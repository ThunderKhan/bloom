#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../../windows/display/display.h"
#include "../../windows/camera/camera.h"
#include "../../windows/audio/audio.hpp"
#include <shlobj.h>
#include <commctrl.h>
#pragma comment(lib, "comctl32.lib")
#include <functiondiscoverykeys_devpkey.h>
#include <filesystem>
#include <fstream>
#include <future>
#include <thread>
#include "../../ui/start/start.hpp"

namespace bloom::record {
// Native dialogs inherit Windows focus, text scaling and high contrast.
// A failed confirmation must never count as permission to start.
inline bool recorderDialog(HWND owner, PCWSTR heading, const std::wstring& body,
                           PCWSTR action = nullptr, bool warning = false) {
    TASKDIALOGCONFIG config{};
    config.cbSize = sizeof(config);
    config.hwndParent = owner;
    config.pszWindowTitle = L"Bloom";
    config.pszMainInstruction = heading;
    config.pszContent = body.c_str();
    config.pszMainIcon = warning ? TD_WARNING_ICON : nullptr;
    config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION;
    config.dwCommonButtons = action ? TDCBF_CANCEL_BUTTON : TDCBF_CLOSE_BUTTON;
    constexpr int confirmId = 101;
    TASKDIALOG_BUTTON confirm{confirmId, action};
    if (action) {
        config.pButtons = &confirm;
        config.cButtons = 1;
        config.nDefaultButton = confirmId;
    }
    int answer = IDCANCEL;
    if (SUCCEEDED(TaskDialogIndirect(&config, &answer, nullptr, nullptr))) return action && answer == confirmId;
    if (action) return false;
    MessageBoxW(owner, body.c_str(), heading, warning ? MB_ICONWARNING : MB_OK);
    return false;
}

inline std::vector<BYTE> copyCamera(camera::Mode mode, IMFSample* sample) {
    if (!sample || !mode.supported()) return {};
    winrt::com_ptr<IMFMediaBuffer> buffer;
    if (FAILED(sample->ConvertToContiguousBuffer(buffer.put()))) return {};
    const DWORD row = mode.width * 4;
    std::vector<BYTE> pixels(row * mode.height);
    BYTE *top{}, *base{};
    LONG pitch{};
    DWORD length{};
    auto plane = buffer.try_as<IMF2DBuffer2>();
    if (plane) {
        if (FAILED(plane->Lock2DSize(MF2DBuffer_LockFlags_Read, &top, &pitch, &base, &length)))
            return {};
    } else {
        // Uncompressed DIB RGB32 defaults to bottom-up with DWORD aligned rows.
        if (FAILED(buffer->Lock(&base, nullptr, &length))) return {};
        if (length == pixels.size()) {
            top = base + length - row;
            pitch = -LONG(row);
        }
    }
    bool ok = base && top && std::abs(int64_t(pitch)) >= row;
    for (DWORD y = 0; ok && y < mode.height; ++y) {
        auto offset = int64_t(uintptr_t(top)) - int64_t(uintptr_t(base)) + int64_t(y) * pitch;
        ok = offset >= 0 && offset + row <= length;
        if (ok) std::memcpy(pixels.data() + y * row, base + offset, row);
    }
    if (FAILED(plane ? plane->Unlock2D() : buffer->Unlock()) || !ok) return {};
    for (size_t i = 3; i < pixels.size(); i += 4) pixels[i] = 255;
    return pixels;
}

class Setup : public start::Host {
    using Id = start::Token;
    using Path = std::filesystem::path;
    using Text = std::wstring;
    struct Device { Text name, key; };
    struct Channel {
        Id token{};
        std::atomic_int state{}; // 0 opening, 1 ready, -1 failed
        std::atomic_uint peak{};
        std::jthread worker;
    };
    Channel video, input, output;
    std::mutex guard;
    std::vector<BYTE> image;
    camera::Mode size{};
    struct Screen { Id id; HMONITOR handle; };
    std::vector<Screen> screens;
    Id serial{}, confirmed{}, folderId{}, topology{};

    static Path home() {
        PWSTR path{};
        winrt::check_hresult(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path));
        Path root(path);
        CoTaskMemFree(path);
        root /= L"Bloom";
        std::filesystem::create_directories(root);
        return root;
    }
    static uint64_t available(const Path& root) {
        ULARGE_INTEGER free{};
        wchar_t volume[MAX_PATH]{}, format[32]{};
        if (!GetVolumePathNameW(root.c_str(), volume, MAX_PATH) ||
            GetDriveTypeW(volume) != DRIVE_FIXED ||
            !GetVolumeInformationW(volume, nullptr, 0, nullptr, nullptr, nullptr, format, 32) ||
            _wcsicmp(format, L"NTFS") != 0 ||
            !GetDiskFreeSpaceExW(root.c_str(), &free, nullptr, nullptr)) return 0;
        return free.QuadPart;
    }

