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

int main() {
    Routes r{};
    assert(!r.ready(true,true));
    r.tray = true;
    assert(r.ready(false,true) && !r.ready(true,false));
    assert(clockText(360005000000LL) == L"100:00:05");

    constexpr UINT mods = MOD_CONTROL | MOD_ALT;
    assert(RegisterHotKey(nullptr, 71, mods, '1'));
    Queue q;
    Strip strip(Queue::send, &q);
    assert(strip.prepare(false));
    auto routes = strip.availability();
    assert(!routes.hot[0] && routes.hot[6]);
    Snapshot s{42,3,State::Recording,Scene::Bubble,true,true,true,false,3000000,2000000};
    assert(!strip.begin(s,false,false));
    assert(strip.begin(s,true,false));
    HWND w = strip.handle();
    auto read = [w](int id) {
        wchar_t buf[256];
        GetDlgItemTextW(w,id,buf,256);
        return std::wstring(buf);
    };
    auto click = [w](int i) { SendDlgItemMessageW(w,first+i,BM_CLICK,0,0); };
    assert(!IsWindowVisible(w) && !strip.previewHost());
    assert(read(14).find(L"Unavailable Ctrl+Alt: 1") != std::wstring::npos);
    assert(read(11) == L"00:00:03");
    SendMessageW(w,WM_HOTKEY,first,0);
    assert(q.count == 0);
    for (int i = 0; i < 4; ++i) {
        click(i);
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
        click(4);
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
    click(5);
    assert(q.last.command == Command::Mark);
    s.fault = Fault::Busy;
    assert(strip.acknowledge(s));
    assert(read(10).find(L"Busy") != std::wstring::npos);
    s.fault = Fault::None;
    click(4);
    assert(q.last.command == Command::Pause);
    s.state = State::Paused;
    assert(strip.acknowledge(s));
    assert(read(10).starts_with(L"Paused") && read(11) == L"00:00:03");
    assert(!IsWindowEnabled(GetDlgItem(w,first)));
    q.accept = false;
    click(4);
    assert(q.last.command == Command::Resume && read(10).find(L"refused") != std::wstring::npos);
    q.accept = true;
    click(4);
    SendMessageW(w,WM_HOTKEY,first+6,0);
    assert(q.last.command == Command::Stop);
    auto count = q.count;
    SendMessageW(w,WM_HOTKEY,first+6,0);
    assert(q.count == count);
    s.state = State::Finalizing;
    assert(strip.acknowledge(s));
    assert(!strip.handle() && !strip.acknowledge(s));
    assert(RegisterHotKey(nullptr,72,mods,'S'));
    assert(UnregisterHotKey(nullptr,72));
    assert(UnregisterHotKey(nullptr,71));
    strip.close();
    puts("Live controls: conflict, hidden strip, ordered replies and cleanup passed");
}
