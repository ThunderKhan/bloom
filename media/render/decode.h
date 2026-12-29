#pragma once
#define NOMINMAX
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <source_location>
#include <stdexcept>
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include "compositor.h"

namespace bloom::render {
using Time = int64_t;
namespace fs = std::filesystem;
inline void require(bool ok, std::source_location where=std::source_location::current()) {
    if (!ok) throw std::runtime_error(std::string(where.function_name())+" line "+std::to_string(where.line()));
}
inline Time tick(Time t, int rate) {
    return t/1000000*rate + (t%1000000*rate+999999)/1000000;
}

// Only verified T008 groups under the host's locked project root.
struct Group { Time start, end; };
struct Audio { int channels=0; double gain=1; bool muted=false; };
struct Revision {
    fs::path root;
    std::vector<Group> groups;
    Time start, end;
    bool camera=false, reduced=false;
    Audio mic, playback;
    std::vector<Time> scenes, marks;
    std::vector<double> boxes, points;
};

class Video {
    com_ptr<IMFSourceReader> reader;
    fs::path file;
    Time next=0;
    Bytes pixels;
public:
    const Bytes& read(const fs::path& path, Time frame, UINT32 width, UINT32 height) {
        constexpr DWORD stream = static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM);
        require(frame>=0 && frame<150);
        if (!reader || path!=file || frame<next-1) {
            com_ptr<IMFSourceReader> fresh;
            check_hresult(MFCreateSourceReaderFromURL(path.c_str(),nullptr,fresh.put()));
            com_ptr<IMFMediaType> type;
            check_hresult(fresh->GetNativeMediaType(stream,0,type.put()));
            UINT32 nw{},nh{};
            check_hresult(MFGetAttributeSize(type.get(),MF_MT_FRAME_SIZE,&nw,&nh));
            require(nw==width && nh==height);
            type=nullptr;
            check_hresult(MFCreateMediaType(type.put()));
            check_hresult(type->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video));
            check_hresult(type->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_NV12));
            check_hresult(fresh->SetCurrentMediaType(stream,nullptr,type.get()));
            file=path;
            reader=std::move(fresh);
            next=0;
        }
        while (next<=frame) {
            com_ptr<IMFSample> sample;
            DWORD flags{};
            LONGLONG pts{};
            check_hresult(reader->ReadSample(stream,0,nullptr,&flags,&pts,sample.put()));
            auto expected=next*10000000/30;
            require(sample && pts>=expected-1000 && pts<=expected+1000 &&
                !(flags & (MF_SOURCE_READERF_ERROR|MF_SOURCE_READERF_STREAMTICK)));
            com_ptr<IMFMediaType> actual;
            check_hresult(reader->GetCurrentMediaType(stream,actual.put()));
            UINT32 w{},h{};
            GUID format{};
            check_hresult(actual->GetGUID(MF_MT_SUBTYPE,&format));
            check_hresult(MFGetAttributeSize(actual.get(),MF_MT_FRAME_SIZE,&w,&h));
            // Some H.264 transforms report macroblock-aligned 1088-line surfaces.
            // Keep the verified 1080 visible rows and locate UV after the padded Y plane.
            require(format==MFVideoFormat_NV12 && width==w &&
                (height==h || (height==1080 && h==1088)));
            com_ptr<IMFMediaBuffer> buffer;
            check_hresult(sample->ConvertToContiguousBuffer(buffer.put()));
            pixels.resize(w*h*3/2);
            if (auto image=buffer.try_as<IMF2DBuffer>()) {
                check_hresult(image->ContiguousCopyTo(pixels.data(),static_cast<DWORD>(pixels.size())));
            } else {
                BYTE* bytes{};
                DWORD size{};
                check_hresult(buffer->Lock(&bytes,nullptr,&size));
                if (size==pixels.size()) memcpy(pixels.data(),bytes,size);
                check_hresult(buffer->Unlock());
                require(size==pixels.size());
            }
            if (h!=height) {
                memmove(pixels.data()+w*height,pixels.data()+w*h,w*height/2);
                pixels.resize(w*height*3/2);
            }
            ++next;
        }
        return pixels;
    }
};

// T008 writes canonical 44-byte PCM16 headers. Read only a requested slice.
inline void append(const fs::path& path, Audio a, Time offset, Time count, std::vector<double>& dest) {
    if (a.muted || !a.channels) return;
    std::ifstream stream(path,std::ios::binary);
    DWORD hdr[11]{};
    stream.read(reinterpret_cast<char*>(hdr),sizeof hdr);
    require(stream && hdr[0]==0x46464952 && hdr[2]==0x45564157 && hdr[3]==0x20746d66 &&
        hdr[4]==16 && hdr[5]==((DWORD(a.channels)<<16)|1) && hdr[6]==48000 &&
        hdr[8]==((16u<<16)|DWORD(2*a.channels)) && hdr[9]==0x61746164 &&
        (offset+count)*2*a.channels<=hdr[10]);
    stream.seekg(44+offset*2*a.channels);
    std::vector<int16_t> samples(static_cast<size_t>(count*a.channels));
    stream.read(reinterpret_cast<char*>(samples.data()),count*2*a.channels);
    require(stream.good());
    for (size_t i=0;i<samples.size();i+=a.channels) {
        dest.push_back(samples[i]/32768.);
        dest.push_back(a.channels==1 ? 0. : samples[i+1]/32768.);
    }
}
}
