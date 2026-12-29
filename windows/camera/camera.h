#pragma once
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <winrt/base.h>
#include <stop_token>
#include <mutex>
#include <string>
#include <cstdint>

namespace bloom::camera {
using winrt::check_hresult;
using winrt::com_ptr;
enum class Result { disabled, cancelled, permission, unsupported, lost, clock, overload };
struct Mode {
    UINT32 width, height, numerator, denominator;
    bool supported() const noexcept {
        return height && width >= height && width <= 1280 && height <= 720 &&
               numerator && denominator && numerator <= 30ULL * denominator;
    }
};

// Calibrate once per stream. The session clock handles pause intervals and trim.
class Calibration {
    int64_t first = -1, last = -1, anchor = 0, previous = -1;
public:
    bool map(int64_t ticks100ns, int64_t nowUs, int64_t& mappedUs) noexcept {
        if (ticks100ns <= last || nowUs < 0 || nowUs < previous) return false;
        if (first < 0) {
            first = ticks100ns;
            anchor = nowUs;
        }
        const auto delta = (ticks100ns - first) / 10;
        if (delta > INT64_MAX - anchor) return false;
        mappedUs = anchor + delta;
        if (mappedUs - nowUs > 80000 || nowUs - mappedUs > 80000) return false;
        last = ticks100ns;
        previous = nowUs;
        return true;
    }
};

struct Packet {
    com_ptr<IMFSample> sample;
    int64_t ticks100ns = 0;
    bool discontinuity = false;
};

class Reader {
    com_ptr<IMFMediaSource> source;
    com_ptr<IMFSourceReader> reader;
    static constexpr DWORD video = static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM);
    std::once_flag shutdown;

public:
    ~Reader() { cancel(); }
    void cancel() noexcept {
        // May run on the cancelling MTA thread to unblock a synchronous read.
        std::call_once(shutdown, [this] { if (source) source->Shutdown(); });
    }

    Mode open(const std::wstring& link) {
        com_ptr<IMFAttributes> attributes;
        check_hresult(MFCreateAttributes(attributes.put(), 2));
        check_hresult(attributes->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE,
                                          MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID));
        check_hresult(attributes->SetString(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_SYMBOLIC_LINK,
                                            link.c_str()));
        check_hresult(MFCreateDeviceSource(attributes.get(), source.put()));
        check_hresult(attributes->DeleteAllItems());
        check_hresult(attributes->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE));
        check_hresult(attributes->SetUINT32(MF_SOURCE_READER_DISCONNECT_MEDIASOURCE_ON_SHUTDOWN, TRUE));
        check_hresult(MFCreateSourceReaderFromMediaSource(source.get(), attributes.get(), reader.put()));
        com_ptr<IMFMediaType> rgb, actual;
        check_hresult(MFCreateMediaType(rgb.put()));
        check_hresult(rgb->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video));
        check_hresult(rgb->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32));
        check_hresult(reader->SetCurrentMediaType(video, nullptr, rgb.get()));
        check_hresult(reader->GetCurrentMediaType(video, actual.put()));
        Mode mode{};
        GUID subtype{};
        check_hresult(actual->GetGUID(MF_MT_SUBTYPE, &subtype));
        if (subtype != MFVideoFormat_RGB32) return {};
        check_hresult(MFGetAttributeSize(actual.get(), MF_MT_FRAME_SIZE, &mode.width, &mode.height));
        check_hresult(MFGetAttributeRatio(actual.get(), MF_MT_FRAME_RATE,
                                         &mode.numerator, &mode.denominator));
        return mode;
    }

    Packet next() {
        Packet packet;
        DWORD flags = 0;
        check_hresult(reader->ReadSample(video, 0, nullptr, &flags,
                                         &packet.ticks100ns, packet.sample.put()));
        if (flags & (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_ENDOFSTREAM |
                     MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED | MF_SOURCE_READERF_NATIVEMEDIATYPECHANGED))
            winrt::throw_hresult(MF_E_SHUTDOWN);
        packet.discontinuity = (flags & MF_SOURCE_READERF_STREAMTICK) ||
            (packet.sample && MFGetAttributeUINT32(packet.sample.get(), MFSampleExtension_Discontinuity, FALSE));
        return packet;
    }
};

// One fresh reader per invocation. Sink borrows the frame for this call only.
template<class Source = Reader, class Clock, class Sink>
Result run(bool enabled, const std::wstring& link, std::stop_token stop,
           Clock nowUs, Sink consume) noexcept {
    if (!enabled) return Result::disabled;
    if (stop.stop_requested()) return Result::cancelled;
    if (link.empty() || link.find(L'\0') != std::wstring::npos) return Result::unsupported;
    try {
        Source device;
        auto mode = device.open(link);
        if (!mode.supported()) return Result::unsupported;
        std::stop_callback cancel(stop, [&device]() noexcept { device.cancel(); });
        Calibration clock;
        bool started = false;
        while (!stop.stop_requested()) {
            auto packet = device.next();
            if (stop.stop_requested()) break;
            if (packet.discontinuity && started) return Result::clock;
            if (!packet.sample) return Result::lost;
            int64_t mappedUs;
            if (!clock.map(packet.ticks100ns, nowUs(), mappedUs)) return Result::clock;
            started = true;
            if (!consume(mode, packet.sample.get(), mappedUs)) return Result::overload;
        }
        return Result::cancelled;
    } catch (const winrt::hresult_error& error) {
        if (stop.stop_requested()) return Result::cancelled;
        if (error.code() == E_ACCESSDENIED) return Result::permission;
        if (error.code() == MF_E_INVALIDMEDIATYPE) return Result::unsupported;
        return Result::lost;
    } catch (...) {
        return Result::lost;
    }
}
}
