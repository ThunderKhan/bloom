#pragma once
#include <windows.h>
#include <shellapi.h>
#include <cstdint>
#include <string>

namespace bloom::live {

enum class State { Recording, Paused, Finalizing, Review, Idle };
enum class Scene { Screen, Bubble, Presenter, Split };
enum class Command { None, Scene, Pause, Resume, Mark, Stop };
enum class Fault { None, InvalidState, Permission, Unsupported, DeviceLost,
                   DiskLow, Busy, InvalidProject, Stale, Overload, Encode };

struct Snapshot {
    uint64_t id, generation;
    State state;
    Scene scene;
    bool screen, camera, mic, mix;
    int64_t elapsedUs, sealedUs;
    Command pending = Command::None;
    Fault fault = Fault::None;
};

struct Request {
    uint64_t id, generation;
    Command command;
    Scene scene;
};

// Local host interface only. The host supplies the scene rectangle or current
// normalized mark position, queues the command and returns without blocking.
using Submit = bool (*)(void*, Request) noexcept;
inline constexpr wchar_t keys[] = L"1234PZS";
inline constexpr const wchar_t* layouts[] = {L"Screen", L"Bubble", L"Presenter", L"Split"};
inline constexpr UINT trayMessage = WM_APP + 11;
inline constexpr int first = 101;

inline std::wstring clockText(int64_t us) {
    wchar_t out[48];
    auto seconds = us / 1000000;
    swprintf_s(out, L"%02lld:%02lld:%02lld", seconds / 3600, seconds / 60 % 60, seconds % 60);
    return out;
}

struct Routes {
    bool hot[7]{};
    bool tray{};
    bool excluded{};
    bool ready(bool testedKey, bool testedTray) const {
        return (hot[6] && testedKey) || (tray && testedTray);
    }
    std::wstring help() const {
        std::wstring line = tray ? L"Double-click tray icon to stop." : L"Tray unavailable.";
        bool any = false;
        for (int i = 0; i < 7; ++i) {
            if (!hot[i]) {
                if (!any) line += L"  Unavailable Ctrl+Alt:";
                line += L" ";
                line += keys[i];
                any = true;
            }
        }
        return line;
    }
};

class Strip {
    HWND window{}, buttons[7]{}, status{}, badges{}, timer{}, help{}, preview{};
    HFONT font{};
    NOTIFYICONDATAW icon{};
    Routes routes{};
    Snapshot s{};
    Submit submit;
    void* context;
    bool active{}, rejected{}, confirming{};
    Command sent{};
    std::wstring last;

    bool enabled(int i) const {
        if (!active || sent == Command::Stop || s.pending == Command::Stop) return false;
        if (i == 6) return true;
        if (sent != Command::None || s.pending != Command::None) return false;
        if (i == 4) return true;
        if (s.state != State::Recording) return false;
        if (i == 5) return s.screen && s.scene != Scene::Presenter;
        return i == 0 ? s.screen : s.camera && (i == 2 || s.screen);
    }

    void act(int i) {
        if (!enabled(i)) return;
        auto cmd = i < 4 ? Command::Scene : i == 5 ? Command::Mark :
                   i == 6 ? Command::Stop :
                   s.state == State::Paused ? Command::Resume : Command::Pause;
        confirming = false;
        rejected = !submit(context, {s.id, s.generation, cmd,
                                     i < 4 ? static_cast<Scene>(i) : s.scene});
        if (!rejected) sent = cmd;
        refresh();
    }

