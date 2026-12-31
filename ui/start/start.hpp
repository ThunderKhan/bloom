#pragma once
#include <windows.h>
#include "ids.h"
#include "paint.hpp"
#include "interaction.hpp"
#ifdef _MSC_VER
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif
#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace bloom::start {
using std::wstring;
using std::to_wstring;
using Token = uint64_t;

struct Preferences {
    int seconds = 3;
    bool reduced = false;

    // Only these two preferences can cross the settings boundary.
    std::string encode() const {
        return "{\"version\":1,\"reducedMotion\":" + std::string(reduced ? "true" : "false") +
               ",\"countdownSeconds\":" + std::to_string(seconds) + "}\n";
    }
    static Preferences decode(const std::string& bytes) {
        for (int seconds : {0, 3, 5})
            for (bool reduced : {false, true})
                if (Preferences{seconds, reduced}.encode() == bytes) return {seconds, reduced};
        return {};
    }
};

struct Display {
    Token id;
    unsigned number, width, height;
    wstring label() const {
        return L"Display " + to_wstring(number) + L" (" + to_wstring(width) +
               L" x " + to_wstring(height) + L")";
    }
};
struct Folder {
    Token id{};
    wstring path;
    uint64_t freeBytes{};
};
enum class Scene { screen, bubble, presenter, split };
struct Selection {
    Token display{}, camera{}, mic{}, mix{}, folder{};
    Scene scene{};
    bool clicks{};
    Preferences options{};
    uint64_t groupBudget() const {
        // Five seconds including the 20 percent storage margin.
        return 6ULL * (1000000 + (camera ? 375000 : 0) +
                       (mic ? 192000 : 0) + (mix ? 192000 : 0));
    }
};

enum class Phase { arming, recording, idle };
struct Snapshot {
    Token session, generation;
    Phase phase;
    unsigned remainingSeconds;
    wstring fault;
};

// UI-thread facade over the native host. Queries use acknowledged cached
// values or modal pickers. The host owns all devices and worker queues.
struct Host {
    virtual std::vector<Display> pick(HWND owner) = 0;
    virtual bool confirm(Token display) = 0; // compare against live picker result
    virtual Folder destination(HWND owner, bool choose) = 0;
    virtual Token preview(HWND owner, int control) = 0; // exact chosen device or zero
    virtual void closePreview(Token device) = 0;
    virtual void draw(Token camera, HDC dc, RECT bounds) = 0;
    virtual unsigned level(Token audio) = 0;
    virtual void savePreferences(std::string bytes) = 0;
    virtual void openProject(HWND owner) = 0;
    // Configure and Start. Host revalidates identities and disk and owns
    // the countdown clock. A zero session means refusal.
    virtual Token begin(Selection selection) = 0;
    virtual void cancel(Token session) = 0;
protected:
    ~Host() = default;
};

class Panel {
    Host& host;
    HWND window{};
    HFONT heading{}, section{}, numeral{}, body{};
    bool contrast{};
    unsigned levels[2]{};
    UINT_PTR animationTimer{};
    HWND tracked{};
    Transition heat[6]{};
    Canvas canvas;
    ChoiceFace faces[3]{};
    CheckRow rows[6]{};
    static constexpr int checks[]{CAMERA,MIC,MIX,CLICKS,MOTION,CONSENT};
    static constexpr int actions[]{PICK, CONFIRM, FOLDER, OPEN_PROJECT, RECORD_TAKE, IDCANCEL};
    void hover(bool finish=false) {
        POINT cursor{};
        HWND over=GetCursorPos(&cursor)?WindowFromPoint(cursor):nullptr;
        if (over!=tracked) {
            tracked=nullptr;
            if(over && GetParent(over)==window) {
                TRACKMOUSEEVENT leave{sizeof(leave),TME_LEAVE,over,0};
                if(TrackMouseEvent(&leave)) tracked=over;
            }
        }
        const bool instant=finish || take.options.reduced || !IsWindowVisible(window);
        auto now=GetTickCount64();
        bool moving=false;
        for(int i=0;i<6;++i) {
            HWND button=item(actions[i]);
            HWND row=item(checks[i]);
            auto target=[&](HWND child){return over==child && IsWindowEnabled(child)?100:0;};
            auto& visual=rows[i];
            if(heat[i].advance(target(button),now,instant))
                InvalidateRect(button,nullptr,FALSE);
            bool changed=visual.hover.advance(target(row),now,instant);
            bool on=checked(checks[i]);
            if(visual.mark.advance(on?100:0,now,!on || instant || visual.keyboard || !IsWindowEnabled(row))) changed=true;
            if(changed) InvalidateRect(row,nullptr,FALSE);
            moving |= heat[i].moving() || visual.hover.moving() || visual.mark.moving();
        }
        if(moving && !animationTimer) {
            animationTimer=SetTimer(window,2,motionFrameMs,nullptr);
            if(!animationTimer) hover(true);
        }
        if(!moving && animationTimer) { KillTimer(window,2); animationTimer=0; }
    }
    Folder folder;
    std::vector<Display> choices;
    Selection take;
    Token session{}, generation{};
    std::optional<unsigned> countdown;
    wstring testAction;
    unsigned testSeconds{};
    Preferences preferred;
    bool lockedMotion, finished{}, cancelling{}, modal{}, displayInvalid{};
    int fullWidth{}, fullHeight{}, offset{}, left{};
    bool sizing{};
    static constexpr uint64_t reserve = 512ULL << 20;
    static constexpr int delays[] = {0, 3, 5};

