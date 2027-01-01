#define NOMINMAX
#include "capture.hpp"
#include "capture_api.hpp"
#include <d3d11_4.h>
#include <wrl/client.h>
#include <cwchar>

namespace lumen {
using namespace capture_api;
using Microsoft::WRL::ComPtr;
namespace {
constexpr auto format=DXGI_FORMAT_B8G8R8A8_UNORM;
template<class T>
HRESULT factory(const wchar_t* name,const wchar_t* iid,ComPtr<T>& object) {
    HSTRING key{};
    HRESULT hr=WindowsCreateString(name,UINT32(std::wcslen(name)),&key);
    if(FAILED(hr)) return hr;
    hr=RoGetActivationFactory(key,id(iid),reinterpret_cast<void**>(object.GetAddressOf()));
    WindowsDeleteString(key);
    return hr;
}
void closeObject(IUnknown* object) {
    ComPtr<Closable> closer;
    if(object && SUCCEEDED(object->QueryInterface(id(L"{30d5a829-7fa4-4026-83bb-d75bae4ea99e}"),
        reinterpret_cast<void**>(closer.GetAddressOf())))) closer->Close();
}
bool usable(Size s) {
    return s.width>0 && s.height>0 && s.width<=16384 && s.height<=16384 &&
           INT64(s.width)*s.height<=4096LL*4096;
}
}

struct WindowCapture::Impl {
    HWND window{};
    DWORD pid{},thread{};
    WindowInput input{nullptr,0,0};
    Size size{};
    ComPtr<ID3D11Device> device;
    ComPtr<IInspectable> native;
    ComPtr<Item> item;
    ComPtr<Closed> closed;
    INT64 token{};
    bool registered=false;
    ULONGLONG waitingSince{};
    bool retried=false;
    ComPtr<Pool> pool;
    ComPtr<Session> session;
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11ShaderResourceView> view;

    ~Impl() {
        if(registered) item->remove_Closed(token);
        closeObject(session.Get());
        closeObject(pool.Get());
        closeObject(native.Get());
    }
    HRESULT open() {
        ComPtr<Support> support;
        boolean supported=false;
        if(FAILED(factory(L"Windows.Graphics.Capture.GraphicsCaptureSession",
            L"{2224a540-5974-49aa-b232-0882536f4cb5}",support)) ||
           FAILED(support->IsSupported(&supported)) || !supported) return E_NOTIMPL;
        ComPtr<Interop> interop;
        if(FAILED(factory(L"Windows.Graphics.Capture.GraphicsCaptureItem",
            L"{3628e81b-3cac-4c60-b7f4-23ce0e0c3356}",interop))) return E_NOTIMPL;
        HRESULT hr=interop->CreateForWindow(window,id(L"{79c3f95b-31f7-4ec2-a464-632ef5d30760}"),
            reinterpret_cast<void**>(item.GetAddressOf()));
        if(FAILED(hr)) return hr;
        closed.Attach(new Closed);
        hr=item->add_Closed(closed.Get(),&token);
        if(FAILED(hr)) return hr;
        registered=true;
        if(FAILED(hr=item->get_Size(&size))) return hr;
        if(!usable(size)) return E_INVALIDARG;

        ComPtr<IDXGIDevice> dx;
        ComPtr<IInspectable> wrapped;
        ComPtr<ID3D11Multithread> threading;
        ComPtr<ID3D11DeviceContext> context;
        device->GetImmediateContext(&context);
        if(SUCCEEDED(context.As(&threading))) threading->SetMultithreadProtected(TRUE);
        if(FAILED(hr=device.As(&dx)) ||
           FAILED(hr=CreateDirect3D11DeviceFromDXGIDevice(dx.Get(),&wrapped)) ||
           FAILED(hr=wrapped->QueryInterface(id(L"{a37624ab-8d5f-4650-9d3e-9eae3d9bc670}"),
               reinterpret_cast<void**>(native.GetAddressOf())))) return hr;
        return startPool();
    }

    HRESULT startPool() {
        waitingSince=GetTickCount64();
        HRESULT hr;
        ComPtr<PoolFactory> make;
        if(FAILED(factory(L"Windows.Graphics.Capture.Direct3D11CaptureFramePool",
            L"{589b103f-6bbc-5df5-a991-02e28b3b66d5}",make))) return E_NOTIMPL;
        if(FAILED(hr=make->CreateFreeThreaded(native.Get(),format,2,size,&pool)) ||
           FAILED(hr=pool->CreateCaptureSession(item.Get(),&session))) return hr;
        return session->StartCapture();
    }

