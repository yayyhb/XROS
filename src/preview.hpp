#pragma once
#include <windows.h>
#include <string_view>

namespace lumen {
struct GpuInfo {
    unsigned textures{}, slots{}, bytes{}, uploads{};
    unsigned long long local{}, nonlocal{};
    bool warp{}, measured{};
};
class Preview {
public:
    HRESULT open(HWND owner, bool hidden, bool software);
    void close();
    bool active() const;
    HRESULT update(unsigned slot, std::wstring_view base64);
    GpuInfo stats() const;
    bool verifyPixels() const;
};
constexpr UINT previewClosed=WM_APP+12;
}
