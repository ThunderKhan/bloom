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
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "mf.lib")
#pragma comment(lib, "ole32.lib")

struct Timing {
    LONGLONG first = 0, last = 0;
    unsigned count = 0;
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
        check_hresult(MFCreateSourceReaderFromMediaSource(source.get(), nullptr, reader.put()));
        const auto stop = Clock::now() + 30s;
        while (Clock::now() < stop) {
            DWORD flags = 0;
            LONGLONG timestamp = 0;
            com_ptr<IMFSample> sample;
            check_hresult(reader->ReadSample(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, nullptr,
                                             &flags, &timestamp, sample.put()));
            if (flags & (MF_SOURCE_READERF_ENDOFSTREAM | MF_SOURCE_READERF_ERROR))
                throw std::runtime_error("Camera stopped");
            if (sample) timing.add(timestamp);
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
    check_hresult(client->Initialize(AUDCLNT_SHAREMODE_SHARED,
        loopback ? AUDCLNT_STREAMFLAGS_LOOPBACK : 0, 1000000, 0, format.get(), nullptr));
    com_ptr<IAudioCaptureClient> stream;
    check_hresult(client->GetService(IID_PPV_ARGS(stream.put())));
    Timing timing;
    check_hresult(client->Start());
    const auto stop = Clock::now() + 30s;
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
        check_hresult(stream->ReleaseBuffer(frames));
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
    session.StartCapture();
    const auto stop = Clock::now() + 30s;
    while (Clock::now() < stop) {
        if (auto frame = pool.TryGetNextFrame()) {
            timing.add(frame.SystemRelativeTime().count());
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
    watchDisplay().report("WGC");
    camera.get().report("Source Reader");
    microphone.get().report("WASAPI mic");
    playback.get().report("WASAPI mix");
}
