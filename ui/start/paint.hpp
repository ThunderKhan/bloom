#pragma once
#include "canvas.hpp"
#include "../type.hpp"
#include <cmath>

namespace bloom::start {

enum class ActionMark { None, Screen, Folder, Record, ActiveLayout };

inline void paintAction(Canvas& canvas, const DRAWITEMSTRUCT& d, bool primary, int heat, ActionMark mark=ActionMark::None) {
    HDC dc = d.hDC;
    const int saved = SaveDC(dc);
    if (!saved) return;
    RECT box = d.rcItem;
    const int h = box.bottom - box.top;
    const bool disabled = (d.itemState & (ODS_DISABLED | ODS_GRAYED)) != 0;
    const bool pressed = (d.itemState & ODS_SELECTED) != 0 && !disabled;
    const bool focus = (d.itemState & ODS_FOCUS) && !(d.itemState & ODS_NOFOCUSRECT);
    const COLORREF white = RGB(255,255,255);
    auto tint=[&](COLORREF a,COLORREF b){
        auto mix=[&](int x,int y){return x+(y-x)*heat/100;};
        return RGB(mix(GetRValue(a),GetRValue(b)),mix(GetGValue(a),GetGValue(b)),mix(GetBValue(a),GetBValue(b)));
    };
    const COLORREF fill = disabled ? RGB(242,241,245) :
        primary ? (pressed ? RGB(153,19,62) : tint(ui::accent,RGB(159,15,57))) :
        pressed ? RGB(251,233,240) : tint(white,RGB(255,240,245));
    const COLORREF ink = disabled ? RGB(106,103,116) :
        primary ? white : ui::ink;
    const COLORREF edge = primary || disabled ? fill :
        pressed ? ui::accent : tint(ui::border,ui::accent);

    FillRect(dc, &box, reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SelectObject(dc, GetStockObject(DC_PEN));
    // Press changes color immediately without moving the border or label.
    SetDCBrushColor(dc, fill);
    SetDCPenColor(dc, edge);
    RoundRect(dc, box.left, box.top, box.right, box.bottom, h/3, h/3);

    const auto font = SendMessageW(d.hwndItem, WM_GETFONT, 0, 0);
    if (font) SelectObject(dc, reinterpret_cast<HFONT>(font));
    wchar_t label[128]{};
    GetWindowTextW(d.hwndItem, label, 128);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, ink);
    UINT flags = DT_SINGLELINE | DT_CENTER | DT_VCENTER;
    if (d.itemState & ODS_NOACCEL) flags |= DT_HIDEPREFIX;
    RECT content = box;
    InflateRect(&content, -h/6, 0);
    RECT measured{};
    DrawTextW(dc,label,-1,&measured,DT_CALCRECT|DT_SINGLELINE);
    float dpi=GetDpiForWindow(d.hwndItem)/96.f;
    int diameter=mark==ActionMark::Record ? h/4 : int(17*dpi);
    int lead=diameter+int(8*dpi);
    bool icon=(mark!=ActionMark::None && mark!=ActionMark::ActiveLayout) && measured.right+lead<=content.right-content.left;
    if(canvas.paint(dc,d.rcItem,[&](Canvas& c){
        float x=float(box.left),y=float(box.top),w=float(box.right-box.left),height=float(box.bottom-box.top);
        float ring=focus ? 2*dpi : 0;
        c.rect(x,y,w,height,7*dpi,fill,focus && !primary ? ui::focus : edge,
               primary ? 0.f : focus ? ring : dpi);
        if (focus && primary) {
            float pad=3*dpi;
            c.rect(x+pad,y+pad,w-2*pad,height-2*pad,5*dpi,fill,white,1.6f*dpi);
        }
        if(mark==ActionMark::ActiveLayout && !disabled) {
            // The underline distinguishes the active layout even without color.
            float cx=x+w/2;
            c.line(cx-10*dpi,y+height-5*dpi,cx+10*dpi,y+height-5*dpi,edge,2*dpi);
        }
        if(!icon) return;
        float a=x+(w-measured.right-lead)/2,b=y+(height-diameter)/2;
        float u=diameter/16.f;
        auto stroke=(primary||disabled)?ink:tint(ink,ui::accent);
        auto line=[&](float l,float t,float r,float end){ c.line(a+l*u,b+t*u,a+r*u,b+end*u,stroke,1.4f*u); };
        if(mark==ActionMark::Record) c.circle(a+8*u,b+8*u,8*u,ink);
        else if(mark==ActionMark::Screen) {
            c.rect(a,b+u,16*u,11*u,1.6f*u,fill,stroke,1.4f*u);
            line(8,12,8,15); line(5,15,11,15);
        } else {
            line(1,3,6,3); line(6,3,8,5); line(8,5,15,5); line(15,5,15,14);
            line(15,14,1,14); line(1,14,1,3);
        }
    })) {
        if(icon) content.left+=lead;
    } else if(focus) DrawFocusRect(dc,&content);
    DrawTextW(dc,label,-1,&content,flags|DT_END_ELLIPSIS);
    RestoreDC(dc,saved);
}

inline void paintBrand(Canvas& canvas, const DRAWITEMSTRUCT& d) {
    HDC dc = d.hDC;
    const int saved = SaveDC(dc);
    if (!saved) return;
    const RECT box = d.rcItem;
    FillRect(dc, &box, reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
    const int w = box.right - box.left, h = box.bottom - box.top;
    const int size = w < h ? w : h;
    const int cx = box.left + w/2, cy = box.top + h/2;
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SelectObject(dc, GetStockObject(NULL_PEN));
    // Six petals on a 100-unit grid surrounding a recording light.
    auto petals=[&](Canvas* vector){
    auto circle = [&](int dx, int dy, int radius, COLORREF color) {
        if(vector) {
            float unit=size/100.f;
            vector->circle(cx+dx*unit,cy+dy*unit,radius*unit,color);
            return;
        }
        SetDCBrushColor(dc, color);
        Ellipse(dc, cx + MulDiv(dx-radius,size,100), cy + MulDiv(dy-radius,size,100),
                    cx + MulDiv(dx+radius,size,100), cy + MulDiv(dy+radius,size,100));
    };
    circle(0,-29,19,RGB(251,126,163));
    circle(25,-14,19,RGB(244,81,132));
    circle(25,14,19,RGB(224,47,104));
    circle(0,29,19,ui::accent);
    circle(-25,14,19,RGB(174,22,74));
    circle(-25,-14,19,RGB(222,52,117));
    circle(0,0,17,RGB(255,255,255));
    circle(0,0,10,ui::accent);
    };
    if(!canvas.paint(dc,box,[&](Canvas& c){ petals(&c); })) petals(nullptr);
    RestoreDC(dc, saved);
}


// Blend just the boundary pixels of an opaque preview. This keeps camera
// frames in their existing memory DC and never reads from the desktop.
inline void whiteEdge(DWORD& pixel,float coverage) {
    if(coverage<=0) return;
    if(coverage>=1) { pixel=0xffffff; return; }
    auto channel=[&](unsigned v){return DWORD(v+(255-v)*coverage+0.5f);};
    pixel=channel(pixel&255) | (channel((pixel>>8)&255)<<8) | (channel((pixel>>16)&255)<<16);
}
inline void smoothCorners(DWORD* pixels,int w,int h,int radius) {
    for(int y=0;y<radius;++y) for(int x=0;x<radius;++x) {
        float alpha=std::hypot(radius-x-.5f,radius-y-.5f)-radius+.5f;
        for(int row : {y,h-y-1}) {
            whiteEdge(pixels[row*w+x],alpha);
            whiteEdge(pixels[row*w+w-x-1],alpha);
        }
    }
}
inline void bubbleRim(DWORD* pixels,int width,int x,int y,int size,int stroke) {
    float radius=size*.5f;
    for(int j=-stroke;j<size+stroke;++j) for(int i=-stroke;i<size+stroke;++i) {
        float dx=i+.5f-radius,dy=j+.5f-radius;
        float d=std::hypot(dx,dy)-radius;
        whiteEdge(pixels[(y+j)*width+x+i],d<0?d+stroke*.5f+.5f:stroke*.5f-d+.5f);
    }
}

inline void drawMeter(const DRAWITEMSTRUCT& d,unsigned level,bool contrast) {
    auto dc=d.hDC;
    int saved=SaveDC(dc);
    FillRect(dc,&d.rcItem,GetSysColorBrush(contrast?COLOR_BTNFACE:COLOR_WINDOW));
    for (int i=0;i<12;i++) {
        auto w=d.rcItem.right, h=d.rcItem.bottom;
        RECT bar{i*w/12,h/5,(i+1)*w/12-2,h-h/5};
        bool active=level*12>unsigned(i*100);
        SetDCBrushColor(dc,contrast ? GetSysColor(active?COLOR_BTNTEXT:COLOR_BTNFACE) :
            active ? ui::accent : RGB(231,227,230));
        FillRect(dc,&bar,reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    }
    RestoreDC(dc,saved);
}

} // namespace bloom::start
