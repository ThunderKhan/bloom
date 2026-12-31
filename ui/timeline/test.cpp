#include "timeline.h"
#include <oleacc.h>
#include <cassert>
#include <iostream>

using namespace timeline;

struct Fake final : Host {
    View v{42,3,1,6000000,false,true,{1000000,5000000,
        {{1,0,Layout::Bubble},{2,2000000,Layout::Split}},
        {{3,3000000,.5,.5,true}}, {{3,true,1,false}},true}};
    Draft disk = v.draft;
    std::vector<Draft> undo, redo;
    std::vector<Action> sent;
    bool blocked{}, stale{};
    Time at{};
    void seek(Time us) override { at = us; }
    void paint(HDC dc, RECT r, bool) override { FillRect(dc, &r, GetSysColorBrush(COLOR_WINDOW)); }
    const wchar_t* submit(const Action& a, View& reply) override {
        sent.push_back(a);
        assert(a.session == 42 && a.generation == 3 && a.base == v.revision);
        if (stale) { reply = v; ++reply.generation; return nullptr; }
        switch (a.op) {
        case Op::Edit: undo.push_back(v.draft); redo.clear(); v.draft = a.draft; break;
        case Op::Undo:
            if (undo.empty()) return L"Nothing to undo";
            redo.push_back(v.draft); v.draft = undo.back(); undo.pop_back(); break;
        case Op::Redo:
            if (redo.empty()) return L"Nothing to redo";
            undo.push_back(v.draft); v.draft = redo.back(); redo.pop_back(); break;
        case Op::Save:
            if (blocked) return L"Busy. Retry save.";
            disk = v.draft; ++v.revision; break;
        }
        v.dirty = a.op != Op::Save;
        reply = v;
        return nullptr;
    }
};

static wstring name(HWND h) {
    IAccessible* object{};
    assert(SUCCEEDED(AccessibleObjectFromWindow(h, DWORD(OBJID_CLIENT), IID_IAccessible, (void**)&object)));
    VARIANT self{};
    self.vt = VT_I4;
    self.lVal = CHILDID_SELF;
    BSTR str{};
    auto hr = object->get_accName(self, &str);
    object->Release();
    assert(hr == S_OK && str);
    wstring value(str);
    SysFreeString(str);
    return value;
}

