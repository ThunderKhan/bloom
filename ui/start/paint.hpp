#pragma once
#include <windows.h>

namespace bloom::start {

inline void paintAction(const DRAWITEMSTRUCT& d, bool primary) {
    HDC dc = d.hDC;
    const int saved = SaveDC(dc);
    if (!saved) return;
    const RECT box = d.rcItem;
    const int h = box.bottom - box.top;
    const int w = box.right - box.left;
    const bool disabled = (d.itemState & (ODS_DISABLED | ODS_GRAYED)) != 0;
    const bool pressed = (d.itemState & ODS_SELECTED) != 0 && !disabled;
    const bool focus = (d.itemState & ODS_FOCUS) && !(d.itemState & ODS_NOFOCUSRECT);
    const COLORREF white = RGB(255,255,255);
    const COLORREF fill = disabled ? RGB(242,241,245) :
        primary ? (pressed ? RGB(153,19,62) : RGB(194,31,80)) :
        pressed ? RGB(251,233,240) : white;
    const COLORREF ink = disabled ? RGB(106,103,116) :
        primary ? white : RGB(40,35,49);
    const COLORREF edge = primary || disabled ? fill :
        pressed ? RGB(194,31,80) : RGB(207,204,214);

    FillRect(dc, &box, reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SelectObject(dc, GetStockObject(DC_PEN));
    SetDCBrushColor(dc, fill);
    SetDCPenColor(dc, edge);
    RoundRect(dc, box.left, box.top, box.right, box.bottom, h/2, h/2);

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
    if (pressed) OffsetRect(&content, 0, 1);
    if (primary) {
        RECT measured{};
        DrawTextW(dc, label, -1, &measured, DT_CALCRECT | DT_SINGLELINE);
        const int diameter = h/4;
        const int lead = diameter + h/5;
        const int width = measured.right + lead;
        if (width <= content.right - content.left) {
            const int x = box.left + (w-width)/2;
            const int y = content.top + (h-diameter)/2;
            SetDCBrushColor(dc, ink);
            SelectObject(dc, GetStockObject(NULL_PEN));
            Ellipse(dc, x, y, x+diameter, y+diameter);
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

} // namespace bloom::start