    // Panel's picker contract is modal. Keep dispatching STA and paint messages.
    template<class Ready>
    static void waitFor(Ready ready) {
        int quit = -1;
        while (!ready()) {
            MsgWaitForMultipleObjectsEx(0, nullptr, 15, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            MSG m{};
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
                if (m.message == WM_QUIT) quit = int(m.wParam);
                else { TranslateMessage(&m); DispatchMessageW(&m); }
            }
        }
        if (quit != -1) PostQuitMessage(quit);
    }

    static std::vector<Device> devices(int control) {
        std::vector<Device> list;
        if (control == CAMERA) {
            winrt::com_ptr<IMFAttributes> attributes;
            winrt::check_hresult(MFCreateAttributes(attributes.put(), 1));
            winrt::check_hresult(attributes->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE,
                                                     MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID));
            struct Sources {
                IMFActivate** items{};
                UINT32 count{};
                ~Sources() {
                    for (UINT32 i = 0; i < count; ++i) items[i]->Release();
                    CoTaskMemFree(items);
                }
            } sources;
            winrt::check_hresult(MFEnumDeviceSources(attributes.get(), &sources.items, &sources.count));
            for (UINT32 i = 0; i < sources.count; ++i) {
                auto read = [&](const GUID& key) {
                    PWSTR value{};
                    UINT32 length{};
                    winrt::check_hresult(sources.items[i]->GetAllocatedString(key, &value, &length));
                    Text result(value, length);
                    CoTaskMemFree(value);
                    return result;
                };
                list.push_back({read(MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME),
                                read(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_SYMBOLIC_LINK)});
            }
        } else {
            winrt::com_ptr<IMMDeviceEnumerator> enumerator;
            winrt::check_hresult(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                                  IID_PPV_ARGS(enumerator.put())));
            winrt::com_ptr<IMMDeviceCollection> collection;
            winrt::check_hresult(enumerator->EnumAudioEndpoints(control == MIC ? eCapture : eRender,
                                                               DEVICE_STATE_ACTIVE, collection.put()));
            UINT count{};
            winrt::check_hresult(collection->GetCount(&count));
            for (UINT i = 0; i < count; ++i) {
                winrt::com_ptr<IMMDevice> device;
                winrt::com_ptr<IPropertyStore> properties;
                PROPVARIANT name{};
                PWSTR id{};
                if (FAILED(collection->Item(i, device.put())) ||
                    FAILED(device->OpenPropertyStore(STGM_READ, properties.put()))) continue;
                if (SUCCEEDED(properties->GetValue(PKEY_Device_FriendlyName, &name)) &&
                    name.vt == VT_LPWSTR && SUCCEEDED(device->GetId(&id)))
                    list.push_back({name.pwszVal, id});
                CoTaskMemFree(id);
                PropVariantClear(&name);
            }
        }
        return list;
    }
    static Text chooseDevice(HWND owner, int control) {
        auto job = std::async(std::launch::async, [control] {
            winrt::init_apartment();
            struct Cleanup { ~Cleanup() { winrt::uninit_apartment(); } } cleanup;
            return devices(control);
        });
        waitFor([&] { return job.wait_for(std::chrono::seconds(0)) == std::future_status::ready; });
        auto list = job.get();
        if (list.empty()) return {};
        HMENU menu = CreatePopupMenu();
        if (!menu) return {};
        for (size_t i = 0; i < list.size(); ++i) {
            auto title = std::to_wstring(i + 1) + L". " + list[i].name;
            // Escape menu accelerators without changing device names.
            for (size_t at=0; (at=title.find(L'&',at))!=Text::npos; at+=2)
                title.insert(at,1,L'&');
            AppendMenuW(menu, MF_STRING, i + 1, title.c_str());
        }
        RECT r{};
        GetWindowRect(GetDlgItem(owner, control), &r);
        UINT choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, r.left, r.bottom,
                                     0, owner, nullptr);
        DestroyMenu(menu);
        return choice && choice <= list.size() ? list[choice - 1].key : Text{};
    }
    void cameraPreview(std::stop_token stop, const Text& key) {
        auto now = []() -> int64_t {
            return std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
        };
        camera::run(true, key, stop, now, [&](camera::Mode mode, IMFSample* sample, int64_t) {
            auto pixels = copyCamera(mode, sample);
            if (pixels.empty()) return false;
            std::lock_guard lock(guard);
            size = mode;
            image.swap(pixels);
            video.state = 1;
            return true;
        });
    }
    static void audioPreview(std::stop_token stop, Channel& channel, int control, const Text& key) {
        audio::Endpoint endpoint;
        audio::Format format;
        auto track = control == MIC ? audio::Track::mic : audio::Track::mix;
        if (endpoint.open(track, key, format) != audio::Status::ok) return;
        channel.state = 1;
        while (!stop.stop_requested()) {
            audio::Packet packet;
            if (endpoint.read(packet) != audio::Status::ok) return;
            if (!packet.frames) { Sleep(5); continue; }
            float peak = 0;
            if (packet.data && !(packet.flags & AUDCLNT_BUFFERFLAGS_SILENT)) {
                for (UINT i = 0; i < packet.frames * format.channels; ++i) {
                    float sample = format.floating ? reinterpret_cast<const float*>(packet.data)[i]
                        : reinterpret_cast<const short*>(packet.data)[i] / 32768.f;
                    peak = std::max(peak, std::abs(sample));
                }
            }
            if (endpoint.release(packet.frames) != audio::Status::ok) return;
            channel.peak = std::max(channel.peak.load(), unsigned(std::min(peak, 1.f) * 100));
        }
    }