    void refresh() {
        bool paused = s.state == State::Paused;
        std::wstring tracks;
        if (s.screen) tracks += !paused && s.scene == Scene::Presenter ?
            L"Screen still recording   " : L"Screen   ";
        if (s.camera) tracks += !paused && s.scene == Scene::Screen ?
            L"Camera still recording   " : L"Camera   ";
        if (s.mic) tracks += L"Mic   ";
        if (s.mix) tracks += L"Playback";
        std::wstring line = paused ? L"Paused" : L"Recording";
        line += L"  /  ";
        line += layouts[static_cast<int>(s.scene)];
        if (confirming) line += L"   Stop to finish, Esc to keep recording";
        else if (rejected) line += L"   Request refused. Try again.";
        else if (s.fault != Fault::None) {
            constexpr const wchar_t* reasons[] = {L"", L"Invalid state", L"Permission", L"Unsupported",
                L"Device lost", L"Disk low", L"Busy", L"Invalid project", L"Stale", L"Overload", L"Encode"};
            line += L"   ";
            line += reasons[static_cast<int>(s.fault)];
            line += L". Stop. Saved " + clockText(s.sealedUs);
        } else if (sent != Command::None || s.pending != Command::None)
            line += sent == Command::Stop || s.pending == Command::Stop ? L"   Stopping..." : L"   Working...";

        SetWindowTextW(timer, clockText(s.elapsedUs).c_str());
        SetWindowTextW(badges, tracks.c_str());
        SetWindowTextW(help, routes.help().c_str());
        SetWindowTextW(buttons[4], paused ? L"Resume  P" : L"Pause  P");
        for (int i = 0; i < 7; ++i) {
            if (!enabled(i) && GetFocus() == buttons[i]) SetFocus(buttons[6]);
            EnableWindow(buttons[i], enabled(i));
        }
        if (line + tracks != last) {
            last = line + tracks;
            SetWindowTextW(status, line.c_str());
            NotifyWinEvent(EVENT_SYSTEM_ALERT, status, OBJID_CLIENT, CHILDID_SELF);
        }
        if (routes.tray) {
            auto tip = line + L"\n" + tracks + L"\nDouble-click to stop";
            wcsncpy_s(icon.szTip, tip.c_str(), _TRUNCATE);
            if (!Shell_NotifyIconW(NIM_MODIFY, &icon)) routes.tray = false;
        }
    }

    static INT_PTR CALLBACK dialog(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_INITDIALOG) {
            SetWindowLongPtrW(w, DWLP_USER, lp);
            return TRUE;
        }
        auto self = reinterpret_cast<Strip*>(GetWindowLongPtrW(w, DWLP_USER));
        if (!self || !self->active) return FALSE;
        if (msg == WM_HOTKEY && wp >= first && wp < first + 7) {
            if (self->routes.hot[wp-first]) self->act(static_cast<int>(wp-first));
        } else if (msg == trayMessage && wp == 1 && lp == WM_LBUTTONDBLCLK && self->routes.tray) {
            self->act(6);
        } else if (msg == WM_COMMAND && LOWORD(wp) >= first &&
                   LOWORD(wp) < first + 7 && HIWORD(wp) == BN_CLICKED) {
            self->act(LOWORD(wp)-first);
        } else if (msg == WM_CLOSE || (msg == WM_COMMAND && LOWORD(wp) == IDCANCEL)) {
            self->confirming = msg == WM_CLOSE;
            self->refresh();
            if (self->confirming) SetFocus(self->buttons[6]);
        } else return FALSE;
        return TRUE;
    }

public:
    Strip(Submit handler, void* user) : submit(handler), context(user) {}
    Strip(const Strip&) = delete;
    Strip& operator=(const Strip&) = delete;
    ~Strip() { close(); }

    HWND handle() const { return window; }
    HWND previewHost() const { return active && routes.excluded ? preview : nullptr; }
    Routes availability() const { return routes; }

