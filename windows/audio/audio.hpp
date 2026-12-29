#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <ks.h>
#include <ksmedia.h>
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace bloom::audio {
using Microsoft::WRL::ComPtr;
using Us = int64_t;
enum class Track { mic, mix };
enum class Status { ok, permission, unsupported, lost, discontinuity, overflow, invalid };
inline Status classify(HRESULT hr) {
    if (hr == E_ACCESSDENIED) return Status::permission;
    if (hr == AUDCLNT_E_UNSUPPORTED_FORMAT) return Status::unsupported;
    return FAILED(hr) ? Status::lost : Status::ok;
}

struct Packet {
    const BYTE* data{};
    UINT32 frames{};
    DWORD flags{};
    UINT64 position{}, qpc100ns{};
};
struct Format {
    unsigned rate{}, channels{};
    bool floating{};
};
class Endpoint {
    ComPtr<IAudioClient> client;
    ComPtr<IAudioCaptureClient> reader;
    bool running{};
public:
    Endpoint() = default;
    Endpoint(const Endpoint&) = delete;
    ~Endpoint() { close(); }
    void close() {
        if (running) client->Stop();
        running = false;
        reader.Reset();
        client.Reset();
    }
    Status open(Track track, const std::wstring& id, Format& format) {
        if (id.empty() || id.find(L'\0') != std::wstring::npos) return Status::invalid;
        ComPtr<IMMDeviceEnumerator> devices;
        HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                      IID_PPV_ARGS(&devices));
        if (FAILED(hr)) return classify(hr);
        ComPtr<IMMDevice> device;
        if (FAILED(hr = devices->GetDevice(id.c_str(), &device))) return classify(hr);
        ComPtr<IMMEndpoint> endpoint;
        EDataFlow flow{};
        if (FAILED(device.As(&endpoint)) || FAILED(endpoint->GetDataFlow(&flow)) ||
            flow != (track == Track::mic ? eCapture : eRender)) return Status::unsupported;
        if (FAILED(hr = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                                         reinterpret_cast<void**>(client.GetAddressOf()))))
            return classify(hr);
        WAVEFORMATEX* w{};
        if (FAILED(hr = client->GetMixFormat(&w))) return classify(hr);
        unsigned tag = w->wFormatTag;
        if (tag == WAVE_FORMAT_EXTENSIBLE && w->cbSize >= 22) {
            auto& sub = reinterpret_cast<WAVEFORMATEXTENSIBLE*>(w)->SubFormat;
            if (sub == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT) tag = WAVE_FORMAT_IEEE_FLOAT;
            if (sub == KSDATAFORMAT_SUBTYPE_PCM) tag = WAVE_FORMAT_PCM;
        }
        format = {w->nSamplesPerSec, w->nChannels, tag == WAVE_FORMAT_IEEE_FLOAT};
        if (format.channels < 1 || format.channels > 2 ||
            format.rate < 8000 || format.rate > 192000 ||
            !(format.floating || tag == WAVE_FORMAT_PCM) ||
            w->wBitsPerSample != (format.floating ? 32 : 16) ||
            w->nBlockAlign != w->nChannels * (w->wBitsPerSample / 8))
            hr = AUDCLNT_E_UNSUPPORTED_FORMAT;
        else
            hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED,
                track == Track::mix ? AUDCLNT_STREAMFLAGS_LOOPBACK : 0,
                2500000, 0, w, nullptr);
        CoTaskMemFree(w);
        if (FAILED(hr)) return classify(hr);
        if (FAILED(hr = client->GetService(IID_PPV_ARGS(&reader)))) return classify(hr);
        hr = client->Start();
        running = SUCCEEDED(hr);
        return classify(hr);
    }
    Status read(Packet& p) {
        BYTE* data{};
        HRESULT hr = reader->GetBuffer(&data, &p.frames, &p.flags, &p.position, &p.qpc100ns);
        p.data = data;
        return classify(hr);
    }
    Status release(UINT32 frames) { return classify(reader->ReleaseBuffer(frames)); }
};

// One instance per uninterrupted interval. Session supplies the common start
// in QPC microseconds and the active project offset, including prior groups.
struct Origin { Us wall, active; };
constexpr Us limit = INT64_MAX / 96000 - 1000000;
using Tick = int64_t; // WASAPI QPC units, 100 ns. 48000 / 10000000 = 3 / 625.
constexpr int64_t first(Tick ticks) { return (ticks * 3 + 624) / 625; }
constexpr Tick cutoff(Us stop) { return stop > limit ? INT64_MAX : stop * 10; }

struct Stream {
    Format format{};
    std::vector<float> pending;
    UINT64 nextPosition{};
    Tick previous{}, duration{};
    unsigned count{};

