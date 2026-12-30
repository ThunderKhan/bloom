#pragma once
#include "files.h"
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>

namespace bloom::recover {
inline Tick first(Tick us, int rate) {
    return us/1000000*rate + (us%1000000*rate+999999)/1000000;
}
inline void wave(const File& f, DWORD channels, DWORD samples) {
    DWORD bytes = samples*channels*2;
    std::array<DWORD,11> expected{0x46464952, bytes+36, 0x45564157, 0x20746d66,
        16, (channels<<16)|1, 48000, 96000*channels, (16u<<16)|(2*channels), 0x61746164, bytes};
    decltype(expected) header{};
    need(samples && f.size() == 44+bytes && f.read(header.data(),44) == 44 &&
         header == expected, Reason::Media);
}
inline void video(const File& f, UINT32 width, UINT32 height, Tick count) {
    using winrt::com_ptr;
    auto ok = [](HRESULT hr) { need(SUCCEEDED(hr), Reason::Media); };
    need(count > 0 && count <= 150 && f.size() <= 128*1024*1024, Reason::Media);
    com_ptr<IMFSourceReader> reader;
    ok(MFCreateSourceReaderFromURL(f.path.c_str(), nullptr, reader.put()));
    // MP4 movie timescales may quantize the total to milliseconds. Allow
    // one millisecond (10,000 units of 100 ns), well below one 30 Hz tick.
    constexpr Tick tolerance = 10000;
    const Tick end = count*10000000/30;
    PROPVARIANT duration{};
    auto hr = reader->GetPresentationAttribute(MF_SOURCE_READER_MEDIASOURCE,
                                                MF_PD_DURATION, &duration);
    bool matches = SUCCEEDED(hr) && duration.vt == VT_UI8 &&
        duration.uhVal.QuadPart >= UINT64(end-tolerance) &&
        duration.uhVal.QuadPart <= UINT64(end+tolerance);
    PropVariantClear(&duration);
    need(matches, Reason::Media);
    com_ptr<IMFMediaType> type;
    need(reader->GetNativeMediaType(1,0,type.put()) == MF_E_INVALIDSTREAMNUMBER, Reason::Media);
    ok(reader->GetNativeMediaType(0,0,type.put()));
    GUID codec{};
    UINT32 w{}, h{};
    ok(type->GetGUID(MF_MT_SUBTYPE,&codec));
    ok(MFGetAttributeSize(type.get(), MF_MT_FRAME_SIZE,&w,&h));
    need(codec == MFVideoFormat_H264 && w == width && h == height, Reason::Media);
    type = nullptr;
    ok(MFCreateMediaType(type.put()));
    ok(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video));
    ok(type->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12));
    ok(reader->SetCurrentMediaType(0,nullptr,type.get()));
    for (Tick i = 0; i <= count; ++i) {
        DWORD flags{}, length{};
        Tick time{};
        com_ptr<IMFSample> sample;
        ok(reader->ReadSample(0,0,nullptr,&flags,&time,sample.put()));
        need(!(flags & (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_STREAMTICK |
            MF_SOURCE_READERF_NATIVEMEDIATYPECHANGED)), Reason::Media);
        if (i == count) {
            need(!sample && (flags & MF_SOURCE_READERF_ENDOFSTREAM), Reason::Media);
            return;
        }
        Tick target = i*10000000/30;
        need(sample && time >= target-1000 && time <= target+1000, Reason::Media);
        if (i+1 == count) {
            Tick span{};
            ok(sample->GetSampleDuration(&span));
            need(span >= end-time-tolerance && span <= end-time+tolerance, Reason::Media);
        }
        ok(sample->GetTotalLength(&length));
        need(length >= width*height*3/2, Reason::Media);
    }
}
}
