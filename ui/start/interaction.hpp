#pragma once
#include "canvas.hpp"
#include <commctrl.h>
#pragma comment(lib, "comctl32.lib")

namespace bloom::start {
// Cubic.Out adapted from tween.js v25.0.0, src/Easing.ts (MIT).
// See tween-LICENSE.txt. No JS runtime or background animation loop.
struct Transition {
    int value{}, from{}, target{};
    ULONGLONG began{};
    bool advance(int goal, ULONGLONG now, bool reduced) {
        int before=value;
        if (goal!=target) { from=value; target=goal; began=now; }
        if (reduced || now-began>=150) value=target;
        else if (value!=target) {
            double t=double(now-began)/150.0-1;
            value=int(from+(target-from)*(1+t*t*t)+0.5);
        }
        return before!=value;
    }
    bool moving() const { return value!=target; }
};

inline COLORREF blend(COLORREF a,COLORREF b,int percent) {
    auto mix=[&](int x,int y){return x+(y-x)*percent/100;};
    return RGB(mix(GetRValue(a),GetRValue(b)),mix(GetGValue(a),GetGValue(b)),mix(GetBValue(a),GetBValue(b)));
}

struct CheckRow {
    Transition hover,mark;
    bool unavailable{};
    Canvas* canvas{};
    static LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref) {
        auto& self=*reinterpret_cast<CheckRow*>(ref);
        if(msg==WM_NCDESTROY) RemoveWindowSubclass(w,proc,id);
        if(msg==WM_ERASEBKGND) return TRUE;
        if(msg==WM_PAINT || msg==WM_PRINTCLIENT) {
            PAINTSTRUCT ps{};
            HDC output=msg==WM_PAINT ? BeginPaint(w,&ps) : reinterpret_cast<HDC>(wp);
            RECT r{}; GetClientRect(w,&r);
            HDC dc=CreateCompatibleDC(output);
            HBITMAP image=CreateCompatibleBitmap(output,r.right,r.bottom);
            if(dc && image) {
                auto prev=SelectObject(dc,image);
                self.draw(w,dc,r,GetDpiForWindow(w));
                BitBlt(output,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);
                SelectObject(dc,prev);
            } else if(output) self.draw(w,output,r,GetDpiForWindow(w));
            if(image) DeleteObject(image);
            if(dc) DeleteDC(dc);
            if(msg==WM_PAINT) EndPaint(w,&ps);
            return 0;
        }
        auto result=DefSubclassProc(w,msg,wp,lp);
        if(msg==BM_SETSTATE || msg==BM_SETCHECK || msg==WM_SETFOCUS ||
           msg==WM_KILLFOCUS || msg==WM_ENABLE || msg==WM_UPDATEUISTATE)
            InvalidateRect(w,nullptr,FALSE);
        return result;
    }
    void draw(HWND w,HDC dc,RECT r,UINT dpi) const {
        int saved=SaveDC(dc);
        auto state=SendMessageW(w,BM_GETSTATE,0,0);
        bool on=(state&BST_CHECKED)!=0, active=IsWindowEnabled(w);
        bool pushed=active && (state&BST_PUSHED);
        bool focus=(state&BST_FOCUS) && !(SendMessageW(w,WM_QUERYUISTATE,0,0)&UISF_HIDEFOCUS);
        int row=r.bottom, size=MulDiv(18,dpi,96);
        int inset=(row-size)/2, gap=MulDiv(8,dpi,96);
        auto white=RGB(255,255,255), accent=RGB(185,24,72);
        auto ink=active ? (unavailable ? RGB(156,27,48) : RGB(39,35,46)) : RGB(105,100,110);
        int hot=active ? hover.value : 0;
        FillRect(dc,&r,reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
        SelectObject(dc,GetStockObject(DC_BRUSH));
        SelectObject(dc,GetStockObject(DC_PEN));
        auto panel=pushed?RGB(249,224,232):blend(white,RGB(253,240,244),hot);
        int x=inset,y=inset;
        auto edge=on ? (active?accent:RGB(112,107,117)) : blend(RGB(133,127,138),accent,hot);
        float scale=size/18.f;
        if(!canvas || !canvas->paint(dc,r,[&](Canvas& c){
            c.rect(0,0,float(r.right),float(row),6*scale,panel,accent,focus?2*scale:0);
            c.rect(float(x),float(y),float(size),float(size),4*scale,on?edge:white,edge,on?0:1.4f*scale);
            if(on) {
                float t=mark.value/100.f;
                c.line(x+4*scale,y+9*scale,x+7.5f*scale,y+12.5f*scale,white,2.1f*scale);
                c.line(x+7.5f*scale,y+12.5f*scale,x+(10+4*t)*scale,y+(10-4*t)*scale,white,2.1f*scale);
            }
        })) {
            SetDCBrushColor(dc,panel); SetDCPenColor(dc,focus?accent:panel);
            RoundRect(dc,0,0,r.right,row,row/3,row/3);
            if(focus) RoundRect(dc,1,1,r.right-1,row-1,row/3,row/3);
            SetDCPenColor(dc,edge);
            SetDCBrushColor(dc,on?edge:white);
            RoundRect(dc,x,y,x+size,y+size,size/2,size/2);
            if(on) {
                // Show the state immediately, then finish the stroke.
                int end=8+(mark.value*2+50)/100;
                HPEN pen=CreatePen(PS_SOLID,(size+1)/7+1,white);
                auto old=SelectObject(dc,pen);
                MoveToEx(dc,x+size/5,y+size/2,nullptr);
                LineTo(dc,x+size*5/12,y+size*7/10);
                LineTo(dc,x+size*end/12,y+size*(13-end)/10);
                SelectObject(dc,old); DeleteObject(pen);
            }
        }
        auto font=SendMessageW(w,WM_GETFONT,0,0);
        if(font) SelectObject(dc,reinterpret_cast<HFONT>(font));
        wchar_t label[240]{};
        GetWindowTextW(w,label,240);
        SetTextColor(dc,ink); SetBkMode(dc,TRANSPARENT);
        r.left=x+size+gap; r.right-=gap/2;
        DrawTextW(dc,label,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
        RestoreDC(dc,saved);
    }
};

// Keep the Windows popup, accessibility tree, selection and keyboard handling.
// Only the closed face uses Bloom's palette.
struct ChoiceFace {
    Canvas* canvas{};
    const wchar_t* emptyLabel=L"";
    bool hot{};
    static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR ref) {
        auto& self=*reinterpret_cast<ChoiceFace*>(ref);
        if(msg==WM_NCDESTROY) RemoveWindowSubclass(w,proc,id);
        if(msg==WM_MOUSEMOVE && !self.hot) {
            TRACKMOUSEEVENT e{sizeof(e),TME_LEAVE,w,0};
            if(TrackMouseEvent(&e)) { self.hot=true; InvalidateRect(w,nullptr,FALSE); }
        }
        if(msg==WM_MOUSELEAVE) { self.hot=false; InvalidateRect(w,nullptr,FALSE); }
        if(msg==WM_PAINT || msg==WM_PRINTCLIENT) {
            PAINTSTRUCT ps{};
            HDC dc=msg==WM_PAINT?BeginPaint(w,&ps):reinterpret_cast<HDC>(wp);
            if(dc) self.draw(w,dc);
            if(msg==WM_PAINT) EndPaint(w,&ps);
            return 0;
        }
        auto result=DefSubclassProc(w,msg,wp,lp);
        if(msg==WM_SETFOCUS || msg==WM_KILLFOCUS || msg==CB_SETCURSEL || msg==WM_ENABLE ||
           msg==CB_SHOWDROPDOWN || msg==WM_KEYUP || msg==WM_LBUTTONUP)
            InvalidateRect(w,nullptr,FALSE);
        return result;
    }
    void draw(HWND w,HDC dc) {
        RECT r{}; GetClientRect(w,&r);
        int saved=SaveDC(dc);
        bool open=SendMessageW(w,CB_GETDROPPEDSTATE,0,0)!=0;
        bool enabled=IsWindowEnabled(w), focused=GetFocus()==w || open;
        auto stroke=focused?RGB(181,25,72):hot&&enabled?RGB(92,78,94):enabled?RGB(141,136,150):RGB(205,201,207);
        auto text=enabled?RGB(36,31,47):RGB(102,97,108);
        float u=GetDpiForWindow(w)/96.f;
        if(!canvas->paint(dc,r,[&](Canvas& c){
            c.rect(0,0,float(r.right),float(r.bottom),7*u,enabled?RGB(255,255,255):RGB(245,244,245),
                   stroke,(focused?2.f:1.f)*u);
            float x=r.right-16*u,y=r.bottom*.5f,dy=open?-2*u:2*u;
            c.line(x-4*u,y-dy,x,y+dy,text,1.5f*u);
            c.line(x,y+dy,x+4*u,y-dy,text,1.5f*u);
        })) {
            FillRect(dc,&r,GetSysColorBrush(COLOR_WINDOW));
            DrawEdge(dc,&r,EDGE_SUNKEN,BF_RECT);
            RECT arrow=r; arrow.left=arrow.right-20;
            DrawFrameControl(dc,&arrow,DFC_SCROLL,DFCS_SCROLLDOWN);
        }
        wchar_t label[160]{};
        GetWindowTextW(w,label,160);
        SetTextColor(dc,text); SetBkMode(dc,TRANSPARENT);
        SelectObject(dc,reinterpret_cast<HFONT>(SendMessageW(w,WM_GETFONT,0,0)));
        r.left+=int(11*u); r.right-=int(29*u);
        DrawTextW(dc,*label?label:emptyLabel,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
        RestoreDC(dc,saved);
    }
};
}
