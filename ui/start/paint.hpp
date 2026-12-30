#pragma once
#include <windows.h>

namespace bloom::start {

inline void paintAction(const DRAWITEMSTRUCT& d, bool primary, int heat) {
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
    if (primary || screen || folder) {
        RECT measured{};
        DrawTextW(dc, label, -1, &measured, DT_CALCRECT | DT_SINGLELINE);
        const int diameter = primary ? h/4 : MulDiv(16,GetDpiForWindow(d.hwndItem),96);
        const int lead = diameter + h/5;
        const int width = measured.right + lead;
        if (width <= content.right - content.left) {
            const int x = box.left + (box.right-box.left-width)/2;
            const int y = content.top + (h-diameter)/2;
            if(primary) {
                SetDCBrushColor(dc, ink);
                SelectObject(dc, GetStockObject(NULL_PEN));
                Ellipse(dc, x, y, x+diameter, y+diameter);
            } else {
                int size=diameter;
                auto pen=CreatePen(PS_SOLID,(size+6)/12,disabled ? ink : tint(ink,RGB(185,24,72)));
                auto old=SelectObject(dc,pen);
                SelectObject(dc,GetStockObject(NULL_BRUSH));
                if(screen) {
                    RoundRect(dc,x,y,x+size,y+size*3/4,4,4);
                    MoveToEx(dc,x+size/2,y+size*3/4,nullptr);
                    LineTo(dc,x+size/2,y+size-1);
                    MoveToEx(dc,x+size/4,y+size-1,nullptr);
                    LineTo(dc,x+size*3/4+1,y+size-1);
                } else {
                    POINT path[]{{x,y+size/8},{x+size/3,y+size/8},{x+size/2,y+size/3},
                        {x+size-1,y+size/3},{x+size-1,y+size*7/8},{x,y+size*7/8},{x,y+size/8}};
                    Polyline(dc,path,7);
                }
                SelectObject(dc,old); DeleteObject(pen);
            }
            content.left += lead;
        }
    }
    DrawTextW(dc, label, -1, &content, flags | DT_END_ELLIPSIS);
    if (focus) {
        RECT ring = box;
        InflateRect(&ring, -h/9, -h/9);
        SelectObject(dc, GetStockObject(NULL_BRUSH));
        SelectObject(dc, GetStockObject(DC_PEN));
        SetDCPenColor(dc, primary ? white : RGB(194,31,80));
        RoundRect(dc, ring.left, ring.top, ring.right, ring.bottom, h/3, h/3);
    }
    RestoreDC(dc, saved);
}

inline void paintBrand(const DRAWITEMSTRUCT& d) {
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
    auto circle = [&](int dx, int dy, int radius, COLORREF color) {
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
    RestoreDC(dc, saved);
}


// A layout illustration only. The picker never supplies preview pixels.
inline void landscape(HDC dc, RECT box) {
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
