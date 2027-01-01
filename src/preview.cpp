#define NOMINMAX
#include "preview.hpp"
#include "xr_session.hpp"
#include <d3d11.h>
#include <windowsx.h>
#include <d3dcompiler.h>
#include <cmath>
#include <chrono>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <wincrypt.h>
#include <array>
#include <algorithm>
#include <vector>
#include <memory>
#include <cstring>

namespace lumen {
namespace {
using Microsoft::WRL::ComPtr;
struct Area { UINT x,y,w,h; };
constexpr Area areas[]={{22,18,320,205},{20,248,324,48},{20,313,324,48}};
constexpr UINT width=364,height=382;
static_assert(signBytes==areas[0].w*areas[0].h*4 && barBytes==areas[1].w*areas[1].h*4 &&
              barBytes==areas[2].w*areas[2].h*4);
using Clock=std::chrono::steady_clock;
constexpr UINT_PTR animationTimer=17;
// Full-screen triangle clipped to the sign's viewport. Fractional viewport
// coordinates and linear sampling keep a five-pixel movement smooth.
constexpr char shader[]=R"(
struct Vertex { float4 position:SV_POSITION; float2 uv:TEXCOORD; };
Vertex vs(uint id:SV_VertexID) {
    Vertex v;
    v.uv=float2((id<<1)&2,id&2);
    v.position=float4(v.uv*float2(2,-2)+float2(-1,1),0,1);
    return v;
}
Texture2D image:register(t0);
SamplerState linearClamp:register(s0);
float4 ps(Vertex v):SV_TARGET { return image.Sample(linearClamp,v.uv); }
cbuffer Layout : register(b0) { float4 corners[4]; float4 accent; float4 outputFlags; float4 pointers; };
Vertex panelVS(uint id:SV_VertexID) {
    Vertex v;
    v.position=corners[id];
    v.uv=float2(id&1,id>>1);
    return v;
}
float4 panelColor(Vertex v) {
    float2 uv=v.uv;
    float2 edge=min(uv,1-uv);
    if(outputFlags.y>0) {
        float2 metric=float2(1.777778,1);
        float d=min(length((uv-pointers.xy)*metric),length((uv-pointers.zw)*metric));
        if(d<.024) return d<.016 ? float4(1,1,1,1) : float4(.04,.06,.10,1);
    }
    if(min(edge.x*1.777778,edge.y)<.022) return accent;
    if(outputFlags.y>0 && outputFlags.y<2 && edge.x<=.10) {
        // Diagonal corner marks resize. Side handles rotate about the vertical axis.
        if(edge.y<=.16 && abs(edge.x*1.777778+edge.y-.18)<.014) return accent;
        if(abs(uv.y-.5)<=.12 && abs(edge.x-.05)<.009) return accent;
    }
    if(outputFlags.z!=0) {
        float4 matte=float4(.035,.055,.085,1);
        if(outputFlags.z<0) return matte;
        // Fit inside the frame, preserving window aspect and all four edges.
        float2 coord=(uv-.5)/outputFlags.zw+.5;
        if(any(coord<0) || any(coord>1)) return matte;
        return float4(image.SampleLevel(linearClamp,coord,0).rgb,1);
    }
    if(uv.y<.19) return float4(.14,.21,.30,1);
    float2 bar=(uv-float2(.06,.384))/float2(.88,.232);
    if(all(bar>=0) && all(bar<=1)) return image.SampleLevel(linearClamp,bar,0);
    return float4(.075,.115,.169,1);
}
float4 panelPS(Vertex v):SV_TARGET {
    float4 color=panelColor(v);
    if(outputFlags.x>0) color.rgb=pow(max(color.rgb,0),2.2);
    return color;
}
)";
struct Image {
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11ShaderResourceView> resource;
    std::vector<BYTE> pixels;
};
struct Renderer {
    HWND owner{}, hwnd{};
    bool warp=false;
    unsigned uploads=0,sharedUploads=0,frames=0;
    int rate=0;
    unsigned phase=0;
    float offset=0;
    Clock::time_point started;
    ComPtr<ID3D11VertexShader> vertex;
    ComPtr<ID3D11PixelShader> pixel;
    ComPtr<ID3D11SamplerState> sampler;
    bool spatial=false;
    xoros::Workspace workspace;
    xoros::Gestures gestures;
    bool sampled=false,committed=false;
    struct Layout {xoros::Surface::Clip corners[4];float accent[4],outputFlags[4],pointers[4];};
    ComPtr<ID3D11Buffer> layout;
    ComPtr<ID3D11VertexShader> panelVS;
    ComPtr<ID3D11PixelShader> panelPS;
    ComPtr<ID3D11DepthStencilView> depth;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<IDXGISwapChain> chain;
    ComPtr<IDXGIAdapter3> adapter;
    ComPtr<ID3D11Texture2D> back;
    ComPtr<ID3D11RenderTargetView> target;
    std::array<std::shared_ptr<Image>,3> slots;
    WindowCapture sources[2];
    bool inputChanged=false;
    xoros::PointerGesture mouse;
    bool enlarged=false;
    UINT displayWidth=width,displayHeight=height;
    bool capturing() const { return sources[0].active() || sources[1].active(); }
    bool visible(int i) const { return sources[i].active() || bool(slots[i+1]); }
    std::unique_ptr<StereoSession> xr;
    HRESULT init(D3D_DRIVER_TYPE type,IDXGIAdapter* preferred) {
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
        HRESULT hr=D3D11CreateDeviceAndSwapChain(preferred,preferred?D3D_DRIVER_TYPE_UNKNOWN:type,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,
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
        ComPtr<ID3DBlob> vs,ps;
        hr=D3DCompile(shader,sizeof(shader)-1,nullptr,nullptr,nullptr,"vs","vs_4_0",0,0,&vs,nullptr);
        if(FAILED(hr)) return hr;
        hr=D3DCompile(shader,sizeof(shader)-1,nullptr,nullptr,nullptr,"ps","ps_4_0",0,0,&ps,nullptr);
        if(FAILED(hr)) return hr;
        hr=device->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,&vertex);
        if(FAILED(hr)) return hr;
        hr=device->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,&pixel);
        if(FAILED(hr)) return hr;
        D3D11_SAMPLER_DESC s{};
        s.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
        s.ComparisonFunc=D3D11_COMPARISON_NEVER;
        hr=device->CreateSamplerState(&s,&sampler);
        if(FAILED(hr)) return hr;
        ComPtr<ID3DBlob> vsPanel,psPanel;
        hr=D3DCompile(shader,sizeof(shader)-1,nullptr,nullptr,nullptr,"panelVS","vs_4_0",0,0,&vsPanel,nullptr);
        if(FAILED(hr)) return hr;
        hr=D3DCompile(shader,sizeof(shader)-1,nullptr,nullptr,nullptr,"panelPS","ps_4_0",0,0,&psPanel,nullptr);
        if(FAILED(hr)) return hr;
        hr=device->CreateVertexShader(vsPanel->GetBufferPointer(),vsPanel->GetBufferSize(),nullptr,&panelVS);
        if(FAILED(hr)) return hr;
        hr=device->CreatePixelShader(psPanel->GetBufferPointer(),psPanel->GetBufferSize(),nullptr,&panelPS);
        if(FAILED(hr)) return hr;
        D3D11_BUFFER_DESC cb{};
        cb.ByteWidth=sizeof(Layout);
        cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        hr=device->CreateBuffer(&cb,nullptr,&layout);
        if(FAILED(hr)) return hr;
        return createTargets();
    }
    HRESULT createTargets() {
        HRESULT hr=chain->GetBuffer(0,IID_PPV_ARGS(&back));
        if(FAILED(hr)) return hr;
        hr=device->CreateRenderTargetView(back.Get(),nullptr,&target);
        if(FAILED(hr)) return hr;
        D3D11_TEXTURE2D_DESC z{};
        z.Width=displayWidth;z.Height=displayHeight;
        z.ArraySize=z.MipLevels=z.SampleDesc.Count=1;
        z.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;
        z.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        ComPtr<ID3D11Texture2D> texture;
        hr=device->CreateTexture2D(&z,nullptr,&texture);
        if(FAILED(hr)) return hr;
        return device->CreateDepthStencilView(texture.Get(),nullptr,&depth);
    }
    HRESULT fitPreview() {
        if(enlarged==capturing()) return S_OK;
        enlarged=capturing();
        RECT area{};
        SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
        const auto half=std::clamp<LONG>(std::min((area.right-area.left-80)/2,area.bottom-area.top-120),180,540);
        displayWidth=enlarged?2*half:width;
        displayHeight=enlarged?half:height;
        target.Reset();
        back.Reset();
        depth.Reset();
        HRESULT hr=chain->ResizeBuffers(0,displayWidth,displayHeight,DXGI_FORMAT_UNKNOWN,0);
        if(FAILED(hr) || FAILED(hr=createTargets())) return hr;
        RECT rect{0,0,LONG(displayWidth),LONG(displayHeight)};
        AdjustWindowRect(&rect,DWORD(GetWindowLongPtrW(hwnd,GWL_STYLE)),FALSE);
        SetWindowTextW(hwnd,enlarged?L"Lumen | Live  -  Esc beendet Vorschau und Freigaben":L"Lumen | Direct3D 11");
        SetWindowPos(hwnd,nullptr,0,0,rect.right-rect.left,rect.bottom-rect.top,
                     SWP_NOZORDER|SWP_NOMOVE|SWP_NOACTIVATE);
        return S_OK;
    }
    unsigned visibleMask() const { return (visible(0)?1u:0u)|(visible(1)?2u:0u); }
    void cancelInput() {
        gestures.cancel();
        mouse.cancel();
    }
    xoros::InputTargets targets() const {
        xoros::InputTargets result;
        result.millis=GetTickCount64();
        for(int i=0;i<2;++i) {
            auto mode=sources[i].inputState();
            if(mode==InputState::off) continue;
            result.enabled|=1u<<i;
            result.area[i]=xoros::ImageArea::fit(sources[i].aspect());
            if(mode==InputState::focused && workspace.focused()==i) result.focused=i;
        }
        return result;
    }
    bool dispatch(const xoros::PointerAction& action) {
        if(action.kind==xoros::PointerKind::none || action.slot<0 || action.slot>1) return false;
        if(action.kind!=xoros::PointerKind::focus && targets().focused!=action.slot) return false;
        inputChanged=true;
        if(!sources[action.slot].dispatch(action)) {
            cancelInput();
            return false;
        }
        if(action.kind!=xoros::PointerKind::focus) return false;
        sources[1-action.slot].blur();
        return workspace.setPose(action.slot,workspace.view(action.slot));
    }
    void mouseInput(UINT msg,WPARAM wp,LPARAM lp) {
        const auto policy=targets();
        POINT point{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        if(msg==WM_MOUSEWHEEL && !ScreenToClient(hwnd,&point)) return;
        xoros::Point uv{},image{};
        int i=xoros::Gestures::monitorPick(workspace,visibleMask(),
            {(point.x+.5f)/displayWidth,(point.y+.5f)/displayHeight},uv);
        if(!policy.allows(i) || !policy.area[i].map(uv,image)) {
            mouse.cancel();
            return;
        }
        if(msg==WM_LBUTTONDOWN) {
            gestures.cancel();
            mouse.begin(i,image,policy);
        } else if(msg==WM_LBUTTONUP && mouse.active()) {
            if(dispatch(mouse.move(i,image,true,policy))) PostMessageW(owner,previewFocused,i,0);
        } else if(msg==WM_MOUSEWHEEL && policy.focused==i) {
            const int steps=std::clamp(GET_WHEEL_DELTA_WPARAM(wp)/WHEEL_DELTA,-3,3);
            if(steps) dispatch({xoros::PointerKind::wheel,i,image,steps});
        }
    }
    static void input(void* renderer,const xoros::HandFrame& frame) {
        auto& r=*static_cast<Renderer*>(renderer);
        r.sampled=true;
        r.committed=r.gestures.update(r.workspace,frame,r.visibleMask(),r.targets());
    }
    static void drawEye(void* renderer,const xoros::Eye& eye,ID3D11RenderTargetView* color,
                        ID3D11DepthStencilView* z,D3D11_VIEWPORT viewport,bool srgb,bool opaque) {
        auto& r=*static_cast<Renderer*>(renderer);
        const float bg[]={.004f,.007f,.012f,1},transparent[]={0,0,0,0};
        r.context->ClearRenderTargetView(color,opaque?bg:transparent);
        r.drawPanels(viewport,color,z,&eye,srgb);
    }
    void drawPanels(D3D11_VIEWPORT viewport,ID3D11RenderTargetView* color,
                    ID3D11DepthStencilView* z,const xoros::Eye* eye=nullptr,bool srgb=false) {
        context->RSSetViewports(1,&viewport);
        context->ClearDepthStencilView(z,D3D11_CLEAR_DEPTH,1,0);
        context->OMSetRenderTargets(1,&color,z);
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        context->VSSetShader(panelVS.Get(),nullptr,0);
        context->PSSetShader(panelPS.Get(),nullptr,0);
        context->VSSetConstantBuffers(0,1,layout.GetAddressOf());
        context->PSSetConstantBuffers(0,1,layout.GetAddressOf());
        context->PSSetSamplers(0,1,sampler.GetAddressOf());
        for(int i:{workspace.focused(),1-workspace.focused()}) {
            if(!visible(i)) continue;
            auto& source=sources[i];
            auto* resource=source.active()?source.image():slots[i+1]->resource.Get();
            const bool showHands=eye && sampled;
            const auto pose=showHands?gestures.view(workspace,i):workspace.view(i);
            Layout data{};
            for(int j=0;j<4;++j)
                data.corners[j]=eye?eye->project(pose.worldCorner(j)):pose.corner(j,workspace.camera());
            data.outputFlags[0]=srgb?1.f:0.f;
            const auto mode=source.inputState();
            if(source.active()) {
                const auto area=xoros::ImageArea::fit(source.aspect());
                data.outputFlags[2]=resource?area.width:-1.f;
                data.outputFlags[3]=area.height;
            }
            if(showHands && (gestures.hovered(i) || gestures.grabbed()==i)) {
                data.outputFlags[1]=mode==InputState::off?1.f:2.f;
                for(int hand=0;hand<2;++hand) {
                    const auto point=gestures.pointer(i,hand);
                    data.pointers[2*hand]=point.x;
                    data.pointers[2*hand+1]=point.y;
                }
            }
            data.accent[0]=i?.65f:.46f;
            data.accent[1]=i?.57f:.96f;
            data.accent[2]=i?1.f:.82f;
            data.accent[3]=1;
            if(mode!=InputState::off) {
                const bool focused=mode==InputState::focused && workspace.focused()==i;
                data.accent[0]=focused?.18f:1.f;
                const bool blocked=mode==InputState::blocked || mode==InputState::needsFocus;
                data.accent[1]=blocked?.28f:focused?1.f:.74f;
                data.accent[2]=focused?.35f:.12f;
            } else if(showHands && gestures.grabbed()==i) {
                data.accent[0]=gestures.twoHands()?.2f:1.f;
                data.accent[1]=.78f;
                data.accent[2]=gestures.twoHands()?1.f:.22f;
            } else if(showHands && gestures.hovered(i)) {
                data.accent[0]=data.accent[1]=data.accent[2]=1;
            }
            context->UpdateSubresource(layout.Get(),0,nullptr,&data,0,0);
            context->PSSetShaderResources(0,1,&resource);
            context->Draw(4,0);
        }
        ID3D11ShaderResourceView* empty=nullptr;
        context->PSSetShaderResources(0,1,&empty);
        context->OMSetRenderTargets(0,nullptr,nullptr);
    }
    void drawSign() {
        const auto a=areas[0];
        D3D11_VIEWPORT viewport{float(a.x),float(a.y)-offset,float(a.w),float(a.h),0,1};
        context->RSSetViewports(1,&viewport);
        context->OMSetRenderTargets(1,target.GetAddressOf(),nullptr);
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context->VSSetShader(vertex.Get(),nullptr,0);
        context->PSSetShader(pixel.Get(),nullptr,0);
        context->PSSetSamplers(0,1,sampler.GetAddressOf());
        context->PSSetShaderResources(0,1,slots[0]->resource.GetAddressOf());
        context->Draw(3,0);
        ID3D11ShaderResourceView* empty=nullptr;
        context->PSSetShaderResources(0,1,&empty);
        context->OMSetRenderTargets(0,nullptr,nullptr);
    }
    void draw() {
        const float bg[]={11/255.f,17/255.f,28/255.f,1.f};
        context->ClearRenderTargetView(target.Get(),bg);
        if(enlarged) {
            drawPanels({0,0,float(displayWidth),float(displayHeight),0,1},target.Get(),depth.Get());
            return;
        }
        for(unsigned i=0;i<slots.size();++i) if(slots[i]) {
            if(spatial && i>0) continue;
            if(i==0 && offset>0) {drawSign();continue;}
            auto a=areas[i];
            context->CopySubresourceRegion(back.Get(),0,a.x,a.y,0,slots[i]->texture.Get(),0,nullptr);
        }
        if(spatial) drawPanels({22,222,320,160,0,1},target.Get(),depth.Get());
    }
    HRESULT present() {
        if(auto hr=fitPreview();FAILED(hr)) return hr;
        const double elapsed=std::chrono::duration<double,std::milli>(Clock::now()-started).count();
        offset=float(2.5*(1-std::cos((phase+elapsed*rate/100.)*6.283185307179586/3200.)));
        draw();
        ++frames;
        return chain->Present(0,0);
    }
};
std::unique_ptr<Renderer> renderer;
LRESULT CALLBACK previewProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    if(renderer && renderer->hwnd==hwnd && renderer->enlarged) {
        if(msg==WM_MOUSEACTIVATE && LOWORD(lp)==HTCLIENT && renderer->targets().enabled)
            return MA_NOACTIVATE;
        if(msg==WM_LBUTTONDOWN || msg==WM_LBUTTONUP || msg==WM_MOUSEWHEEL) {
            renderer->mouseInput(msg,wp,lp);
            if(msg==WM_LBUTTONDOWN && renderer->mouse.active()) SetCapture(hwnd);
            if(msg==WM_LBUTTONUP && GetCapture()==hwnd) ReleaseCapture();
            return 0;
        }
        if(msg==WM_CAPTURECHANGED || msg==WM_CANCELMODE) renderer->mouse.cancel();
    }
    if(msg==WM_TIMER && wp==animationTimer && renderer && renderer->hwnd==hwnd) {
        if(renderer->rate && renderer->slots[0] && !IsIconic(renderer->owner) &&
           FAILED(renderer->present())) PostMessageW(renderer->owner,previewClosed,0,0);
        return 0;
    }
    if(msg==WM_CLOSE || (msg==WM_KEYDOWN && wp==VK_ESCAPE)) {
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
bool Preview::capturing() const { return active() && renderer->capturing(); }
InputState Preview::inputState(unsigned index) const {
    return active() && index<2?renderer->sources[index].inputState():InputState::off;
}
void Preview::enableInput(unsigned index,bool enabled) {
    if(!active() || index>=2) return;
    renderer->cancelInput();
    renderer->sources[index].enableInput(enabled);
    renderer->inputChanged=true;
}
SourceState Preview::sourceState(unsigned index) const {
    return active() && index<2?renderer->sources[index].state():SourceState::svg;
}
HRESULT Preview::share(unsigned index,HWND source) {
    if(index>=2 || !active() || !renderer->spatial) return E_INVALIDARG;
    auto& r=*renderer;
    r.cancelInput();
    if(source) r.sources[index].start(source,r.device.Get());
    else r.sources[index].stop();
    // Capture errors are isolated to the slot and reported through sourceState.
    return r.present();
}
HRESULT Preview::pollSources(bool& changed) {
    changed=false;
    if(!capturing()) return S_OK;
    auto& r=*renderer;
    bool redraw=changed=r.inputChanged;
    r.inputChanged=false;
    for(int i=0;i<2;++i) {
        auto& source=r.sources[i];
        const auto before=source.state();
        const auto mode=source.inputState();
        redraw|=source.poll(r.context.Get());
        if(before!=source.state() || mode!=source.inputState()) {
            changed=redraw=true;
            r.cancelInput();
        }
    }
    return redraw?r.present():S_OK;
}
bool Preview::hasXR() const { return active() && renderer->xr; }
bool Preview::renderingXR() const { return hasXR() && renderer->xr->rendering(); }
int Preview::handCount() const { return hasXR()?renderer->xr->handCount():0; }
void Preview::stopXR() {
    if(!active()) return;
    renderer->cancelInput();
    if(hasXR()) {
        for(auto& source:renderer->sources) source.enableInput(false);
        renderer->inputChanged=true;
    }
    renderer->sampled=false;
    renderer->xr.reset();
}
const wchar_t* Preview::startXR(HWND owner,const xoros::Workspace& workspace,bool probeOnly) {
    if(hasXR()) return renderer->xr->status();
    auto xr=std::make_unique<StereoSession>();
    const auto error=xr->discover();
    if(probeOnly) return error?error:L"detected";
    auto preferred=error || active()?ComPtr<IDXGIAdapter>{}:xr->adapter();
    if(FAILED(open(owner,false,false,preferred.Get())) || FAILED(layout(true,workspace))) {
        close();
        return L"preview";
    }
    if(error) return error;
    if(renderer->warp) return L"adapter";
    if(auto failure=xr->connect(renderer->device.Get())) return failure;
    renderer->xr=std::move(xr);
    return renderer->xr->status();
}
const wchar_t* Preview::tickXR(xoros::Workspace& room,bool& changed) {
    changed=false;
    if(!hasXR()) return nullptr;
    auto& r=*renderer;
    auto& xr=*r.xr;
    const std::wstring_view before=xr.status();
    r.sampled=r.committed=false;
    if(!xr.tick(renderer.get(),Renderer::drawEye,Renderer::input)) {
        const bool ended=std::wstring_view(xr.status())==L"idle";
        r.workspace=room;
        stopXR();
        return ended?L"idle":L"lost";
    }
    if(!r.sampled) r.gestures.cancel();
    // Nothing leaves Lumen until both views have completed successfully.
    else if(r.dispatch(r.gestures.action())) r.committed=true;
    if(r.committed) {
        room=r.workspace;
        changed=true;
    }
    return before==xr.status()?nullptr:xr.status();
}
HRESULT Preview::layout(bool spatial,const xoros::Workspace& workspace) {
    if(!active()) return S_OK;
    if(!spatial) {
        stopXR();
        for(auto& source:renderer->sources) source.stop();
    }
    renderer->cancelInput();
    renderer->workspace=workspace;
    renderer->sources[1-workspace.focused()].blur();
    renderer->spatial=spatial;
    return renderer->present();
}
HRESULT Preview::open(HWND owner,bool hidden,bool software,IDXGIAdapter* adapter) {
    if(active()) return S_OK;
    WNDCLASSW cls{};
    cls.hInstance=GetModuleHandleW(nullptr);
    cls.lpfnWndProc=previewProc;
    cls.lpszClassName=L"LumenTexturePreview";
    cls.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
    if(!RegisterClassW(&cls) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)
        return HRESULT_FROM_WIN32(GetLastError());
    const DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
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
        HRESULT hr=next->init(type,type==D3D_DRIVER_TYPE_HARDWARE?adapter:nullptr);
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
HRESULT Preview::animate(int rate,unsigned phase) {
    if(!active() || (rate!=0 && rate!=50 && rate!=100 && rate!=200) || phase>=3200)
        return E_INVALIDARG;
    auto& r=*renderer;
    r.rate=rate;
    r.phase=phase;
    r.started=Clock::now();
    if(rate) {
        if(!SetTimer(r.hwnd,animationTimer,16,nullptr)) return E_FAIL;
    } else KillTimer(r.hwnd,animationTimer);
    return r.present();
}
HRESULT Preview::update(unsigned slot,std::wstring_view encoded,const BYTE* shared) {
    if(!active() || slot>=renderer->slots.size()) return E_INVALIDARG;
    auto& r=*renderer;
    auto& current=r.slots[slot];
    if(encoded.empty() && !shared) {
        if(slot && r.gestures.grabbed()==int(slot)-1) r.gestures.cancel();
        if(!slot) {r.rate=0;r.phase=0;KillTimer(r.hwnd,animationTimer);}
        current.reset();
        return r.present();
    }
    const auto area=areas[slot];
    const DWORD bytes=area.w*area.h*4;
    std::vector<BYTE> pixels(bytes);
    if(shared) {
        const unsigned start=slot==0?0:signBytes+(slot-1)*barBytes;
        std::memcpy(pixels.data(),shared+start,bytes);
        ++r.sharedUploads;
    } else {
        if(encoded.size()!=4*((bytes+2)/3)) return E_INVALIDARG;
        DWORD actual=bytes;
        if(!CryptStringToBinaryW(encoded.data(),DWORD(encoded.size()),CRYPT_STRING_BASE64,
                                pixels.data(),&actual,nullptr,nullptr) || actual!=bytes) return E_INVALIDARG;
    }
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
    hr=r.device->CreateShaderResourceView(image->texture.Get(),nullptr,&image->resource);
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
    info.sharedUploads=r.sharedUploads;
    info.frames=r.frames;
    info.motionRate=r.rate;
    info.offsetMilli=int(std::round(r.offset*1000));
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
bool Preview::verifyPixels(bool stereo) const {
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
    if(stereo) {
        // Default layout at 1.8 m. A 64 mm baseline shifts the left panel's
        // outer border by 6-7 pixels between eyes at 364 px and 90 degrees.
        const auto border=[&](float x,int red,int blue) {
            Renderer::drawEye(&r,xoros::Eye{x},r.target.Get(),r.depth.Get(),
                              {0,0,float(width),float(height),0,1},false,true);
            r.context->CopyResource(staging.Get(),r.back.Get());
            D3D11_MAPPED_SUBRESOURCE pixels{};
            if(FAILED(r.context->Map(staging.Get(),0,D3D11_MAP_READ,0,&pixels))) return -1;
            auto row=static_cast<const BYTE*>(pixels.pData)+(height/2)*pixels.RowPitch;
            int column=0;
            while(column<int(width) && row[4*column+1]<190) ++column;
            if(column==int(width) || std::abs(int(row[4*column])-red)>2 ||
               std::abs(int(row[4*column+2])-blue)>2) column=-1;
            r.context->Unmap(staging.Get(),0);
            return column;
        };
        const int left=border(-.032f,117,209),right=border(.032f,117,209);
        // Feed the same input callback as the runtime. Check the white hover,
        // amber drag, blue two-hand highlight and rollback in actual pixels.
        xoros::HandFrame frame;
        const auto pinch=[](float x,float gap) {
            return xoros::HandSample{{x,-gap/2,.5f},{x,gap/2,.5f},true};
        };
        frame.hands={pinch(-.28f,.05f),pinch(-.12f,.05f)};
        Renderer::input(&r,frame);
        const bool hover=border(-.032f,255,255)==left;
        frame.hands[0]=pinch(-.28f,.01f);
        Renderer::input(&r,frame);
        frame.hands[0]=pinch(-.23f,.01f);
        Renderer::input(&r,frame);
        const int moved=border(-.032f,255,56);
        frame.hands[1]=pinch(-.12f,.01f);
        Renderer::input(&r,frame);
        const bool paired=border(-.032f,51,255)==moved;
        Renderer::input(&r,{});
        const bool restored=border(-.032f,117,209)==left && !r.committed;
        r.sampled=false;
        r.draw();
        return std::abs(left-48)<=1 && std::abs(right-41)<=1 && std::abs(left-right-7)<=1 &&
               hover && std::abs(moved-left-18)<=1 && paired && restored;
    }
    r.context->CopyResource(staging.Get(),r.back.Get());
    D3D11_MAPPED_SUBRESOURCE map{};
    if(FAILED(r.context->Map(staging.Get(),0,D3D11_MAP_READ,0,&map))) return false;
    bool ok=true;
    if(r.enlarged) {
        // The capture integration test feeds red on the left and blue on
        // the right. Sample their projected centres and the gap in between.
        const auto row=static_cast<const BYTE*>(map.pData)+(desc.Height/2)*map.RowPitch;
        const auto left=row+4*(3*desc.Width/10),right=row+4*(7*desc.Width/10);
        const auto gap=row+4*(desc.Width/2);
        ok=left[0]>200 && left[2]<40 && right[0]<40 && right[2]>200 &&
           gap[0]<40 && gap[2]<40;
        r.context->Unmap(staging.Get(),0);
        return ok;
    }
    // Test pose: both panels centred, front bar 40%, rear bar 20%.
    // The sample at u=0.32 is filled only on the front panel.
    if(r.spatial) {
        const auto* row=static_cast<const BYTE*>(map.pData)+302*map.RowPitch;
        const auto& eye=r.workspace.camera();
        const auto* sample=row+(163-int(std::round(160*eye.x/1.8f)))*4;
        const bool leftNearer=r.workspace.view(0).distance<r.workspace.view(1).distance;
        ok=leftNearer ? sample[0]>230 && sample[1]>140 : sample[0]<60 && sample[1]<100;
        if(leftNearer && eye.x>.2f) ok=ok && row[163*4]<60;
        r.context->Unmap(staging.Get(),0);
        return ok;
    }
    for(unsigned i=0;i<r.slots.size();++i) {
        if(!r.slots[i]) {ok=false;break;}
        auto a=areas[i];
        if(!i) a.y-=UINT(std::round(r.offset));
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
