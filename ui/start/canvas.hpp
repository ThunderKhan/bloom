#pragma once
#include <windows.h>
#include <initializer_list>
#include <d2d1.h>
#include <wrl/client.h>
#pragma comment(lib,"d2d1.lib")

namespace bloom::start {
// Coordinates are device pixels from the native controls. Bind at 96 DPI
// to avoid applying the dialog's scaling a second time.
class Canvas {
    template<class T> using Ptr=Microsoft::WRL::ComPtr<T>;
    Ptr<ID2D1Factory> factory;
    Ptr<ID2D1DCRenderTarget> target;
    Ptr<ID2D1SolidColorBrush> brush;
    Ptr<ID2D1StrokeStyle> round;
    static D2D1_COLOR_F color(COLORREF c) {
        return D2D1::ColorF(GetRValue(c)/255.f,GetGValue(c)/255.f,GetBValue(c)/255.f);
    }
    ID2D1Brush* use(COLORREF c) { brush->SetColor(color(c)); return brush.Get(); }
    void reset() { brush.Reset(); target.Reset(); }
    bool prepare() {
        if(!factory && FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()))) return false;
        if(!round) {
            auto style=D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,
                D2D1_CAP_STYLE_ROUND,D2D1_LINE_JOIN_ROUND);
            if(FAILED(factory->CreateStrokeStyle(style,nullptr,0,round.GetAddressOf()))) return false;
        }
        if(!target) {
            auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),96,96);
            if(FAILED(factory->CreateDCRenderTarget(&props,target.GetAddressOf()))) return false;
            if(FAILED(target->CreateSolidColorBrush(color(0),brush.GetAddressOf()))) { reset(); return false; }
        }
        return true;
    }
public:
    template<class F> bool paint(HDC dc, RECT box, F render) {
        if(!prepare() || FAILED(target->BindDC(dc,&box))) { reset(); return false; }
        target->BeginDraw();
        target->Clear(color(RGB(255,255,255)));
        render(*this);
        if(FAILED(target->EndDraw())) { reset(); return false; }
        return true;
    }
    void rect(float x,float y,float w,float h,float radius,COLORREF fill,COLORREF edge,float stroke) {
        float i=stroke/2;
        auto r=D2D1::RoundedRect(D2D1::RectF(x+i,y+i,x+w-i,y+h-i),radius,radius);
        target->FillRoundedRectangle(r,use(fill));
        if(stroke>0) target->DrawRoundedRectangle(r,use(edge),stroke);
    }
    void ridge(float w,float h,COLORREF c,int y,const POINT (&points)[6]) {
        Ptr<ID2D1PathGeometry> path;
        Ptr<ID2D1GeometrySink> sink;
        if(FAILED(factory->CreatePathGeometry(path.GetAddressOf())) ||
           FAILED(path->Open(sink.GetAddressOf()))) return;
        auto map=[&](POINT p){return D2D1::Point2F(p.x*w/800,p.y*h/450);};
        sink->BeginFigure(map({0,y}),D2D1_FIGURE_BEGIN_FILLED);
        for(int i : {0,3})
            sink->AddBezier(D2D1::BezierSegment(map(points[i]),map(points[i+1]),map(points[i+2])));
        sink->AddLine(D2D1::Point2F(w,h));
        sink->AddLine(D2D1::Point2F(0,h));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        if(SUCCEEDED(sink->Close())) target->FillGeometry(path.Get(),use(c));
    }
    void circle(float x,float y,float radius,COLORREF c) {
        target->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x,y),radius,radius),use(c));
    }
    void line(float x,float y,float u,float v,COLORREF c,float width) {
        target->DrawLine(D2D1::Point2F(x,y),D2D1::Point2F(u,v),use(c),width,round.Get());
    }
};
}
