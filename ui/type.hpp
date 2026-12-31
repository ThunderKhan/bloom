#pragma once
#include <windows.h>

namespace bloom::ui {
inline constexpr COLORREF ink=RGB(36,31,47), secondary=RGB(91,86,104);
inline constexpr COLORREF accent=RGB(185,24,72), focus=RGB(76,47,83);
inline constexpr COLORREF border=RGB(133,127,138), error=RGB(153,43,21);
inline constexpr int bodySize=14, sectionSize=16, titleSize=22;

inline HFONT face(HWND window,int size,int weight=FW_NORMAL,const wchar_t* family=L"Segoe UI") {
    return CreateFontW(-MulDiv(size,GetDpiForWindow(window),96),0,0,0,weight,
        FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,family);
}

// Keep resource dialog units independent of the display type scale.
inline void setBody(HWND dialog, HFONT font) {
    if (!font) return;
    for (HWND child=GetWindow(dialog,GW_CHILD); child; child=GetWindow(child,GW_HWNDNEXT))
        SendMessageW(child,WM_SETFONT,WPARAM(font),FALSE);
}
}