    HWND item(int id) const { return GetDlgItem(window, id); }
    bool checked(int id) const { return IsDlgButtonChecked(window, id) == BST_CHECKED; }
    void check(int id, bool on) { CheckDlgButton(window, id, on ? BST_CHECKED : BST_UNCHECKED); }
    int index(int id) const { return int(SendMessageW(item(id), CB_GETCURSEL, 0, 0)); }
    void add(int id, const wchar_t* s) { SendMessageW(item(id), CB_ADDSTRING, 0, LPARAM(s)); }
    void select(int id, int i) { SendMessageW(item(id), CB_SETCURSEL, i, 0); }
    void status(const wstring& s) {
        SetDlgItemTextW(window, STATUS_TEXT, s.c_str());
        NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, item(STATUS_TEXT), OBJID_CLIENT, CHILDID_SELF);
    }
    void layouts() {
        SendMessageW(item(LAYOUT), CB_RESETCONTENT, 0, 0);
        add(LAYOUT, L"Screen");
        if (take.camera) {
            add(LAYOUT, L"Camera bubble");
            add(LAYOUT, L"Presenter");
            add(LAYOUT, L"Side by side");
        }
        select(LAYOUT, 0);
        take.scene = Scene::screen;
    }
    bool enough() const { return folder.id && folder.freeBytes >= reserve + take.groupBudget(); }
    bool ready() const {
        return take.display && enough() && checked(CONSENT) &&
               checked(CAMERA) == bool(take.camera) && checked(MIC) == bool(take.mic) &&
               checked(MIX) == bool(take.mix);
    }
    bool denied(int id) const {
        return checked(id) && !(id==CAMERA ? take.camera : id==MIC ? take.mic : take.mix);
    }
    void guide() {
        if (session || finished) return;
        if (denied(CAMERA) || denied(MIC) || denied(MIX))
            status(L"Uncheck unavailable inputs or check permissions.");
        else if (!take.display)
            status(choices.empty() ? L"Choose a screen to begin." :
                index(DISPLAY)<0 ? L"Select the matching display number." : L"Check that the numbers match.");
        else if (!enough()) status(L"Use Change folder to pick another drive.");
        else if (!checked(CONSENT)) status(L"Check your sources and folder, then confirm.");
        else status(take.options.seconds ? L"Test the stop control to start the countdown." :
                    L"Recording starts as soon as you test the stop control.");
    }
    void meters() {
        if (take.camera && !session) InvalidateRect(item(PREVIEW), nullptr, FALSE);
        auto meter = [&](int id, Token token) {
            int slot=id==MIC_LEVEL ? 0 : 1;
            auto value=token && !session ? (std::min)(100u,host.level(token)) : 0u;
            if (levels[slot]!=value) {
                levels[slot]=value;
                InvalidateRect(item(slot?MIX_BAR:MIC_BAR),nullptr,FALSE);
            }
            auto label=token ? (session ? wstring(L"On") : to_wstring(value)+L"%") : wstring(L"Off");
            wchar_t old[16]{};
            GetDlgItemTextW(window,id,old,16);
            if (label!=old) SetDlgItemTextW(window,id,label.c_str());
        };
        meter(MIC_LEVEL, take.mic);
        meter(MIX_LEVEL, take.mix);
    }
    void frame(HDC dc, RECT area) {
        const Display* selected=nullptr;
        for(auto& d:choices) if(take.display && take.display==d.id) selected=&d;
        float w=float(area.right-area.left),h=float(area.bottom-area.top);
        float ratio=selected && selected->height ? float(selected->width)/selected->height : 16.f/9;
        float u=GetDpiForWindow(window)/96.f;
        float fw=(std::min)(w-32*u,(h-32*u)*ratio),fh=fw/ratio;
        float x=(w-fw)/2,y=(h-fh)/2;
        bool compact=fw<146*u || fh<94*u;
        if(!canvas.paint(dc,area,[&](Canvas& c){
            c.rect(0,0,w,h,0,RGB(32,29,35),0,0);
            c.rect(x,y,fw,fh,4*u,RGB(48,42,51),RGB(93,82,94),u);
            // Keep the center clear for the screen name and resolution.
            if(!compact && u>0) for(float dx=0;dx<fw/2-9*u;dx+=16*u) {
                for(float dy=0;dy<fh/2-9*u;dy+=16*u) {
                    if(dx<78*u && dy<54*u) continue;
                    for(float sx:{-1.f,1.f}) for(float sy:{-1.f,1.f}) {
                        if((!dx && sx<0) || (!dy && sy<0)) continue;
                        c.circle(w/2+sx*dx,h/2+sy*dy,u,RGB(82,71,84));
                    }
                }
            }
            float guide=(std::min)({16*u,fw*.22f,fh*.22f});
            auto ink=selected?RGB(255,147,169):RGB(175,166,178);
            for(float dx:{-1.f,1.f}) for(float dy:{-1.f,1.f}) {
                float a=w/2+dx*fw/2,b=h/2+dy*fh/2;
                c.line(a,b,a-dx*guide,b,ink,2*u);
                c.line(a,b,a,b-dy*guide,ink,2*u);
            }
            if(!compact) {
                float cx=w/2,cy=h/2-23*u;
                c.rect(cx-15*u,cy-10*u,30*u,20*u,3*u,RGB(48,42,51),ink,2*u);
                c.line(cx,cy+10*u,cx,cy+15*u,ink,2*u);
                c.line(cx-6*u,cy+15*u,cx+6*u,cy+15*u,ink,2*u);
            }
        })) FillRect(dc,&area,reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        int save=SaveDC(dc);
        SetBkMode(dc,TRANSPARENT);
        SetTextColor(dc,RGB(255,251,252));
        SelectObject(dc,section);
        auto title=selected ? L"Display "+to_wstring(selected->number) : wstring(choices.empty() ? L"Layout preview" : L"Waiting for confirmation");
        RECT label=area;
        OffsetRect(&label,0,compact?0:int(10*u));
        DrawTextW(dc,title.c_str(),-1,&label,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        if(!compact && selected) {
            OffsetRect(&label,0,int(21*u));
            SelectObject(dc,reinterpret_cast<HFONT>(SendMessageW(item(VIEW_LABEL),WM_GETFONT,0,0)));
            SetTextColor(dc,RGB(219,211,221));
            auto resolution=to_wstring(selected->width)+L" \u00d7 "+to_wstring(selected->height);
            DrawTextW(dc,resolution.c_str(),-1,&label,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        }
        RestoreDC(dc,save);
    }
    void viewfinder(const DRAWITEMSTRUCT& d) {
        RECT box=d.rcItem;
        int width=box.right,height=box.bottom;
        bool live=take.camera && !session;
        if (contrast && !(live && take.scene==Scene::screen)) {
            FillRect(d.hDC,&box,GetSysColorBrush(COLOR_WINDOW));
            if (live) host.draw(take.camera,d.hDC,box);
            else {
                SetTextColor(d.hDC,GetSysColor(COLOR_WINDOWTEXT));
                SetBkMode(d.hDC,TRANSPARENT);
                DrawTextW(d.hDC,session ? L"Preview paused" : denied(CAMERA) ? L"Camera unavailable" : L"Camera off",-1,&box,DT_SINGLELINE|DT_CENTER|DT_VCENTER);
            }
            return;
        }
        HDC dc=CreateCompatibleDC(d.hDC);
        if(width<4 || height<4) { if(dc) DeleteDC(dc); return; }
        BITMAPINFO info{};
        info.bmiHeader={sizeof(BITMAPINFOHEADER),width,-height,1,32,BI_RGB};
        void* bits=nullptr;
        HBITMAP bitmap=CreateDIBSection(d.hDC,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        if (!dc || !bitmap) { if(dc) DeleteDC(dc); if(bitmap) DeleteObject(bitmap); return; }
        auto old=SelectObject(dc,bitmap);
        FillRect(dc,&box,reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
        int unit=MulDiv(4,GetDpiForWindow(window),96);
        int corner=(std::min)({width/2,height/2,MulDiv(10,GetDpiForWindow(window),96)});
        int size=height*2/5;
        int margin=3*unit;
        int x=width-size-margin,y=height-size-margin;
        bool bubble=live && take.scene==Scene::bubble && x>=unit && y>=unit;
        auto dark=[&](RECT r){
            SetDCBrushColor(dc,contrast ? GetSysColor(COLOR_WINDOW) : RGB(39,34,44));
            FillRect(dc,&r,reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        };
        if (session && !countdown && !testAction.empty() && !cancelling) {
            dark(box);
            SetBkMode(dc,TRANSPARENT);
            RECT line=box;
            OffsetRect(&line,0,-10*unit);
            SelectObject(dc,section);
            SetTextColor(dc,RGB(255,160,186));
            DrawTextW(dc,L"Test the stop control",-1,&line,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            OffsetRect(&line,0,10*unit);
            SelectObject(dc,testAction.size()>22 ? section : heading);
            SetTextColor(dc,RGB(255,255,255));
            DrawTextW(dc,testAction.c_str(),-1,&line,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            OffsetRect(&line,0,10*unit);
            SelectObject(dc,body);
            SetTextColor(dc,RGB(219,211,221));
            auto timeLeft=to_wstring(testSeconds)+(testSeconds==1 ? L" second left" : L" seconds left");
            DrawTextW(dc,timeLeft.c_str(),-1,&line,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        } else if (session && countdown) {
            dark(box);
            bool counting=!cancelling && *countdown && numeral && height>=32*unit;
            if(counting) canvas.paint(dc,box,[&](Canvas& c){
                float cx=width*.5f,cy=height*.5f;
                c.rect(0,0,float(width),float(height),0,RGB(39,34,44),0,0);
                c.circle(cx,cy,15.f*unit,RGB(251,126,163));
                c.circle(cx,cy,14.25f*unit,RGB(54,41,55));
            });
            SelectObject(dc,counting ? numeral : heading);
            SetTextColor(dc,RGB(255,246,248));
            SetBkMode(dc,TRANSPARENT);
            auto title=cancelling ? wstring(L"Cancelling...") :
                *countdown ? (counting ? L"" : L"Starting in ") + to_wstring(*countdown) : wstring(L"Starting...");
            DrawTextW(dc,title.c_str(),-1,&box,DT_SINGLELINE|DT_CENTER|DT_VCENTER);
        } else if (!live) frame(dc,box);
        else if (take.scene==Scene::screen) {
            int split=height*7/10;
            if(contrast) {
                RECT top{0,0,width,split};
                dark(top);
                SetTextColor(dc,GetSysColor(COLOR_WINDOWTEXT));
                SetBkMode(dc,TRANSPARENT);
                DrawTextW(dc,L"Screen",-1,&top,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            } else frame(dc,{0,0,width,split});
            dark({0,split,width,height});
            int thumb=(height-split)*16/9;
            host.draw(take.camera,dc,{0,split,thumb,height});
            RECT label{thumb+8,split,width-4,height};
            SelectObject(dc,reinterpret_cast<HFONT>(SendMessageW(window,WM_GETFONT,0,0)));
            SetTextColor(dc,contrast?GetSysColor(COLOR_WINDOWTEXT):RGB(255,255,255));
            SetBkMode(dc,TRANSPARENT);
            DrawTextW(dc,L"Camera check",-1,&label,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        } else if (bubble) {
            frame(dc,box);
            auto circle=CreateEllipticRgn(x,y,x+size,y+size);
            SelectClipRgn(dc,circle); DeleteObject(circle);
            dark(box);
            int extra=size*7/18;
            host.draw(take.camera,dc,{x-extra,y,x+size+extra,y+size});
        } else if(take.scene==Scene::split) {
            dark(box);
            frame(dc,{0,0,width/2,height});
            host.draw(take.camera,dc,{width/2,0,width,height});
        } else {
            dark(box);
            host.draw(take.camera,dc,box);
        }
        if (!contrast) {
            GdiFlush();
            auto pixels=static_cast<DWORD*>(bits);
            if(bubble) bubbleRim(pixels,width,x,y,size,unit);
            smoothCorners(pixels,width,height,corner);
        }
        BitBlt(d.hDC,0,0,width,height,dc,0,0,SRCCOPY);
        SelectObject(dc,old); DeleteObject(bitmap); DeleteDC(dc);
    }
    void refresh() {
        bool idle = !session && !finished;
        for (int id : {PICK, CAMERA, MIC, MIX, CLICKS, LAYOUT, FOLDER, DELAY, CONSENT, OPEN_PROJECT})
            EnableWindow(item(id), idle);
        EnableWindow(item(MOTION), idle && !lockedMotion);
        EnableWindow(item(DISPLAY), idle && !choices.empty() && !take.display);
        EnableWindow(item(CONFIRM), idle && index(DISPLAY) >= 0 && !take.display);
        EnableWindow(item(RECORD_TAKE), idle && ready());
        EnableWindow(item(IDCANCEL), !finished && !cancelling);
        bool matching=!take.display && !choices.empty();
        for(int id:{DISPLAY_LABEL,DISPLAY,CONFIRM}) ShowWindow(item(id),matching?SW_SHOWNA:SW_HIDE);
        ShowWindow(item(SCREEN_TITLE),!matching && !take.display?SW_SHOWNA:SW_HIDE);
        ShowWindow(item(SCREEN_HINT),matching?SW_HIDE:SW_SHOWNA);
        ShowWindow(item(SUMMARY),take.display?SW_SHOWNA:SW_HIDE);
        SetDlgItemTextW(window,PICK,matching ? L"Pick again" : take.display ? L"Change screen" : L"Choose screen");
        SetDlgItemTextW(window,CONFIRM,L"Confirm screen");
        InvalidateRect(item(PICK),nullptr,FALSE);
        InvalidateRect(item(CONFIRM),nullptr,FALSE);
        SetDlgItemTextW(window,VIEW_LABEL,session ? L"Preview paused while you test Stop" :
            denied(CAMERA) ? L"Camera unavailable" :
            !take.camera ? L"Screen capture hasn\u2019t started." :
            take.scene==Scene::screen ? L"Your camera records separately." :
            take.scene==Scene::presenter ? L"Camera preview for presenter mode" :
            L"Layout preview with your camera");
        InvalidateRect(item(PREVIEW),nullptr,FALSE);
        // A denied checkbox stays checked until explicitly disabled. Keep
        // the reason visible even when other controls change the status.
        // A meter represents live samples, not an unavailable or paused input.
        ShowWindow(item(MIC_BAR),take.mic && idle ? SW_SHOWNA : SW_HIDE);
        ShowWindow(item(MIX_BAR),take.mix && idle ? SW_SHOWNA : SW_HIDE);
        ShowWindow(item(MIC_LEVEL),denied(MIC) ? SW_HIDE : SW_SHOWNA);
        ShowWindow(item(MIX_LEVEL),denied(MIX) ? SW_HIDE : SW_SHOWNA);
        SetDlgItemTextW(window, CAMERA, checked(CAMERA) && !take.camera ? L"Camera unavailable" : L"Camera");
        SetDlgItemTextW(window, MIC, checked(MIC) && !take.mic ? L"Mic unavailable" : L"Microphone");
        SetDlgItemTextW(window, MIX, checked(MIX) && !take.mix ? L"Sound unavailable" : L"Computer audio");
        if(!contrast) {
            for(int i=0;i<3;++i) {
                bool blocked=denied(checks[i]);
                if (rows[i].unavailable!=blocked) {
                    rows[i].unavailable=blocked;
                    InvalidateRect(item(checks[i]),nullptr,FALSE);
                }
            }
            hover();
        }
        SetDlgItemTextW(window, DESTINATION, folder.path.c_str());
        wstring capacity = !folder.id ? L"Choose a local folder." :
            !enough() ? L"Low disk space. Free at least " +
              to_wstring((reserve + take.groupBudget() - folder.freeBytes + 1048575) >> 20) + L" MB." :
            ((folder.freeBytes-reserve)/take.groupBudget()<12 ? wstring(L"Under 1 min") :
             L"About "+to_wstring((folder.freeBytes-reserve)/take.groupBudget()/12)+L" min") +
            L" left. Anyone with folder access can watch the recording.";
        SetDlgItemTextW(window, SPACE_LEFT, capacity.c_str());
        wstring summary = choices.empty() ? L"No display selected" : L"Display confirmation pending";
        for (auto& d : choices) if (take.display && d.id == take.display) summary = L"Display " + to_wstring(d.number);
        if (take.camera) summary += L"  /  Camera";
        if (take.mic) summary += L"  /  Microphone";
        if (take.mix) summary += L"  /  Computer audio";
        if (take.clicks) summary += L"  /  Click positions";
        // Keep every requested source visible, including optional click logging.
        if (body && section && take.display) {
            HWND field=item(SUMMARY);
            RECT bounds{};
            GetClientRect(field,&bounds);
            if (HDC dc=GetDC(field)) {
                auto old=SelectObject(dc,section);
                SIZE extent{};
                bool fits=GetTextExtentPoint32W(dc,summary.c_str(),int(summary.size()),&extent)
                    && extent.cx<=bounds.right;
                SelectObject(dc,old);
                ReleaseDC(field,dc);
                SendMessageW(field,WM_SETFONT,WPARAM(fits ? section : body),FALSE);
            }
        }
        SetDlgItemTextW(window, SUMMARY, summary.c_str());
        meters();
    }
    void stopPreviews() {
        for (Token* t : {&take.camera, &take.mic, &take.mix}) {
            if (!session && *t) host.closePreview(*t);
            *t = 0;
        }
    }
    void closeInputs(bool preserveDenied = false) {
        // Checked inputs without a token are denied. Closing other previews
        // must not silently dismiss any outstanding permission failures.
        if (!preserveDenied || take.camera) check(CAMERA, false);
        if (!preserveDenied || take.mic) check(MIC, false);
        if (!preserveDenied || take.mix) check(MIX, false);
        stopPreviews();
        check(CLICKS, false);
        check(CONSENT, false);
        take.clicks = false;
        layouts();
    }
    void reset(const wstring& reason) {
        closeInputs();
        session = generation = take.display = 0;
        countdown.reset();
        testAction.clear();
        cancelling = false;
        choices.clear();
        SendMessageW(item(DISPLAY), CB_RESETCONTENT, 0, 0);
        refresh();
        SetFocus(item(PICK));
        status(reason);
    }
    void command(int id, int event) {
        if (modal || finished) return;
        if (id == IDCANCEL) {
            if (session) {
                if (!cancelling) {
                    cancelling = true;
                    refresh();
                    status(L"Cancelling...");
                    host.cancel(session);
                }
            } else DestroyWindow(window);
            return;
        }
        if (session || !item(id) || !IsWindowEnabled(item(id))) return;
        if (id == DISPLAY || id == LAYOUT || id == DELAY) {
            if (event != CBN_SELCHANGE || index(id) < 0) return;
        } else if (event != BN_CLICKED) return;

        modal = true;
        if (id != CONSENT && id != RECORD_TAKE) check(CONSENT, false);
        if (id == PICK) {
            reset(L"Choose a display in the system picker.");
            choices = host.pick(window);
            for (auto& d : choices) add(DISPLAY, d.label().c_str());
            status(choices.empty() ? L"Selection cancelled." : L"Select the screen you picked in Windows.");
            refresh();
            SetFocus(item(choices.empty() ? PICK : DISPLAY));
        } else if (id == CONFIRM) {
            auto d = choices.at(index(DISPLAY));
            if (!d.id || !host.confirm(d.id)) reset(L"The numbers didn\u2019t match. Choose the screen again.");
            else {
                take.display = d.id;
                SetFocus(item(CAMERA));
                status(L"Display confirmed. Check the inputs and folder.");
            }
        } else if (id >= CAMERA && id <= MIX) {
            Token& t = id == CAMERA ? take.camera : id == MIC ? take.mic : take.mix;
            if (checked(id)) {
                t = host.preview(window, id);
                if (!t) closeInputs(true);
            } else {
                if (t) host.closePreview(t);
                t = 0;
            }
            if (id == CAMERA) layouts();
            SetFocus(item(id));
        } else if (id == CLICKS) take.clicks = checked(id);
        else if (id == LAYOUT) take.scene = Scene(index(id));
        else if (id == FOLDER) {
            status(L"A shared or synced folder may expose recordings.");
            auto chosen = host.destination(window, true);
            if (chosen.id) folder = chosen;
            SetFocus(item(FOLDER));
        } else if (id == DELAY || id == MOTION) {
            preferred.seconds = delays[index(DELAY)];
            if (!lockedMotion) preferred.reduced = checked(MOTION);
            take.options = preferred;
            take.options.reduced |= lockedMotion;
            host.savePreferences(preferred.encode());
        } else if (id == OPEN_PROJECT) {
            reset(L"Choose a project.");
            host.openProject(window);
            SetFocus(item(OPEN_PROJECT));
        } else if (id == RECORD_TAKE && ready()) {
            take.folder = folder.id;
            auto confirmed = take;
            // Close devices before handoff, retaining the confirmed layout
            // and source indicators for the duration of the countdown.
            stopPreviews();
            session = host.begin(confirmed);
            if (!session) reset(L"Start denied. Check permissions and space, then choose again.");
            else {
                take = confirmed;
                status(take.options.seconds ? L"Test Stop to start the countdown. Esc cancels." :
                       L"Test Stop to start recording immediately. Esc cancels.");
                SetFocus(item(IDCANCEL));
            }
        }
        modal = false;
        if (displayInvalid) {
            displayInvalid=false;
            displayChanged();
            return;
        }
        refresh();
        if (id != PICK && id != OPEN_PROJECT && id != RECORD_TAKE &&
            (id != CONFIRM || take.display)) guide();
    }
    void scroll(int pos, int axis=SB_VERT) {
        SCROLLINFO info{sizeof(info), SIF_POS};
        info.nPos = pos;
        int next = SetScrollInfo(window, axis, &info, TRUE);
        int& current = axis==SB_VERT ? offset : left;
        if (current == next) return;
        ScrollWindow(window, axis==SB_HORZ ? current-next : 0,
                     axis==SB_VERT ? current-next : 0, nullptr, nullptr);
        current = next;
        if (!contrast) hover();
    }
    void ensureFocus() {
        HWND focus = GetFocus();
        if (!IsChild(window, focus)) return;
        RECT r{}, client{};
        GetWindowRect(focus, &r);
        MapWindowPoints(nullptr, window, reinterpret_cast<POINT*>(&r), 2);
        GetClientRect(window, &client);
        // For an oversized row keep its checkbox and label start in view.
        if (r.left < 4 || r.right-r.left >= client.right-8)
            scroll(left + r.left - 4, SB_HORZ);
        else if (r.right > client.right - 4)
            scroll(left + r.right - client.right + 4, SB_HORZ);
        if (r.top < 4) scroll(offset + r.top - 4);
        else if (r.bottom > client.bottom - 4) scroll(offset + r.bottom - client.bottom + 4);
    }
    void fitViewport() {
        if (sizing || !fullWidth || IsIconic(window)) return;
        sizing=true; // Changing scrollbar visibility can send WM_SIZE synchronously.
        RECT client{};
        GetClientRect(window,&client);
        const auto style=GetWindowLongW(window,GWL_STYLE);
        const auto dpi=GetDpiForWindow(window);
        const int barWidth=GetSystemMetricsForDpi(SM_CXVSCROLL,dpi);
        const int barHeight=GetSystemMetricsForDpi(SM_CYHSCROLL,dpi);
        // Start with the space available without bars. Otherwise two visible
        // bars can keep each other alive even after all content fits.
        int width=client.right+((style&WS_VSCROLL) ? barWidth : 0);
        int height=client.bottom+((style&WS_HSCROLL) ? barHeight : 0);
        bool vertical=fullHeight>height;
        bool horizontal=fullWidth>width-(vertical ? barWidth : 0);
        vertical=fullHeight>height-(horizontal ? barHeight : 0);
        auto fit=[&](int axis,int extent,int page,int pos) {
            SCROLLINFO info{sizeof(info),SIF_RANGE|SIF_PAGE,0,extent-1,UINT((std::max)(1,page))};
            SetScrollInfo(window,axis,&info,TRUE);
            scroll(pos,axis);
        };
        fit(SB_HORZ,fullWidth,width-(vertical ? barWidth : 0),left);
        fit(SB_VERT,fullHeight,height-(horizontal ? barHeight : 0),offset);
        sizing=false;
        ensureFocus();
    }
    void init() {
        RECT r{}, client{};
        GetWindowRect(window, &r);
        GetClientRect(window, &client);
        // The initial client rect excludes the resource's horizontal bar.
        // Include the actual footer, even when it extends below that rect.
        fullHeight = client.bottom;
        for (int id : {STATUS_TEXT, IDCANCEL, RECORD_TAKE}) {
            RECT footer{};
            GetWindowRect(item(id),&footer);
            MapWindowPoints(nullptr,window,reinterpret_cast<POINT*>(&footer),2);
            fullHeight=(std::max)(fullHeight,int(footer.bottom)+4);
        }
        MONITORINFO monitor{sizeof(monitor)};
        GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor);
        auto work = monitor.rcWork;
        fullWidth = client.right;
        auto width = (std::min)(r.right-r.left, work.right-work.left);
        auto height = (std::min)(r.bottom-r.top, work.bottom-work.top);
        SetWindowPos(window, nullptr, work.left+(work.right-work.left-width)/2,
                     work.top+(work.bottom-work.top-height)/2, width, height, SWP_NOZORDER);
        fitViewport();
        HIGHCONTRASTW hc{sizeof(hc)};
        contrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) &&
                   (hc.dwFlags & HCF_HIGHCONTRASTON);
        if (!contrast) {
            body=ui::face(window,ui::bodySize);
            ui::setBody(window,body);
        }
        numeral=ui::face(window,58,FW_SEMIBOLD);
        heading=ui::face(window,ui::titleSize,FW_SEMIBOLD);
        section=ui::face(window,ui::sectionSize,FW_SEMIBOLD);
        if(heading) SendMessageW(item(HEADING), WM_SETFONT, WPARAM(heading), TRUE);
        // SUMMARY stays native in high contrast. Otherwise refresh fits its font.
        if(section) for (int id : {SCREEN_TITLE, INPUT_TITLE, RECORD_TAKE, DESTINATION})
            SendMessageW(item(id), WM_SETFONT, WPARAM(section), TRUE);
        if (contrast) ShowWindow(item(BRAND_MARK), SW_HIDE);
        else for (int id : {PICK, CONFIRM, FOLDER, OPEN_PROJECT, RECORD_TAKE, IDCANCEL})
            SendMessageW(item(id), BM_SETSTYLE, BS_OWNERDRAW, TRUE);
        // Resource coordinates round independently. Anchor adjacent rows to
        // one pixel height so a scaled dialog never has gaps or overlaps.
        RECT anchor{};
        GetWindowRect(item(CAMERA),&anchor);
        MapWindowPoints(nullptr,window,reinterpret_cast<POINT*>(&anchor),2);
        const int rowHeight=anchor.bottom-anchor.top;
        for(int i=1;i<=2;++i)
            SetWindowPos(item(checks[i]),nullptr,anchor.left,anchor.top+i*rowHeight,0,0,
                         SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
        if (!contrast) for(int i=0;i<6;++i) {
            rows[i].canvas=&canvas;
            SetWindowSubclass(item(checks[i]),CheckRow::proc,1,reinterpret_cast<DWORD_PTR>(&rows[i]));
        }
        if(!contrast) {
            int i=0;
            for(int id:{DISPLAY,LAYOUT,DELAY}) {
                auto& face=faces[i++];
                face.canvas=&canvas;
                if(id==DISPLAY) face.emptyLabel=L"Select screen";
                SetWindowSubclass(item(id),ChoiceFace::proc,2,reinterpret_cast<DWORD_PTR>(&face));
                SendMessageW(item(id),CB_SETITEMHEIGHT,WPARAM(-1),MulDiv(30,GetDpiForWindow(window),96));
            }
        }
        folder = host.destination(window, false);
        for (auto label : {L"Off", L"3 seconds", L"5 seconds"}) add(DELAY, label);
        select(DELAY, take.options.seconds == 5 ? 2 : take.options.seconds == 0 ? 0 : 1);
        check(MOTION, take.options.reduced);
        reset(L"Camera and audio are optional.");
        ensureFocus();
        SetTimer(window, 1, 100, nullptr);
    }
    static INT_PTR CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
        auto self = reinterpret_cast<Panel*>(GetWindowLongPtrW(w, DWLP_USER));
        if (msg == WM_INITDIALOG) {
            self = reinterpret_cast<Panel*>(lp);
            SetWindowLongPtrW(w, DWLP_USER, lp);
            self->window = w;
            self->init();
            return FALSE;
        }
        if (!self) return FALSE;
        switch (msg) {
        case WM_SIZE:
            if (wp!=SIZE_MINIMIZED) self->fitViewport();
            return FALSE;
        case WM_COMMAND: {
            HWND before=GetFocus();
            self->command(LOWORD(wp), HIWORD(wp));
            if (self->window && GetFocus()!=before) self->ensureFocus();
            return TRUE;
        }
        case WM_CLOSE: self->command(IDCANCEL, 0); return TRUE;
        case WM_TIMER:
            if (wp==2) { if(self->animationTimer) self->hover(); return TRUE; }
            if (!self->session && !self->modal) self->meters();
            return TRUE;
        case WM_MOUSEWHEEL:
            if (GET_KEYSTATE_WPARAM(wp)&MK_SHIFT)
                self->scroll(self->left - GET_WHEEL_DELTA_WPARAM(wp),SB_HORZ);
            else self->scroll(self->offset - GET_WHEEL_DELTA_WPARAM(wp));
            return TRUE;
        case WM_MOUSEHWHEEL:
            self->scroll(self->left + GET_WHEEL_DELTA_WPARAM(wp),SB_HORZ);
            return TRUE;
        case WM_HSCROLL:
        case WM_VSCROLL: {
            int axis = msg==WM_VSCROLL ? SB_VERT : SB_HORZ;
            int current = axis==SB_VERT ? self->offset : self->left;
            SCROLLINFO info{sizeof(info), SIF_ALL};
            GetScrollInfo(w, axis, &info);
            switch (LOWORD(wp)) {
            case SB_TOP: self->scroll(0,axis); break;
            case SB_BOTTOM: self->scroll(info.nMax,axis); break;
            case SB_THUMBPOSITION:
            case SB_THUMBTRACK: self->scroll(info.nTrackPos,axis); break;
            case SB_LINEUP: self->scroll(current - 32,axis); break;
            case SB_LINEDOWN: self->scroll(current + 32,axis); break;
            case SB_PAGEUP: self->scroll(current - int(info.nPage),axis); break;
            case SB_PAGEDOWN: self->scroll(current + int(info.nPage),axis); break;
            }
            return TRUE;
        }
        case WM_CTLCOLORDLG:
            if (!self->contrast) return INT_PTR(GetStockObject(WHITE_BRUSH));
            return FALSE;
        case WM_CTLCOLORBTN:
        case WM_CTLCOLORSTATIC: {
            if (self->contrast) return FALSE;
            HDC dc = reinterpret_cast<HDC>(wp);
            HWND control = reinterpret_cast<HWND>(lp);
            int id = GetDlgCtrlID(control);
            bool warning = (id==SPACE_LEFT && !self->enough()) ||
                ((id==MIC || id==CAMERA || id==MIX) && self->denied(id));
            bool hint = id==VIEW_LABEL || id==AUDIO_HINT || id==SCREEN_HINT || id==LOCAL_HINT || id==SPACE_LEFT || id==MIC_LEVEL || id==MIX_LEVEL;
            SetTextColor(dc, warning ? ui::error : hint ? ui::secondary : ui::ink);
            SetBkColor(dc, RGB(255,255,255));
            return INT_PTR(GetStockObject(WHITE_BRUSH));
        }
        case WM_DRAWITEM: {
            auto& data = *reinterpret_cast<DRAWITEMSTRUCT*>(lp);
            if (wp==BRAND_MARK) { paintBrand(self->canvas,data); return TRUE; }
            if (wp==MIC_BAR || wp==MIX_BAR) {
                drawMeter(data,self->levels[wp==MIX_BAR],self->contrast);
                return TRUE;
            }
            if (data.CtlType==ODT_BUTTON) {
                for(int i=0;i<6;++i) if (wp==WPARAM(actions[i])) {
                    const auto primary = self->take.display ? RECORD_TAKE :
                        self->choices.empty() ? PICK : CONFIRM;
                    paintAction(self->canvas,data,wp==WPARAM(primary),self->heat[i].value,
                                wp==PICK ? ActionMark::Screen : wp==FOLDER ? ActionMark::Folder :
                                wp==RECORD_TAKE ? ActionMark::Record : ActionMark::None);
                    return TRUE;
                }
                return FALSE;
            }
            if (wp != PREVIEW) return FALSE;
            self->viewfinder(data);
            return TRUE;
        }
        case WM_DESTROY:
            KillTimer(w, 1);
            KillTimer(w, 2);
            if (self->session && !self->finished && !self->cancelling)
                self->host.cancel(self->session);
            self->closeInputs();
            DeleteObject(self->body);
            DeleteObject(self->numeral);
            DeleteObject(self->heading);
            DeleteObject(self->section);
            self->window = nullptr;
            return TRUE;
        }
        return FALSE;
    }
public:
    Panel(Host& h, std::string preferences, bool osReduced)
        : host(h), preferred(Preferences::decode(preferences)), lockedMotion(osReduced) {
        take.options = preferred;
        take.options.reduced |= lockedMotion;
    }
    Panel(const Panel&) = delete;
    ~Panel() { if (window) DestroyWindow(window); }
    HWND create() {
        return CreateDialogParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(START_PANEL),
                                  nullptr, proc, LPARAM(this));
    }
    bool translate(MSG& msg) {
        if (window && !contrast && !modal &&
            ((msg.message==WM_MOUSEMOVE && msg.hwnd!=tracked) ||
             (msg.message==WM_MOUSELEAVE && msg.hwnd==tracked))) {
            tracked=nullptr;
            hover();
        }
        bool handled = window && IsDialogMessageW(window, &msg);
        if (window && (msg.message == WM_KEYDOWN || msg.message == WM_KEYUP)) ensureFocus();
        return handled;
    }
    // Pickers pump messages. Discard their result after the command returns.
    void displayChanged() {
        if (!window || finished || session) return;
        if (modal) { displayInvalid=true; return; }
        reset(L"Screen access changed. Choose your screen again.");
        ensureFocus();
    }
    void stopTest(const wstring& action,unsigned seconds) {
        if (!window || !session || cancelling || countdown || !seconds) return;
        bool changed=testAction!=action;
        testAction=action;
        testSeconds=seconds;
        if (changed) {
            SetDlgItemTextW(window,VIEW_LABEL,take.options.seconds ?
                L"The countdown starts when the test succeeds." :
                L"Recording starts immediately after the test.");
            status(action+L" Esc cancels.");
        }
        if(contrast) SetDlgItemTextW(window,STATUS_TEXT,
            (action+L" "+to_wstring(seconds)+L"s left. Esc cancels.").c_str());
        InvalidateRect(item(PREVIEW),nullptr,FALSE);
    }
    void update(const Snapshot& s) {
        if (!window || !session || finished || s.session != session ||
            !s.generation || s.generation < generation) return;
        // A generation identifies a Start, not a notification. Arming ticks
        // count down within it, then Recording or Idle ends the countdown.
        if (s.generation != generation) countdown.reset();
        generation = s.generation;
        if (s.phase == Phase::idle) {
            reset(s.fault.empty() ? L"Cancelled. Choose a display to try again." : s.fault);
            ensureFocus();
        } else if (s.phase == Phase::recording) {
            finished = true;
            DestroyWindow(window);
        } else if (!cancelling) {
            if (countdown && s.remainingSeconds >= *countdown) return;
            countdown = s.remainingSeconds;
            SetDlgItemTextW(window,VIEW_LABEL,s.remainingSeconds ? L"Press Esc to cancel the countdown." : L"");
            InvalidateRect(item(PREVIEW),nullptr,FALSE);
            status(s.remainingSeconds ? L"Recording in " + to_wstring(s.remainingSeconds) +
                (s.remainingSeconds==1 ? L" second." : L" seconds.") :
                wstring(L"Starting recording..."));
        }
    }
};
}
