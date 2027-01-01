#define NOMINMAX
#include "xr_session.hpp"
#include <algorithm>
#include <cstring>

namespace lumen {
namespace {
constexpr auto stereo=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
bool matches(IDXGIAdapter* adapter,LUID id) {
    DXGI_ADAPTER_DESC desc{};
    return SUCCEEDED(adapter->GetDesc(&desc)) && desc.AdapterLuid.HighPart==id.HighPart &&
           desc.AdapterLuid.LowPart==id.LowPart;
}
}

StereoSession::~StereoSession() {
    for(auto& out:outputs) {
        out.targets.clear();
        out.depth.Reset();
        if(out.chain) xrDestroySwapchain(out.chain);
    }
    if(space) xrDestroySpace(space);
    if(session) xrDestroySession(session);
    if(instance) xrDestroyInstance(instance);
}

const wchar_t* StereoSession::discover() {
    uint32_t n=0;
    auto result=xrEnumerateInstanceExtensionProperties(nullptr,0,&n,nullptr);
    if(result==XR_ERROR_RUNTIME_UNAVAILABLE) return L"runtime";
    if(XR_FAILED(result)) return L"init";
    std::vector<XrExtensionProperties> extensions(n,{XR_TYPE_EXTENSION_PROPERTIES});
    if(XR_FAILED(xrEnumerateInstanceExtensionProperties(nullptr,n,&n,extensions.data()))) return L"init";
    const char* graphics=XR_KHR_D3D11_ENABLE_EXTENSION_NAME;
    if(std::none_of(extensions.begin(),extensions.end(),[&](auto& e){
        return std::strcmp(e.extensionName,graphics)==0;
    })) return L"d3d";
    XrInstanceCreateInfo info{XR_TYPE_INSTANCE_CREATE_INFO};
    std::strcpy(info.applicationInfo.applicationName,"Lumen");
    info.applicationInfo.apiVersion=XR_MAKE_VERSION(1,0,0);
    info.enabledExtensionCount=1;
    info.enabledExtensionNames=&graphics;
    result=xrCreateInstance(&info,&instance);
    if(result==XR_ERROR_RUNTIME_UNAVAILABLE) return L"runtime";
    if(XR_FAILED(result)) return L"init";
    XrSystemGetInfo request{XR_TYPE_SYSTEM_GET_INFO};
    request.formFactor=XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
    result=xrGetSystem(instance,&request,&system);
    if(result==XR_ERROR_FORM_FACTOR_UNAVAILABLE || result==XR_ERROR_FORM_FACTOR_UNSUPPORTED)
        return L"headset";
    if(XR_FAILED(result)) return L"init";

    PFN_xrGetD3D11GraphicsRequirementsKHR query{};
    if(XR_FAILED(xrGetInstanceProcAddr(instance,"xrGetD3D11GraphicsRequirementsKHR",
        reinterpret_cast<PFN_xrVoidFunction*>(&query))) || !query ||
        XR_FAILED(query(instance,system,&requirements))) return L"d3d";
    return nullptr;
}

Microsoft::WRL::ComPtr<IDXGIAdapter> StereoSession::adapter() const {
    Ptr<IDXGIFactory> factory;
    if(FAILED(CreateDXGIFactory(IID_PPV_ARGS(&factory)))) return {};
    for(UINT i=0;;++i) {
        Ptr<IDXGIAdapter> candidate;
        if(FAILED(factory->EnumAdapters(i,&candidate))) return {};
        if(matches(candidate.Get(),requirements.adapterLuid)) return candidate;
    }
}

const wchar_t* StereoSession::connect(ID3D11Device* device) {
    Ptr<IDXGIDevice> dx;
    Ptr<IDXGIAdapter> gpu;
    if(FAILED(device->QueryInterface(IID_PPV_ARGS(&dx))) || FAILED(dx->GetAdapter(&gpu)) ||
       !matches(gpu.Get(),requirements.adapterLuid) ||
       device->GetFeatureLevel()<requirements.minFeatureLevel) return L"adapter";

    uint32_t n=0;
    XrViewConfigurationView views[2]={{XR_TYPE_VIEW_CONFIGURATION_VIEW},{XR_TYPE_VIEW_CONFIGURATION_VIEW}};
    if(XR_FAILED(xrEnumerateViewConfigurationViews(instance,system,stereo,2,&n,views)) ||
       n!=2) return L"stereo";
    if(XR_FAILED(xrEnumerateEnvironmentBlendModes(instance,system,stereo,0,&n,nullptr)) || !n)
        return L"stereo";
    std::vector<XrEnvironmentBlendMode> modes(n);
    if(XR_FAILED(xrEnumerateEnvironmentBlendModes(instance,system,stereo,n,&n,modes.data())))
        return L"stereo";
    blend=modes.front();

    XrGraphicsBindingD3D11KHR binding{XR_TYPE_GRAPHICS_BINDING_D3D11_KHR};
    binding.device=device;
    XrSessionCreateInfo info{XR_TYPE_SESSION_CREATE_INFO};
    info.next=&binding;
    info.systemId=system;
    if(XR_FAILED(xrCreateSession(instance,&info,&session))) return L"session";
    XrReferenceSpaceCreateInfo local{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
    local.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_LOCAL;
    local.poseInReferenceSpace.orientation.w=1;
    if(XR_FAILED(xrCreateReferenceSpace(session,&local,&space))) return L"session";

    if(XR_FAILED(xrEnumerateSwapchainFormats(session,0,&n,nullptr))) return L"format";
    std::vector<int64_t> formats(n);
    if(XR_FAILED(xrEnumerateSwapchainFormats(session,n,&n,formats.data()))) return L"format";
    for(auto format:formats) {
        srgb=format==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || format==DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
        if(!srgb && format!=DXGI_FORMAT_R8G8B8A8_UNORM && format!=DXGI_FORMAT_B8G8R8A8_UNORM) continue;
        for(int i=0;i<2;++i)
            if(!createOutput(outputs[i],device,DXGI_FORMAT(format),views[i])) return L"output";
        return nullptr;
    }
    return L"format";
}

bool StereoSession::createOutput(Output& out,ID3D11Device* device,DXGI_FORMAT format,
                                 const XrViewConfigurationView& view) {
    XrSwapchainCreateInfo info{XR_TYPE_SWAPCHAIN_CREATE_INFO};
    info.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT;
    info.width=view.recommendedImageRectWidth;
    info.height=view.recommendedImageRectHeight;
    info.format=format;
    info.sampleCount=info.faceCount=info.arraySize=info.mipCount=1;
    out.extent={int32_t(info.width),int32_t(info.height)};
    if(xrCreateSwapchain(session,&info,&out.chain)!=XR_SUCCESS) return false;
    uint32_t n=0;
    if(xrEnumerateSwapchainImages(out.chain,0,&n,nullptr)!=XR_SUCCESS || !n) return false;
    std::vector<XrSwapchainImageD3D11KHR> images(n,{XR_TYPE_SWAPCHAIN_IMAGE_D3D11_KHR});
    if(xrEnumerateSwapchainImages(out.chain,n,&n,
        reinterpret_cast<XrSwapchainImageBaseHeader*>(images.data()))!=XR_SUCCESS) return false;
    out.targets.resize(n);
    D3D11_RENDER_TARGET_VIEW_DESC color{};
    color.Format=format;
    color.ViewDimension=D3D11_RTV_DIMENSION_TEXTURE2D;
    for(uint32_t i=0;i<n;++i)
        if(FAILED(device->CreateRenderTargetView(images[i].texture,&color,&out.targets[i]))) return false;
    D3D11_TEXTURE2D_DESC z{};
    z.Width=info.width;
    z.Height=info.height;
    z.MipLevels=z.ArraySize=z.SampleDesc.Count=1;
    z.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;
    z.BindFlags=D3D11_BIND_DEPTH_STENCIL;
    Ptr<ID3D11Texture2D> texture;
    return SUCCEEDED(device->CreateTexture2D(&z,nullptr,&texture)) &&
        SUCCEEDED(device->CreateDepthStencilView(texture.Get(),nullptr,&out.depth));
}

bool StereoSession::events() {
    for(;;) {
        XrEventDataBuffer event{XR_TYPE_EVENT_DATA_BUFFER};
        const auto result=xrPollEvent(instance,&event);
        if(result==XR_EVENT_UNAVAILABLE) return true;
        if(result!=XR_SUCCESS || event.type==XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING) return false;
        if(event.type!=XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) continue;
        const auto& change=reinterpret_cast<const XrEventDataSessionStateChanged&>(event);
        if(change.session!=session) continue;
        switch(change.state) {
        case XR_SESSION_STATE_READY: {
            XrSessionBeginInfo begin{XR_TYPE_SESSION_BEGIN_INFO};
            begin.primaryViewConfigurationType=stereo;
            if(xrBeginSession(session,&begin)!=XR_SUCCESS) return false;
            running=true;
            break;
        }
        case XR_SESSION_STATE_STOPPING:
            running=false;
            state=L"waiting";
            if(xrEndSession(session)!=XR_SUCCESS) return false;
            break;
        case XR_SESSION_STATE_EXITING:
            state=L"idle";
            return false;
        case XR_SESSION_STATE_LOSS_PENDING:
            return false;
        default: break;
        }
    }
}

bool StereoSession::tick(void* renderer,Draw draw) {
    if(!events()) return false;
    if(!running) return true;
    XrFrameState frame{XR_TYPE_FRAME_STATE};
    XrFrameWaitInfo wait{XR_TYPE_FRAME_WAIT_INFO};
    XrFrameBeginInfo begin{XR_TYPE_FRAME_BEGIN_INFO};
    if(xrWaitFrame(session,&wait,&frame)!=XR_SUCCESS ||
       XR_FAILED(xrBeginFrame(session,&begin))) return false;

    XrCompositionLayerProjectionView projections[2]{};
    XrCompositionLayerProjection layer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};
    layer.space=space;
    layer.viewCount=2;
    layer.views=projections;
    if(blend==XR_ENVIRONMENT_BLEND_MODE_ALPHA_BLEND)
        layer.layerFlags=XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
    const auto* base=reinterpret_cast<const XrCompositionLayerBaseHeader*>(&layer);
    XrFrameEndInfo end{XR_TYPE_FRAME_END_INFO};
    end.displayTime=frame.predictedDisplayTime;
    end.environmentBlendMode=blend;

    // Always close a begun frame. Invalid tracking submits no stale view.
    const auto render=[&]() {
        if(!frame.shouldRender) {state=L"waiting";return true;}
        XrViewLocateInfo locate{XR_TYPE_VIEW_LOCATE_INFO};
        locate.viewConfigurationType=stereo;
        locate.displayTime=frame.predictedDisplayTime;
        locate.space=space;
        XrView views[2]={{XR_TYPE_VIEW},{XR_TYPE_VIEW}};
        XrViewState flags{XR_TYPE_VIEW_STATE};
        uint32_t count=0;
        if(xrLocateViews(session,&locate,&flags,2,&count,views)!=XR_SUCCESS) return false;
        constexpr auto valid=XR_VIEW_STATE_ORIENTATION_VALID_BIT | XR_VIEW_STATE_POSITION_VALID_BIT;
        state=L"tracking";
        if(count!=2 || (flags.viewStateFlags&valid)!=valid) return true;
        for(int i=0;i<2;++i) {
            const auto& pose=views[i].pose;
            const auto& fov=views[i].fov;
            const auto& p=pose.position;
            const auto& q=pose.orientation;
            xoros::Eye eye{p.x,p.y,p.z,q.x,q.y,q.z,q.w,
                std::tan(fov.angleLeft),std::tan(fov.angleRight),
                std::tan(fov.angleDown),std::tan(fov.angleUp)};
            if(!eye.valid()) return true;
            auto& out=outputs[i];
            uint32_t index=0;
            XrSwapchainImageAcquireInfo acquire{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
            XrSwapchainImageWaitInfo ready{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
            ready.timeout=XR_INFINITE_DURATION;
            XrSwapchainImageReleaseInfo release{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
            if(xrAcquireSwapchainImage(out.chain,&acquire,&index)!=XR_SUCCESS ||
               xrWaitSwapchainImage(out.chain,&ready)!=XR_SUCCESS) return false;
            draw(renderer,eye,out.targets[index].Get(),out.depth.Get(),
                 {0,0,float(out.extent.width),float(out.extent.height),0,1},
                 srgb,blend==XR_ENVIRONMENT_BLEND_MODE_OPAQUE);
            if(xrReleaseSwapchainImage(out.chain,&release)!=XR_SUCCESS) return false;
            auto& view=projections[i];
            view.type=XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW;
            view.pose=pose;
            view.fov=fov;
            view.subImage.swapchain=out.chain;
            view.subImage.imageRect.extent=out.extent;
        }
        end.layerCount=1;
        end.layers=&base;
        state=L"active";
        return true;
    };
    const bool ok=render();
    return xrEndFrame(session,&end)==XR_SUCCESS && ok;
}
}
