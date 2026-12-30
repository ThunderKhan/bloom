#pragma once
#define NOMINMAX
#include <windows.h>
#include <winrt/base.h>
#include <filesystem>
#include <array>
#include "json.h"

namespace bloom::recover {
using Path = std::filesystem::path;
struct File {
    enum Mode { Read, Lock, Directory, Create };
    Path path;
    winrt::handle h;
    explicit File(Path p, Mode mode = Read) : path(p) {
        bool dir = mode == Directory;
        HANDLE raw = CreateFileW(p.c_str(), dir ? FILE_READ_ATTRIBUTES :
            mode == Create ? GENERIC_WRITE : GENERIC_READ,
            mode == Read ? FILE_SHARE_READ : dir ? FILE_SHARE_READ | FILE_SHARE_WRITE : 0,
            nullptr, mode == Create ? CREATE_NEW : OPEN_EXISTING,
            FILE_FLAG_OPEN_REPARSE_POINT | (dir ? FILE_FLAG_BACKUP_SEMANTICS : 0), nullptr);
        if (raw == INVALID_HANDLE_VALUE) {
            auto err = GetLastError();
            if (mode != Create && (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND))
                throw Reason::Missing;
            throw err == ERROR_SHARING_VIOLATION ? Reason::Busy : Reason::IO;
        }
        h.attach(raw);
        BY_HANDLE_FILE_INFORMATION info{};
        wchar_t name[32768];
        auto n = GetFinalPathNameByHandleW(raw, name, 32768, 0);
        need(GetFileInformationByHandle(raw, &info) && n && n < 32768 &&
            !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
            bool(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == dir &&
            (dir || info.nNumberOfLinks == 1) &&
            !_wcsicmp(name, (L"\\\\?\\" + path.native()).c_str()), Reason::Unsafe);
    }
    Tick size() const {
        LARGE_INTEGER n{};
        need(GetFileSizeEx(h.get(), &n) && n.QuadPart >= 0, Reason::IO);
        return n.QuadPart;
    }
    void rewind() const {
        need(SetFilePointerEx(h.get(), {}, nullptr, FILE_BEGIN), Reason::IO);
    }
    DWORD read(void* buf, DWORD n) const {
        DWORD got{};
        need(ReadFile(h.get(), buf, n, &got, nullptr), Reason::IO);
        return got;
    }
    string document() const {
        auto n = size();
        need(n <= 16*1024*1024, Reason::Limit);
        string data(static_cast<size_t>(n), 0);
        need(read(data.data(), DWORD(n)) == n, Reason::IO);
        return data;
    }
    void rows(auto consume) const {
        string line;
        std::array<char,8192> buf;
        while (auto n = read(buf.data(), DWORD(buf.size()))) {
            for (DWORD i = 0; i < n; ++i) {
                if (buf[i] == '\n') {
                    consume(line);
                    line.clear();
                } else {
                    need(line.size() < 65536, Reason::Limit);
                    line += buf[i];
                }
            }
        }
        need(line.empty(), Reason::Torn);
    }
    void write(const void* buf, DWORD n) {
        DWORD done{};
        need(WriteFile(h.get(), buf, n, &done, nullptr) && done == n, Reason::IO);
    }
    void append(const string& data) { write(data.data(), DWORD(data.size())); }
    void flush() { need(FlushFileBuffers(h.get()), Reason::IO); }
    void copy(Path to) const {
        File out(to, Create);
        rewind();
        std::array<char,65536> buf;
        while (auto n = read(buf.data(), DWORD(buf.size()))) out.write(buf.data(), n);
        out.flush();
    }
};
inline void save(Path path, const string& data) {
    File out(path, File::Create);
    out.append(data);
    out.flush();
}
inline vector<File> pin(Path path) {
    need(path.is_absolute() && path.extension() == L".bloom" &&
        path.root_name().native().size() == 2 && path.native().find(L':',2) == string::npos &&
        path == path.lexically_normal(), Reason::Unsafe);
    Path current = path.root_path();
    wchar_t fs[32]{};
    need(GetDriveTypeW(current.c_str()) == DRIVE_FIXED &&
        GetVolumeInformationW(current.c_str(), nullptr, 0, nullptr, nullptr, nullptr, fs, 32) &&
        !_wcsicmp(fs,L"NTFS"), Reason::Unsafe);
    vector<File> pins;
    for (auto& part : path.relative_path()) {
        need(!part.empty() && part != "." && part != "..", Reason::Unsafe);
        current /= part;
        pins.emplace_back(current, File::Directory);
    }
    pins.emplace_back(path / "project.lock", File::Lock);
    return pins;
}
}
