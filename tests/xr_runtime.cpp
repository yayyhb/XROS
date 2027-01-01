// Link the real session implementation against a scripted runtime, never the
// system loader. D3D11 resources and render-target views are real WARP objects.
#define NOMINMAX
#include "../src/xr_session.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>

#define CHECK(test) do { if(!(test)) { std::printf("XR check failed: %s\n",#test); std::exit(1); } } while(false)

namespace {
using Microsoft::WRL::ComPtr;
ComPtr<ID3D11Device> device;
LUID luid;
XrSession session;
XrSessionState event=XR_SESSION_STATE_UNKNOWN;
bool visible=true,tracked=true,failSecond=false;
int created=0,destroyed=0,draws=0,released=0,frames=0,layers=0;
bool running=false,inFrame=false;
bool extension=false,supported=false,secondHand=true,validTip=true;
int sampled=0,freed=0,located=0;
xoros::HandFrame last;
void input(void*,const xoros::HandFrame& hands) {
    last=hands;
    ++sampled;
}
XrResult XRAPI_CALL createTracker(XrSession s,const XrHandTrackerCreateInfoEXT* info,XrHandTrackerEXT* out) {
    CHECK(s==session && info->handJointSet==XR_HAND_JOINT_SET_DEFAULT_EXT);
    if(info->hand==XR_HAND_RIGHT_EXT && !secondHand) return XR_ERROR_FEATURE_UNSUPPORTED;
    *out=info->hand==XR_HAND_LEFT_EXT?XrHandTrackerEXT(4):XrHandTrackerEXT(5);
    return XR_SUCCESS;
}
XrResult XRAPI_CALL destroyTracker(XrHandTrackerEXT) {
    CHECK(session); ++freed; return XR_SUCCESS;
}
XrResult XRAPI_CALL locateTracker(XrHandTrackerEXT tracker,const XrHandJointsLocateInfoEXT* info,
                                  XrHandJointLocationsEXT* out) {
    CHECK(inFrame && info->baseSpace==XrSpace(3) && info->time==1234);
    CHECK(out->jointCount==XR_HAND_JOINT_COUNT_EXT);
    ++located;
    out->isActive=XR_TRUE;
    for(auto id:{XR_HAND_JOINT_THUMB_TIP_EXT,XR_HAND_JOINT_INDEX_TIP_EXT}) {
        auto& joint=out->jointLocations[id];
        joint.locationFlags=XR_SPACE_LOCATION_POSITION_VALID_BIT;
        if(validTip || id==XR_HAND_JOINT_THUMB_TIP_EXT)
            joint.locationFlags|=XR_SPACE_LOCATION_POSITION_TRACKED_BIT;
        joint.pose.position={tracker==XrHandTrackerEXT(4)?-.2f:.2f,id==XR_HAND_JOINT_THUMB_TIP_EXT?0.f:.05f,-.5f};
    }
    return XR_SUCCESS;
}
struct Chain {
    ComPtr<ID3D11Texture2D> texture;
    int stage=0;
} chains[2];

XrResult XRAPI_CALL requirements(XrInstance,XrSystemId,XrGraphicsRequirementsD3D11KHR* req) {
    req->adapterLuid=luid;
    req->minFeatureLevel=D3D_FEATURE_LEVEL_10_0;
    return XR_SUCCESS;
}
void draw(void*,const xoros::Eye& eye,ID3D11RenderTargetView* target,ID3D11DepthStencilView* depth,
          D3D11_VIEWPORT viewport,bool srgb,bool opaque) {
    const int index=draws%2;
    CHECK(target && depth && viewport.Width==128+index && srgb && !opaque);
    CHECK(eye.valid() && eye.x==(index?.032f:-.032f) && chains[index].stage==2);
    ++draws;
}
}

