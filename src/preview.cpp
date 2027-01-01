#define NOMINMAX
#include "preview.hpp"
#include <d3d11.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <wincrypt.h>
#include <array>
#include <vector>
#include <memory>
#include <cstring>

namespace lumen {
namespace {
using Microsoft::WRL::ComPtr;
struct Area { UINT x,y,w,h; };
constexpr Area areas[]={{22,18,320,205},{20,248,324,48},{20,313,324,48}};
constexpr UINT width=364,height=382;
struct Image {
    ComPtr<ID3D11Texture2D> texture;
    std::vector<BYTE> pixels;
};
struct Renderer {
    HWND owner{}, hwnd{};
    bool warp=false;
    unsigned uploads=0;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<IDXGISwapChain> chain;
    ComPtr<IDXGIAdapter3> adapter;
    ComPtr<ID3D11Texture2D> back;
    ComPtr<ID3D11RenderTargetView> target;
    std::array<std::shared_ptr<Image>,3> slots;
    HRESULT init(D3D_DRIVER_TYPE type) {
        DXGI_SWAP_CHAIN_DESC desc{};
        desc.BufferDesc.Width=width;
        desc.BufferDesc.Height=height;
        desc.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count=1;
        desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.BufferCount=2;
        desc.OutputWindow=hwnd;
        desc.Windowed=TRUE;
        desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        warp=type==D3D_DRIVER_TYPE_WARP;
        HRESULT hr=D3D11CreateDeviceAndSwapChain(nullptr,type,nullptr,0,nullptr,0,
            D3D11_SDK_VERSION,&desc,&chain,&device,nullptr,&context);
        if(FAILED(hr)) return hr;
        ComPtr<IDXGIDevice> dx;
        ComPtr<IDXGIAdapter> base;
        if(SUCCEEDED(device.As(&dx)) && SUCCEEDED(dx->GetAdapter(&base))) {
            base.As(&adapter);
            ComPtr<IDXGIFactory> factory;
            if(SUCCEEDED(base->GetParent(IID_PPV_ARGS(&factory))))
                factory->MakeWindowAssociation(hwnd,DXGI_MWA_NO_ALT_ENTER);
        }
        hr=chain->GetBuffer(0,IID_PPV_ARGS(&back));
        if(FAILED(hr)) return hr;
        return device->CreateRenderTargetView(back.Get(),nullptr,&target);
    }
    void draw() {
        const float bg[]={11/255.f,17/255.f,28/255.f,1.f};
        context->ClearRenderTargetView(target.Get(),bg);
        for(unsigned i=0;i<slots.size();++i) if(slots[i]) {
            auto a=areas[i];
            context->CopySubresourceRegion(back.Get(),0,a.x,a.y,0,slots[i]->texture.Get(),0,nullptr);
        }
    }
    HRESULT present() {
        draw();
        return chain->Present(0,0);
    }
};
std::unique_ptr<Renderer> renderer;
LRESULT CALLBACK previewProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    if(msg==WM_CLOSE) {
        if(renderer) PostMessageW(renderer->owner,previewClosed,0,0);
        return 0;
    }
    if(msg==WM_PAINT) {
        PAINTSTRUCT ps{};
        BeginPaint(hwnd,&ps);
        if(renderer && renderer->hwnd==hwnd) renderer->present();
        EndPaint(hwnd,&ps);
        return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
}

bool Preview::active() const { return bool(renderer); }
HRESULT Preview::open(HWND owner,bool hidden,bool software) {
    if(active()) return S_OK;
    WNDCLASSW cls{};
    cls.hInstance=GetModuleHandleW(nullptr);
    cls.lpfnWndProc=previewProc;
    cls.lpszClassName=L"LumenTexturePreview";
    cls.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
    if(!RegisterClassW(&cls) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)
        return HRESULT_FROM_WIN32(GetLastError());
    const DWORD style=WS_CAPTION|WS_SYSMENU;
    RECT rect{0,0,width,height},parent{};
    AdjustWindowRect(&rect,style,FALSE);
    GetWindowRect(owner,&parent);
    for(auto type:{D3D_DRIVER_TYPE_HARDWARE,D3D_DRIVER_TYPE_WARP}) {
        if(software && type==D3D_DRIVER_TYPE_HARDWARE) continue;
        auto next=std::make_unique<Renderer>();
        next->owner=owner;
        next->hwnd=CreateWindowW(cls.lpszClassName,L"Lumen | Direct3D 11",style,
            parent.left+30,parent.top+80,rect.right-rect.left,rect.bottom-rect.top,
            owner,nullptr,cls.hInstance,nullptr);
        if(!next->hwnd) return HRESULT_FROM_WIN32(GetLastError());
        HRESULT hr=next->init(type);
        if(FAILED(hr)) {
            DestroyWindow(next->hwnd);
            if(type==D3D_DRIVER_TYPE_WARP) return hr;
            continue;
        }
        renderer=std::move(next);
        if(!hidden) ShowWindow(renderer->hwnd,SW_SHOWNOACTIVATE);
        hr=renderer->present();
        if(FAILED(hr)) close();
        return hr;
    }
    return E_FAIL;
}
void Preview::close() {
    if(!active()) return;
    HWND hwnd=renderer->hwnd;
    renderer.reset();
    DestroyWindow(hwnd);
}
HRESULT Preview::update(unsigned slot,std::wstring_view encoded) {
    if(!active() || slot>=renderer->slots.size()) return E_INVALIDARG;
    auto& r=*renderer;
    auto& current=r.slots[slot];
    if(encoded.empty()) {
        current.reset();
        return r.present();
    }
    const auto area=areas[slot];
    const DWORD bytes=area.w*area.h*4;
    if(encoded.size()!=4*((bytes+2)/3)) return E_INVALIDARG;
    std::vector<BYTE> pixels(bytes);
    DWORD actual=bytes;
    if(!CryptStringToBinaryW(encoded.data(),DWORD(encoded.size()),CRYPT_STRING_BASE64,
                            pixels.data(),&actual,nullptr,nullptr) || actual!=bytes) return E_INVALIDARG;
    // At most three active slots. Share exact RGBA matches, no historical entries.
    for(unsigned i=0;i<r.slots.size();++i) {
        const auto& other=r.slots[i];
        if(other && areas[i].w==area.w && areas[i].h==area.h && other->pixels==pixels) {
            if(other==current) return S_OK;
            current=other;
            return r.present();
        }
    }
    auto image=std::make_shared<Image>();
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=area.w;desc.Height=area.h;
    desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.Usage=D3D11_USAGE_IMMUTABLE;
    desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA data{pixels.data(),area.w*4,0};
    HRESULT hr=r.device->CreateTexture2D(&desc,&data,&image->texture);
    if(FAILED(hr)) return hr;
    image->pixels=std::move(pixels);
    current=std::move(image);
    ++r.uploads;
    return r.present();
}
GpuInfo Preview::stats() const {
    GpuInfo info;
    if(!active()) return info;
    const auto& r=*renderer;
    info.warp=r.warp;
    info.uploads=r.uploads;
    for(unsigned i=0;i<r.slots.size();++i) if(r.slots[i]) {
        ++info.slots;
        bool first=true;
        for(unsigned j=0;j<i;++j) if(r.slots[j]==r.slots[i]) first=false;
        if(first) {
            ++info.textures;
            info.bytes+=unsigned(r.slots[i]->pixels.size());
        }
    }
    DXGI_QUERY_VIDEO_MEMORY_INFO local{},nonlocal{};
    if(!info.warp && r.adapter &&
        SUCCEEDED(r.adapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&local)) &&
        SUCCEEDED(r.adapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL,&nonlocal))) {
        info.local=local.CurrentUsage;
        info.nonlocal=nonlocal.CurrentUsage;
        info.measured=true;
    }
    return info;
}

