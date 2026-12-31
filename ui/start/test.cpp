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
    std::string actions;
    std::vector<Display> pick(HWND) override {
        actions += 'P';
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

#include <fstream>
static void shot(HWND w,const char* path="panel.bmp"){ RECT bounds{}; GetClientRect(w,&bounds);
    RedrawWindow(w,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);
    HDC dc=GetDC(w), mem=CreateCompatibleDC(dc);
    int width=392,height=64*46;
    BITMAPINFO bi{};
    bi.bmiHeader={sizeof(BITMAPINFOHEADER),width,-height,1,32,BI_RGB};
    void* bits=nullptr;
    HBITMAP bm=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
    SelectObject(mem,bm);
    Canvas canvas;
    CheckRow row; row.canvas=&canvas;
    Transition heat;
    bool reduced=path[0]=='c';
    RECT sheet{0,0,width,height}; FillRect(mem,&sheet,(HBRUSH)GetStockObject(WHITE_BRUSH));
    HDC frame=CreateCompatibleDC(dc);
    HBITMAP tile=CreateCompatibleBitmap(dc,width,64);
    auto previous=SelectObject(frame,tile);
    HWND mic=GetDlgItem(w,MIC),button=GetDlgItem(w,FOLDER);
    SetFocus(button);
    for(int i=0;i<46;++i){
        RECT client{0,0,width,64};
        FillRect(frame,&client,(HBRUSH)GetStockObject(WHITE_BRUSH));
        bool checked=i>=9 && i<40;
        bool pushed=i==8 || i==39;
        CheckDlgButton(w,MIC,checked?BST_CHECKED:BST_UNCHECKED);
        SendMessageW(mic,BM_SETSTATE,pushed,0);
        row.hover.advance((i>=2 && i<=12)||i>=37?100:0,i*20,reduced);
        row.mark.advance(checked?100:0,i*20,reduced || !checked);
        int save=SaveDC(frame);

        row.draw(mic,frame,{0,0,183,44},96);
        RestoreDC(frame,save);
        BitBlt(mem,8,64*i+10,183,44,frame,0,0,SRCCOPY);
        heat.advance((i>=14 && i<17)||(i>=21 && i<=31)?100:0,i*20,reduced);
        DRAWITEMSTRUCT d{};
        d.hwndItem=button; d.hDC=frame; d.rcItem={0,0,180,44};
        if(i==28||i==29) d.itemState=ODS_SELECTED;
        paintAction(canvas,d,false,heat.value,ActionMark::Folder);
        BitBlt(mem,204,64*i+10,180,44,frame,0,0,SRCCOPY);
    }
    SelectObject(frame,previous); DeleteObject(tile); DeleteDC(frame);
    GdiFlush();
    std::ofstream out(path,std::ios::binary);
    DWORD n=width*height*4;
    BITMAPFILEHEADER head{0x4d42,n+54,0,0,54};
    out.write((char*)&head,14).write((char*)&bi,40).write((char*)bits,n);
    out.close(); DeleteDC(mem); DeleteObject(bm); ReleaseDC(w,dc);
}
int main() {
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
    assert(!recordable());
    assert(label(PICK)==L"Choose screen");
    RECT bounds{}, actions{};
    GetClientRect(w,&bounds);
    GetWindowRect(GetDlgItem(w,RECORD_TAKE),&actions);
    MapWindowPoints(nullptr,w,reinterpret_cast<POINT*>(&actions),2);
    if (!(GetWindowLongW(w,GWL_STYLE)&WS_HSCROLL)) assert(actions.right<=bounds.right);
    if (!(GetWindowLongW(w,GWL_STYLE)&WS_VSCROLL)) assert(actions.bottom<=bounds.bottom);
    choose();
    assert(label(STATUS_TEXT).find(L"confirm") != wstring::npos);
    assert(!IsWindowVisible(GetDlgItem(w,DISPLAY)) && IsWindowVisible(GetDlgItem(w,SUMMARY)));
    assert(GetFocus() == GetDlgItem(w, CAMERA));
    for (int i = 0; i < 8; ++i) key(VK_TAB);
    ShowWindow(GetDlgItem(w,OPEN_PROJECT),SW_HIDE);
    shot(w); shot(w,"count.bmp"); return 0;
    key(VK_TAB);
    key(VK_TAB);
    space(RECORD_TAKE);
    auto& s = host.last;
    assert(host.actions == "PCB" && s.display == 42 && s.folder == 17);
    assert(!s.camera && !s.mic && !s.mix && !s.clicks && s.options.seconds == 3);
    panel.update({1, 2, Phase::arming, 2});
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
    for (int id : {CAMERA, MIC, MIX, CLICKS, CONSENT})
        assert(IsDlgButtonChecked(w, id) && !IsWindowEnabled(GetDlgItem(w, id)));
    assert(s.scene == Scene::presenter && SendDlgItemMessageW(w, LAYOUT, CB_GETCURSEL, 0, 0) == 2);
    assert(label(SUMMARY) == L"Display 2  /  Camera  /  Microphone  /  Computer audio  /  Click positions");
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
    click(CONSENT);
    click(RECORD_TAKE);
    panel.update({4, 2, Phase::arming, 3});
    assert(label(STATUS_TEXT).find(L"3 seconds") != wstring::npos);
    panel.update({4, 2, Phase::arming, 2});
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
