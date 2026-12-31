#pragma once
#include "engine.hpp"
#include "setup.hpp"

namespace bloom::record {
struct Input {
    start::Selection selection;
    display::Item item{nullptr};
    HMONITOR monitor{};
    RECT bounds{};
    std::wstring camera, mic, mix;
    std::filesystem::path folder;
};

struct Readback {
    winrt::com_ptr<ID3D11Texture2D> staging;
    winrt::com_ptr<ID3D11DeviceContext> ctx;
    Picture operator()(display::dx::Direct3D11::IDirect3DSurface surface) {
        auto bridge=surface.as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
        winrt::com_ptr<ID3D11Texture2D> tex;
        winrt::check_hresult(bridge->GetInterface(IID_PPV_ARGS(tex.put())));
        D3D11_TEXTURE2D_DESC d{};
        tex->GetDesc(&d);
        need(d.Format==DXGI_FORMAT_B8G8R8A8_UNORM,Fault::Unsupported);
        if (!staging) {
            winrt::com_ptr<ID3D11Device> device;
            tex->GetDevice(device.put());
            device->GetImmediateContext(ctx.put());
            d.Usage=D3D11_USAGE_STAGING;
            d.BindFlags=d.MiscFlags=0;
            d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
            winrt::check_hresult(device->CreateTexture2D(&d,nullptr,staging.put()));
        }
        ctx->CopyResource(staging.get(),tex.get());
        D3D11_MAPPED_SUBRESOURCE map{};
        winrt::check_hresult(ctx->Map(staging.get(),0,D3D11_MAP_READ,0,&map));
        struct Release {
            Readback& self;
            ~Release(){ self.ctx->Unmap(self.staging.get(),0); }
        } release{*this};
        return convert(static_cast<BYTE*>(map.pData),int(map.RowPitch),int(d.Width),int(d.Height),false);
    }
};

// Preserve actionable adapter results across the recorder boundary.
inline Fault captureFault(display::Result r) {
    using R=display::Result;
    switch (r) {
    case R::permission: return Fault::Permission;
    case R::resolution: case R::color: case R::unsupported: return Fault::Unsupported;
    case R::overload: return Fault::Overload;
    default: return Fault::DeviceLost;
    }
}
inline Fault captureFault(camera::Result r) {
    using R=camera::Result;
    switch (r) {
    case R::permission: return Fault::Permission;
    case R::unsupported: return Fault::Unsupported;
    case R::overload: return Fault::Overload;
    default: return Fault::DeviceLost;
    }
}
inline Fault captureFault(audio::Status r) {
    using R=audio::Status;
    switch (r) {
    case R::ok: return Fault::None;
    case R::permission: return Fault::Permission;
    case R::unsupported: return Fault::Unsupported;
    case R::overflow: return Fault::Overload;
    default: return Fault::DeviceLost;
    }
}

struct Interval {
    const Input& in;
    Time origin{},offset{};
    Video video[2];
    Pcm pcm[2];
    std::atomic<Fault> failed{Fault::None};
    audio::Capture<> audioInput;
    std::jthread screen, cameraWorker;
    Interval(const Input& input,Time activeOffset):in(input),offset(activeOffset) {
        pcm[0].first=pcm[1].first=tick(offset,48000);
    }
    void fail(Fault reason) {
        Fault expected=Fault::None;
        failed.compare_exchange_strong(expected,reason);
    }
    void open() {
        screen=std::jthread([this](std::stop_token stop){
            try {
                winrt::init_apartment();
                Readback read;
                auto r=display::run(in.item,in.monitor,stop,[&](auto surface,Time time){
                    try { video[0].push(time/10,read(surface)); }
                    catch (Fault f) {
                        if (!stop.stop_requested()) fail(f);
                        return false;
                    }
                    return true;
                });
                if (!stop.stop_requested()) fail(captureFault(r));
            } catch (...) { fail(Fault::DeviceLost); }
        });
        if (in.selection.camera) cameraWorker=std::jthread([this](std::stop_token stop){
            try {
                winrt::init_apartment();
                auto r=camera::run(true,in.camera,stop,now,[&](camera::Mode m,IMFSample* s,Time t){
                    auto bgra=copyCamera(m,s);
                    if (bgra.empty()) {
                        if (!stop.stop_requested()) fail(Fault::DeviceLost);
                        return false;
                    }
                    try { video[1].push(t,convert(bgra.data(),m.width*4,m.width,m.height,true)); }
                    catch (Fault f) {
                        if (!stop.stop_requested()) fail(f);
                        return false;
                    }
                    return true;
                });
                if (!stop.stop_requested()) fail(captureFault(r));
            } catch (...) { fail(Fault::DeviceLost); }
        });
    }
    bool primed() {
        std::scoped_lock lock(video[0].guard,video[1].guard);
        return video[0].last>=0 && (!in.selection.camera || video[1].last>=0);
    }
    void armAudio() {
        origin=now()+500000;
        for(auto& v:video) v.arm(origin,offset);
        auto r=audioInput.start(in.selection.mic?&in.mic:nullptr,
                                in.selection.mix?&in.mix:nullptr,{origin,offset});
        need(r==audio::Status::ok,captureFault(r));
        need(now()<origin,Fault::Overload);
    }
    void check() const { if(auto f=failed.load(); f!=Fault::None) throw f; }
    void poll(Time stop=INT64_MAX) {
        check();
        auto sink=[&](audio::Track t,Time i,const int16_t* p,unsigned channels){
            return pcm[t==audio::Track::mix].add(i,p,channels);
        };
        auto r=audioInput.poll(sink,stop);
        need(r==audio::Status::ok,captureFault(r));
    }
    // Wait for the endpoint packet spanning the fixed stop instant. Never pass
    // samples from a later packet to the writer or fabricate missing coverage.
    bool covered(Time end) const {
        const Time target=tick(end,48000);
        for (int i=0;i<2;++i) {
            if (!(i?in.selection.mix:in.selection.mic)) continue;
            if (pcm[i].first+Time(pcm[i].queue.size())<target) return false;
        }
        return true;
    }
    void drain(Time wall,Time end) {
        // Allow one endpoint period plus scheduling slack. Pass the cutoff
        // to the resampler before it consumes the straddling packet.
        if (!covered(end)) {
            Sleep(40);
            poll(wall);
        } else audioInput.close();
        need(covered(end),Fault::DeviceLost);
    }
    void close() {
        screen.request_stop(); cameraWorker.request_stop();
        audioInput.close();
        if (screen.joinable()) screen.join();
        if (cameraWorker.joinable()) cameraWorker.join();
    }
    void finish(Time wall,Time end) {
        screen.request_stop();
        cameraWorker.request_stop();
        drain(wall,end);
        close();
        // A producer may have reported a fault during the last drain.
        check();
    }
    ~Interval(){ close(); }
};
}
