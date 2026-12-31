#include "start.hpp"
#include <cassert>
#include <fstream>
#include <cstdio>

using namespace bloom::start;

struct Fake : Host {
    uint64_t free = 2000000000;
    bool deny{}, mismatch{}, dismiss{}, refuseStart{};
    int frames{}, cancels{}, starts{}, previews{};
    Selection last{};
    Panel* invalidateDuringPick{};
    std::string actions;
    std::vector<Display> pick(HWND) override {
        actions += 'P';
        if (invalidateDuringPick) invalidateDuringPick->displayChanged();
        if (dismiss) return {};
        return {{42, 2, 1920, 1080}};
    }
    bool confirm(Token d) override {
        actions += 'C';
        return d == 42 && !mismatch;
    }
    Folder destination(HWND, bool) override { return {17, L"Test folder", free}; }
    Token preview(HWND, int id) override {
        if (deny) return 0;
        ++previews;
        actions += '+';
        return id;
    }
    void closePreview(Token) override { --previews; actions += '-'; }
    void draw(Token t, HDC, RECT) override { assert(previews && t == CAMERA); ++frames; }
    unsigned level(Token) override { return 63; }
    void savePreferences(std::string bytes) override {
        std::ofstream("preferences.test", std::ios::binary) << bytes;
    }
    void openProject(HWND) override {}
    Token begin(Selection s) override {
        assert(!previews);
        last = s;
        actions += 'B';
        if (refuseStart) return 0;
        return ++starts;
    }
    void cancel(Token id) override {
        assert(id == Token(starts));
        ++cancels;
        actions += 'X';
    }
};

// Render real checkbox paths into a memory DC. Binary edges have no
// intermediate coverage between the solid accent and white background.
void checkEdges(HWND owner) {
    Canvas canvas;
    CheckRow row;
    row.canvas=&canvas;
    row.mark.value=100;
    HWND box=GetDlgItem(owner,CONSENT);
    HDC screen=GetDC(owner), dc=CreateCompatibleDC(screen);
    for (int dpi : {96,120,144,192}) {
        int h=MulDiv(40,dpi,96), glyph=MulDiv(18,dpi,96), start=(h-glyph)/2;
        HBITMAP image=CreateCompatibleBitmap(screen,h,h);
        auto old=SelectObject(dc,image);
        for(int state : {BST_UNCHECKED,BST_CHECKED}) {
            CheckDlgButton(owner,CONSENT,state);
            row.draw(box,dc,{0,0,h,h},dpi);
            int partial=0;
            for(int y=start;y<start+glyph;++y) for(int x=start;x<start+glyph;++x) {
                auto pixel=GetPixel(dc,x,y);
                int green=GetGValue(pixel);
                if(green>155 && green<250) ++partial;
            }
            assert(partial>=glyph/2);
        }
        SelectObject(dc,old); DeleteObject(image);
    }
    CheckDlgButton(owner,CONSENT,BST_UNCHECKED);
    DeleteDC(dc); ReleaseDC(owner,screen);
}

static void checkPalette() {
    auto onWhite=[](COLORREF color) {
        auto linear=[](double byte) {
            double v=byte/255.;
            return v<=.04045 ? v/12.92 : std::pow((v+.055)/1.055,2.4);
        };
        double y=.2126*linear(GetRValue(color))+.7152*linear(GetGValue(color))+.0722*linear(GetBValue(color));
        return 1.05/(y+.05);
    };
    using namespace bloom::ui;
    for(auto color : {ink,secondary,error,accent}) assert(onWhite(color)>=4.5);
    for(auto color : {focus,border}) assert(onWhite(color)>=3.);
}

