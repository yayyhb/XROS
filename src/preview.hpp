#pragma once
#include <windows.h>
#include <string_view>
#include <xoros/workspace.hpp>

namespace lumen {
struct GpuInfo {
    unsigned textures{}, slots{}, bytes{}, uploads{}, sharedUploads{}, frames{};
    int motionRate{}, offsetMilli{};
    unsigned long long local{}, nonlocal{};
    bool warp{}, measured{};
};
class Preview {
public:
    HRESULT open(HWND owner, bool hidden, bool software);
    void close();
    bool active() const;
    HRESULT update(unsigned slot, std::wstring_view base64, const BYTE* shared=nullptr);
    HRESULT animate(int rate, unsigned phase);
    HRESULT layout(bool spatial,const xoros::Workspace& workspace);
    GpuInfo stats() const;
    bool verifyPixels() const;
};
constexpr UINT previewClosed=WM_APP+12;
constexpr unsigned signBytes=320*205*4, barBytes=324*48*4;
constexpr unsigned bufferBytes=signBytes+2*barBytes;
}