XrResult XRAPI_CALL xrEnumerateInstanceExtensionProperties(const char*,uint32_t cap,uint32_t* n,
                                                           XrExtensionProperties* out) {
    *n=extension?2:1;
    if(cap) std::strcpy(out->extensionName,XR_KHR_D3D11_ENABLE_EXTENSION_NAME);
    if(cap && extension) std::strcpy(out[1].extensionName,XR_EXT_HAND_TRACKING_EXTENSION_NAME);
    return XR_SUCCESS;
}
XrResult XRAPI_CALL xrCreateInstance(const XrInstanceCreateInfo* info,XrInstance* out) {
    CHECK(info->enabledExtensionCount==(extension?2:1));
    if(extension) CHECK(!std::strcmp(info->enabledExtensionNames[1],XR_EXT_HAND_TRACKING_EXTENSION_NAME));
    *out=XrInstance(1); return XR_SUCCESS;
}
XrResult XRAPI_CALL xrGetSystemProperties(XrInstance,XrSystemId,XrSystemProperties* out) {
    CHECK(extension && out->next);
    auto* props=static_cast<XrSystemHandTrackingPropertiesEXT*>(out->next);
    CHECK(props->type==XR_TYPE_SYSTEM_HAND_TRACKING_PROPERTIES_EXT);
    props->supportsHandTracking=supported;
    return XR_SUCCESS;
}
XrResult XRAPI_CALL xrGetSystem(XrInstance,const XrSystemGetInfo*,XrSystemId* out) {
    *out=1; return XR_SUCCESS;
}
XrResult XRAPI_CALL xrGetInstanceProcAddr(XrInstance,const char* name,PFN_xrVoidFunction* fn) {
    if(!std::strcmp(name,"xrGetD3D11GraphicsRequirementsKHR"))
        *fn=reinterpret_cast<PFN_xrVoidFunction>(requirements);
    else if(!std::strcmp(name,"xrCreateHandTrackerEXT")) *fn=reinterpret_cast<PFN_xrVoidFunction>(createTracker);
    else if(!std::strcmp(name,"xrDestroyHandTrackerEXT")) *fn=reinterpret_cast<PFN_xrVoidFunction>(destroyTracker);
    else if(!std::strcmp(name,"xrLocateHandJointsEXT")) *fn=reinterpret_cast<PFN_xrVoidFunction>(locateTracker);
    else return XR_ERROR_FUNCTION_UNSUPPORTED;
    return XR_SUCCESS;
}
XrResult XRAPI_CALL xrEnumerateViewConfigurationViews(XrInstance,XrSystemId,XrViewConfigurationType type,
                                                      uint32_t cap,uint32_t* n,XrViewConfigurationView* out) {
    CHECK(type==XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO && cap==2);
    *n=2;
    for(int i=0;i<2;++i) {
        out[i].recommendedImageRectWidth=128+i;
        out[i].recommendedImageRectHeight=128;
    }
    return XR_SUCCESS;
}
XrResult XRAPI_CALL xrEnumerateEnvironmentBlendModes(XrInstance,XrSystemId,XrViewConfigurationType,
                                                     uint32_t cap,uint32_t* n,XrEnvironmentBlendMode* out) {
    *n=1; if(cap) *out=XR_ENVIRONMENT_BLEND_MODE_ALPHA_BLEND; return XR_SUCCESS;
}
XrResult XRAPI_CALL xrCreateSession(XrInstance,const XrSessionCreateInfo* info,XrSession* out) {
    CHECK(static_cast<const XrGraphicsBindingD3D11KHR*>(info->next)->device==device.Get());
    *out=session=XrSession(2); return XR_SUCCESS;
}
XrResult XRAPI_CALL xrCreateReferenceSpace(XrSession,const XrReferenceSpaceCreateInfo* info,XrSpace* out) {
    CHECK(info->referenceSpaceType==XR_REFERENCE_SPACE_TYPE_LOCAL);
    *out=XrSpace(3); return XR_SUCCESS;
}
XrResult XRAPI_CALL xrEnumerateSwapchainFormats(XrSession,uint32_t cap,uint32_t* n,int64_t* out) {
    *n=1; if(cap) *out=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB; return XR_SUCCESS;
}
XrResult XRAPI_CALL xrCreateSwapchain(XrSession,const XrSwapchainCreateInfo* info,XrSwapchain* out) {
    const int index=created%2;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=info->width; desc.Height=info->height;
    desc.ArraySize=desc.MipLevels=desc.SampleDesc.Count=1;
    desc.Format=DXGI_FORMAT_R8G8B8A8_TYPELESS;
    desc.BindFlags=D3D11_BIND_RENDER_TARGET;
    CHECK(SUCCEEDED(device->CreateTexture2D(&desc,nullptr,&chains[index].texture)));
    *out=reinterpret_cast<XrSwapchain>(&chains[index]);
    ++created;
    return XR_SUCCESS;
}
XrResult XRAPI_CALL xrEnumerateSwapchainImages(XrSwapchain chain,uint32_t cap,uint32_t* n,
                                               XrSwapchainImageBaseHeader* out) {
    *n=1;
    if(cap) reinterpret_cast<XrSwapchainImageD3D11KHR*>(out)->texture=reinterpret_cast<Chain*>(chain)->texture.Get();
    return XR_SUCCESS;
}
XrResult XRAPI_CALL xrPollEvent(XrInstance,XrEventDataBuffer* buffer) {
    if(!event) return XR_EVENT_UNAVAILABLE;
    XrEventDataSessionStateChanged change{XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED};
    change.state=event;
    change.session=session;
    std::memcpy(buffer,&change,sizeof change);
    event=XR_SESSION_STATE_UNKNOWN;
    return XR_SUCCESS;
}
XrResult XRAPI_CALL xrBeginSession(XrSession,const XrSessionBeginInfo*) {
    CHECK(!running); running=true; return XR_SUCCESS;
}
XrResult XRAPI_CALL xrEndSession(XrSession) {
    CHECK(running); running=false; return XR_SUCCESS;
}
XrResult XRAPI_CALL xrWaitFrame(XrSession,const XrFrameWaitInfo*,XrFrameState* frame) {
    CHECK(running && !inFrame);
    frame->predictedDisplayTime=1234; frame->shouldRender=visible; return XR_SUCCESS;
}
XrResult XRAPI_CALL xrBeginFrame(XrSession,const XrFrameBeginInfo*) {
    inFrame=true; return XR_SUCCESS;
}
XrResult XRAPI_CALL xrLocateViews(XrSession,const XrViewLocateInfo* info,XrViewState* state,
                                  uint32_t cap,uint32_t* n,XrView* views) {
    CHECK(visible && inFrame && info->displayTime==1234 && cap==2);
    *n=2;
    state->viewStateFlags=XR_VIEW_STATE_ORIENTATION_VALID_BIT;
    if(tracked) state->viewStateFlags|=XR_VIEW_STATE_POSITION_VALID_BIT;
    for(int i=0;i<2;++i) {
        views[i].pose.orientation.w=1;
        views[i].pose.position.x=i?.032f:-.032f;
        views[i].fov={-.8f,.8f,.8f,-.8f};
    }
    return XR_SUCCESS;
}
XrResult XRAPI_CALL xrAcquireSwapchainImage(XrSwapchain chain,const XrSwapchainImageAcquireInfo*,uint32_t* out) {
    auto& c=*reinterpret_cast<Chain*>(chain);
    if(failSecond && &c==&chains[1]) return XR_ERROR_SESSION_LOST;
    CHECK(c.stage==0); c.stage=1; *out=0; return XR_SUCCESS;
}
XrResult XRAPI_CALL xrWaitSwapchainImage(XrSwapchain chain,const XrSwapchainImageWaitInfo*) {
    auto& c=*reinterpret_cast<Chain*>(chain);
    CHECK(c.stage==1); c.stage=2; return XR_SUCCESS;
}
XrResult XRAPI_CALL xrReleaseSwapchainImage(XrSwapchain chain,const XrSwapchainImageReleaseInfo*) {
    auto& c=*reinterpret_cast<Chain*>(chain);
    CHECK(c.stage==2); c.stage=0; ++released; return XR_SUCCESS;
}
XrResult XRAPI_CALL xrEndFrame(XrSession,const XrFrameEndInfo* end) {
    CHECK(inFrame && end->displayTime==1234 && !chains[0].stage && !chains[1].stage);
    inFrame=false;
    ++frames;
    if(end->layerCount) {
        CHECK(end->layerCount==1 && released==draws);
        auto layer=reinterpret_cast<const XrCompositionLayerProjection*>(end->layers[0]);
        CHECK(layer->viewCount==2 && (layer->layerFlags&XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT));
        for(int i=0;i<2;++i) {
            CHECK(layer->views[i].subImage.swapchain==reinterpret_cast<XrSwapchain>(&chains[i]));
            CHECK(layer->views[i].pose.position.x==(i?.032f:-.032f));
        }
        ++layers;
    }
    return XR_SUCCESS;
}
XrResult XRAPI_CALL xrDestroySwapchain(XrSwapchain chain) {
    reinterpret_cast<Chain*>(chain)->texture.Reset(); ++destroyed; return XR_SUCCESS;
}
XrResult XRAPI_CALL xrDestroySpace(XrSpace) { return XR_SUCCESS; }
XrResult XRAPI_CALL xrDestroySession(XrSession) { running=false; session={}; return XR_SUCCESS; }
XrResult XRAPI_CALL xrDestroyInstance(XrInstance) { CHECK(!session); return XR_SUCCESS; }

