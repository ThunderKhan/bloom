#pragma once
#include <d3d11.h>
#include <d3dcompiler.h>
#include <winrt/base.h>
#include <array>
#include <vector>

namespace bloom::render {
using winrt::com_ptr;
using winrt::check_hresult;
using Bytes = std::vector<BYTE>;

// NV12 inputs are limited-range Rec.709. Both outputs consume the same full-range RGBA8.
constexpr char program[] = R"shader(
Texture2D<float> screenY : register(t0);
Texture2D<float2> screenUV : register(t1);
Texture2D<float> cameraY : register(t2);
Texture2D<float2> cameraUV : register(t3);
RWTexture2D<unorm float4> target : register(u0);
cbuffer Plan { float4 rects[6]; float4 crop; float4 blend; };

float3 sample709(bool camera, float2 uv) {
    int2 size = camera ? int2(1280,720) : int2(1920,1080);
    int2 p = clamp(int2(uv * size), int2(0,0), size - 1);
    float y = camera ? cameraY[p] : screenY[p];
    float2 c = camera ? cameraUV[p/2] : screenUV[p/2];
    y = (y*255-16)/219;
    c = (c*255-128)/224;
    return saturate(y + float3(1.5748*c.y,-0.187324*c.x-0.468124*c.y,1.8556*c.x));
}
bool inside(float2 p, float4 r) {
    return all(p >= r.xy) && all(p < r.xy+r.zw);
}
float3 scene(float2 p, int base, bool circle) {
    float4 cam = rects[base+1];
    if (inside(p,cam)) {
        float2 uv = (p-cam.xy)/cam.zw;
        float4 region = rects[base+2];
        if (!circle || dot(uv-.5,uv-.5) <= .25)
            return sample709(true,region.xy+uv*region.zw);
    }
    float4 r = rects[base];
    if (inside(p,r)) return sample709(false,crop.xy+(p-r.xy)/r.zw*crop.zw);
    return 0;
}
[numthreads(8,8,1)]
void main(uint3 id:SV_DispatchThreadID) {
    float2 p = id.xy + .5;
    target[id.xy] = float4(lerp(scene(p,0,blend.y>0),scene(p,3,blend.z>0),blend.x),1);
}
)shader";

class Compositor {
    com_ptr<ID3D11Device> device;
    com_ptr<ID3D11DeviceContext> ctx;
    com_ptr<ID3D11ComputeShader> shader;
    com_ptr<ID3D11Buffer> constants;
    com_ptr<ID3D11Texture2D> output, staging, planes[4];
    com_ptr<ID3D11ShaderResourceView> inputs[4];
    com_ptr<ID3D11UnorderedAccessView> target;
public:
    explicit Compositor(bool software = false) {
        check_hresult(D3D11CreateDevice(nullptr,software ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE,
            nullptr,0,nullptr,0,D3D11_SDK_VERSION,device.put(),nullptr,ctx.put()));
        com_ptr<ID3DBlob> code, errors;
        auto hr = D3DCompile(program,sizeof(program)-1,nullptr,nullptr,nullptr,"main","cs_5_0",
                             0,0,code.put(),errors.put());
        if (FAILED(hr) && errors) fprintf(stderr,"%s",static_cast<char*>(errors->GetBufferPointer()));
        check_hresult(hr);
        check_hresult(device->CreateComputeShader(code->GetBufferPointer(),code->GetBufferSize(),
                                                 nullptr,shader.put()));
        D3D11_BUFFER_DESC b{};
        b.ByteWidth=128;
        b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        check_hresult(device->CreateBuffer(&b,nullptr,constants.put()));
        D3D11_TEXTURE2D_DESC d{};
        d.Width=1920; d.Height=1080;
        d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
        d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
        d.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
        check_hresult(device->CreateTexture2D(&d,nullptr,output.put()));
        check_hresult(device->CreateUnorderedAccessView(output.get(),nullptr,target.put()));
        d.BindFlags=0; d.Usage=D3D11_USAGE_STAGING; d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        check_hresult(device->CreateTexture2D(&d,nullptr,staging.put()));
        d.BindFlags=D3D11_BIND_SHADER_RESOURCE; d.Usage=D3D11_USAGE_DEFAULT; d.CPUAccessFlags=0;
        for (int i=0;i<4;++i) {
            d.Width=(i<2 ? 1920 : 1280) >> (i%2);
            d.Height=(i<2 ? 1080 : 720) >> (i%2);
            d.Format=i%2 ? DXGI_FORMAT_R8G8_UNORM : DXGI_FORMAT_R8_UNORM;
            check_hresult(device->CreateTexture2D(&d,nullptr,planes[i].put()));
            check_hresult(device->CreateShaderResourceView(planes[i].get(),nullptr,inputs[i].put()));
        }
    }
    Bytes compose(const double* plan, const Bytes& screen, const Bytes& camera) {
        float data[32];
        for (int i=0;i<32;++i) data[i]=static_cast<float>(plan[i]);
        ctx->UpdateSubresource(constants.get(),0,nullptr,data,0,0);
        for (int i=0;i<4;++i) {
            const auto& src = i<2 ? screen : camera;
            if (src.empty()) continue;
            UINT width=i<2 ? 1920 : 1280, height=i<2 ? 1080 : 720;
            if (src.size()!=width*height*3/2) throw std::runtime_error("NV12 extent");
            ctx->UpdateSubresource(planes[i].get(),0,nullptr,
                src.data()+(i%2)*width*height,width,0);
        }
        ID3D11ShaderResourceView* views[]{inputs[0].get(),inputs[1].get(),inputs[2].get(),inputs[3].get()};
        auto c=constants.get();
        auto u=target.get();
        ctx->CSSetShader(shader.get(),nullptr,0);
        ctx->CSSetConstantBuffers(0,1,&c);
        ctx->CSSetShaderResources(0,4,views);
        ctx->CSSetUnorderedAccessViews(0,1,&u,nullptr);
        ctx->Dispatch(240,135,1);
        ctx->CopyResource(staging.get(),output.get());
        Bytes rgba(1920*1080*4);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        check_hresult(ctx->Map(staging.get(),0,D3D11_MAP_READ,0,&mapped));
        for (int y=0;y<1080;++y)
            memcpy(rgba.data()+y*7680,static_cast<BYTE*>(mapped.pData)+y*mapped.RowPitch,7680);
        ctx->Unmap(staging.get(),0);
        return rgba;
    }
};
}
