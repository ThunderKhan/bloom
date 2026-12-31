#include "live.hpp"
#include <cassert>
#include <cstdio>
using namespace bloom::live;

struct Queue {
    Request last{};
    int count{};
    bool accept = true;
    static bool send(void* ctx, Request r) noexcept {
        auto& q = *static_cast<Queue*>(ctx);
        q.last = r;
        ++q.count;
        return q.accept;
    }
};

// A shell double for unattended runners. Inspect the real popup and return
// a selection at the same boundary as TrackPopupMenu.
struct TestTray {
    int selected = -1;
    int openings{};
    bool enabled[7]{}, checked[4]{};
    Routes routes{};
    std::wstring pauseLabel;
    bool failModify{};
    static BOOL notify(void* context, DWORD event, NOTIFYICONDATAW* data) {
        if(event==NIM_MODIFY && static_cast<TestTray*>(context)->failModify) return FALSE;
        assert(data->uCallbackMessage == trayMessage && data->uID == 1);
        return TRUE;
    }
    static int choose(void* context, HWND owner, HMENU menu) {
        auto& tray = *static_cast<TestTray*>(context);
        assert(!IsWindowVisible(owner));
        ++tray.openings;
        assert(GetMenuItemCount(menu) == 7);
        for (int i = 0; i < 7; ++i) {
            UINT id = GetMenuItemID(menu, i);
            assert(id == static_cast<UINT>(first+i));
            tray.enabled[i] = !(GetMenuState(menu,id,MF_BYCOMMAND) & (MF_DISABLED|MF_GRAYED));
            wchar_t label[32]{};
            assert(GetMenuStringW(menu,id,label,32,MF_BYCOMMAND));
            std::wstring text=label;
            auto split=text.find(L'\t');
            if (tray.routes.hot[i]) {
                assert(split!=std::wstring::npos);
                assert(text.substr(split)==std::wstring(L"\tCtrl+Alt+")+keys[i]);
            } else assert(split==std::wstring::npos);
            if (i == 4) tray.pauseLabel = text.substr(0,split);
            if (i < 4) {
                tray.checked[i]=(GetMenuState(menu,id,MF_BYCOMMAND)&MF_CHECKED)!=0;
                assert(text.substr(0,split)==layouts[i]);
            }
        }
        return tray.selected < 0 || !tray.enabled[tray.selected] ? 0 : first+tray.selected;
    }
};

