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
#include <atomic>
#include <string_view>

namespace {
using Microsoft::WRL::ComPtr;
using lumen::SourceState;
ComPtr<ID3D11Device> device;
ComPtr<ID3D11DeviceContext> context;
bool inputTest=false;
std::atomic<int> presses{},releases{},wheelDelta{},unexpected{};

LRESULT CALLBACK paint(HWND window,UINT msg,WPARAM wp,LPARAM lp) {
    if(msg==WM_APP+2) {
        return CreateWindowExW(0,L"LumenCaptureTest",L"Input target",WS_CHILD|WS_VISIBLE,
            96,32,32,32,window,nullptr,GetModuleHandleW(nullptr),nullptr)!=nullptr;
    }
    if(msg==WM_LBUTTONDOWN || msg==WM_LBUTTONUP || msg==WM_MOUSEWHEEL) {
        if(!GetParent(window)) ++unexpected;
        if(msg==WM_MOUSEWHEEL) {
            POINT screen{16,16};
            ClientToScreen(window,&screen);
            if(lp!=MAKELPARAM(screen.x,screen.y)) ++unexpected;
            wheelDelta+=GET_WHEEL_DELTA_WPARAM(wp);
        } else {
            if(lp!=MAKELPARAM(16,16)) ++unexpected;
            if(msg==WM_LBUTTONDOWN) ++presses;
            else ++releases;
        }
        return 0;
    }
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

struct TestForeground {
    static inline HWND currentWindow{};
    static HWND current() { return currentWindow; }
    static void request(HWND window) { currentWindow=window; }
};

bool checkInput(HWND a,lumen::WindowCapture& left,lumen::WindowCapture& right) {
    using enum xoros::PointerKind;
    const xoros::PointerAction tap{click,0,{.5f,.5f}};
    const xoros::PointerAction activate{focus,0,{.5f,.5f}};
    if(!SendMessageW(a,WM_APP+2,0,0) || left.dispatch(activate) || right.dispatch(tap)) return false;
    left.enableInput(true);
    if(left.dispatch(tap)) return false;
    const bool native=left.dispatch(activate);
    if(!native && (left.inputState()!=lumen::InputState::needsFocus || left.dispatch(tap))) return false;
    if(presses || releases || wheelDelta) return false;
    // A background CI process may not own the foreground. In that case
    // exercise the identical routing logic on our own fixture with a test
    // focus provider. Neither the host nor the capture session uses it.
    DWORD pid=0;
    const DWORD thread=GetWindowThreadProcessId(a,&pid);
    if(pid!=GetCurrentProcessId()) return false;
    lumen::WindowInputRouter<TestForeground> fixture(a,pid,thread);
    fixture.enable(true);
    if(native) std::puts("Windows granted foreground focus");
    else std::puts("Windows denied focus, no input forwarded. Testing with simulated focus on our own fixture");
    auto send=[&](xoros::PointerAction event) {
        return native?left.dispatch(event):fixture.dispatch(event,224,96);
    };
    if(send({click,0,{1,.5f}}) || !send(activate) || !send(tap) ||
       !send({wheel,0,{.5f,.5f},-2})) return false;
    const auto start=GetTickCount64();
    while(!wheelDelta && GetTickCount64()-start<1000) Sleep(5);
    left.enableInput(false);
    fixture.enable(false);
    if(send(tap) || send(activate) || left.dispatch(tap)) return false;
    std::printf("Button down/up: %d/%d, wheel: %d, unexpected messages: %d\n",
        int(presses),int(releases),int(wheelDelta),int(unexpected));
    return presses==1 && releases==1 && wheelDelta==-2*WHEEL_DELTA && !unexpected;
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
    left.enableInput(true);
    if(left.inputState()!=lumen::InputState::enabled) return 12;
    SendMessageW(a,WM_APP+1,1,0);
    if(!waitFor(left,SourceState::minimized) || left.image()) return 10;
    SendMessageW(a,WM_APP+1,0,0);
    color(a,RGB(0,0,255),224);
    if(!waitFor(left,SourceState::live,0,224)) return 11;
    if(left.inputState()!=lumen::InputState::off) return 13;
    if(inputTest && !checkInput(a,left,right)) return 14;
    std::puts("Releasing first source");
    left.stop();
    if(left.active() || left.image() || !IsWindow(a)) return 6;
    std::puts("Refreshing second source");
    color(b,RGB(0,255,0),160);
    if(!waitFor(right,SourceState::live,1)) return 7;
    std::puts("Closing second source");
    PostMessageW(b,WM_CLOSE,0,0);
    if(!waitFor(right,SourceState::closed) || right.image()) return 8;
    std::puts("Two-window capture, live updates, resize, minimize, restore, release and source closure passed");
    return 0;
}
}
int main(int argc,char** argv) {
    inputTest=argc==2 && std::string_view(argv[1])=="--input";
    SetProcessDPIAware();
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
