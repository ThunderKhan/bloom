// Optional, attended-only timing probe. No input samples leave these functions.
#pragma once
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <d3d11.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <windows.graphics.capture.interop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <memory>
#include <ks.h>
#include <ksmedia.h>
#include <cmath>
#include "markers.h"
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "mf.lib")
#pragma comment(lib, "ole32.lib")

struct Timing {
    LONGLONG first = 0, last = 0;
    unsigned count = 0;
    Markers markers;
    void add(LONGLONG time) {
        if (count && time <= last) throw std::runtime_error("Non-monotonic source time");
        if (!count++) first = time;
        last = time;
    }
    void report(const char* name) const {
        std::cout << name << " count=" << count << " source_span_ms=" << (last-first)/10000.0 << '\n';
        if (count < 2) throw std::runtime_error("Insufficient samples");
    }
};

static Timing watchCamera() {
    winrt::init_apartment();
    com_ptr<IMFAttributes> attrs;
    check_hresult(MFCreateAttributes(attrs.put(), 1));
    check_hresult(attrs->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE,
                                 MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID));
    IMFActivate** list = nullptr;
    UINT32 count = 0;
    check_hresult(MFEnumDeviceSources(attrs.get(), &list, &count));
    com_ptr<IMFActivate> device;
    if (count == 1) device.attach(list[0]);
    else for (UINT32 i = 0; i < count; ++i) list[i]->Release();
    CoTaskMemFree(list);
    if (!device) throw std::runtime_error("Connect exactly one test camera");
    auto source = com_ptr<IMFMediaSource>{};
    check_hresult(device->ActivateObject(IID_PPV_ARGS(source.put())));
    Timing timing;
    try {
        com_ptr<IMFSourceReader> reader;
        check_hresult(attrs->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE));
        check_hresult(MFCreateSourceReaderFromMediaSource(source.get(), attrs.get(), reader.put()));
        const DWORD video = static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM);
        com_ptr<IMFMediaType> rgb, actual;
        check_hresult(MFCreateMediaType(rgb.put()));
        check_hresult(rgb->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video));
        check_hresult(rgb->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32));
        check_hresult(reader->SetCurrentMediaType(video, nullptr, rgb.get()));
        check_hresult(reader->GetCurrentMediaType(video, actual.put()));
        UINT32 width = 0, height = 0;
        check_hresult(MFGetAttributeSize(actual.get(), MF_MT_FRAME_SIZE, &width, &height));
        if (!width || !height || width > 4096 || height > 4096)
            throw std::runtime_error("Unsupported camera size");
        const auto stop = Clock::now() + 36s;
        while (Clock::now() < stop) {
            DWORD flags = 0;
            LONGLONG timestamp = 0;
            com_ptr<IMFSample> sample;
            check_hresult(reader->ReadSample(video, 0, nullptr,
                                             &flags, &timestamp, sample.put()));
            if (flags & (MF_SOURCE_READERF_ENDOFSTREAM | MF_SOURCE_READERF_ERROR))
                throw std::runtime_error("Camera stopped");
            if (!sample) continue;
            UINT64 qpc;
            check_hresult(sample->GetUINT64(MFSampleExtension_DeviceTimestamp, &qpc));
            timing.add(qpc);
            com_ptr<IMFMediaBuffer> pixels;
            check_hresult(sample->ConvertToContiguousBuffer(pixels.put()));
            BYTE* bytes = nullptr;
            DWORD length = 0;
            check_hresult(pixels->Lock(&bytes, nullptr, &length));
            const bool packed = length == width * height * 4;
            const bool bright = packed && bytes[4 * (width * (height/2) + width/2) + 1] >= 128;
            check_hresult(pixels->Unlock());
            if (!packed) throw std::runtime_error("Expected packed RGB32");
            timing.markers.observe(qpc, bright);
        }
    } catch (...) {
        source->Shutdown();
        throw;
    }
    check_hresult(source->Shutdown());
    return timing;
}

