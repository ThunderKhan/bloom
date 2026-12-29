#pragma once
#include <windows.h>
#include <shobjidl_core.h>
#include <d3d11.h>
#include <dxgi1_6.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <windows.graphics.capture.interop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <atomic>
#include <memory>
#include <stop_token>

namespace bloom::display {
namespace capture = winrt::Windows::Graphics::Capture;
namespace dx = winrt::Windows::Graphics::DirectX;
using winrt::check_hresult;
using winrt::com_ptr;
using Item = capture::GraphicsCaptureItem;
using Size = winrt::Windows::Graphics::SizeInt32;
enum class Result { ready, cancelled, mismatch, resolution, color, resized,
                    closed, lost, permission, clock, overload, unsupported };

// UI apartment only. Await this operation without blocking the window pump.
inline auto pick(HWND owner) {
    capture::GraphicsCapturePicker picker;
    check_hresult(picker.as<IInitializeWithWindow>()->Initialize(owner));
    return picker.PickSingleItemAsync();
}

inline bool same(Size a, Size b) noexcept {
    return a.Width == b.Width && a.Height == b.Height;
}

inline Result validate(bool picked, bool confirmed, bool matches, Size size, bool sdr) {
    if (!picked || !confirmed) return Result::cancelled;
    if (!matches) return Result::mismatch;
    if (size.Height <= 0 || size.Width < size.Height ||
        size.Width > 1920 || size.Height > 1080) return Result::resolution;
    return sdr ? Result::ready : Result::color;
}

struct Output {
    com_ptr<IDXGIFactory1> factory;
    com_ptr<IDXGIAdapter1> adapter;
    com_ptr<IDXGIOutput6> output;
    DXGI_OUTPUT_DESC1 initial{};

    bool find(HMONITOR monitor) {
        check_hresult(CreateDXGIFactory1(IID_PPV_ARGS(factory.put())));
        for (UINT i = 0;; ++i) {
            com_ptr<IDXGIAdapter1> candidate;
            HRESULT hr = factory->EnumAdapters1(i, candidate.put());
            if (hr == DXGI_ERROR_NOT_FOUND) return false;
            check_hresult(hr);
            for (UINT j = 0;; ++j) {
                com_ptr<IDXGIOutput> port;
                hr = candidate->EnumOutputs(j, port.put());
                if (hr == DXGI_ERROR_NOT_FOUND) break;
                check_hresult(hr);
                DXGI_OUTPUT_DESC desc{};
                check_hresult(port->GetDesc(&desc));
                if (desc.Monitor != monitor || !desc.AttachedToDesktop) continue;
                adapter = candidate;
                output = port.as<IDXGIOutput6>();
                check_hresult(output->GetDesc1(&initial));
                return initial.Monitor == monitor && initial.AttachedToDesktop;
            }
        }
    }

    Result status() const {
        if (!factory->IsCurrent()) return Result::lost;
        DXGI_OUTPUT_DESC1 current{};
        check_hresult(output->GetDesc1(&current));
        if (!current.AttachedToDesktop || current.Monitor != initial.Monitor) return Result::lost;
        if (!EqualRect(&initial.DesktopCoordinates, &current.DesktopCoordinates) ||
            current.Rotation != initial.Rotation) return Result::resized;
        return current.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709
            ? Result::ready : Result::color;
    }
};

// Each call owns at most one frame. Unwind the lease before shutting down the pool.
template<class T> struct Lease {
    T value;
    ~Lease() noexcept {
        if (value) {
            try { value.Close(); }
            catch (...) { OutputDebugStringW(L"Bloom capture resource close failed"); }
        }
    }
};

template<class Pool, class Status, class Sink>
Result pump(Pool& pool, Size size, std::stop_token stop, Status status, Sink consume) {
    int64_t last = -1;
    while (!stop.stop_requested()) {
        auto state = status();
        if (state != Result::ready) return state;
        Lease frame{pool.TryGetNextFrame()};
        if (!frame.value) {
            Sleep(2);
            continue;
        }
        if (stop.stop_requested()) break;
        state = status();
        if (state != Result::ready) return state;
        if (!same(frame.value.ContentSize(), size)) return Result::resized;
        auto ticks = frame.value.SystemRelativeTime().count();
        if (ticks <= last) return Result::clock;
        last = ticks;
        if (!consume(frame.value.Surface(), ticks)) return Result::overload;
    }
    return Result::cancelled;
}

// The second selection is authoritative. Do not infer a handle from text or size.
// Only a monitor item can supply pixels, even if a window mimics its title.
template<class Sink>
Result run(Item const& picked, HMONITOR confirmed, std::stop_token stop, Sink consume) noexcept {
    try {
        if (!picked || !confirmed || stop.stop_requested()) return Result::cancelled;
        if (!capture::GraphicsCaptureSession::IsSupported()) return Result::unsupported;
        Output target;
        if (!target.find(confirmed)) return Result::lost;
        auto factory = winrt::get_activation_factory<Item, IGraphicsCaptureItemInterop>();
        Item item{nullptr};
        check_hresult(factory->CreateForMonitor(confirmed, winrt::guid_of<Item>(), winrt::put_abi(item)));
        auto size = item.Size();
        auto match = same(size, picked.Size()) && item.DisplayName() == picked.DisplayName();
        auto result = validate(true, true, match, size,
            target.initial.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709);
        if (result != Result::ready) return result;

        auto closed = std::make_shared<std::atomic_bool>(false);
        auto onClose = [closed](auto const&, auto const&) { closed->store(true); };
        auto first = picked.Closed(winrt::auto_revoke, onClose);
        auto second = item.Closed(winrt::auto_revoke, onClose);
        auto status = [&] { return closed->load() ? Result::closed : target.status(); };

        com_ptr<ID3D11Device> d3d;
        check_hresult(D3D11CreateDevice(target.adapter.get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
            d3d.put(), nullptr, nullptr));
        com_ptr<::IInspectable> inspectable;
        check_hresult(CreateDirect3D11DeviceFromDXGIDevice(d3d.as<IDXGIDevice>().get(), inspectable.put()));
        auto device = inspectable.as<dx::Direct3D11::IDirect3DDevice>();
        Lease pool{capture::Direct3D11CaptureFramePool::CreateFreeThreaded(
            device, dx::DirectXPixelFormat::B8G8R8A8UIntNormalized, 3, size)};
        Lease session{pool.value.CreateCaptureSession(item)};
        session.value.IsCursorCaptureEnabled(true);
        if (stop.stop_requested()) return Result::cancelled;
        result = status();
        if (result != Result::ready) return result;
        session.value.StartCapture();
        return pump(pool.value, size, stop, status, consume);
    } catch (const winrt::hresult_error& error) {
        if (error.code() == E_ACCESSDENIED) return Result::permission;
        if (error.code() == RO_E_CLOSED) return Result::closed;
        return Result::lost;
    } catch (...) {
        return Result::lost;
    }
}
}
