#pragma once
#include <windows.h>
#include <d3d11.h>
#include <roapi.h>
#include <winstring.h>
#include <atomic>

// The Zig/MinGW distribution has the WinRT base interfaces but no
// windows.graphics.capture.h. Keep the Windows SDK ABI subset here, in IDL
// method order. See Windows.Graphics.Capture and the two DXGI interop headers.
extern "C" HRESULT WINAPI CreateDirect3D11DeviceFromDXGIDevice(IDXGIDevice*,IInspectable**);

namespace lumen::capture_api {
inline GUID id(const wchar_t* text) {
    GUID value{};
    IIDFromString(text,&value);
    return value;
}
struct Size { INT32 width,height; };
struct Closable : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE Close()=0;
};
struct SurfaceAccess : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetInterface(REFIID,void**)=0;
};
struct Item : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_DisplayName(HSTRING*)=0;
    virtual HRESULT STDMETHODCALLTYPE get_Size(Size*)=0;
    virtual HRESULT STDMETHODCALLTYPE add_Closed(IUnknown*,INT64*)=0;
    virtual HRESULT STDMETHODCALLTYPE remove_Closed(INT64)=0;
};
struct Interop : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE CreateForWindow(HWND,REFIID,void**)=0;
};
struct Frame : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Surface(IInspectable**)=0;
    virtual HRESULT STDMETHODCALLTYPE get_SystemRelativeTime(INT64*)=0;
    virtual HRESULT STDMETHODCALLTYPE get_ContentSize(Size*)=0;
};
struct Session : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE StartCapture()=0;
};
struct Support : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE IsSupported(boolean*)=0;
};
struct Pool : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE Recreate(IInspectable*,INT32,INT32,Size)=0;
    virtual HRESULT STDMETHODCALLTYPE TryGetNextFrame(Frame**)=0;
    virtual HRESULT STDMETHODCALLTYPE add_FrameArrived(IUnknown*,INT64*)=0;
    virtual HRESULT STDMETHODCALLTYPE remove_FrameArrived(INT64)=0;
    virtual HRESULT STDMETHODCALLTYPE CreateCaptureSession(Item*,Session**)=0;
};
struct PoolFactory : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE CreateFreeThreaded(IInspectable*,INT32,INT32,Size,Pool**)=0;
};

// ITypedEventHandler<GraphicsCaptureItem,IInspectable>. The event can run
// off-thread, so it only sets a flag and holds no pointer to the renderer.
struct Closed : IUnknown {
    std::atomic<ULONG> refs{1};
    std::atomic<bool> signalled{false};
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** result) override {
        if(!result) return E_POINTER;
        *result=nullptr;
        if(iid!=IID_IUnknown && iid!=id(L"{e9c610c0-a68c-5bd9-8021-8589346eeee2}") &&
           iid!=id(L"{94ea2b94-e9cc-49e0-c0ff-ee64ca8f5b90}")) return E_NOINTERFACE;
        *result=this;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override {
        const auto count=--refs;
        if(!count) delete this;
        return count;
    }
    virtual HRESULT STDMETHODCALLTYPE Invoke(Item*,IInspectable*) {
        signalled=true;
        return S_OK;
    }
};
}