static Timing watchAudio(bool loopback) {
    winrt::init_apartment();
    com_ptr<IMMDeviceEnumerator> devices;
    check_hresult(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                   IID_PPV_ARGS(devices.put())));
    com_ptr<IMMDevice> device;
    check_hresult(devices->GetDefaultAudioEndpoint(loopback ? eRender : eCapture,
                                                  eConsole, device.put()));
    com_ptr<IAudioClient> client;
    check_hresult(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, client.put_void()));
    WAVEFORMATEX* raw = nullptr;
    check_hresult(client->GetMixFormat(&raw));
    std::unique_ptr<WAVEFORMATEX, decltype(&CoTaskMemFree)> format(raw, CoTaskMemFree);
    const bool floats = format->wFormatTag == WAVE_FORMAT_IEEE_FLOAT ||
        (format->wFormatTag == WAVE_FORMAT_EXTENSIBLE && format->cbSize >= 22 &&
         reinterpret_cast<WAVEFORMATEXTENSIBLE*>(raw)->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT);
    if (!floats || format->wBitsPerSample != 32 || format->nChannels == 0 ||
        format->nBlockAlign != 4 * format->nChannels || !format->nSamplesPerSec)
        throw std::runtime_error("Expected float32 audio endpoints");
    check_hresult(client->Initialize(AUDCLNT_SHAREMODE_SHARED,
        loopback ? AUDCLNT_STREAMFLAGS_LOOPBACK : 0, 1000000, 0, format.get(), nullptr));
    com_ptr<IAudioCaptureClient> stream;
    check_hresult(client->GetService(IID_PPV_ARGS(stream.put())));
    Timing timing;
    check_hresult(client->Start());
    const auto stop = Clock::now() + 36s;
    while (Clock::now() < stop) {
        UINT32 frames = 0;
        check_hresult(stream->GetNextPacketSize(&frames));
        if (!frames) {
            std::this_thread::sleep_for(3ms);
            continue;
        }
        BYTE* data = nullptr;
        DWORD flags = 0;
        UINT64 qpc = 0;
        check_hresult(stream->GetBuffer(&data, &frames, &flags, nullptr, &qpc));
        UINT32 hit = 0;
        if (flags & AUDCLNT_BUFFERFLAGS_SILENT) hit = frames;
        else while (hit < frames) {
            float level;
            std::memcpy(&level, data + hit * format->nBlockAlign, sizeof level);
            if (std::abs(level) > 0.04f) break;
            ++hit;
        }
        check_hresult(stream->ReleaseBuffer(frames));
        timing.markers.observe(qpc + hit * 10000000LL / format->nSamplesPerSec, hit < frames);
        if ((flags & AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR) ||
            (timing.count && (flags & AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY)))
            throw std::runtime_error("Audio clock discontinuity");
        timing.add(qpc);
    }
    check_hresult(client->Stop());
    return timing;
}

static Timing watchDisplay() {
    namespace capture = winrt::Windows::Graphics::Capture;
    namespace dx = winrt::Windows::Graphics::DirectX;
    com_ptr<ID3D11Device> d3d;
    check_hresult(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, d3d.put(), nullptr, nullptr));
    com_ptr<::IInspectable> inspectable;
    check_hresult(CreateDirect3D11DeviceFromDXGIDevice(d3d.as<IDXGIDevice>().get(), inspectable.put()));
    const auto device = inspectable.as<dx::Direct3D11::IDirect3DDevice>();
    auto factory = winrt::get_activation_factory<capture::GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
    capture::GraphicsCaptureItem item{nullptr};
    check_hresult(factory->CreateForMonitor(MonitorFromPoint(POINT{}, MONITOR_DEFAULTTOPRIMARY),
        winrt::guid_of<capture::GraphicsCaptureItem>(), winrt::put_abi(item)));
    auto pool = capture::Direct3D11CaptureFramePool::CreateFreeThreaded(
        device, dx::DirectXPixelFormat::B8G8R8A8UIntNormalized, 3, item.Size());
    auto session = pool.CreateCaptureSession(item);
    Timing timing;
    com_ptr<ID3D11DeviceContext> context;
    d3d->GetImmediateContext(context.put());
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = desc.Height = desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    com_ptr<ID3D11Texture2D> pixel;
    check_hresult(d3d->CreateTexture2D(&desc, nullptr, pixel.put()));
    session.StartCapture();
    const auto stop = Clock::now() + 36s;
    while (Clock::now() < stop) {
        if (auto frame = pool.TryGetNextFrame()) {
            timing.add(frame.SystemRelativeTime().count());
            auto surface = frame.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
            com_ptr<ID3D11Texture2D> texture;
            check_hresult(surface->GetInterface(IID_PPV_ARGS(texture.put())));
            D3D11_TEXTURE2D_DESC size{};
            texture->GetDesc(&size);
            UINT x = size.Width / 2, y = size.Height / 2;
            D3D11_BOX box{x, y, 0, x+1, y+1, 1};
            context->CopySubresourceRegion(pixel.get(), 0, 0, 0, 0, texture.get(), 0, &box);
            D3D11_MAPPED_SUBRESOURCE mapped{};
            check_hresult(context->Map(pixel.get(), 0, D3D11_MAP_READ, 0, &mapped));
            bool bright = static_cast<const BYTE*>(mapped.pData)[1] >= 128;
            context->Unmap(pixel.get(), 0);
            timing.markers.observe(timing.last, bright);
            frame.Close();
        } else std::this_thread::sleep_for(3ms);
    }
    session.Close();
    pool.Close();
    return timing;
}

static void exerciseDevices() {
    winrt::init_apartment();
    auto camera = std::async(std::launch::async, watchCamera);
    auto microphone = std::async(std::launch::async, watchAudio, false);
    auto playback = std::async(std::launch::async, watchAudio, true);
    auto screen = watchDisplay();
    auto cam = camera.get();
    auto mic = microphone.get();
    auto mix = playback.get();
    screen.report("WGC");
    cam.report("Source Reader");
    mic.report("WASAPI mic");
    mix.report("WASAPI mix");
    auto compare = [](const char* pair, const Timing& a, const Timing& b) {
        auto offset = a.markers.worstOffset(b.markers);
        std::cout << pair << " absolute peak ms=" << offset / 10000.0 << std::endl;
        if (offset > 800000) throw std::runtime_error("Physical offset exceeds 80 ms");
    };
    compare("screen/mix", screen, mix);
    compare("camera/mic", cam, mic);
    compare("screen/camera", screen, cam);
    compare("screen/mic", screen, mic);
    compare("camera/mix", cam, mix);
    compare("mic/mix", mic, mix);
}
