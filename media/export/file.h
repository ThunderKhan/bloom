#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <winrt/base.h>
#include <filesystem>
#include <vector>
#include <memory>
#include <cmath>
#include <algorithm>

namespace bloom::delivery {
namespace fs=std::filesystem;
using namespace winrt;
using Time=int64_t;
enum class Failure { path, space, invalid, cancelled, publish };
inline void require(bool ok, Failure why=Failure::invalid) { if (!ok) throw why; }

// Pin ancestors against rename and compare physical directory IDs, including short aliases.
struct Directory {
    std::vector<handle> pins;
    FILE_ID_INFO id{};
    Directory(fs::path path,const FILE_ID_INFO* forbidden=nullptr) {
        auto drive=path.root_name().wstring();
        require(path.native().find(L'\0')==std::wstring::npos && path.is_absolute() && drive.size()==2 && drive[1]==':' &&
                GetDriveTypeW(path.root_path().c_str())==DRIVE_FIXED,Failure::path);
        // A SUBST drive rooted inside the project would skip the forbidden ancestor.
        wchar_t device[512]{};
        require(QueryDosDeviceW(drive.c_str(),device,512) &&
                std::wstring_view(device).starts_with(L"\\Device\\HarddiskVolume") &&
                !wcschr(device+8,L'\\'),Failure::path);
        fs::path here=path.root_path();
        auto lock=[&] {
            HANDLE h=CreateFileW(here.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
                nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
            require(h!=INVALID_HANDLE_VALUE,Failure::path);
            handle pin{h};
            BY_HANDLE_FILE_INFORMATION info{};
            require(GetFileInformationByHandle(h,&info) &&
                (info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) &&
                !(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT) &&
                GetFileInformationByHandleEx(h,FileIdInfo,&id,sizeof id) &&
                (!forbidden || memcmp(&id,forbidden,sizeof id)),Failure::path);
            pins.push_back(std::move(pin));
        };
        lock();
        for(auto& part:path.relative_path()) {
            auto s=part.wstring();
            require(!s.empty() && s.find_first_of(L":/\\")==s.npos &&
                s.back()!=L'.' && s.back()!=L' ',Failure::path);
            here/=part;
            lock();
        }
    }
};

// A seekable stream over the exclusive file. MF never resolves a writable path.
struct Stream : implements<Stream,IStream> {
    std::shared_ptr<handle> file;
    explicit Stream(std::shared_ptr<handle> h):file(std::move(h)) {}
    HRESULT STDMETHODCALLTYPE Read(void* p,ULONG n,ULONG* out) noexcept override {
        DWORD count{};
        if(!ReadFile(file->get(),p,n,&count,nullptr)) return STG_E_READFAULT;
        if(out) *out=count;
        return count==n?S_OK:S_FALSE;
    }
    HRESULT STDMETHODCALLTYPE Write(const void* p,ULONG n,ULONG* out) noexcept override {
        DWORD count{};
        if(!WriteFile(file->get(),p,n,&count,nullptr)) return STG_E_WRITEFAULT;
        if(out) *out=count;
        return count==n?S_OK:STG_E_MEDIUMFULL;
    }
    HRESULT STDMETHODCALLTYPE Seek(LARGE_INTEGER pos,DWORD origin,ULARGE_INTEGER* result) noexcept override {
        LARGE_INTEGER at{};
        if(!SetFilePointerEx(file->get(),pos,&at,origin)) return STG_E_SEEKERROR;
        if(result) result->QuadPart=at.QuadPart;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetSize(ULARGE_INTEGER n) noexcept override {
        FILE_END_OF_FILE_INFO end{};
        end.EndOfFile.QuadPart=n.QuadPart;
        return SetFileInformationByHandle(file->get(),FileEndOfFileInfo,&end,sizeof end)?S_OK:STG_E_MEDIUMFULL;
    }
    HRESULT STDMETHODCALLTYPE Stat(STATSTG* s,DWORD) noexcept override {
        *s={};
        s->type=STGTY_STREAM;
        s->grfMode=STGM_READWRITE|STGM_SHARE_EXCLUSIVE;
        LARGE_INTEGER size{};
        if(!GetFileSizeEx(file->get(),&size)) return E_FAIL;
        s->cbSize.QuadPart=size.QuadPart;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Commit(DWORD) noexcept override {return FlushFileBuffers(file->get())?S_OK:E_FAIL;}
    HRESULT STDMETHODCALLTYPE Revert() noexcept override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE Clone(IStream**) noexcept override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE LockRegion(ULARGE_INTEGER,ULARGE_INTEGER,DWORD) noexcept override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE UnlockRegion(ULARGE_INTEGER,ULARGE_INTEGER,DWORD) noexcept override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE CopyTo(IStream*,ULARGE_INTEGER,ULARGE_INTEGER*,ULARGE_INTEGER*) noexcept override {return E_NOTIMPL;}
};

inline com_ptr<IMFByteStream> bytes(std::shared_ptr<handle> file) {
    auto stream=make_self<Stream>(file);
    check_hresult(stream->Seek({},STREAM_SEEK_SET,nullptr));
    com_ptr<IMFByteStream> result;
    check_hresult(MFCreateMFByteStreamOnStream(stream.get(),result.put()));
    return result;
}

inline void publish(HANDLE h,const fs::path& path) {
    auto size=DWORD(path.native().size()*sizeof(wchar_t));
    std::vector<BYTE> data(sizeof(FILE_RENAME_INFO)+size);
    auto name=reinterpret_cast<FILE_RENAME_INFO*>(data.data());
    name->FileNameLength=size;
    memcpy(name->FileName,path.c_str(),size);
    require(SetFileInformationByHandle(h,FileRenameInfo,name,DWORD(data.size())),Failure::publish);
}
}