int main() {
    for (Time us : std::vector<Time>{0,1,33333,1000000,2100000,3661000001LL,std::numeric_limits<Time>::max()})
        assert(parseSeconds(secondsText(us)) == us);
    for (auto bad : {L"",L"1.",L"-1",L"1.0000001",L"1..1",L"1e3",L"9223372036854.775808"}) {
        try { parseSeconds(bad); assert(false); } catch (const wchar_t*) {}
    }
    assert(SUCCEEDED(OleInitialize(nullptr)));
    auto owner = CreateWindowExW(0, L"STATIC", L"F2", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        0,0,1000,700,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(owner);
    Fake peer;
    Panel p(peer, peer.v);
    auto win = p.create(owner);
    auto control = [&](int id){ return GetDlgItem(win,id); };
    auto click = [&](int id){ SendMessageW(control(id), BM_CLICK, 0, 0); };
    auto choose = [&](int id,int index) {
        SendMessageW(control(id), CB_SETCURSEL, index, 0);
        SendMessageW(win, WM_COMMAND, MAKEWPARAM(id,CBN_SELCHANGE), LPARAM(control(id)));
    };
    auto key = [&](int id,int k,bool ctrl=true) {
        MSG msg{control(id),WM_KEYDOWN,WPARAM(k)};
        return p.key(msg,ctrl);
    };
    auto set = [&](int id,const wchar_t* value){ SetWindowTextW(control(id), value); };
    auto get = [&](int id){ wchar_t text[256]; GetWindowTextW(control(id),text,256); return wstring(text); };
    for(int id : {T_IN,T_OUT,T_AT,T_X,T_Y,T_SIZE,T_GAIN})
        assert(GetWindowLongW(control(id),GWL_STYLE) & ES_RIGHT);
    assert(name(control(T_SAVE)) == L"Save");
    assert(name(control(T_X)).find(L"Center X") != wstring::npos);
    assert(get(T_MARK) == L"Camera bubble   0 to 2 s");
    assert(GetWindowLongW(control(T_SIZE),GWL_STYLE)&WS_VISIBLE);
    assert(peer.at == 1000000 && get(T_CLOCK) == L"1 s" && get(T_OUT) == L"5");
    SendMessageW(win, WM_HSCROLL, TB_LINEDOWN, LPARAM(control(T_RULER)));
    assert(peer.at == 1033333 && get(T_CLOCK) == L"1.033333 s");
    auto slide = [&](int id, int value) {
        SendMessageW(control(id), TBM_SETPOS, TRUE, value);
        SendMessageW(win, WM_HSCROLL, TB_THUMBPOSITION, LPARAM(control(id)));
    };
    slide(T_RULER,5000);
    assert(peer.at == 3000000 && get(T_MARK) == L"Side by side   2 to 6 s");
    assert(!IsWindowEnabled(control(T_X)));
    set(T_AT,L"0.199999");
    click(T_APPLY);
    assert(peer.sent.empty() && get(T_STATUS).starts_with(L"Keep scene"));
    click(T_RESET);
    slide(T_RULER,2500);
    assert(peer.at == 1500000 && get(T_MARK) == L"Camera bubble   0 to 2 s");
    assert(!key(T_X,'Z'));
    set(T_X,L"0.25"); set(T_Y,L"0.5");
    click(T_APPLY);
    assert(peer.sent.size() == 1);
    auto numeric = peer.sent.back();
    assert(numeric.draft.scenes[0].x == .25 && numeric.draft.scenes[0].y == .5);
    assert(numeric.draft.scenes[1] == peer.disk.scenes[1]);
    assert(key(T_MARK,'Z') && peer.v.draft == peer.disk);
    auto pad = control(T_PAD);
    RECT r{};
    GetClientRect(pad,&r);
    int w = std::min(r.right,r.bottom*16/9);
    int h = w*9/16;
    const auto startX=get(T_X), startY=get(T_Y);
    auto editsBefore=peer.sent.size();
    for(bool escape : {false,true}) {
        SendMessageW(pad,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(w-10,h-10));
        assert(GetCapture()==pad);
        SendMessageW(pad,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(10,12));
        assert(get(T_X)==startX && get(T_Y)==startY);
        if(escape) assert(key(T_MARK,VK_ESCAPE,false));
        else ReleaseCapture();
        assert(GetCapture()!=pad);
        SendMessageW(pad,WM_LBUTTONUP,0,MAKELPARAM(10,12));
        assert(peer.sent.size()==editsBefore && get(T_X)==startX && get(T_Y)==startY);
    }
    SendMessageW(pad,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(w-10,h-10));
    SendMessageW(pad,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(-5,-5));
    SendMessageW(pad,WM_LBUTTONUP,0,MAKELPARAM(-5,-5));
    assert(peer.v.draft.scenes[0].x == .11*9/16 && peer.v.draft.scenes[0].y == .11);
    auto drag = peer.sent.back();
    assert(key(T_MARK,'Z'));
    set(T_X,L"0"); set(T_Y,L"0"); click(T_APPLY);
    assert(peer.sent.back() == drag);
    assert(key(T_SAVE,'S') && peer.disk == drag.draft && peer.v.revision == 2);
    choose(T_MARK,2);
    for (int id : {T_SIZE_LABEL,T_SIZE,T_SIZE_HINT})
        assert(!(GetWindowLongW(control(id),GWL_STYLE)&WS_VISIBLE));
    assert(peer.at == 3000000 && get(T_MARK) == L"Manual zoom   3 to 4.4 s");
    assert(key(T_MARK,VK_DELETE,false) && peer.v.draft.zooms.empty());
    assert(key(T_MARK,'Z') && peer.v.draft.zooms.size()==1);
    assert(key(T_MARK,'Y') && peer.v.draft.zooms.empty());
    auto before = peer.sent.size();
    set(T_IN,get(T_OUT).c_str()); click(T_APPLY);
    assert(GetFocus()==control(T_IN) && peer.sent.size()==before);
    click(T_RESET);
    set(T_OUT,L"1"); click(T_APPLY);
    assert(GetFocus()==control(T_OUT));
    assert(peer.sent.size()==before && get(T_STATUS).starts_with(L"Trim start"));
    assert(!p.canClose([]{return IDYES;}));
    click(T_RESET);
    set(T_GAIN,L"nan"); click(T_APPLY);
    assert(GetFocus()==control(T_GAIN));
    assert(SendMessageW(control(T_GAIN),EM_GETSEL,0,0)==MAKELONG(0,3));
    assert(peer.sent.size()==before);
    set(T_GAIN,L"1.25"); click(T_MUTE); click(T_APPLY);
    assert(peer.v.draft.audio[0].muted && peer.v.draft.audio[0].gain == 1.25);
    assert(peer.sent.back().base == 2);
    SetFocus(control(T_GAIN));
    assert(!p.canClose([&]{SetFocus(control(T_SAVE));return IDCANCEL;}));
    assert(GetFocus() == control(T_GAIN));
    peer.blocked = true;
    assert(!p.canClose([]{return IDYES;}) && peer.v.dirty);
    peer.blocked = false;
    peer.stale = true;
    assert(!p.canClose([]{return IDYES;}) && get(T_STATUS).starts_with(L"Stale"));
    peer.stale = false;
    assert(p.canClose([]{return IDYES;}) && !peer.v.dirty && peer.v.revision==3);
    slide(T_START,2500);
    slide(T_END,7500);
    slide(T_LEVEL,150);
    click(T_APPLY);
    assert(peer.v.draft.in == 1500000 && peer.v.draft.out == 4500000);
    assert(peer.v.draft.audio[0].gain == 1.5);
    choose(T_MARK,1);
    set(T_AT,L"2.5");
    choose(T_LAYOUT,0);
    click(T_APPLY);
    assert(peer.v.draft.scenes[1].layout == Layout::Screen && peer.at == 2500000);
    assert(peer.v.draft.scenes[0] == peer.disk.scenes[0]);
    assert(p.canClose([]{return IDNO;}) && peer.disk != peer.v.draft);
    assert(DestroyWindow(win));

    // Open on the cut and inside its interval. The first edit belongs to the split.
    for (Time start : {2000000, 2500000}) {
        Fake trimmed;
        trimmed.v.draft.in = start;
        auto opening = trimmed.v.draft.scenes.front();
        Panel panel(trimmed, trimmed.v);
        win = panel.create(owner);
        assert(trimmed.at == start && get(T_MARK) == L"Side by side   2 to 6 s");
        choose(T_LAYOUT, int(Layout::Screen));
        click(T_SAVE);
        assert(trimmed.at == start && trimmed.v.revision == 2);
        assert(trimmed.disk.scenes[0] == opening);
        assert(trimmed.disk.scenes[1].id == 2 && trimmed.disk.scenes[1].layout == Layout::Screen);
    }
    {
        Fake clicks;
        clicks.v.draft.zooms = {{5,1600000,.2,.2,false}, {3,3000000,.5,.5,true},
                                {4,4500000,.8,.8,false}};
        const auto original = clicks.v.draft.zooms;
        Panel panel(clicks, clicks.v);
        win = panel.create(owner);
        choose(T_MARK,3);
        auto& marks = clicks.v.draft.zooms;
        set(T_AT,L"3.5"); click(T_APPLY);
        assert(marks.size() == 2 && marks[0] == original[0]);
        assert(marks[1].id == 3 && marks[1].us == 3500000 && marks[1].manual);
        click(T_UNDO);
        assert(marks == original && get(T_AT) == L"3");
        set(T_AT,L"2.5"); click(T_APPLY);
        assert(marks.size() == 2 && marks[1] == original[2]);
        assert(marks[0].id == 3 && get(T_MARK) == L"Manual zoom   2.5 to 3.9 s");
        click(T_UNDO);
        assert(marks == original && get(T_AT) == L"3");
        click(T_REDO);
        assert(get(T_AT) == L"2.5" && marks[0].id == 3);
        set(T_X,L"0.4"); click(T_SAVE);
        assert(clicks.disk.zooms[0].x == .4 && clicks.disk.zooms[1] == original[2]);
    }
    {
        Fake manual;
        manual.v.draft.zooms.push_back({4,4500000,.8,.8,true});
        Panel panel(manual, manual.v);
        win = panel.create(owner);
        choose(T_MARK,2);
        set(T_AT,L"3.5"); click(T_APPLY);
        assert(manual.sent.empty() && get(T_STATUS).starts_with(L"Keep zooms"));
        set(T_AT,L"3.1"); click(T_APPLY);
        assert(manual.sent.size() == 1 && manual.v.draft.zooms.size() == 2);
        assert(manual.v.draft.zooms[0].us == 3100000 && manual.v.draft.zooms[1].us == 4500000);
    }
    {
        Fake silent;
        silent.v.draft.audio.clear();
        Panel panel(silent,silent.v);
        win = panel.create(owner);
        for (int id : {T_MUTE,T_GAIN,T_LEVEL,T_GAIN_LABEL,T_LEVEL_LABEL})
            assert(!(GetWindowLongW(control(id),GWL_STYLE)&WS_VISIBLE));
        assert(get(T_TRACK) == L"No audio" && !IsWindowEnabled(control(T_MUTE)));
        set(T_IN,L"0.0000001"); click(T_APPLY);
        assert(silent.sent.empty() && get(T_STATUS).starts_with(L"Enter seconds"));
        set(T_IN,L"0.000001"); click(T_APPLY);
        assert(silent.v.draft.in == 1 && get(T_IN) == L"0.000001");
    }
    DestroyWindow(owner);
    OleUninitialize();
    std::cout << "PASS F2 native controls, names, drag, history, save, trim selection, zoom precedence and close\n";
}
