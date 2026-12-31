#pragma once
#include <windows.h>
#include <shellapi.h>
#include "../start/paint.hpp"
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
inline constexpr const wchar_t* layouts[] = {L"Screen", L"Camera bubble", L"Presenter", L"Side by side"};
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
    bool readyFor(const Snapshot& take, bool testedKey, bool testedTray) const {
        if (!ready(testedKey, testedTray)) return false;
        if (excluded || (tray && testedTray)) return true;
        // A hidden strip without a tested menu needs each applicable shortcut.
        return hot[4] && (!take.screen || (hot[0] && hot[5])) &&
               (!take.camera || hot[2]) && (!(take.screen && take.camera) || (hot[1] && hot[3]));
    }
    std::wstring unavailableKeys() const {
        std::wstring line;
        bool any = false;
        for (int i = 0; i < 7; ++i) {
            if (!hot[i]) {
                if (!any) line += L"Unavailable Ctrl+Alt:";
                line += any ? L", " : L" ";
                line += keys[i];
                any = true;
            }
        }
        return line;
    }
    std::wstring help() const {
        std::wstring line = tray ? L"Right-click Bloom in the system tray for controls. Double-click to stop." : L"Tray unavailable.";
        auto missing=unavailableKeys();
        if (!missing.empty()) line+=L"\r\n"+missing;
        return line;
    }
};

// Bloom's six petals at notification-area size. Premultiplied BGRA keeps
// the silhouette legible on either taskbar theme without a white tile.
inline HICON flowerIcon(UINT dpi) {
    int n = GetSystemMetricsForDpi(SM_CXSMICON, dpi);
    if (n < 8 || n > 128) return nullptr;
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), n, -n, 1, 32, BI_RGB};
    void* bits{};
    HBITMAP color = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!color) return nullptr;
    constexpr POINT centers[] = {{0,-29},{25,-14},{25,14},{0,29},{-25,14},{-25,-14}};
    for (int y=0; y<n; ++y) for (int x=0; x<n; ++x) {
        DWORD a=0, r=0, g=0, b=0;
        for (int i=0; i<16; ++i) {
            auto u = ((x*4+i%4+.5)*25/n)-50;
            auto v = ((y*4+i/4+.5)*25/n)-50;
            bool inside = false;
            for (auto p : centers)
                if ((u-p.x)*(u-p.x)+(v-p.y)*(v-p.y) <= 400) inside = true;
            if (!inside && u*u+v*v>225) continue;
            bool center = u*u+v*v<=225;
            a+=255; r+=center?255:227; g+=center?255:50; b+=center?255:101;
        }
        static_cast<DWORD*>(bits)[y*n+x] = ((a/16)<<24)|((r/16)<<16)|((g/16)<<8)|(b/16);
    }
    BYTE empty[128*16]{};
    HBITMAP mask = CreateBitmap(n,n,1,1,empty);
    ICONINFO icon{TRUE,0,0,mask,color};
    HICON handle = mask ? CreateIconIndirect(&icon) : nullptr;
    if (mask) DeleteObject(mask);
    DeleteObject(color);
    return handle;
}

enum class StopGuard { Available, Stopping, Failed };

struct Tray {
    void* context{};
    BOOL (*notify)(void*, DWORD, NOTIFYICONDATAW*) =
        [](void*, DWORD op, NOTIFYICONDATAW* data) { return Shell_NotifyIconW(op, data); };
    int (*choose)(void*, HWND, HMENU) = [](void*, HWND owner, HMENU menu) {
        POINT point{};
        if (!GetCursorPos(&point)) return 0;
        SetForegroundWindow(owner);
        int id = TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
                                point.x, point.y, 0, owner, nullptr);
        PostMessageW(owner, WM_NULL, 0, 0);
        return id;
    };
};