int main() {
    Routes r{};
    assert(!r.ready(true,true));
    r.tray = true;
    assert(r.ready(false,true) && !r.ready(true,false));
    assert(clockText(360005000000LL) == L"100:00:05");

    constexpr UINT mods = MOD_CONTROL | MOD_ALT;
    assert(RegisterHotKey(nullptr, 71, mods, '1'));
    assert(RegisterHotKey(nullptr, 73, mods, 'P'));
    Queue q;
    TestTray tray;
    Strip strip(Queue::send, &q, {&tray, TestTray::notify, TestTray::choose});
    assert(strip.prepare(false));
    auto routes = strip.availability();
    tray.routes=routes;
    assert(routes.unavailableKeys().starts_with(L"Unavailable Ctrl+Alt: 1"));
    assert(routes.unavailableKeys().find(L"Double-click")==std::wstring::npos);
    assert(!routes.hot[0] && !routes.hot[4] && routes.hot[6] && routes.tray);
    Snapshot s{42,3,State::Recording,Scene::Bubble,true,true,true,false,3000000,2000000};
    assert(!strip.begin(s,false,false));
    assert(!strip.begin(s,true,false)); // Stop alone cannot cover the conflicts.
    assert(strip.begin(s,true,true));
    HWND w = strip.handle();
    auto read = [w](int id) {
        wchar_t buf[256];
        GetDlgItemTextW(w,id,buf,256);
        return std::wstring(buf);
    };
    auto choose = [&](int i) {
        tray.selected = i;
        auto opened = tray.openings;
        SendMessageW(w,trayMessage,1,WM_RBUTTONUP);
        assert(tray.openings == opened+1);
    };
    assert(!IsWindowVisible(w) && !strip.previewHost());
    assert(read(14).find(L"Unavailable Ctrl+Alt: 1") != std::wstring::npos);
    assert(read(11) == L"00:00:03");
    {
        HWND timer=GetDlgItem(w,11);
        RECT bounds{};
        GetClientRect(timer,&bounds);
        HDC dc=GetDC(timer);
        auto old=SelectObject(dc,reinterpret_cast<HFONT>(SendMessageW(timer,WM_GETFONT,0,0)));
        SIZE narrow{}, wide{};
        assert(GetTextExtentPoint32W(dc,L"11:11:11",8,&narrow));
        assert(GetTextExtentPoint32W(dc,L"88:88:88",8,&wide));
        assert(narrow.cx==wide.cx && wide.cx<=bounds.right && wide.cy<=bounds.bottom);
        SelectObject(dc,old);
        ReleaseDC(timer,dc);
    }
    assert(!strip.updateClock(3999999));
    assert(strip.updateClock(4000000) && read(11)==L"00:00:04");
    assert(read(first)==L"Screen" && read(first+4)==L"Pause");
    assert(read(first+6).ends_with(L" S"));
    for(int i=0;i<7;++i) {
        RECT r{};
        GetWindowRect(GetDlgItem(w,first+i),&r);
        assert(r.bottom-r.top >= MulDiv(40,GetDpiForWindow(w),96));
    }
    SendMessageW(w,WM_HOTKEY,first,0);
    SendMessageW(w,WM_HOTKEY,first+4,0);
    choose(-1);
    assert(tray.enabled[0] && tray.enabled[4] && tray.enabled[6]);
    assert(q.count == 0);
    for (int i = 0; i < 4; ++i) {
        choose(i);
        for(int n=0;n<4;n++) assert(tray.checked[n]==(n==int(s.scene)));
        assert(q.last.command == Command::Scene && static_cast<int>(q.last.scene) == i);
        assert(q.last.id == 42 && q.last.generation == 3);
        auto stale = s;
        stale.generation++;
        assert(!strip.acknowledge(stale));
        stale = s;
        stale.id++;
        assert(!strip.acknowledge(stale));
        s.pending = Command::Scene;
        assert(strip.acknowledge(s));
        assert(read(10).find(L"Working") != std::wstring::npos);
        choose(4);
        assert(!tray.enabled[4] && tray.enabled[6]);
        assert(q.count == i+1);
        s.pending = Command::None;
        s.scene = static_cast<Scene>(i);
        assert(strip.acknowledge(s));
        if (i == 0) assert(read(12).find(L"Camera still recording") != std::wstring::npos);
        if (i == 2) {
            assert(read(12).find(L"Screen still recording") != std::wstring::npos);
            assert(!IsWindowEnabled(GetDlgItem(w,first+5)));
        }
    }
    choose(5);
    assert(q.last.command == Command::Mark);
    s.fault = Fault::Busy;
    assert(strip.acknowledge(s));
    assert(read(10).find(L"Busy") != std::wstring::npos);
    s.fault = Fault::None;
    choose(4);
    assert(tray.pauseLabel == L"Pause" && q.last.command == Command::Pause);
    s.state = State::Paused;
    assert(strip.acknowledge(s));
    assert(read(10).starts_with(L"Paused") && read(11) == L"00:00:03");
    assert(!IsWindowEnabled(GetDlgItem(w,first)));
    q.accept = false;
    choose(4);
    assert(tray.pauseLabel == L"Resume");
    assert(q.last.command == Command::Resume && read(10).find(L"refused") != std::wstring::npos);
    q.accept = true;
    choose(4);
    SendMessageW(w,WM_HOTKEY,first+6,0);
    assert(q.last.command == Command::Stop);
    auto count = q.count;
    auto expectStopping = [&] {
        choose(4);
        choose(6);
        SendMessageW(w,WM_HOTKEY,first+6,0);
        SendMessageW(w,trayMessage,1,WM_LBUTTONDBLCLK);
        assert(!tray.enabled[4] && !tray.enabled[6]);
        assert(q.count == count);
        assert(read(10).find(L"Stopping") != std::wstring::npos);
    };
    expectStopping();
    s.pending = Command::Resume;
    assert(strip.acknowledge(s));
    expectStopping();
    s.pending = Command::None;
    s.state = State::Recording;
    assert(strip.acknowledge(s));
    expectStopping();
    s.pending = Command::Stop;
    assert(strip.acknowledge(s));
    expectStopping();
    s.pending = Command::None;
    s.fault = Fault::Busy;
    assert(strip.acknowledge(s));
    choose(-1);
    assert(tray.enabled[4] && tray.enabled[6]);
    s.fault = Fault::None;

    // An earlier command may fail without sending a pending snapshot.
    choose(4);
    assert(q.last.command == Command::Pause);
    choose(6);
    assert(q.last.command == Command::Stop);
    count = q.count;
    s.fault = Fault::Busy;
    assert(strip.acknowledge(s));
    choose(6);
    assert(!tray.enabled[6] && q.count == count);
    assert(strip.acknowledge(s)); // Stop itself failed, so retry is legal.
    SendMessageW(w,trayMessage,1,WM_LBUTTONDBLCLK);
    assert(q.count == count+1 && q.last.command == Command::Stop);
    s.fault = Fault::None;
    tray.failModify=true;
    assert(strip.acknowledge(s));
    assert(strip.checkStopRoute()==StopGuard::Available);
    assert(!strip.availability().tray && read(14).starts_with(L"Tray unavailable."));
    assert(read(14).find(L"Double-click")==std::wstring::npos);
    s.state = State::Finalizing;
    assert(strip.acknowledge(s));
    assert(!strip.handle() && !strip.acknowledge(s));
    assert(RegisterHotKey(nullptr,72,mods,'S'));
    assert(UnregisterHotKey(nullptr,72));
    assert(UnregisterHotKey(nullptr,71));
    assert(UnregisterHotKey(nullptr,73));
    strip.close();
    for (auto state : {State::Recording,State::Paused}) {
        for (bool accept : {true,false}) {
            Queue sink;
            sink.accept=accept;
            TestTray shell;
            Strip guard(Queue::send,&sink,{&shell,TestTray::notify,TestTray::choose});
            assert(guard.prepare(false));
            Snapshot take{42,3,state,Scene::Bubble,true,true,true,false,3000000,2000000};
            assert(guard.begin(take,false,true));
            assert(guard.checkStopRoute()==StopGuard::Available && !sink.count);
            shell.failModify=true;
            assert(guard.checkStopRoute()==(accept ? StopGuard::Stopping : StopGuard::Failed));
            if (accept) guard.checkStopRoute();
            assert(sink.count==1 && sink.last.command==Command::Stop);
            guard.close();
        }
    }
    puts("Live controls: conflict, hidden strip, ordered replies and cleanup passed");
}
