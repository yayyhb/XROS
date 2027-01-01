// Opt-in Windows integration test. Only two new, solid-colour test windows
// created by this process are ever used as sources. No desktop readback.
#define NOMINMAX
#include "../src/capture.hpp"
#include "../src/preview.hpp"
#include <roapi.h>
#include <wrl/client.h>
#include <cstdio>
#include <thread>
#include <future>

namespace {
using Microsoft::WRL::ComPtr;
using lumen::SourceState;
ComPtr<ID3D11Device> device;
ComPtr<ID3D11DeviceContext> context;

LRESULT CALLBACK paint(HWND window,UINT msg,WPARAM wp,LPARAM lp) {
    if(msg==WM_APP+1) {
        ShowWindow(window,wp?SW_SHOWMINNOACTIVE:SW_SHOWNOACTIVATE);
        return 0;
    }
    if(msg==WM_APP) {
        SetWindowLongPtrW(window,GWLP_USERDATA,wp);
        SetWindowPos(window,HWND_BOTTOM,0,0,int(lp),96,SWP_SHOWWINDOW|SWP_NOACTIVATE|SWP_NOMOVE);
        RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
        return 0;
    }
    if(msg!=WM_PAINT) return DefWindowProcW(window,msg,wp,lp);
    PAINTSTRUCT ps{};
    auto dc=BeginPaint(window,&ps);
    auto brush=CreateSolidBrush(COLORREF(GetWindowLongPtrW(window,GWLP_USERDATA)));
    FillRect(dc,&ps.rcPaint,brush);
    DeleteObject(brush);
    EndPaint(window,&ps);
    return 0;
}
void color(HWND window,COLORREF rgb,int width) {
    SendMessageW(window,WM_APP,rgb,width);
}
bool pixel(lumen::WindowCapture& source,int channel,int width) {
    ComPtr<ID3D11Resource> frame;
    source.image()->GetResource(&frame);
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=desc.Height=desc.ArraySize=desc.SampleDesc.Count=desc.MipLevels=1;
    desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.Usage=D3D11_USAGE_STAGING;
    desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staging;
    if(FAILED(device->CreateTexture2D(&desc,nullptr,&staging))) return false;
    D3D11_BOX centre{40,40,0,41,41,1};
    context->CopySubresourceRegion(staging.Get(),0,0,0,0,frame.Get(),0,&centre);
    D3D11_MAPPED_SUBRESOURCE map{};
    if(FAILED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&map))) return false;
    auto bytes=static_cast<BYTE*>(map.pData);
    bool ok=bytes[channel]>200 && bytes[(channel+1)%3]<40 && bytes[(channel+2)%3]<40;
    context->Unmap(staging.Get(),0);
    return ok && source.aspect()==float(width)/96;
}

bool waitFor(lumen::WindowCapture& source,SourceState state,int channel=0,int width=160) {
    const auto start=GetTickCount64();
    while(GetTickCount64()-start<4000) {
        MSG msg{};
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) DispatchMessageW(&msg);
        source.poll(context.Get());
        if(source.state()==state && (state!=SourceState::live || pixel(source,channel,width))) return true;
        if(!source.active()) break;
        Sleep(15);
    }
    std::printf("Expected %d, received %d, aspect %.3f, HRESULT 0x%08lx\n",
        int(state),int(source.state()),source.aspect(),static_cast<unsigned long>(source.lastError()));
    return false;
}

bool checkPreview(HWND a,HWND b) {
    lumen::Preview preview;
    struct Cleanup {
        lumen::Preview& preview;
        ~Cleanup() { preview.close(); }
    } cleanup{preview};
    if(FAILED(preview.open(nullptr,true,false)) || FAILED(preview.layout(true,{})) ||
       FAILED(preview.share(0,a)) || FAILED(preview.share(1,b))) return false;
    const auto start=GetTickCount64();
    while(GetTickCount64()-start<5000) {
        MSG msg{};
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) DispatchMessageW(&msg);
        bool changed;
        if(FAILED(preview.pollSources(changed))) break;
        if(preview.sourceState(0)==SourceState::live && preview.sourceState(1)==SourceState::live &&
           preview.verifyPixels()) {
            if(FAILED(preview.share(0,nullptr)) || preview.sourceState(1)!=SourceState::live) break;
            return SUCCEEDED(preview.layout(false,{})) && !preview.capturing();
        }
        Sleep(15);
    }
    std::printf("Preview states: %d and %d\n",int(preview.sourceState(0)),int(preview.sourceState(1)));
    return false;
}

int test(HWND a,HWND b) {
    lumen::WindowCapture left,right;
    color(a,RGB(255,0,0),160);
    color(b,RGB(0,0,255),160);
    if(!checkPreview(a,b)) return 9;
    std::puts("Direct3D panel readback and release passed");
    for(auto window:{a,b}) {
        auto hr=(window==a?left:right).start(window,device.Get());
        if(FAILED(hr)) {
            std::printf("Capture start failed: 0x%08lx\n",static_cast<unsigned long>(hr));
            return 2;
        }
    }
    if(!waitFor(left,SourceState::live,2) || !waitFor(right,SourceState::live,0)) return 3;
    color(a,RGB(0,255,0),160);
    if(!waitFor(left,SourceState::live,1)) return 4;
    color(a,RGB(255,0,0),224);
    if(!waitFor(left,SourceState::live,2,224)) return 5;
    SendMessageW(a,WM_APP+1,1,0);
    if(!waitFor(left,SourceState::minimized) || left.image()) return 10;
    SendMessageW(a,WM_APP+1,0,0);
    color(a,RGB(0,0,255),224);
    if(!waitFor(left,SourceState::live,0,224)) return 11;
    left.stop();
    if(left.active() || left.image() || !IsWindow(a)) return 6;
    color(b,RGB(0,255,0),160);
    if(!waitFor(right,SourceState::live,1)) return 7;
    SendMessageW(b,WM_CLOSE,0,0);
    if(!waitFor(right,SourceState::closed) || right.image()) return 8;
    std::puts("Two-window capture, live updates, resize, minimize, restore, release and source closure passed");
    return 0;
}
}
int main() {
    std::setvbuf(stdout,nullptr,_IONBF,0);
    if(FAILED(RoInitialize(RO_INIT_SINGLETHREADED))) return 1;
    WNDCLASSW cls{};
    cls.hInstance=GetModuleHandleW(nullptr);
    cls.lpfnWndProc=paint;
    cls.lpszClassName=L"LumenCaptureTest";
    if(!RegisterClassW(&cls) || FAILED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context))) return 1;
    auto make=[&](int x){
        return CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,cls.lpszClassName,L"Lumen test",WS_POPUP,
            x,30,160,96,nullptr,nullptr,cls.hInstance,nullptr);
    };
    std::promise<std::pair<HWND,HWND>> sources;
    auto ready=sources.get_future();
    std::thread app([&]{
        HWND a=make(30),b=make(270);
        sources.set_value({a,b});
        MSG msg{};
        while(GetMessageW(&msg,nullptr,0,0)>0) DispatchMessageW(&msg);
        if(IsWindow(a)) DestroyWindow(a);
        if(IsWindow(b)) DestroyWindow(b);
    });
    auto [a,b]=ready.get();
    int result=a && b?test(a,b):1;
    PostThreadMessageW(GetThreadId(app.native_handle()),WM_QUIT,0,0);
    app.join();
    context.Reset();
    device.Reset();
    RoUninitialize();
    return result;
}
