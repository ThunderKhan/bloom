#pragma once
#define NOMINMAX
#include <windows.h>
#include <filesystem>
#include <cstring>
#include "document.h"

namespace edits {
using Path = std::filesystem::path;
struct Handle {
    HANDLE h;
    explicit Handle(HANDLE file) : h(file) {}
    Handle(const Handle&) = delete;
    ~Handle() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
    void check(const Path& path) const {
        BY_HANDLE_FILE_INFORMATION info{};
        require(h != INVALID_HANDLE_VALUE && GetFileInformationByHandle(h, &info));
        require(!(info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY))
            && info.nNumberOfLinks == 1);
        wchar_t finalName[32768];
        DWORD n = GetFinalPathNameByHandleW(h, finalName, 32768, 0);
        require(n && n < 32768 && !_wcsicmp(finalName, (L"\\\\?\\" + path.native()).c_str()));
    }
    string contents() const {
        LARGE_INTEGER size{}, zero{};
        require(GetFileSizeEx(h, &size) && size.QuadPart >= 0 && size.QuadPart <= static_cast<LONGLONG>(limit));
        require(SetFilePointerEx(h, zero, nullptr, FILE_BEGIN));
        string data(static_cast<size_t>(size.QuadPart), '\0');
        DWORD count{};
        require(ReadFile(h, data.data(), static_cast<DWORD>(data.size()), &count, nullptr)
            && count == data.size());
        return data;
    }
};

// The host holds the exclusive project lock and pins the verified local NTFS
// directory chain throughout review. Only fixed sibling names are accepted.
class Files {
    Path root;
    static std::optional<string> load(const Path& path) {
        Handle file(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
            OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        if (file.h == INVALID_HANDLE_VALUE && GetLastError() == ERROR_FILE_NOT_FOUND)
            return std::nullopt;
        file.check(path);
        return file.contents();
    }

    // Publish by handle so another process cannot exchange the validated
    // temporary file between readback and rename. A crash may leave an orphan.
    void stage(const Path& target, const string& bytes, bool replace, auto verify) {
        auto temp = root / (target.filename().native() + L"-" + std::to_wstring(GetCurrentProcessId()) + L"-"
            + std::to_wstring(GetTickCount64()) + L".tmp");
        Handle file(CreateFileW(temp.c_str(), GENERIC_READ | GENERIC_WRITE | DELETE, 0,
            nullptr, CREATE_NEW, FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
        require(file.h != INVALID_HANDLE_VALUE, Fault::Busy);
        try {
            file.check(temp);
            DWORD count{};
            require(WriteFile(file.h, bytes.data(), static_cast<DWORD>(bytes.size()), &count, nullptr)
                && count == bytes.size() && FlushFileBuffers(file.h), Fault::DiskLow);
            verify(file.contents());
            const auto length = target.native().size() * sizeof(wchar_t);
            require(length < 65536);
            vector<unsigned char> space(sizeof(FILE_RENAME_INFO) + length);
            auto* rename = new (space.data()) FILE_RENAME_INFO{};
            rename->ReplaceIfExists = replace;
            rename->FileNameLength = static_cast<DWORD>(length);
            std::memcpy(rename->FileName, target.c_str(), length);
            require(SetFileInformationByHandle(file.h, FileRenameInfo, rename,
                static_cast<DWORD>(space.size())), Fault::Busy);
        } catch (...) {
            FILE_DISPOSITION_INFO discard{TRUE};
            require(SetFileInformationByHandle(file.h, FileDispositionInfo, &discard, sizeof discard), Fault::Busy);
            throw;
        }
    }
public:
    explicit Files(Path lockedProject) : root(std::move(lockedProject)) {
        require(root.is_absolute() && root.extension() == L".bloom"
            && root.root_name().native().size() == 2 && root == root.lexically_normal());
        require(GetDriveTypeW(root.root_path().c_str()) == DRIVE_FIXED);
        wchar_t fs[32]{};
        require(GetVolumeInformationW(root.root_path().c_str(), nullptr, 0, nullptr, nullptr,
            nullptr, fs, 32) && !_wcsicmp(fs, L"NTFS"));
        Path path = root.root_path();
        for (auto& part : root.relative_path()) {
            path /= part;
            DWORD attr = GetFileAttributesW(path.c_str());
            require(attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)
                && !(attr & FILE_ATTRIBUTE_REPARSE_POINT));
        }
    }
    auto read() const { return load(root / L"edit.json"); }
    auto backup() const { return load(root / L"edit.json.bak"); }
    void publish(const std::optional<string>& old, const string& bytes, auto verify) {
        // Stage and validate the new edit before rotating the backup. A failed
        // primary rename must not consume the previous undo point on disk.
        std::optional<string> prior;
        bool rotated = false;
        auto writeBackup = [&](const string& data) {
            stage(root / L"edit.json.bak", data, true, [&](const string& copy) {
                require(copy == data);
            });
        };
        try {
            stage(root / L"edit.json", bytes, old.has_value(), [&](const string& copy) {
                verify(copy);
                require(read() == old, Fault::Stale);
                if (old) {
                    prior = backup();
                    writeBackup(*old);
                    rotated = true;
                }
            });
        } catch (...) {
            if (rotated && prior) writeBackup(*prior);
            throw;
        }
    }
};
}
