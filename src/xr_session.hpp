#pragma once
#include <windows.h>
#include <d3d11.h>
#include <wrl/client.h>
#define XR_USE_PLATFORM_WIN32
#define XR_USE_GRAPHICS_API_D3D11
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <xoros/eye.hpp>
#include <xoros/gestures.hpp>
#include <array>
#include <vector>

namespace lumen {
class StereoSession {
    template<class T> using Ptr=Microsoft::WRL::ComPtr<T>;
    struct Output {
        XrSwapchain chain{};
        XrExtent2Di extent{};
        std::vector<Ptr<ID3D11RenderTargetView>> targets;
        Ptr<ID3D11DepthStencilView> depth;
    };
    XrInstance instance{};
    XrSystemId system{};
    XrSession session{};
    XrSpace space{};
    XrGraphicsRequirementsD3D11KHR requirements{XR_TYPE_GRAPHICS_REQUIREMENTS_D3D11_KHR};
    XrEnvironmentBlendMode blend{};
    std::array<Output,2> outputs;
    bool running=false, srgb=false;
    bool handExtension=false, focused=false;
    XrHandTrackerEXT trackers[2]{};
    PFN_xrDestroyHandTrackerEXT destroyHand{};
    PFN_xrLocateHandJointsEXT locateHand{};
    void setupHands();
    xoros::HandFrame sampleHands(XrTime time,const XrView* views) const;
    const wchar_t* state=L"waiting";
    bool createOutput(Output&,ID3D11Device*,DXGI_FORMAT,const XrViewConfigurationView&);
    bool events();
public:
    using Draw=void(*)(void*,const xoros::Eye&,ID3D11RenderTargetView*,
                       ID3D11DepthStencilView*,D3D11_VIEWPORT,bool,bool);
    using Input=void(*)(void*,const xoros::HandFrame&);
    StereoSession()=default;
    StereoSession(const StereoSession&)=delete;
    StereoSession& operator=(const StereoSession&)=delete;
    ~StereoSession();
    // Null on success. On failure discard the session including partial outputs.
    const wchar_t* discover();
    Ptr<IDXGIAdapter> adapter() const;
    const wchar_t* connect(ID3D11Device*);
    bool tick(void* renderer,Draw draw,Input input=nullptr);
    int handCount() const { return int(bool(trackers[0]))+int(bool(trackers[1])); }
    bool rendering() const { return running; }
    const wchar_t* status() const { return state; }
};
}
