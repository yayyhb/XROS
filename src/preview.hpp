#pragma once
#include <windows.h>
#include <string_view>
#include <xoros/workspace.hpp>
#include "capture.hpp"
struct IDXGIAdapter;

namespace lumen {
struct GpuInfo {
    unsigned textures{}, slots{}, bytes{}, uploads{}, sharedUploads{}, frames{};
    int motionRate{}, offsetMilli{};
    unsigned long long local{}, nonlocal{};
    bool warp{}, measured{};
};
class Preview {
public:
    HRESULT open(HWND owner, bool hidden, bool software,IDXGIAdapter* adapter=nullptr);
    const wchar_t* startXR(HWND owner,const xoros::Workspace& workspace,bool probeOnly=false);
    void stopXR();
    bool hasXR() const;
    bool renderingXR() const;
    int handCount() const;
    const wchar_t* tickXR(xoros::Workspace& room,bool& changed);
    HRESULT share(unsigned index,HWND source);
    HRESULT pollSources(bool& changed);
    SourceState sourceState(unsigned index) const;
    bool capturing() const;
    InputState inputState(unsigned index) const;
    void enableInput(unsigned index,bool enabled);
    void close();
    bool active() const;
    HRESULT update(unsigned slot, std::wstring_view base64, const BYTE* shared=nullptr);
    HRESULT animate(int rate, unsigned phase);
    HRESULT layout(bool spatial,const xoros::Workspace& workspace);
    GpuInfo stats() const;
    bool verifyPixels(bool stereo=false) const;
};
constexpr UINT previewClosed=WM_APP+12;
constexpr UINT previewFocused=WM_APP+13;
constexpr unsigned signBytes=320*205*4, barBytes=324*48*4;
constexpr unsigned bufferBytes=signBytes+2*barBytes;
}