public:
    display::Item picked{nullptr};
    HMONITOR monitor{};
    Text cameraLink, micId, mixId;
    Path destinationRoot;
    ~Setup() { stopPreviews(); }

    static std::string loadPreferences() try {
        std::ifstream file(home() / L"preferences.json", std::ios::binary);
        char data[128]{};
        file.read(data, sizeof(data));
        return start::Preferences::decode(std::string(data, size_t(file.gcount()))).encode();
    } catch (...) { return {}; }
    static bool reducedMotion() {
        BOOL animations{};
        return !SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0) || !animations;
    }
    void savePreferences(std::string bytes) override {
        try {
            auto path = home() / L"preferences.json";
            std::ofstream file(path, std::ios::binary);
            file << start::Preferences::decode(bytes).encode();
        } catch (...) {}
    }
    void invalidateDisplay() {
        ++topology;
        confirmed = 0;
        screens.clear();
    }
    std::vector<start::Display> pick(HWND owner) override try {
        invalidateDisplay();
        picked = nullptr;
        monitor = nullptr;
        auto generation = topology;
        auto operation = display::pick(owner);
        waitFor([&] { return operation.Status() != winrt::Windows::Foundation::AsyncStatus::Started; });
        picked = operation.GetResults();
        if (!picked || generation != topology) return {};
        std::vector<start::Display> choices;
        for (DWORD i = 0;; ++i) {
            DISPLAY_DEVICEW device{sizeof(device)};
            if (!EnumDisplayDevicesW(nullptr, i, &device, 0)) break;
            if (!(device.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)) continue;
            DEVMODEW mode{};
            mode.dmSize = sizeof(mode);
            if (!EnumDisplaySettingsW(device.DeviceName, ENUM_CURRENT_SETTINGS, &mode)) continue;
            auto h = MonitorFromPoint({mode.dmPosition.x, mode.dmPosition.y}, MONITOR_DEFAULTTONULL);
            MONITORINFOEXW info{};
            info.cbSize = sizeof(info);
            if (!h || !GetMonitorInfoW(h, &info) || _wcsicmp(info.szDevice, device.DeviceName)) continue;
            auto suffix = wcspbrk(device.DeviceName, L"0123456789");
            if (!suffix) continue;
            screens.push_back({++serial, h});
            choices.push_back({serial, unsigned(wcstoul(suffix, nullptr, 10)), mode.dmPelsWidth, mode.dmPelsHeight});
        }
        return choices;
    } catch (...) { return {}; }
    bool confirm(Id id) override try {
        if (!picked) return false;
        for (auto screen : screens) if (screen.id == id) {
            auto factory = winrt::get_activation_factory<display::Item, IGraphicsCaptureItemInterop>();
            display::Item item{nullptr};
            winrt::check_hresult(factory->CreateForMonitor(screen.handle, winrt::guid_of<display::Item>(),
                                                          winrt::put_abi(item)));
            if (!display::same(item.Size(), picked.Size()) || item.DisplayName() != picked.DisplayName())
                return false;
            confirmed = id;
            monitor = screen.handle;
            return true;
        }
        return false;
    } catch (...) { return false; }
    start::Folder destination(HWND owner, bool choose) override try {
        Path root;
        if (choose) {
            winrt::com_ptr<IFileOpenDialog> dialog;
            winrt::check_hresult(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                                  IID_PPV_ARGS(dialog.put())));
            winrt::check_hresult(dialog->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM |
                                                   FOS_PATHMUSTEXIST | FOS_DONTADDTORECENT));
            dialog->SetTitle(L"Choose a private folder on a local NTFS drive");
            dialog->SetOkButtonLabel(L"Save recordings here");
            if (FAILED(dialog->Show(owner))) return {};
            winrt::com_ptr<IShellItem> item;
            winrt::check_hresult(dialog->GetResult(item.put()));
            PWSTR path{};
            winrt::check_hresult(item->GetDisplayName(SIGDN_FILESYSPATH, &path));
            root = path;
            CoTaskMemFree(path);
        } else {
            root = home() / L"Projects";
            std::filesystem::create_directories(root);
        }
        auto free = available(root);
        if (!free) {
            recorderDialog(owner, L"Bloom can\u2019t save to this folder",
                L"Choose a folder on a local NTFS drive with free space. "
                L"Shared or synced folders may expose your recording.", nullptr, true);
            return {};
        }
        destinationRoot = root;
        folderId = ++serial;
        return {folderId, root.native(), free};
    } catch (...) { return {}; }
    Id preview(HWND owner, int control) override try {
        auto& channel = control == CAMERA ? video : control == MIC ? input : output;
        auto& key = control == CAMERA ? cameraLink : control == MIC ? micId : mixId;
        closePreview(channel.token);
        const auto epoch=topology;
        key = chooseDevice(owner, control);
        if (epoch!=topology) return 0;
        if (key.empty()) return 0;
        channel.token = ++serial;
        channel.state = 0;
        channel.worker = std::jthread([this, &channel, control, key](std::stop_token stop) {
            try {
                winrt::init_apartment();
                try {
                    if (control == CAMERA) cameraPreview(stop, key);
                    else audioPreview(stop, channel, control, key);
                } catch (...) { channel.state = -1; }
                if (!stop.stop_requested()) channel.state = -1;
                winrt::uninit_apartment();
            } catch (...) { channel.state = -1; }
        });
        auto deadline = GetTickCount64() + 10000;
        waitFor([&] { return channel.state != 0 || GetTickCount64() >= deadline; });
        if (epoch==topology && channel.state == 1) return channel.token;
        closePreview(channel.token);
        return 0;
    } catch (...) { return 0; }

    void closePreview(Id id) override {
        if (!id) return;
        for (auto channel : {&video, &input, &output}) if (channel->token == id) {
            channel->worker = std::jthread{};
            channel->peak = 0;
            if (channel == &video) image.clear();
        }
    }
    void stopPreviews() {
        for (auto channel : {&video, &input, &output}) closePreview(channel->token);
    }
    unsigned level(Id id) override {
        for (auto channel : {&input, &output})
            if (channel->token == id && channel->state == 1) return channel->peak.exchange(0);
        return 0;
    }
    void draw(Id id, HDC dc, RECT r) override {
        std::lock_guard lock(guard);
        if (id != video.token || image.empty() || video.state != 1) return;
        BITMAPINFO info{};
        auto& b = info.bmiHeader;
        b.biSize = sizeof(b);
        b.biWidth = LONG(size.width);
        b.biHeight = -LONG(size.height);
        b.biPlanes = 1;
        b.biBitCount = 32;
        auto scale = std::min(double(r.right - r.left) / size.width,
                              double(r.bottom - r.top) / size.height);
        int w = int(scale * size.width), h = int(scale * size.height);
        StretchDIBits(dc, (r.left + r.right - w) / 2, (r.top + r.bottom - h) / 2, w, h,
                      0, 0, size.width, size.height, image.data(), &info, DIB_RGB_COLORS, SRCCOPY);
    }
    bool valid(const start::Selection& s) {
        auto ready = [](Id id, const Channel& c) {
            return !id || (id == c.token && c.state == 1 && !c.worker.joinable());
        };
        return s.display && s.display == confirmed && confirm(s.display) &&
               s.folder && s.folder == folderId &&
               available(destinationRoot) >= (512ULL << 20) + s.groupBudget() &&
               (s.camera || s.scene == start::Scene::screen) &&
               ready(s.camera, video) && ready(s.mic, input) && ready(s.mix, output);
    }
    void openProject(HWND owner) override {
        recorderDialog(owner, L"Project editing is unavailable", L"This build only records new projects.");
    }
};
}