// Integration test only: read the actual composed back buffer before Present.
bool Preview::verifyPixels() const {
    if(!active()) return false;
    auto& r=*renderer;
    r.draw();
    D3D11_TEXTURE2D_DESC desc{};
    r.back->GetDesc(&desc);
    desc.Usage=D3D11_USAGE_STAGING;
    desc.BindFlags=desc.MiscFlags=0;
    desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staging;
    if(FAILED(r.device->CreateTexture2D(&desc,nullptr,&staging))) return false;
    r.context->CopyResource(staging.Get(),r.back.Get());
    D3D11_MAPPED_SUBRESOURCE map{};
    if(FAILED(r.context->Map(staging.Get(),0,D3D11_MAP_READ,0,&map))) return false;
    bool ok=true;
    for(unsigned i=0;i<r.slots.size();++i) {
        if(!r.slots[i]) {ok=false;break;}
        const auto a=areas[i];
        const BYTE* src=r.slots[i]->pixels.data();
        bool content=false;
        for(UINT y=0;y<a.h;++y) {
            auto row=static_cast<BYTE*>(map.pData)+(a.y+y)*map.RowPitch+a.x*4;
            if(std::memcmp(row,src+y*a.w*4,a.w*4)) ok=false;
            for(UINT x=0;x<a.w;++x) if(row[x*4+1]>140) content=true;
        }
        ok=ok && content;
    }
    r.context->Unmap(staging.Get(),0);
    return ok;
}
}