    // One instance per take. This remains hidden during preflight.
    bool prepare(bool exclusionVerified) {
        if (window || !submit) return false;
        struct alignas(4) Template { DLGTEMPLATE dlg; WORD menu, cls, title; } t{};
        t.dlg.style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_CENTER;
        t.dlg.dwExtendedStyle = WS_EX_TOOLWINDOW | WS_EX_TOPMOST;
        t.dlg.cx = 220;
        t.dlg.cy = 90;
        window = CreateDialogIndirectParamW(GetModuleHandleW(nullptr), &t.dlg, nullptr,
                                            dialog, reinterpret_cast<LPARAM>(this));
        if (!window) return false;
        SetWindowTextW(window, L"Bloom   /   Shortcuts: Ctrl+Alt + indicated key");
        UINT dpi = GetDpiForWindow(window);
        auto px = [dpi](int x) { return MulDiv(x, dpi, 96); };
        RECT r{0, 0, px(528), px(208)};
        AdjustWindowRectExForDpi(&r, t.dlg.style, FALSE, t.dlg.dwExtendedStyle, dpi);
        SetWindowPos(window, nullptr, 0, 0, r.right-r.left, r.bottom-r.top,
                     SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOZORDER);
        font = CreateFontW(-px(14),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,0,0,L"Segoe UI");
        auto add = [&](int id, const wchar_t* name, int x, int y, int width, int height) {
            bool button = id >= first && id < first + 7;
            auto h = CreateWindowExW(0, button ? L"BUTTON" : L"STATIC", name,
                WS_CHILD | WS_VISIBLE | (button ? WS_TABSTOP | BS_PUSHBUTTON : SS_NOPREFIX),
                px(x), px(y), px(width), px(height), window, reinterpret_cast<HMENU>(INT_PTR(id)),
                GetModuleHandleW(nullptr), nullptr);
            SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(font), FALSE);
            return h;
        };
        status = add(10,L"",8,8,400,40);
        timer = add(11,L"",408,8,112,24);
        badges = add(12,L"",8,48,400,24);
        preview = add(13,L"",424,32,96,54);
        help = add(14,L"",8,168,512,40);
        if (!status || !badges || !timer || !help || !preview || !font) { close(); return false; }
        constexpr const wchar_t* names[] = {L"Screen  1",L"Bubble  2",L"Presenter  3",L"Split  4",
                                            L"Pause  P",L"Mark focus  Z",L"\u25a0  Stop  S"};
        for (int i = 0; i < 7; ++i) {
            buttons[i] = i < 4 ? add(first+i,names[i],8+i*130,88,122,32) :
                                 add(first+i,names[i],8+(i-4)*172,128,164,32);
            if (!buttons[i]) { close(); return false; }
            routes.hot[i] = RegisterHotKey(window, first+i, MOD_CONTROL|MOD_ALT|MOD_NOREPEAT, keys[i]) != 0;
        }
        icon.cbSize = sizeof icon;
        icon.hWnd = window;
        icon.uID = 1;
        icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
        icon.uCallbackMessage = trayMessage;
        icon.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
        wcscpy_s(icon.szTip, L"Bloom - preparing");
        routes.tray = Shell_NotifyIconW(NIM_ADD, &icon) != 0;
        DWORD affinity{};
        routes.excluded = exclusionVerified && SetWindowDisplayAffinity(window, WDA_EXCLUDEFROMCAPTURE)
            && GetWindowDisplayAffinity(window, &affinity) && affinity == WDA_EXCLUDEFROMCAPTURE;
        return true;
    }

    bool begin(Snapshot initial, bool testedKey, bool testedTray) {
        if (!window || active || !routes.ready(testedKey, testedTray) ||
            (initial.state != State::Recording && initial.state != State::Paused)) return false;
        s = initial;
        active = true;
        refresh();
        if (!routes.ready(testedKey, testedTray)) { close(); return false; }
        if (routes.excluded) ShowWindow(window, SW_SHOWNOACTIVATE);
        return true;
    }

    // Supply ordered acknowledgements. Return false for stale or closed sessions.
    bool acknowledge(Snapshot next) {
        if (!active || next.id != s.id || next.generation != s.generation) return false;
        if (next.state != State::Recording && next.state != State::Paused) {
            close();
            return true;
        }
        s = next;
        sent = Command::None;
        rejected = false;
        refresh();
        return true;
    }

    void close() {
        active = false;
        if (window) {
            for (int i = 0; i < 7; ++i) if (routes.hot[i]) UnregisterHotKey(window, first+i);
            if (icon.hWnd) Shell_NotifyIconW(NIM_DELETE, &icon);
            DestroyWindow(window);
            window = nullptr;
        }
        if (font) DeleteObject(font);
        font = nullptr;
        routes = {};
        icon = {};
    }
};
}