int main() {
    CHECK(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,
        D3D11_SDK_VERSION,&device,nullptr,nullptr)));
    ComPtr<IDXGIDevice> dx;
    ComPtr<IDXGIAdapter> gpu;
    DXGI_ADAPTER_DESC desc{};
    CHECK(SUCCEEDED(device.As(&dx)) && SUCCEEDED(dx->GetAdapter(&gpu)) && SUCCEEDED(gpu->GetDesc(&desc)));
    luid=desc.AdapterLuid;
    {
        lumen::StereoSession xr;
        CHECK(!xr.discover() && !xr.connect(device.Get()));
        CHECK(!xr.handCount());
        auto tick=[&](){return xr.tick(nullptr,draw);};
        CHECK(tick() && !xr.rendering() && !frames);
        event=XR_SESSION_STATE_READY;
        CHECK(tick() && xr.rendering() && layers==1 && draws==2);
        tracked=false;
        CHECK(tick() && std::wstring_view(xr.status())==L"tracking" && layers==1 && draws==2);
        visible=false;
        CHECK(tick() && frames==3 && layers==1 && draws==2);
        event=XR_SESSION_STATE_STOPPING;
        CHECK(tick() && !xr.rendering() && !running && frames==3);
        visible=tracked=true;
        event=XR_SESSION_STATE_READY;
        CHECK(tick() && layers==2 && draws==4);
        failSecond=true;
        CHECK(!tick() && layers==2 && draws==5 && released==5 && frames==5);
    }
    CHECK(destroyed==2 && !session && !inFrame);
    extension=true;
    failSecond=false;
    draws=released=0;
    for(int count:{0,1,2}) {
        supported=count>0;
        secondHand=count==2;
        sampled=located=0;
        validTip=true;
        lumen::StereoSession xr;
        CHECK(!xr.discover() && !xr.connect(device.Get()) && xr.handCount()==count);
        auto tick=[&](){return xr.tick(nullptr,draw,input);};
        event=XR_SESSION_STATE_READY;
        CHECK(tick() && sampled==0);
        event=XR_SESSION_STATE_FOCUSED;
        CHECK(tick() && located==count && sampled==int(count>0));
        if(!count) continue;
        CHECK(last.head.x==0 && last.hands[0].tracked && last.hands[0].thumb.z==.5f);
        CHECK(last.hands[0].thumb.x<0 && last.hands[1].tracked==secondHand);
        validTip=false;
        CHECK(tick() && !last.hands[0].tracked && !last.hands[1].tracked);
        event=XR_SESSION_STATE_VISIBLE;
        CHECK(tick() && sampled==2 && located==2*count);
    }
    CHECK(freed==3 && destroyed==8 && !session);
    std::puts("OpenXR session simulation passed");
}