    HRESULT copy(Frame* frame,ID3D11DeviceContext* context) {
        ComPtr<IInspectable> surface;
        ComPtr<SurfaceAccess> access;
        ComPtr<ID3D11Texture2D> source;
        HRESULT hr;
        if(FAILED(hr=frame->get_Surface(&surface)) ||
           FAILED(hr=surface->QueryInterface(id(L"{a9b3d012-3df2-4ee3-b8d1-8695f457d3c1}"),
               reinterpret_cast<void**>(access.GetAddressOf()))) ||
           FAILED(hr=access->GetInterface(IID_PPV_ARGS(&source)))) return hr;
        D3D11_TEXTURE2D_DESC desc{};
        source->GetDesc(&desc);
        if(desc.Format!=format) return E_UNEXPECTED;
        if(desc.Width<UINT(size.width) || desc.Height<UINT(size.height)) return S_FALSE;
        if(!texture) {
            D3D11_TEXTURE2D_DESC target{};
            target.Width=size.width;
            target.Height=size.height;
            target.Format=format;
            target.ArraySize=target.MipLevels=target.SampleDesc.Count=1;
            target.BindFlags=D3D11_BIND_SHADER_RESOURCE;
            if(FAILED(hr=device->CreateTexture2D(&target,nullptr,&texture)) ||
               FAILED(hr=device->CreateShaderResourceView(texture.Get(),nullptr,&view))) return hr;
        }
        const D3D11_BOX extent{0,0,0,UINT(size.width),UINT(size.height),1};
        context->CopySubresourceRegion(texture.Get(),0,0,0,0,source.Get(),0,&extent);
        return S_OK;
    }

    // Drain both buffers, then copy only the newest complete frame.
    HRESULT next(ID3D11DeviceContext* context) {
        ComPtr<Frame> frame;
        for(int i=0;i<2;++i) {
            ComPtr<Frame> next;
            HRESULT hr=pool->TryGetNextFrame(&next);
            if(FAILED(hr)) return hr;
            if(!next) break;
            closeObject(frame.Get());
            frame=std::move(next);
        }
        if(!frame) {
            if(view || GetTickCount64()-waitingSince<1500) return S_FALSE;
            // A static source may stop delivering after Recreate. Rebind the
            // same item once, without resolving a possibly reused HWND again.
            if(retried) return HRESULT_FROM_WIN32(ERROR_TIMEOUT);
            retried=true;
            closeObject(session.Get());
            session.Reset();
            closeObject(pool.Get());
            pool.Reset();
            return startPool();
        }
        Size current{};
        HRESULT hr=frame->get_ContentSize(&current);
        if(FAILED(hr)) return hr;
        if(current.width<=0 || current.height<=0) return S_FALSE;
        if(!usable(current)) return E_INVALIDARG;
        if(size.width!=current.width || size.height!=current.height) {
            closeObject(frame.Get());
            frame.Reset();
            view.Reset();
            texture.Reset();
            size=current;
            waitingSince=GetTickCount64();
            retried=false;
            return pool->Recreate(native.Get(),format,2,size);
        }
        hr=copy(frame.Get(),context);
        if(hr==S_OK) retried=false;
        closeObject(frame.Get());
        return hr;
    }
};

WindowCapture::WindowCapture()=default;
WindowCapture::~WindowCapture()=default;
bool WindowCapture::active() const { return bool(data); }
SourceState WindowCapture::state() const { return status; }
ID3D11ShaderResourceView* WindowCapture::image() const { return data?data->view.Get():nullptr; }
float WindowCapture::aspect() const { return data?float(data->size.width)/data->size.height:0; }
InputState WindowCapture::inputState() const {
    if(!data || status!=SourceState::live || data->closed->signalled) return InputState::off;
    return data->input.mode();
}
void WindowCapture::enableInput(bool enabled) {
    if(data) data->input.enable(enabled && status==SourceState::live);
}
void WindowCapture::blur() {
    if(data) data->input.blur();
}
bool WindowCapture::dispatch(const xoros::PointerAction& action) {
    if(inputState()==InputState::off) return false;
    return data->input.dispatch(action,data->size.width,data->size.height);
}
void WindowCapture::stop() {
    data.reset();
    error=S_OK;
    status=SourceState::svg;
}
HRESULT WindowCapture::start(HWND window,ID3D11Device* device) {
    stop();
    auto source=std::make_unique<Impl>();
    source->window=window;
    source->device=device;
    source->thread=GetWindowThreadProcessId(window,&source->pid);
    source->input=WindowInput(window,source->pid,source->thread);
    HRESULT hr=source->thread && device?source->open():E_INVALIDARG;
    if(FAILED(hr)) {
        error=hr;
        status=hr==E_NOTIMPL?SourceState::unavailable:SourceState::error;
        return hr;
    }
    data=std::move(source);
    status=SourceState::waiting;
    return S_OK;
}
bool WindowCapture::poll(ID3D11DeviceContext* context) {
    if(!data) return false;
    auto& s=*data;
    DWORD pid=0;
    if(s.closed->signalled || GetWindowThreadProcessId(s.window,&pid)!=s.thread || pid!=s.pid ||
       !IsWindowVisible(s.window)) {
        stop();
        status=SourceState::closed;
        return true;
    }
    if(IsIconic(s.window)) {
        if(status==SourceState::minimized) return false;
        s.view.Reset();
        s.texture.Reset();
        status=SourceState::minimized;
        s.input.enable(false);
        return true;
    }
    if(status==SourceState::minimized) {
        s.waitingSince=GetTickCount64();
        s.retried=false;
    }
    const HRESULT hr=s.next(context);
    if(FAILED(hr) || s.closed->signalled) {
        const bool ended=s.closed->signalled;
        stop();
        error=hr;
        status=ended?SourceState::closed:SourceState::error;
        return true;
    }
    const auto previous=status;
    status=s.view?SourceState::live:SourceState::waiting;
    if(status!=SourceState::live) s.input.enable(false);
    else s.input.checkFocus();
    return hr==S_OK || previous!=status;
}
}
