#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifdef _MSC_VER
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif
#include <windowsx.h>
#include <commctrl.h>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <limits>
#include <vector>
#include "ids.h"
#include "../start/paint.hpp"
#include "../start/interaction.hpp"

namespace timeline {
using Time = int64_t;
using Id = uint64_t;
using std::wstring;
using std::to_wstring;
enum class Layout { Screen, Bubble, Presenter, Split };
constexpr const wchar_t* layouts[]{L"Screen", L"Camera bubble", L"Presenter", L"Side by side"};
struct Scene {
    Id id;
    Time us;
    Layout layout;
    double x = .915625, y = .85, diameter = .22;
    bool manual = false;
    bool operator==(const Scene&) const = default;
};
struct Zoom {
    Id id;
    Time us;
    double x, y;
    bool manual;
    bool operator==(const Zoom&) const = default;
};
struct Audio {
    Id track;
    bool mic;
    double gain;
    bool muted;
    bool operator==(const Audio&) const = default;
};
struct Draft {
    Time in, out;
    std::vector<Scene> scenes;
    std::vector<Zoom> zooms;
    std::vector<Audio> audio;
    bool motion;
    bool operator==(const Draft&) const = default;
};
struct View {
    Id session, generation, revision;
    Time sealed;
    bool dirty, camera;
    Draft draft;
};
enum class Op { Edit, Undo, Redo, Save };
struct Action {
    Id session, generation, base;
    Op op;
    Draft draft; // Only Edit carries replacement values.
    bool operator==(const Action&) const = default;
};
// In-process host seam. Supply validated Review snapshots and serialized replies.
// The preview hook queues latest-only work. Painting only reads a cached image.
struct Host {
    virtual const wchar_t* submit(const Action&, View& reply) = 0;
    virtual void seek(Time us) = 0;
    virtual void paint(HDC, RECT, bool sourceCoordinates) = 0;
    virtual ~Host() = default;
};

inline void check(bool ok, const wchar_t* hint) {
    if (!ok) throw hint;
}
// Never round a typed cut through floating point. Keep the host contract in
// microseconds while presenting seconds, including single-microsecond edits.
inline wstring secondsText(Time us) {
    wstring text = to_wstring(us / 1000000);
    auto remainder = us % 1000000;
    if (remainder) {
        text += L"." + to_wstring(1000000 + remainder).substr(1);
        while (text.back() == L'0') text.pop_back();
    }
    return text;
}
inline Time parseSeconds(std::wstring_view text) {
    constexpr auto hint = L"Enter seconds with up to six decimal places, for example 2.75.";
    auto point = text.find(L'.');
    auto whole = text.substr(0, point);
    auto fraction = point == text.npos ? std::wstring_view{} : text.substr(point + 1);
    check(!whole.empty() && (point == text.npos || !fraction.empty()) && fraction.size() <= 6, hint);
    Time value = 0;
    auto append = [&](wchar_t c) {
        check(c >= L'0' && c <= L'9', hint);
        auto digit = c - L'0';
        check(value <= (std::numeric_limits<Time>::max() - digit) / 10, L"Time is too large. Check the recording length.");
        value = value * 10 + digit;
    };
    for (auto c : whole) append(c);
    for (auto c : fraction) append(c);
    for (auto i = fraction.size(); i < 6; ++i) append(L'0');
    return value;
}
inline void validate(const Draft& d, Time sealed, bool camera) {
    check(d.in >= 0 && d.in < d.out && d.out <= sealed,
          L"Trim start must precede end within the recording.");
    Time last = -200000;
    for (auto& s : d.scenes) {
        check(s.us >= 0 && s.us < sealed && s.us - 200000 >= last,
              L"Keep scene changes in order, at least 0.2 seconds apart.");
        check(camera || s.layout == Layout::Screen, L"No camera in this recording.");
        last = s.us;
    }
    size_t i = 0;
    last = -1400000;
    for (auto& z : d.zooms) {
        check(z.us >= 0 && z.us < sealed && z.us - 1400000 >= last,
              L"Keep zooms in order, at least 1.4 seconds apart.");
        while (i + 1 < d.scenes.size() && d.scenes[i+1].us <= z.us) ++i;
        check(d.scenes[i].layout != Layout::Presenter, L"Zoom needs a visible screen.");
        last = z.us;
    }
}

// The frame at a cut belongs to the next scene, even when the cut is trimIn.
inline size_t sceneAt(const Draft& draft, Time t) {
    const auto& scenes = draft.scenes;
    auto after = std::upper_bound(scenes.begin(), scenes.end(), t,
        [](Time time, const Scene& scene) { return time < scene.us; });
    return size_t(after - scenes.begin() - 1); // Validated first scene starts at zero.
}

inline void replaceZoom(std::vector<Zoom>& zooms, size_t index, Zoom moved, Time sealed) {
    check(moved.us >= 0 && moved.us < sealed, L"Place the zoom within the recording.");
    moved.manual = true;
    zooms.erase(zooms.begin() + index);
    // Both starts are nonnegative. Compare distances to avoid overflowing an endpoint.
    std::erase_if(zooms, [&](const Zoom& other) {
        return !other.manual && std::abs(other.us - moved.us) < 1400000;
    });
    auto next = std::lower_bound(zooms.begin(), zooms.end(), moved.us,
        [](const Zoom& z, Time time) { return z.us < time; });
    zooms.insert(next, moved); // validate rejects any overlapping manual neighbor.
}

class Panel {
    bloom::start::Canvas canvas;
    bloom::start::CheckRow rows[2]{};
    bloom::start::ChoiceFace faces[3]{};
    bool themed{};
    HFONT body{}, section{};
    Host& host;
    View view;
    HWND win{};
    size_t marker{}, track{};
    Time play{};
    bool filling{}, pending{}, dragging{};
    POINT dragPoint{};
    static constexpr int range = 10000;