class Strip {
    start::Canvas canvas;
    bool themed{};
    HWND window{}, buttons[7]{}, status{}, badges{}, timer{}, help{}, preview{};
    HFONT font{}, heading{}, clockFont{};
    HICON flower{};
    NOTIFYICONDATAW icon{};
    Tray tray;
    Routes routes{};
    Snapshot s{};
    Submit submit;
    void* context;
    bool active{}, rejected{}, confirming{}, reliesOnTray{};
    Command sent{};
    bool awaitingEarlierReply{};
    std::wstring last;
    int64_t displayedSecond{-1};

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
        if (!rejected) {
            awaitingEarlierReply = cmd == Command::Stop &&
                                   (sent != Command::None || s.pending != Command::None);
            sent = cmd;
        }
        refresh();
    }

    void trayMenu() {
        HMENU menu = CreatePopupMenu();
        if (!menu) return;
        const wchar_t* labels[] = {layouts[0], layouts[1], layouts[2], layouts[3],
            s.state == State::Paused ? L"Resume" : L"Pause", L"Mark focus", L"\u25a0 Stop"};
        for (int i = 0; i < 7; ++i) {
            std::wstring name = labels[i];
            if (routes.hot[i]) {
                name += L"\tCtrl+Alt+";
                name += keys[i];
            }
            UINT flags = MF_STRING | (enabled(i) ? MF_ENABLED : MF_GRAYED);
            if (i == static_cast<int>(s.scene)) flags |= MF_CHECKED;
            if (!AppendMenuW(menu, flags, first+i, name.c_str())) {
                DestroyMenu(menu);
                return;
            }
        }
        auto before = s.state;
        int id = tray.choose(tray.context, window, menu);
        DestroyMenu(menu);
        // Tracking pumps messages. Recheck availability and avoid toggling
        // to the opposite action if Pause/Resume changed while the menu was open.
        if (!active || !routes.tray) return;
        tray.notify(tray.context, NIM_SETFOCUS, &icon);
        if (id >= first && id < first+7 && (id != first+4 || before == s.state))
            act(id-first);
    }

    void refresh() {
        bool paused = s.state == State::Paused;
        std::wstring tracks;
        if (s.screen) tracks += !paused && s.scene == Scene::Presenter ?
            L"Screen still recording   " : L"Screen   ";
        if (s.camera) tracks += !paused && s.scene == Scene::Screen ?
            L"Camera still recording   " : L"Camera   ";
        if (s.mic) tracks += L"Mic   ";
        if (s.mix) tracks += L"Computer audio";
        std::wstring line = paused ? L"Paused" : L"Recording";
        line += L"   \u00b7   ";
        line += layouts[static_cast<int>(s.scene)];
        if (confirming) line += L"   Stop to finish or Esc to go back";
        else if (rejected) line += L"   Action refused. Try again.";
        else if (s.fault != Fault::None) {
            constexpr const wchar_t* reasons[] = {L"", L"Action unavailable", L"Access denied", L"Unsupported input",
                L"Device disconnected", L"Disk almost full", L"Busy", L"Invalid project", L"Outdated request", L"Overloaded", L"Encoding failed"};
            line += L"   ";
            line += reasons[static_cast<int>(s.fault)];
            line += L". Stop now. Saved through " + clockText(s.sealedUs);
        } else if (sent != Command::None || s.pending != Command::None)
            line += sent == Command::Stop || s.pending == Command::Stop ? L"   Stopping\u2026" : L"   Working\u2026";

        updateClock(s.elapsedUs);
        SetWindowTextW(badges, tracks.c_str());


        for (int i = 0; i < 7; ++i) {
            if (!enabled(i) && GetFocus() == buttons[i]) SetFocus(buttons[6]);
            EnableWindow(buttons[i], enabled(i));
            if(themed && i<4) InvalidateRect(buttons[i],nullptr,FALSE);
            std::wstring name = i < 4 ? layouts[i] : i == 4 ? (paused ? L"Resume" : L"Pause") :
                                i == 5 ? L"Mark focus" : L"\u25a0 Stop";
            if (routes.hot[i]) { name += L"   "; name += keys[i]; }
            wchar_t current[64]{};
            GetWindowTextW(buttons[i], current, 64);
            if (name != current) SetWindowTextW(buttons[i],name.c_str());
        }
        if (line + tracks != last) {
            last = line + tracks;
            // Leave room for the recovery action and verified time on a second line.
            SendMessageW(status,WM_SETFONT,WPARAM(s.fault==Fault::None ? heading : font),FALSE);
            SetWindowTextW(status, line.c_str());
            NotifyWinEvent(EVENT_SYSTEM_ALERT, status, OBJID_CLIENT, CHILDID_SELF);
        }
        if (routes.tray) {
            auto tip = L"Bloom  " + line + L"\n" + tracks + L"\nRight-click for controls";
            wcsncpy_s(icon.szTip, tip.c_str(), _TRUNCATE);
            if (!tray.notify(tray.context, NIM_MODIFY, &icon)) routes.tray = false;
        }
        SetWindowTextW(help, routes.help().c_str());
    }

    static INT_PTR CALLBACK dialog(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_INITDIALOG) {
            SetWindowLongPtrW(w, DWLP_USER, lp);
            return TRUE;
        }
        auto self = reinterpret_cast<Strip*>(GetWindowLongPtrW(w, DWLP_USER));
        if (!self) return FALSE;
        if (self->themed) {
            if(msg==WM_CTLCOLORDLG) return INT_PTR(GetStockObject(WHITE_BRUSH));
            if(msg==WM_CTLCOLORSTATIC) {
                auto dc=reinterpret_cast<HDC>(wp);
                int id=GetDlgCtrlID(HWND(lp));
                SetTextColor(dc,id==10 && self->s.fault!=Fault::None ? ui::error :
                    id==14 ? ui::secondary : ui::ink);
                SetBkColor(dc,RGB(255,255,255));
                return INT_PTR(GetStockObject(WHITE_BRUSH));
            }
            if(msg==WM_DRAWITEM && wp>=first && wp<first+7) {
                int i=int(wp)-first;
                bool chosen=i<4 && self->active && int(self->s.scene)==i;
                start::paintAction(self->canvas,*reinterpret_cast<DRAWITEMSTRUCT*>(lp),i==6,chosen?100:0,
                    chosen ? start::ActionMark::ActiveLayout : start::ActionMark::None);
                return TRUE;
            }
        }
        if(!self->active) return FALSE;
        if (msg == WM_HOTKEY && wp >= first && wp < first + 7) {
            if (self->routes.hot[wp-first]) self->act(static_cast<int>(wp-first));
        } else if (msg == trayMessage && wp == 1 && self->routes.tray) {
            if (lp == WM_LBUTTONDBLCLK) self->act(6);
            else if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) self->trayMenu();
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
    Strip(Submit handler, void* user, Tray shell = {})
        : tray(shell), submit(handler), context(user) {}
    Strip(const Strip&) = delete;
    Strip& operator=(const Strip&) = delete;
    ~Strip() { close(); }

    // Clock ticks do not acknowledge commands or re-announce the status.
    bool updateClock(int64_t elapsedUs) {
        if (!active || displayedSecond==elapsedUs/1000000) return false;
        if (!SetWindowTextW(timer,clockText(elapsedUs).c_str())) return false;
        displayedSecond=elapsedUs/1000000;
        return true;
    }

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
        SetWindowTextW(window, L"Bloom   /   Shortcuts use Ctrl+Alt and the key shown");
        HIGHCONTRASTW hc{sizeof(hc)};
        themed=SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0) && !(hc.dwFlags&HCF_HIGHCONTRASTON);
        UINT dpi = GetDpiForWindow(window);
        auto px = [dpi](int x) { return MulDiv(x, dpi, 96); };
        RECT r{0, 0, px(568), px(252)};
        AdjustWindowRectExForDpi(&r, t.dlg.style, FALSE, t.dlg.dwExtendedStyle, dpi);
        SetWindowPos(window, nullptr, 0, 0, r.right-r.left, r.bottom-r.top,
                     SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOZORDER);
        font = ui::face(window,ui::bodySize);
        heading = ui::face(window,ui::sectionSize,FW_SEMIBOLD);
        clockFont = ui::face(window,20,FW_BOLD,L"Consolas");
        auto add = [&](int id, const wchar_t* name, int x, int y, int width, int height) {
            bool button = id >= first && id < first + 7;
            auto h = CreateWindowExW(0, button ? L"BUTTON" : L"STATIC", name,
                WS_CHILD | WS_VISIBLE | (button ? WS_TABSTOP | (themed?BS_OWNERDRAW:BS_PUSHBUTTON) : (SS_NOPREFIX | (id==11 ? SS_RIGHT : 0))),
                px(x), px(y), px(width), px(height), window, reinterpret_cast<HMENU>(INT_PTR(id)),
                GetModuleHandleW(nullptr), nullptr);
            SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(id==11 && clockFont ? clockFont : id==10 ? heading : font), FALSE);
            return h;
        };
        status = add(10,L"",16,12,408,44);
        timer = add(11,L"",432,11,120,26);
        badges = add(12,L"",16,56,424,44);
        preview = add(13,L"",456,40,96,54);
        help = add(14,L"",16,204,536,40);
        if (!status || !badges || !timer || !help || !preview || !font || !heading) { close(); return false; }
        for (int i = 0; i < 7; ++i) {
            buttons[i] = i < 4 ? add(first+i,L"",16+i*136,104,128,40) :
                                 add(first+i,L"",16+(i-4)*181,152,174,40);
            if (!buttons[i]) { close(); return false; }
            routes.hot[i] = RegisterHotKey(window, first+i, MOD_CONTROL|MOD_ALT|MOD_NOREPEAT, keys[i]) != 0;
        }
        icon.cbSize = sizeof icon;
        icon.hWnd = window;
        icon.uID = 1;
        icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
        icon.uCallbackMessage = trayMessage;
        flower = flowerIcon(dpi);
        icon.hIcon = flower ? flower : LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
        wcscpy_s(icon.szTip, L"Bloom   /   Preparing to record");
        routes.tray = tray.notify(tray.context, NIM_ADD, &icon) != 0;
        DWORD affinity{};
        routes.excluded = exclusionVerified && SetWindowDisplayAffinity(window, WDA_EXCLUDEFROMCAPTURE)
            && GetWindowDisplayAffinity(window, &affinity) && affinity == WDA_EXCLUDEFROMCAPTURE;
        return true;
    }

    bool begin(Snapshot initial, bool testedKey, bool testedTray) {
        if (!window || active || !routes.readyFor(initial, testedKey, testedTray) ||
            (initial.state != State::Recording && initial.state != State::Paused)) return false;
        s = initial;
        active = true;
        reliesOnTray=testedTray && !(testedKey && routes.hot[6]);
        refresh();
        if (!routes.readyFor(initial, testedKey, testedTray)) { close(); return false; }
        if (routes.excluded) ShowWindow(window, SW_SHOWNOACTIVATE);
        return true;
    }

    // Probe even when no command changes the tray tooltip (including pause).
    // A registered shortcut that the user never tested is not a fallback.
    StopGuard checkStopRoute() {
        if (!active || !reliesOnTray || !enabled(6)) return StopGuard::Available;
        if (routes.tray && tray.notify(tray.context,NIM_MODIFY,&icon)) return StopGuard::Available;
        routes.tray=false;
        act(6);
        return sent==Command::Stop ? StopGuard::Stopping : StopGuard::Failed;
    }

    // Supply ordered acknowledgements. Return false for stale or closed sessions.
    bool acknowledge(Snapshot next) {
        if (!active || next.id != s.id || next.generation != s.generation) return false;
        if (next.state != State::Recording && next.state != State::Paused) {
            close();
            return true;
        }
        // Stop is the only command allowed to queue behind another. The
        // earlier command's completion (even a failure) cannot release Stop.
        if (sent != Command::Stop) {
            sent = Command::None;
        } else if (next.pending == Command::Stop) {
            awaitingEarlierReply = false;
        } else if (next.pending == Command::None) {
            if (!awaitingEarlierReply && next.fault != Fault::None) sent = Command::None;
            awaitingEarlierReply = false;
        }
        s = next;
        rejected = false;
        refresh();
        return true;
    }

    void close() {
        active = false;
        displayedSecond=-1;
        if (window) {
            for (int i = 0; i < 7; ++i) if (routes.hot[i]) UnregisterHotKey(window, first+i);
            if (icon.hWnd) tray.notify(tray.context, NIM_DELETE, &icon);
            DestroyWindow(window);
            window = nullptr;
        }
        if (font) DeleteObject(font);
        if (heading) DeleteObject(heading);
        if (clockFont) DeleteObject(clockFont);
        clockFont=nullptr;
        if (flower) DestroyIcon(flower);
        heading = nullptr;
        flower = nullptr;
        font = nullptr;
        routes = {};
        icon = {};
    }
};
}