int main() {
    checkPalette();
    DWORD pixels[64*64]{};
    smoothCorners(pixels,64,64,10);
    assert(pixels[0]==0xffffff && pixels[32]==0 && pixels[63*64+63]==pixels[0]);
    bubbleRim(pixels,64,24,24,32,4);
    assert(pixels[40*64+40]==0 && pixels[40*64+24]==0xffffff);
    Transition fade;
    fade.advance(100,10,false);
    assert(fade.moving() && fade.value==0);
    fade.advance(100,85,false);
    assert(fade.value==88);
    fade.advance(0,85,false);
    assert(fade.value==88);
    fade.advance(0,235,false);
    assert(!fade.moving() && !fade.value);
    fade.advance(100,235,true);
    assert(fade.value==100 && !fade.moving());
    // Changing the motion preference mid-transition must settle immediately.
    fade.advance(0,240,false);
    fade.advance(0,280,false);
    assert(fade.moving() && fade.value>0 && fade.value<100);
    fade.advance(0,280,true);
    assert(!fade.moving() && fade.value==0);
    // Very short reversals return in proportion to the remaining distance.
    Transition brief;
    brief.advance(100,0,false);
    brief.advance(100,16,false);
    const int turned=brief.value;
    brief.advance(0,16,false);
    assert(turned>0 && turned<50 && brief.value==turned);
    brief.advance(0,91,false);
    assert(brief.value==0 && !brief.moving());
    for(int delay=0;delay<=150;++delay) {
        Transition interrupted;
        interrupted.advance(100,0,false);
        interrupted.advance(100,delay,false);
        int prev=interrupted.value;
        interrupted.advance(0,delay,false);
        assert(interrupted.value==prev);
        for(int t=1;t<=150;++t) {
            interrupted.advance(0,delay+t,false);
            assert(interrupted.value>=0 && interrupted.value<=prev);
            prev=interrupted.value;
        }
        assert(!interrupted.moving() && !prev);
    }
    Fake host;
    Panel panel(host, "", false);
    HWND w = panel.create();
    assert(w);
    checkEdges(w);
    for(int id : {CAMERA,MIC,MIX,CLICKS,MOTION,CONSENT})
        assert((GetWindowLongW(GetDlgItem(w,id),GWL_STYLE)&BS_TYPEMASK)==BS_AUTOCHECKBOX);
    ShowWindow(w, SW_SHOW);
    RECT first{},prev{};
    for(int id:{CAMERA,MIC,MIX,CLICKS}) {
        RECT r{};
        GetWindowRect(GetDlgItem(w,id),&r);
        if(id==CAMERA) first=r;
        assert(r.left==first.left && r.bottom-r.top==first.bottom-first.top);
        if(id==MIC || id==MIX) assert(prev.bottom==r.top);
        prev=r;
    }
    SetFocus(GetDlgItem(w, PICK));
    auto key = [&](int vk) {
        for (UINT m : {WM_KEYDOWN, WM_KEYUP}) {
            MSG msg{GetFocus(), m, WPARAM(vk), m == WM_KEYDOWN ? 1 : LPARAM(0xc0000001)};
            if (!panel.translate(msg)) DispatchMessageW(&msg);
        }
    };
    auto space = [&](int id) {
        assert(GetFocus() == GetDlgItem(w, id));
        key(VK_SPACE);
    };
    auto choose = [&] {
        space(PICK);
        assert(GetFocus() == GetDlgItem(w, DISPLAY));
        assert(IsWindowVisible(GetDlgItem(w,DISPLAY)) && !IsWindowVisible(GetDlgItem(w,SUMMARY)));
        assert(!IsWindowEnabled(GetDlgItem(w, CONFIRM)));
        key(VK_DOWN);
        key(VK_TAB);
        space(CONFIRM);
    };
    auto click = [&](int id) { SendDlgItemMessageW(w, id, BM_CLICK, 0, 0); };
    auto recordable = [&] { return IsWindowEnabled(GetDlgItem(w, RECORD_TAKE)); };
    auto label = [&](int id) {
        wchar_t buffer[256]{};
        GetDlgItemTextW(w, id, buffer, 256);
        return wstring(buffer);
    };
    auto select = [](HWND owner, int id, int i) {
        auto control = GetDlgItem(owner, id);
        assert(SendMessageW(control, CB_SETCURSEL, i, 0) == i);
        SendMessageW(owner, WM_COMMAND, MAKEWPARAM(id, CBN_SELCHANGE), LPARAM(control));
    };
    for(int id:{DISPLAY,LAYOUT,DELAY}) {
        HWND control=GetDlgItem(w,id);
        assert((GetWindowLongW(control,GWL_STYLE)&3)==CBS_DROPDOWNLIST);
    }
    auto visible = [&](int id) { return IsWindowVisible(GetDlgItem(w,id))!=FALSE; };
    assert(!visible(MIC_BAR) && !visible(MIX_BAR) && visible(MIC_LEVEL) && visible(MIX_LEVEL));
    assert(label(RECORD_TAKE)==L"Test and record");
    assert(!recordable());
    assert(label(PICK)==L"Choose screen" && label(STATUS_TEXT).find(L"optional")!=wstring::npos);
    RECT bounds{}, actions{};
    GetClientRect(w,&bounds);
    GetWindowRect(GetDlgItem(w,RECORD_TAKE),&actions);
    MapWindowPoints(nullptr,w,reinterpret_cast<POINT*>(&actions),2);
    if (!(GetWindowLongW(w,GWL_STYLE)&WS_HSCROLL)) assert(actions.right<=bounds.right);
    if (!(GetWindowLongW(w,GWL_STYLE)&WS_VSCROLL)) assert(actions.bottom<=bounds.bottom);
    // Exercise a constrained work area independently of the runner display.
    RECT original{};
    GetWindowRect(w,&original);
    auto resize=[&](int divisor) {
        assert(SetWindowPos(w,nullptr,0,0,(original.right-original.left)/divisor,
                            (original.bottom-original.top)/divisor,SWP_NOMOVE|SWP_NOZORDER));
    };
    resize(2);
    for (int axis : {SB_HORZ,SB_VERT}) {
        SCROLLINFO info{sizeof(info),SIF_ALL};
        assert(GetScrollInfo(w,axis,&info));
        RECT viewport{};
        GetClientRect(w,&viewport);
        assert(info.nPage==UINT(axis==SB_VERT ? viewport.bottom : viewport.right));
        assert(info.nPage<UINT(info.nMax+1));
    }
    SendMessageW(w,WM_HSCROLL,SB_LEFT,0);
    SendMessageW(w,WM_MOUSEHWHEEL,MAKEWPARAM(0,WHEEL_DELTA),0);
    assert(GetScrollPos(w,SB_HORZ)>0);
    SendMessageW(w,WM_MOUSEWHEEL,MAKEWPARAM(MK_SHIFT,WHEEL_DELTA),0);
    assert(GetScrollPos(w,SB_HORZ)==0);
    SendMessageW(w,WM_VSCROLL,SB_BOTTOM,0);
    assert(GetScrollPos(w,SB_VERT)>0);
    RECT bottomButton{}, clipped{};
    GetWindowRect(GetDlgItem(w,RECORD_TAKE),&bottomButton);
    MapWindowPoints(nullptr,w,reinterpret_cast<POINT*>(&bottomButton),2);
    GetClientRect(w,&clipped);
    assert(bottomButton.top>=0 && bottomButton.bottom<=clipped.bottom-4);
    choose();
    RECT camera{}, viewport{};
    GetClientRect(w,&viewport);
    GetWindowRect(GetDlgItem(w,CAMERA),&camera);
    MapWindowPoints(nullptr,w,reinterpret_cast<POINT*>(&camera),2);
    assert(camera.top>=0 && camera.bottom<=viewport.bottom);
    resize(1);
    assert(GetFocus()==GetDlgItem(w,CAMERA));
    resize(3);
    GetWindowRect(GetDlgItem(w,CAMERA),&camera);
    MapWindowPoints(nullptr,w,reinterpret_cast<POINT*>(&camera),2);
    assert(camera.left>=0 && camera.left<=4);
    resize(1);
    GetClientRect(w,&viewport);
    assert(EqualRect(&bounds,&viewport));
    RECT restored{};
    GetWindowRect(GetDlgItem(w,RECORD_TAKE),&restored);
    MapWindowPoints(nullptr,w,reinterpret_cast<POINT*>(&restored),2);
    if (!(GetWindowLongW(w,GWL_STYLE)&(WS_HSCROLL|WS_VSCROLL)))
        assert(EqualRect(&actions,&restored));
    assert(label(PICK)==L"Change screen");
    assert(label(STATUS_TEXT).find(L"confirm") != wstring::npos);
    assert(!IsWindowVisible(GetDlgItem(w,DISPLAY)) && IsWindowVisible(GetDlgItem(w,SUMMARY)));
    assert(GetFocus() == GetDlgItem(w, CAMERA));
    for (int i = 0; i < 8; ++i) key(VK_TAB);
    space(CONSENT);
    key(VK_TAB);
    key(VK_TAB);
    space(RECORD_TAKE);
    auto& s = host.last;
    assert(host.actions == "PCB" && s.display == 42 && s.folder == 17);
    assert(!s.camera && !s.mic && !s.mix && !s.clicks && s.options.seconds == 3);
    panel.stopTest(L"Press Ctrl+Alt+S.",30);
    assert(label(STATUS_TEXT).find(L"Ctrl+Alt+S")!=wstring::npos);
    panel.stopTest(L"Double-click the Bloom tray icon.",12);
    assert(label(STATUS_TEXT).find(L"tray icon")!=wstring::npos);
    panel.update({1, 2, Phase::arming, 2});
    panel.stopTest(L"Stale test",1);
    assert(label(STATUS_TEXT).find(L"2 seconds") != wstring::npos);
    panel.update({1, 1, Phase::idle});
    panel.update({2, 3, Phase::idle});
    key(VK_ESCAPE);
    key(VK_ESCAPE);
    assert(host.actions == "PCBX" && host.cancels == 1);
    panel.update({1, 2, Phase::idle});
    assert(!recordable());
    host.dismiss = true;
    space(PICK);
    assert(!recordable() && GetFocus() == GetDlgItem(w, PICK));
    host.dismiss = false;
    host.mismatch = true;
    choose();
    assert(!recordable());
    host.mismatch = false;
    choose();
    select(w,DELAY,0);
    click(CONSENT);
    assert(recordable() && label(STATUS_TEXT).find(L"as soon as")!=wstring::npos);
    select(w,DELAY,1);
    assert(!recordable() && !IsDlgButtonChecked(w,CONSENT));
    click(CONSENT);
    assert(recordable() && label(STATUS_TEXT).find(L"countdown")!=wstring::npos);
    SetFocus(GetDlgItem(w,CAMERA));
    space(CAMERA);
    UpdateWindow(GetDlgItem(w, PREVIEW));
    assert(host.frames && host.previews == 1);
    assert(label(VIEW_LABEL).find(L"separately")!=wstring::npos);
    host.deny = true;
    click(MIC);
    click(CONSENT);
    assert(!host.previews && !recordable() && IsDlgButtonChecked(w, MIC));
    click(FOLDER);
    assert(label(MIC) == L"Mic unavailable");
    assert(!visible(MIC_BAR) && !visible(MIC_LEVEL));
    assert(label(STATUS_TEXT).find(L"Uncheck") != wstring::npos);
    click(MIX);
    assert(IsDlgButtonChecked(w, MIC) && IsDlgButtonChecked(w, MIX));
    assert(label(MIC) == L"Mic unavailable" && label(MIX) == L"Sound unavailable");
    click(MIX);
    click(CONSENT);
    assert(!recordable() && !host.previews && label(MIC) == L"Mic unavailable");
    click(MIC);
    click(CONSENT);
    assert(recordable() && label(MIC) == L"Microphone" && label(MIX) == L"Computer audio");
    host.deny = false;
    host.free = (512ULL << 20) + 5999999;
    click(FOLDER);
    click(CONSENT);
    assert(!recordable());
    assert(label(SPACE_LEFT).find(L"1 MB") != wstring::npos);
    assert(label(STATUS_TEXT).find(L"Change folder") != wstring::npos);
    ++host.free;
    click(FOLDER);
    click(CONSENT);
    assert(recordable());
    click(CAMERA);
    click(CONSENT);
    assert(!recordable());
    host.free = 2000000000;
    click(FOLDER);
    click(MIC);
    click(MIX);
    click(CLICKS);
    assert(visible(MIC_BAR) && visible(MIX_BAR) && visible(MIC_LEVEL) && visible(MIX_LEVEL));
    assert(label(MIC_LEVEL)==L"63%" && label(MIX_LEVEL)==L"63%");
    for (int scene : {1,3}) {
        select(w,LAYOUT,scene);
        int before=host.frames;
        UpdateWindow(GetDlgItem(w,PREVIEW));
        assert(host.frames>before && label(VIEW_LABEL)==L"Layout preview with your camera");
    }
    select(w, LAYOUT, 2);
    click(MOTION);
    click(CONSENT);
    click(RECORD_TAKE);
    assert(host.starts == 2 && !host.previews && s.camera && s.mic && s.mix && s.clicks);
    assert(s.groupBudget() == 10554000 && s.options.reduced);
    panel.update({2, 1, Phase::arming, 3});
    assert(!visible(MIC_BAR) && !visible(MIX_BAR));
    for (int id : {CAMERA, MIC, MIX, CLICKS, CONSENT})
        assert(IsDlgButtonChecked(w, id) && !IsWindowEnabled(GetDlgItem(w, id)));
    assert(s.scene == Scene::presenter && SendDlgItemMessageW(w, LAYOUT, CB_GETCURSEL, 0, 0) == 2);
    assert(label(SUMMARY) == L"Display 2  /  Camera  /  Microphone  /  Computer audio  /  Click positions");
    {
        HWND field=GetDlgItem(w,SUMMARY);
        HDC dc=GetDC(field);
        auto old=SelectObject(dc,reinterpret_cast<HFONT>(SendMessageW(field,WM_GETFONT,0,0)));
        RECT r{};
        SIZE size{};
        GetClientRect(field,&r);
        auto text=label(SUMMARY);
        assert(GetTextExtentPoint32W(dc,text.c_str(),int(text.size()),&size));
        assert(size.cx<=r.right && size.cy<=r.bottom);
        SelectObject(dc,old);
        ReleaseDC(field,dc);
    }
    panel.update({2, 2, Phase::idle, 0, L"Permission denied"});
    assert(label(STATUS_TEXT) == L"Permission denied");
    assert(!IsWindowVisible(GetDlgItem(w,SUMMARY)) && IsWindowVisible(GetDlgItem(w,SCREEN_TITLE)));
    assert(!recordable() && !host.previews);
    choose();
    click(CAMERA);
    click(CLICKS);
    click(CONSENT);
    click(RECORD_TAKE);
    assert(host.starts == 3 && !host.previews);
    key(VK_ESCAPE);
    panel.update({3, 1, Phase::idle});
    assert(host.cancels == 2 && !recordable());
    for (int id : {CAMERA, MIC, MIX, CLICKS, CONSENT}) assert(!IsDlgButtonChecked(w, id));
    choose();
    host.refuseStart = true;
    click(MIC);
    click(CONSENT);
    click(RECORD_TAKE);
    assert(!host.previews && !recordable() && !IsDlgButtonChecked(w, MIC));
    host.refuseStart = false;
    choose();
    click(MIC);
    click(CLICKS);
    click(CONSENT);
    assert(recordable() && host.previews==1);
    panel.displayChanged();
    assert(!recordable() && !host.previews && GetFocus()==GetDlgItem(w,PICK));
    for (int id : {MIC, CLICKS, CONSENT}) assert(!IsDlgButtonChecked(w,id));
    assert(label(STATUS_TEXT).find(L"Screen access changed")!=wstring::npos);
    host.invalidateDuringPick=&panel;
    space(PICK);
    host.invalidateDuringPick=nullptr;
    assert(!IsWindowVisible(GetDlgItem(w,DISPLAY)) && !recordable());
    assert(GetFocus()==GetDlgItem(w,PICK));
    choose();
    click(CONSENT);
    click(RECORD_TAKE);
    panel.update({4, 2, Phase::arming, 3});
    assert(label(STATUS_TEXT).find(L"3 seconds") != wstring::npos);
    panel.update({4, 2, Phase::arming, 2});
    panel.displayChanged(); // The active job owns cancellation.
    assert(label(STATUS_TEXT).find(L"2 seconds") != wstring::npos);
    panel.update({4, 2, Phase::arming, 3}); // delayed earlier tick
    panel.update({4, 1, Phase::recording}); // obsolete generation
    assert(IsWindow(w) && label(STATUS_TEXT).find(L"2 seconds") != wstring::npos);
    panel.update({4, 2, Phase::recording});
    assert(!IsWindow(w) && host.starts == 4 && host.cancels == 2);
    std::ifstream file("preferences.test", std::ios::binary);
    std::string bytes{std::istreambuf_iterator<char>(file), {}};
    assert(bytes == "{\"version\":1,\"reducedMotion\":true,\"countdownSeconds\":3}\n");
    file.close();
    std::remove("preferences.test");
    Panel restart(host, bytes, false);
    HWND next = restart.create();
    assert(next && IsDlgButtonChecked(next, MOTION));
    for (int id : {CAMERA, MIC, MIX, CLICKS, CONSENT})
        assert(!IsDlgButtonChecked(next, id));
    assert(!IsWindowEnabled(GetDlgItem(next, RECORD_TAKE)));
    Panel locked(host, bytes, true);
    HWND settings = locked.create();
    assert(settings && !IsWindowEnabled(GetDlgItem(settings, MOTION)));
    select(settings, DELAY, 2);
    std::ifstream saved("preferences.test", std::ios::binary);
    std::string updated{std::istreambuf_iterator<char>(saved), {}};
    assert(updated == "{\"version\":1,\"reducedMotion\":true,\"countdownSeconds\":5}\n");
    saved.close();
    std::remove("preferences.test");
    puts("Start keyboard, consent, countdown, storage, denial and restart passed");
}