    HWND item(int id) const { return GetDlgItem(win, id); }
    LRESULT send(int id, UINT msg, WPARAM a = 0, LPARAM b = 0) const {
        return SendMessageW(item(id), msg, a, b);
    }
    void put(int id, const wstring& s) { SetDlgItemTextW(win, id, s.c_str()); }
    void announce(const wchar_t* s) noexcept {
        wchar_t prior[256];
        GetDlgItemTextW(win, T_STATUS, prior, 256);
        if (lstrcmpW(prior, s) == 0) return;
        SetDlgItemTextW(win, T_STATUS, s);
        NotifyWinEvent(EVENT_OBJECT_LIVEREGIONCHANGED, item(T_STATUS), OBJID_CLIENT, CHILDID_SELF);
    }
    template<class N> void show(int id, N value) {
        char buf[64];
        auto r = std::to_chars(buf, buf + sizeof buf, value);
        wchar_t valueText[65]{};
        std::copy(buf, r.ptr, valueText);
        SetDlgItemTextW(win, id, valueText);
    }
    template<class N> N read(int id) {
        wchar_t wide[64];
        int n = GetDlgItemTextW(win, id, wide, 64);
        char buf[64];
        const auto hint = L"Enter a number. Use a decimal point for fractions.";
        check(n && n < 63, hint);
        for (int i = 0; i < n; ++i) {
            check(wide[i] < 128, hint);
            buf[i] = char(wide[i]);
        }
        N value{};
        auto r = std::from_chars(buf, buf+n, value);
        check(r.ec == std::errc{} && r.ptr == buf+n && std::isfinite(double(value)), hint);
        return value;
    }
    Time readTime(int id) const {
        wchar_t text[64]{};
        check(GetWindowTextLengthW(item(id)) < 64, L"Time is too long. Enter seconds, for example 2.75.");
        GetDlgItemTextW(win, id, text, 64);
        return parseSeconds(text);
    }
    bool zoom() const { return marker >= view.draft.scenes.size(); }
    size_t zi() const { return marker - view.draft.scenes.size(); }
    bool bubble() const { return !zoom() && send(T_LAYOUT, CB_GETCURSEL) == int(Layout::Bubble); }
    void enableFields() {
        for (int id : {T_X, T_Y, T_PAD}) EnableWindow(item(id), zoom() || bubble());
        EnableWindow(item(T_SIZE), bubble());
        for (int id : {T_SIZE_LABEL, T_SIZE, T_SIZE_HINT})
            ShowWindow(item(id), bubble() ? SW_SHOWNA : SW_HIDE);
        EnableWindow(item(T_REMOVE), zoom() && !pending);
        EnableWindow(item(T_AT), marker != 0);
        EnableWindow(item(T_LAYOUT), !zoom() && view.camera);
        EnableWindow(item(T_MARK), !pending);
        EnableWindow(item(T_RULER), !pending);
        EnableWindow(item(T_TRACK), !pending && !view.draft.audio.empty());
        for (int id : {T_MUTE, T_GAIN, T_LEVEL}) EnableWindow(item(id), !view.draft.audio.empty());
        InvalidateRect(item(T_PAD), nullptr, TRUE);
        InvalidateRect(item(T_SAVE), nullptr, FALSE);
    }
    void add(int id, const wstring& text) {
        check(send(id, CB_ADDSTRING, 0, LPARAM(text.c_str())) >= 0, L"Cannot list cues. Reopen review.");
    }
    int position(Time us) const { return int(std::round(double(us) / view.sealed * range)); }
    void seek(Time us) {
        play = std::clamp<Time>(us, 0, view.sealed - 1);
        put(T_CLOCK, secondsText(play) + L" s");
        send(T_RULER, TBM_SETPOS, TRUE, position(play));
        host.seek(play);
        InvalidateRect(item(T_PAD), nullptr, TRUE);
    }
    void cancelDrag() {
        if (!dragging) return;
        dragging=false;
        if (GetCapture()==item(T_PAD)) ReleaseCapture();
        InvalidateRect(item(T_PAD),nullptr,FALSE);
    }
    void fill() {
        cancelDrag();
        filling = true;
        pending = false;
        const auto& d = view.draft;
        if (marker >= d.scenes.size() + d.zooms.size()) marker = 0;
        put(T_IN, secondsText(d.in));
        put(T_OUT, secondsText(d.out));
        send(T_START, TBM_SETPOS, TRUE, position(d.in));
        send(T_END, TBM_SETPOS, TRUE, position(d.out));
        CheckDlgButton(win, T_MOTION, d.motion);
        send(T_MARK, CB_RESETCONTENT);
        for (size_t i = 0; i < d.scenes.size(); ++i) {
            auto& s = d.scenes[i];
            Time end = i+1 < d.scenes.size() ? d.scenes[i+1].us : view.sealed;
            add(T_MARK, wstring(layouts[int(s.layout)]) + L"   " + secondsText(s.us) +
                L" to " + secondsText(end) + L" s");
        }
        for (auto& z : d.zooms)
            add(T_MARK, wstring(z.manual ? L"Manual zoom   " : L"Click zoom   ") +
                secondsText(z.us) + L" to " + secondsText(z.us + std::min<Time>(1400000, view.sealed-z.us)) + L" s");
        send(T_MARK, CB_SETCURSEL, marker);
        if (zoom()) {
            auto& z = d.zooms[zi()];
            put(T_AT, secondsText(z.us));
            show(T_X, z.x);
            show(T_Y, z.y);
            put(T_SIZE, L"");
            send(T_LAYOUT, CB_SETCURSEL, WPARAM(-1));
        } else {
            auto& s = d.scenes[marker];
            put(T_AT, secondsText(s.us));
            show(T_X, s.x);
            show(T_Y, s.y);
            show(T_SIZE, s.diameter);
            send(T_LAYOUT, CB_SETCURSEL, int(s.layout));
        }
        if (!d.audio.empty()) {
            auto& a = d.audio[track];
            show(T_GAIN, a.gain);
            CheckDlgButton(win, T_MUTE, a.muted);
            send(T_LEVEL, TBM_SETPOS, TRUE, std::lround(a.gain * 100));
            send(T_TRACK, CB_SETCURSEL, track);
        }
        enableFields();
        filling = false;
        seek(play);
        announce(view.dirty ? L"Unsaved changes. Press Ctrl+S to save." : L"All changes saved");
    }
    bool submit(Op op, Draft d = {}) {
        View reply{};
        auto error = host.submit({view.session, view.generation, view.revision, op, std::move(d)}, reply);
        if (error) { announce(error); return false; }
        check(reply.session == view.session && reply.generation == view.generation &&
              reply.revision == view.revision + (op == Op::Save) &&
              (op != Op::Save || !reply.dirty), L"Stale reply. Refresh the review.");
        // Follow the adjusted boundary, keeping a still-valid playhead within its interval.
        if (zoom()) {
            // Displacement and undo can shift indices. Follow the cue itself.
            Id selected = view.draft.zooms[zi()].id;
            const auto& zooms = reply.draft.zooms;
            auto found = std::find_if(zooms.begin(), zooms.end(),
                [selected](const Zoom& z) { return z.id == selected; });
            if (found == zooms.end()) marker = sceneAt(reply.draft, play);
            else {
                marker = reply.draft.scenes.size() + size_t(found - zooms.begin());
                if (play < found->us || play - found->us >= 1400000) play = found->us;
            }
        } else {
            auto& scenes = reply.draft.scenes;
            if (play < scenes[marker].us ||
                (marker+1 < scenes.size() && play >= scenes[marker+1].us))
                play = scenes[marker].us;
        }
        view = std::move(reply);
        fill();
        return true;
    }
    bool apply() {
        if (!pending) return true;
        auto d = view.draft;
        auto field = [&](int id, auto parse) {
            try { return parse(id); }
            catch (const wchar_t*) {
                SetFocus(item(id));
                send(id, EM_SETSEL, 0, -1);
                throw;
            }
        };
        auto time = [&](int id) { return readTime(id); };
        auto number = [&](int id, double low, double high, const wchar_t* hint) {
            return field(id, [&](int input) {
                auto value = read<double>(input);
                check(value >= low && value <= high, hint);
                return value;
            });
        };
        d.in = field(T_IN, time);
        d.out = field(T_OUT, time);
        if (d.in >= d.out || d.out > view.sealed) {
            int id = d.in >= view.sealed || d.out == view.draft.out ? T_IN : T_OUT;
            SetFocus(item(id));
            send(id, EM_SETSEL, 0, -1);
            throw L"Trim start must precede end within the recording.";
        }
        d.motion = IsDlgButtonChecked(win, T_MOTION) == BST_CHECKED;
        auto coords = [&](auto& c) {
            c.x = number(T_X, 0, 1, L"Enter a horizontal position between 0 and 1.");
            c.y = number(T_Y, 0, 1, L"Enter a vertical position between 0 and 1.");
        };
        if (zoom()) {
            auto z = d.zooms[zi()];
            z.us = field(T_AT, time);
            coords(z);
            if (z != d.zooms[zi()]) replaceZoom(d.zooms, zi(), z, view.sealed);
        } else {
            auto& s = d.scenes[marker];
            if (marker) s.us = field(T_AT, time);
            s.layout = Layout(send(T_LAYOUT, CB_GETCURSEL));
            if (bubble()) {
                coords(s);
                s.diameter = number(T_SIZE, .12, .40, L"Diameter must be 0.12 to 0.40.");
                double ry = s.diameter / 2, rx = ry * 9 / 16;
                s.x = std::clamp(s.x, rx, 1-rx);
                s.y = std::clamp(s.y, ry, 1-ry);
            }
            if (s != view.draft.scenes[marker]) s.manual = true;
        }
        if (!d.audio.empty()) {
            auto& a = d.audio[track];
            a.muted = IsDlgButtonChecked(win, T_MUTE) == BST_CHECKED;
            a.gain = number(T_GAIN, 0, 2, L"Gain must be 0 to 2.");
        }
        validate(d, view.sealed, view.camera);
        if (d == view.draft) { fill(); return true; }
        return submit(Op::Edit, std::move(d));
    }
    void command(int id, int code) {
        if (filling) return;
        if (code == EN_CHANGE || (code == CBN_SELCHANGE && id == T_LAYOUT) ||
            (code == BN_CLICKED && (id == T_MOTION || id == T_MUTE))) {
            if (!pending) announce(L"Apply or reset your edits to switch scenes or tracks.");
            pending = true;
            enableFields();
            return;
        }
        if (code == CBN_SELCHANGE && (id == T_MARK || id == T_TRACK)) {
            auto index = send(id, CB_GETCURSEL);
            if (index < 0 || pending) return;
            if (id == T_MARK) {
                marker = size_t(index);
                play = zoom() ? view.draft.zooms.at(zi()).us : view.draft.scenes.at(marker).us;
            } else track = size_t(index);
            fill();
        }
        if (code != BN_CLICKED) return;
        switch (id) {
        case T_REMOVE:
            if (zoom() && !pending) {
                auto d = view.draft;
                d.zooms.erase(d.zooms.begin() + zi());
                submit(Op::Edit, std::move(d));
            }
            break;
        case IDOK: case T_APPLY: apply(); break;
        case T_RESET: fill(); break;
        case T_UNDO: case T_REDO:
            if (pending) announce(L"Apply or reset the current fields first.");
            else submit(id == T_UNDO ? Op::Undo : Op::Redo);
            break;
        case T_SAVE: if (apply() && view.dirty) submit(Op::Save); break;
        }
    }
    void scroll(int id, int code) {
        if (code == TB_ENDTRACK) return;
        auto pos = send(id, TBM_GETPOS);
        Time t = view.sealed / range * pos + view.sealed % range * pos / range;
        if (id == T_RULER) {
            if (code == TB_LINEUP || code == TB_LINEDOWN) {
                // Find the tick containing this time, without accumulating rounded frame periods.
                auto frame = play / 1000000 * 30 + ((play % 1000000 + 1)*30-1) / 1000000;
                frame += code == TB_LINEUP ? -1 : 1;
                auto whole = frame / 30 * 1000000;
                auto part = frame % 30 * 1000000 / 30;
                t = part >= view.sealed - whole ? view.sealed - 1 : whole + part;
            }
            if (pending) return;
            t = std::clamp<Time>(t, 0, view.sealed - 1);
            if (zoom()) {
                Time begin = view.draft.zooms[zi()].us;
                if (t >= begin && t - begin < 1400000) { seek(t); return; }
            }
            size_t selected = sceneAt(view.draft, t);
            if (selected == marker) seek(t);
            else { marker = selected; play = t; fill(); }
        } else if (id == T_LEVEL) show(T_GAIN, double(pos)/100);
        else put(id == T_START ? T_IN : T_OUT, secondsText(t));
    }

