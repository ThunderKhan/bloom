#pragma once
#include "canvas.hpp"
#include <cmath>

namespace bloom::start {

inline void paintAction(Canvas& canvas, const DRAWITEMSTRUCT& d, bool primary, int heat) {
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
        primary ? (pressed ? RGB(153,19,62) : tint(RGB(194,31,80),RGB(159,15,57))) :
        pressed ? RGB(251,233,240) : tint(white,RGB(255,240,245));
    const COLORREF ink = disabled ? RGB(106,103,116) :
        primary ? white : RGB(40,35,49);
    const COLORREF edge = primary || disabled ? fill :
        pressed ? RGB(194,31,80) : tint(RGB(207,204,214),RGB(194,31,80));

    FillRect(dc, &box, reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SelectObject(dc, GetStockObject(DC_PEN));
    if (pressed) InflateRect(&box,-1,-1);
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
    const bool screen=d.CtlID==PICK, folder=d.CtlID==FOLDER;
    RECT measured{};
    DrawTextW(dc,label,-1,&measured,DT_CALCRECT|DT_SINGLELINE);
    float dpi=GetDpiForWindow(d.hwndItem)/96.f;
    int diameter=primary ? h/4 : int(17*dpi);
    int lead=diameter+int(8*dpi);
    bool icon=(primary||screen||folder) && measured.right+lead<=content.right-content.left;
    if(canvas.paint(dc,d.rcItem,[&](Canvas& c){
        float x=float(box.left),y=float(box.top),w=float(box.right-box.left),height=float(box.bottom-box.top);
        float ring=focus ? 2*dpi : 0;
        c.rect(x,y,w,height,7*dpi,fill,focus && !primary ? RGB(177,22,68) : edge,
               primary ? 0.f : focus ? ring : dpi);
        if (focus && primary) {
            float pad=3*dpi;
            c.rect(x+pad,y+pad,w-2*pad,height-2*pad,5*dpi,fill,white,1.6f*dpi);
        }
        if(!icon) return;
        float a=x+(w-measured.right-lead)/2,b=y+(height-diameter)/2;
        float u=diameter/16.f;
        auto stroke=disabled?ink:tint(ink,RGB(185,24,72));
        auto line=[&](float l,float t,float r,float end){ c.line(a+l*u,b+t*u,a+r*u,b+end*u,stroke,1.4f*u); };
        if(primary) c.circle(a+8*u,b+8*u,8*u,ink);
        else if(screen) {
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
    circle(0,29,19,RGB(194,31,80));
    circle(-25,14,19,RGB(174,22,74));
    circle(-25,-14,19,RGB(222,52,117));
    circle(0,0,17,RGB(255,255,255));
    circle(0,0,10,RGB(194,31,80));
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

// A layout illustration only. The picker never supplies preview pixels.
inline void landscape(Canvas& canvas,HDC dc, RECT box) {
    if (canvas.paint(dc,box,[&](Canvas& c){
        float w=float(box.right-box.left),h=float(box.bottom-box.top);
        c.rect(0,0,w,h,0,RGB(250,207,186),0,0);
        c.circle(w*.72f,h*.30f,(w<h?w:h)*.18f,RGB(255,245,211));
        c.ridge(w,h,RGB(236,145,130),206,{{180,222},{202,100},{370,149},{580,213},{618,75},{802,124}});
        c.ridge(w,h,RGB(198,81,97),120,{{185,72},{260,278},{446,237},{568,212},{710,177},{802,195}});
        c.ridge(w,h,RGB(129,42,76),277,{{200,146},{304,350},{526,262},{642,225},{738,156},{802,167}});
        c.ridge(w,h,RGB(72,35,62),229,{{165,173},{332,378},{568,337},{678,318},{766,263},{802,280}});
        c.ridge(w,h,RGB(40,30,49),375,{{125,277},{348,306},{490,369},{608,420},{705,368},{802,334}});
    })) return;
    int saved=SaveDC(dc);
    IntersectClipRect(dc,box.left,box.top,box.right,box.bottom);
    SetViewportOrgEx(dc,box.left,box.top,nullptr);
    SetMapMode(dc,MM_ANISOTROPIC);
    SetWindowExtEx(dc,800,450,nullptr);
    SetViewportExtEx(dc,box.right-box.left,box.bottom-box.top,nullptr);
    SelectObject(dc,GetStockObject(NULL_PEN));
    SelectObject(dc,GetStockObject(DC_BRUSH));
    auto fill=[&](COLORREF c){SetDCBrushColor(dc,c);};
    fill(RGB(250,207,186)); Rectangle(dc,0,0,802,452);
    fill(RGB(255,245,211)); Ellipse(dc,492,54,658,220);
    auto ridge=[&](COLORREF color,int y, POINT a,POINT b,POINT c,POINT e,POINT f,POINT g){
        fill(color);
        POINT points[]{a,b,c,e,f,g};
        BeginPath(dc); MoveToEx(dc,0,y,nullptr); PolyBezierTo(dc,points,6);
        LineTo(dc,802,452); LineTo(dc,0,452); CloseFigure(dc); EndPath(dc); FillPath(dc);
    };
    ridge(RGB(236,145,130),206,{180,222},{202,100},{370,149},{580,213},{618,75},{802,124});
    ridge(RGB(198,81,97),120,{185,72},{260,278},{446,237},{568,212},{710,177},{802,195});
    ridge(RGB(129,42,76),277,{200,146},{304,350},{526,262},{642,225},{738,156},{802,167});
    ridge(RGB(72,35,62),229,{165,173},{332,378},{568,337},{678,318},{766,263},{802,280});
    ridge(RGB(40,30,49),375,{125,277},{348,306},{490,369},{608,420},{705,368},{802,334});
    RestoreDC(dc,saved);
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
            active ? RGB(188,30,73) : RGB(231,227,230));
        FillRect(dc,&bar,reinterpret_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    }
    RestoreDC(dc,saved);
}

} // namespace bloom::start