    template<class Sink>
    Status render(Track track, Origin origin, Tick until, Us stop, Sink& sink) {
        Tick span = until - previous;
        if (span <= 0 || span > 3000000 || std::abs(span * format.rate - Tick(count) * 10000000)
                         > Tick(count) * 200000 + 2 * format.rate)
            return Status::discontinuity;
        duration = span;
        Tick begin = std::max(previous, origin.wall * 10);
        Tick end = std::min(until, cutoff(stop));
        if (begin >= end) return Status::ok;
        // Restrict both interpolation taps to eligible samples.
        auto source = [&](Tick t) { return ((t - previous) * count + span - 1) / span; };
        Us low = source(begin), high = source(end) - 1;
        if (low > high) return Status::discontinuity;
        Tick base = (origin.active - origin.wall) * 10 + previous;
        Us last = first(base + end - previous);
        for (Us i = first(base + begin - previous); i < last; ++i) {
            double x = double(i * 625 - base * 3) * count / (3.0 * span);
            x = std::clamp(x, double(low), double(high));
            Us a = Us(x), b = std::min(a + 1, high);
            int16_t pcm[2]{};
            for (unsigned c = 0; c < format.channels; ++c) {
                double value = std::lerp(double(pending[a * format.channels + c]),
                                         double(pending[b * format.channels + c]), x - a);
                pcm[c] = int16_t(std::clamp(std::round(value * 32768), -32768.0, 32767.0));
            }
            if (!sink(track, i, pcm, format.channels)) return Status::overflow;
        }
        return Status::ok;
    }

    template<class Sink>
    Status accept(Track track, Origin origin, Packet p, Us stop, Sink& sink) {
        if (p.frames > format.rate / 4) return Status::overflow;
        if (p.qpc100ns > UINT64(limit * 10) || p.position > UINT64_MAX - p.frames ||
            (p.flags & AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR) ||
            (count && (p.position != nextPosition ||
                       (p.flags & AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY))))
            return Status::discontinuity;
        Tick now = Tick(p.qpc100ns);
        if (count) {
            Status result = render(track, origin, now, stop, sink);
            if (result != Status::ok) return result;
            duration = (duration * p.frames + count / 2) / count;
        } else duration = (Tick(p.frames) * 10000000 + format.rate / 2) / format.rate;
        previous = now;
        count = p.frames;
        nextPosition = p.position + count;
        pending.resize(count * format.channels);
        if (p.flags & AUDCLNT_BUFFERFLAGS_SILENT) std::fill(pending.begin(), pending.end(), 0.f);
        else if (!p.data) return Status::lost;
        else if (format.floating) {
            std::memcpy(pending.data(), p.data, pending.size() * sizeof(float));
            for (float x : pending) if (!std::isfinite(x)) return Status::unsupported;
        } else {
            for (size_t i = 0; i < pending.size(); ++i) {
                int16_t sample;
                std::memcpy(&sample, p.data + i * 2, 2);
                pending[i] = sample / 32768.f;
            }
        }
        return Status::ok;
    }
};

template<class Device = Endpoint>
class Capture {
    Device devices[2];
    Stream streams[2];
    bool selected[2]{}, live{};
    Origin origin{};
public:
    Capture() = default;
    Capture(const Capture&) = delete;
    ~Capture() { close(); }
    Status close(Status result = Status::ok) {
        for (unsigned i = 0; i < 2; ++i) {
            if (selected[i]) devices[i].close();
            selected[i] = false;
            streams[i] = {};
        }
        live = false;
        return result;
    }
    Status start(const std::wstring* mic, const std::wstring* mix, Origin start) {
        if (live || start.wall < 0 || start.wall > limit ||
            start.active < 0 || start.active > limit) return Status::invalid;
        origin = start;
        for (unsigned i = 0; i < 2; ++i) {
            auto id = i ? mix : mic;
            if (!id) continue;
            selected[i] = true;
            auto& s = streams[i];
            Status result = devices[i].open(Track(i), *id, s.format);
            if (result != Status::ok) return close(result);
            try { s.pending.reserve(s.format.rate / 4 * s.format.channels); }
            catch (...) { return close(Status::overflow); }
        }
        live = true;
        return Status::ok;
    }
    // Poll both once, or drain to an exclusive wall-time cutoff and close.
    template<class Sink>
    Status poll(Sink& sink, Us stop = INT64_MAX) {
        if (!live) return Status::invalid;
        if (stop < origin.wall || (stop != INT64_MAX && stop > limit)) return close(Status::invalid);
        bool finishing = stop != INT64_MAX;
        for (unsigned i = 0; i < 2; ++i) {
            if (!selected[i]) continue;
            auto& s = streams[i];
            auto& device = devices[i];
            do {
                Packet p{};
                Status result = device.read(p);
                if (result != Status::ok) return close(result);
                if (!p.frames) break;
                try { result = s.accept(Track(i), origin, p, stop, sink); }
                catch (...) { result = Status::overflow; }
                auto released = device.release(p.frames);
                if (result != Status::ok) return close(result);
                if (released != Status::ok) return close(released);
            } while (finishing && s.previous < cutoff(stop));
            if (finishing && s.count && s.previous < cutoff(stop)) {
                Status result;
                try { result = s.render(Track(i), origin, s.previous + s.duration, stop, sink); }
                catch (...) { result = Status::overflow; }
                if (result != Status::ok) return close(result);
            }
        }
        return finishing ? close() : Status::ok;
    }
};
} // namespace bloom::audio