    RECT area() const {
        RECT r{};
        GetClientRect(item(T_PAD), &r);
        LONG w = std::min(r.right, r.bottom*16/9);
        LONG h = w*9/16;
        return {(r.right-w)/2, (r.bottom-h)/2, (r.right-w)/2+w, (r.bottom-h)/2+h};
    }
    void draw(HDC dc) {
        RECT r = area();
        host.paint(dc, r, zoom());
        if (themed) {
            const auto oldColor = SetDCBrushColor(dc, RGB(207,204,214));
            FrameRect(dc, &r, reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            SetDCBrushColor(dc, oldColor);
        }
        if (!(bubble() || zoom())) return;
        try {
            auto w = r.right-r.left, h = r.bottom-r.top;
            int x = dragging ? dragPoint.x : r.left + int(std::round(w*std::clamp(read<double>(T_X), 0., 1.)));
            int y = dragging ? dragPoint.y : r.top + int(std::round(h*std::clamp(read<double>(T_Y), 0., 1.)));
            if (zoom()) {
                // A zoom marks a point, not a circle with an adjustable diameter.
                int u=MulDiv(1, GetDpiForWindow(item(T_PAD)), 96);
                int arm=MulDiv(9, GetDpiForWindow(item(T_PAD)), 96);
                auto cross=[&](int extent, int half, int brush) {
                    RECT horizontal{x-extent,y-half,x+extent+1,y+half+1};
                    RECT vertical{x-half,y-extent,x+half+1,y+extent+1};
                    auto ink=reinterpret_cast<HBRUSH>(GetStockObject(brush));
                    FillRect(dc,&horizontal,ink);
                    FillRect(dc,&vertical,ink);
                };
                cross(arm+u,u,WHITE_BRUSH);
                cross(arm,0,BLACK_BRUSH);
                return;
            }
            int a = int(h*std::clamp(read<double>(T_SIZE), .12, .4)/2);
            auto old = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
            auto pen = SelectObject(dc, GetStockObject(WHITE_PEN));
            Ellipse(dc, x-a-1, y-a-1, x+a+1, y+a+1);
            SelectObject(dc, GetStockObject(BLACK_PEN));
            Ellipse(dc, x-a, y-a, x+a, y+a);
            SelectObject(dc, pen);
            SelectObject(dc, old);
        } catch (const wchar_t* hint) { announce(hint); }
    }
    static LRESULT CALLBACK pad(HWND h, UINT msg, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR data) {
        auto& p = *reinterpret_cast<Panel*>(data);
        if (msg == WM_PAINT) {
            PAINTSTRUCT ps{};
            auto dc = BeginPaint(h, &ps);
            FillRect(dc, &ps.rcPaint, p.themed ? reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)) : GetSysColorBrush(COLOR_BTNFACE));
            try { p.draw(dc); } catch (...) { p.announce(L"Preview unavailable."); }
            EndPaint(h, &ps);
            return 0;
        }
        if (msg == WM_CAPTURECHANGED || msg == WM_CANCELMODE) p.cancelDrag();
        if (msg == WM_LBUTTONDOWN && IsWindowEnabled(h)) {
            SetCapture(h);
            p.dragging = GetCapture()==h;
        }
        if (p.dragging && (msg==WM_LBUTTONDOWN || msg==WM_MOUSEMOVE || msg==WM_LBUTTONUP)) {
            auto r=p.area();
            if (IsRectEmpty(&r)) { p.cancelDrag(); return 0; }
            // Only the preview follows the pointer. Keep draft fields and focus
            // untouched until release so a lost capture cannot leave half an edit.
            p.dragPoint={std::clamp<LONG>(GET_X_LPARAM(l),r.left,r.right),
                         std::clamp<LONG>(GET_Y_LPARAM(l),r.top,r.bottom)};
            if (msg==WM_LBUTTONUP) {
                const auto point=p.dragPoint;
                p.cancelDrag();
                p.show(T_X,double(point.x-r.left)/(r.right-r.left));
                p.show(T_Y,double(point.y-r.top)/(r.bottom-r.top));
                SendMessageW(p.win,WM_COMMAND,T_APPLY,0);
            } else InvalidateRect(h,nullptr,FALSE);
            return 0;
        }
        return DefSubclassProc(h, msg, w, l);
    }
    static INT_PTR CALLBACK dialog(HWND h, UINT msg, WPARAM w, LPARAM l) {
        if (msg == WM_INITDIALOG) {
            auto p = reinterpret_cast<Panel*>(l);
            SetWindowLongPtrW(h, DWLP_USER, l);
            p->win = h;
            return TRUE;
        }
        auto p = reinterpret_cast<Panel*>(GetWindowLongPtrW(h, DWLP_USER));
        if (!p) return FALSE;
        try {
            if(p->themed) {
                if(msg==WM_CTLCOLORDLG) return INT_PTR(GetStockObject(WHITE_BRUSH));
                if(msg==WM_CTLCOLORSTATIC || msg==WM_CTLCOLORBTN || msg==WM_CTLCOLOREDIT) {
                    HDC dc=reinterpret_cast<HDC>(w);
                    SetBkColor(dc,RGB(255,255,255));
                    int id=GetDlgCtrlID(HWND(l));
                    SetTextColor(dc,id==T_SIZE_HINT ? bloom::ui::secondary : bloom::ui::ink);
                    return INT_PTR(GetStockObject(WHITE_BRUSH));
                }
                if(msg==WM_DRAWITEM && reinterpret_cast<DRAWITEMSTRUCT*>(l)->CtlType==ODT_BUTTON) {
                    bloom::start::paintAction(p->canvas,*reinterpret_cast<DRAWITEMSTRUCT*>(l),w==T_SAVE && (p->pending || p->view.dirty),0);
                    return TRUE;
                }
            }
            if (msg == WM_CLOSE) {
                SendMessageW(GetAncestor(h, GA_ROOT), WM_CLOSE, 0, 0);
                return TRUE;
            }
            if (msg == WM_COMMAND) p->command(LOWORD(w), HIWORD(w));
            else if (msg == WM_HSCROLL && l) p->scroll(GetDlgCtrlID(HWND(l)), LOWORD(w));
            else if (msg == WM_NCDESTROY) p->win = nullptr;
            else return FALSE;
        } catch (const wchar_t* hint) { p->announce(hint); }
          catch (...) { p->announce(L"Review failed. Check the project and retry."); }
        return TRUE;
    }
public:
    Panel(Host& h, View initial) : host(h), view(std::move(initial)) {}
    Panel(const Panel&) = delete;
    ~Panel() {
        if (win) DestroyWindow(win);
        if (body) DeleteObject(body);
        if (section) DeleteObject(section);
    }
    HWND create(HWND parent) {
        INITCOMMONCONTROLSEX init{sizeof init, ICC_BAR_CLASSES};
        check(!win && InitCommonControlsEx(&init), L"Cannot initialize controls.");
        check(CreateDialogParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_TIMELINE),
              parent, dialog, LPARAM(this)) != nullptr, L"Cannot create review.");
        HIGHCONTRASTW hc{sizeof(hc)};
        themed=SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0) && !(hc.dwFlags&HCF_HIGHCONTRASTON);
        if(themed) {
            if(!body) body=bloom::ui::face(win,bloom::ui::bodySize);
            if(!section) section=bloom::ui::face(win,bloom::ui::sectionSize,FW_SEMIBOLD);
            bloom::ui::setBody(win,body);
            if(section) for(int id : {T_PLAY_LABEL,T_MARK_LABEL,T_TRACK_LABEL,T_CLOCK,T_SAVE})
                send(id,WM_SETFONT,WPARAM(section),TRUE);
            const int inset=MulDiv(7,GetDpiForWindow(win),96);
            for(int id : {T_IN,T_OUT,T_AT,T_X,T_Y,T_SIZE,T_GAIN})
                send(id,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(inset,inset));
            int i=0;
            for(int id:{T_MOTION,T_MUTE}) {
                auto& row=rows[i++];
                row.canvas=&canvas;
                row.mark.value=100;
                SetWindowSubclass(item(id),bloom::start::CheckRow::proc,1,reinterpret_cast<DWORD_PTR>(&row));
            }
            i=0;
            for(int id:{T_MARK,T_LAYOUT,T_TRACK}) {
                auto& face=faces[i++];
                face.canvas=&canvas;
                if(id==T_LAYOUT) face.emptyLabel=L"Not applicable";
                SetWindowSubclass(item(id),bloom::start::ChoiceFace::proc,2,reinterpret_cast<DWORD_PTR>(&face));
                send(id,CB_SETITEMHEIGHT,WPARAM(-1),MulDiv(28,GetDpiForWindow(win),96));
            }
            for(int id:{T_REMOVE,T_APPLY,T_RESET,T_UNDO,T_REDO,T_SAVE})
                send(id,BM_SETSTYLE,BS_OWNERDRAW,TRUE);
        }
        check(SetWindowSubclass(item(T_PAD), pad, 1, DWORD_PTR(this)), L"Cannot bind preview.");
        for (int id : {T_START, T_END, T_RULER, T_LEVEL})
            send(id, TBM_SETRANGEMAX, TRUE, id == T_LEVEL ? 200 : range);
        for (auto layout : layouts) {
            add(T_LAYOUT, layout);
            if (!view.camera) break;
        }
        for (auto& a : view.draft.audio) add(T_TRACK, a.mic ? L"Microphone" : L"Computer audio");
        if (view.draft.audio.empty()) {
            for (int id : {T_MUTE, T_GAIN_LABEL, T_GAIN, T_LEVEL_LABEL, T_LEVEL}) ShowWindow(item(id),SW_HIDE);
            add(T_TRACK, L"No audio");
            send(T_TRACK, CB_SETCURSEL, 0);
        }
        play = view.draft.in;
        marker = sceneAt(view.draft, play);
        fill();
        return win;
    }
    // Call before IsDialogMessageW in the owner's message pump.
    bool key(const MSG& m, bool ctrl) {
        if (m.message != WM_KEYDOWN) return false;
        if (dragging && m.wParam==VK_ESCAPE) { cancelDrag(); return true; }
        if (!IsChild(win, m.hwnd)) return false;
        int id = GetDlgCtrlID(m.hwnd);
        if (id == T_IN || id == T_OUT || id == T_AT || id == T_X || id == T_Y ||
            id == T_SIZE || id == T_GAIN) return false;
        int action = ctrl ? (m.wParam == 'Z' ? T_UNDO : m.wParam == 'Y' ? T_REDO :
                    m.wParam == 'S' ? T_SAVE : 0) :
                    (m.wParam == VK_DELETE && id == T_MARK && zoom() ? T_REMOVE : 0);
        if (action) SendMessageW(win, WM_COMMAND, action, 0);
        return action != 0;
    }
    bool canClose(auto prompt) {
        if (!pending && !view.dirty) return true;
        HWND prior = GetFocus();
        int result = prompt();
        if (result == IDYES) SendMessageW(win, WM_COMMAND, T_SAVE, 0);
        if (prior && IsWindowEnabled(prior)) SetFocus(prior);
        return result == IDNO || (result == IDYES && !pending && !view.dirty);
    }
    bool canClose() {
        return canClose([&] {
            return MessageBoxW(GetAncestor(win, GA_ROOT), L"Save your edits before closing?\n\nChoose No to discard unsaved edits or Cancel to keep editing.",
                L"Bloom review", MB_YESNOCANCEL | MB_DEFBUTTON3 | MB_ICONQUESTION);
        });
    }
};
}
