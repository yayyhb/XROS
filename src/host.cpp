#define NOMINMAX
#include <windows.h>
#include <roapi.h>
#include <shlwapi.h>
#include <psapi.h>
#include <WebView2.h>
#include <xoros/workspace.hpp>
#include <string>
#include <cwchar>
#include <sstream>
#include "volume.hpp"
#include "preview.hpp"
#include "window_list.hpp"

namespace {
HWND window;
ICoreWebView2Controller* controller;
ICoreWebView2* view;
ICoreWebView2Environment8* processSource;
ICoreWebView2SharedBuffer* transfer;
xoros::Workspace workspace;
bool spatial=false;
std::wstring page;
bool testing;
lumen::Preview preview;
lumen::WindowList picker;
constexpr UINT_PTR captureTimer=43;
bool verifiedHardware=false, verifiedSoftware=false;
int result = 1;

void fail(const wchar_t* reason, HRESULT hr) {
    wchar_t error[400];
    swprintf(error,400,L"%ls (0x%08lX)",reason,static_cast<unsigned long>(hr));
    if (!testing) MessageBoxW(window,error,L"Lumen",MB_ICONERROR);
    OutputDebugStringW(error);
    PostMessageW(window,WM_CLOSE,0,0);
}

// Single-window host: all event sinks live for the lifetime of the process.
template<class Interface, class A, class B>
struct Handler final : Interface {
    IID id{};
    HRESULT (*callback)(A,B);
    Handler(const wchar_t* guid,HRESULT (*fn)(A,B)):callback(fn) {
        IIDFromString(guid,&id);
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (riid != IID_IUnknown && riid != id) return E_NOINTERFACE;
        *out = static_cast<Interface*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {return 2;}
    ULONG STDMETHODCALLTYPE Release() override {return 1;}
    HRESULT STDMETHODCALLTYPE Invoke(A a,B b) override {return callback(a,b);}
};

bool localPage(LPCWSTR url) {
    if (!url) return false;
    std::wstring address(url);
    return address.substr(0,address.find(L'#')) == page;
}

void closePreview() {
    KillTimer(window,captureTimer);
    picker.clear();
    preview.close();
    if(transfer) {
        transfer->Close();
        transfer->Release();
        transfer=nullptr;
    }
}

bool sharePixels(ICoreWebView2* sender) {
    if(!processSource || !preview.active() || transfer) return false;
    IID iid{};
    ICoreWebView2Environment12* env=nullptr;
    IIDFromString(L"{f503db9b-739f-48dd-b151-fdfcf253f54e}",&iid);
    if(FAILED(processSource->QueryInterface(iid,reinterpret_cast<void**>(&env)))) return false;
    ICoreWebView2_17* pageView=nullptr;
    IIDFromString(L"{702e75d4-fd44-434d-9d70-1a68a6b1192a}",&iid);
    HRESULT hr=sender->QueryInterface(iid,reinterpret_cast<void**>(&pageView));
    if(SUCCEEDED(hr)) {
        hr=env->CreateSharedBuffer(lumen::bufferBytes,&transfer);
        if(SUCCEEDED(hr)) {
            hr=pageView->PostSharedBufferToScript(transfer,COREWEBVIEW2_SHARED_BUFFER_ACCESS_READ_WRITE,
                L"{\"type\":\"rgba\"}");
            if(FAILED(hr)) {
                transfer->Close();
                transfer->Release();
                transfer=nullptr;
            }
        }
        pageView->Release();
    }
    env->Release();
    return SUCCEEDED(hr);
}

HRESULT navigation(ICoreWebView2*,ICoreWebView2NavigationStartingEventArgs* args) {
    LPWSTR url=nullptr;
    args->get_Uri(&url);
    bool allowed=localPage(url);
    CoTaskMemFree(url);
    if(allowed) closePreview();
    return args->put_Cancel(!allowed);
}

HRESULT reportXR(ICoreWebView2* sender,const wchar_t* state) {
    // Only fixed internal status codes cross the bridge.
    wchar_t response[128];
    swprintf(response,128,L"{\"type\":\"xr\",\"active\":%d,\"hands\":%d,\"state\":\"%ls\"}",
             int(preview.hasXR()),preview.handCount(),state);
    return sender->PostWebMessageAsJson(response);
}

HRESULT reportSources(ICoreWebView2* sender,int stale=-1) {
    const auto name=[&](int i) {
        using enum lumen::SourceState;
        if(i==stale) return L"changed";
        switch(preview.sourceState(i)) {
        case svg: return L"svg";
        case waiting: return L"waiting";
        case live: return L"live";
        case minimized: return L"minimized";
        case closed: return L"closed";
        case unavailable: return L"unavailable";
        default: return L"error";
        }
    };
    const auto input=[](int index) {
        switch(preview.inputState(index)) {
        case lumen::InputState::enabled: return L"enabled";
        case lumen::InputState::focused: return L"focused";
        case lumen::InputState::blocked: return L"blocked";
        case lumen::InputState::needsFocus: return L"needsFocus";
        default: return L"off";
        }
    };
    wchar_t response[192];
    swprintf(response,192,L"{\"type\":\"sources\",\"states\":[\"%ls\",\"%ls\"],\"input\":[\"%ls\",\"%ls\"]}",
             name(0),name(1),input(0),input(1));
    return sender->PostWebMessageAsJson(response);
}

HRESULT reportGraphics(ICoreWebView2* sender,HRESULT hr=S_OK,int ack=-1) {
    const auto g=preview.stats();
    wchar_t response[480];
    swprintf(response,480,
        L"{\"type\":\"graphics\",\"active\":%d,\"warp\":%d,\"textures\":%u,\"slots\":%u,"
        L"\"ack\":%d,\"shared\":%u,\"frames\":%u,\"rate\":%d,\"offset\":%d,"
        L"\"bytes\":%u,\"uploads\":%u,\"measured\":%d,\"local\":%llu,\"nonlocal\":%llu,\"error\":%lu}",
        int(preview.active()),int(g.warp),g.textures,g.slots,ack,g.sharedUploads,g.frames,
        g.motionRate,g.offsetMilli,g.bytes,g.uploads,int(g.measured),
        g.local,g.nonlocal,FAILED(hr)?static_cast<unsigned long>(hr):0UL);
    return sender->PostWebMessageAsJson(response);
}

// Private committed bytes, not working-set or GPU memory.
unsigned long long privateBytes(HANDLE process) {
    PROCESS_MEMORY_COUNTERS_EX counters{};
    counters.cb=sizeof counters;
    if (!GetProcessMemoryInfo(process,reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),
                              sizeof counters)) return 0;
    return counters.PrivateUsage;
}

HRESULT reportMemory(ICoreWebView2* sender) {
    UINT32 total=0, measured=0;
    unsigned long long bytes=0;
    ICoreWebView2ProcessInfoCollection* processes=nullptr;
    if (processSource && SUCCEEDED(processSource->GetProcessInfos(&processes)) && processes) {
        processes->get_Count(&total);
        for (UINT32 i=0;i<total;++i) {
            ICoreWebView2ProcessInfo* info=nullptr;
            if (FAILED(processes->GetValueAtIndex(i,&info)) || !info) continue;
            INT32 pid=0;
            info->get_ProcessId(&pid);
            info->Release();
            if (pid<=0) continue;
            HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
            if (!process) continue;
            const auto used=privateBytes(process);
            CloseHandle(process);
            if (used) {bytes+=used; ++measured;}
        }
        processes->Release();
    }
    wchar_t response[220];
    swprintf(response,220,L"{\"type\":\"memory\",\"host\":%llu,\"web\":%llu,\"measured\":%u,\"total\":%u}",
             privateBytes(GetCurrentProcess()),bytes,measured,total);
    return sender->PostWebMessageAsJson(response);
}

HRESULT reportRoom(ICoreWebView2* sender,bool reply=false) {
    HRESULT hr=preview.layout(spatial,workspace);
    if(FAILED(hr)) {closePreview();reportGraphics(sender,hr);}
    std::wostringstream json;
    json<<L"{\"type\":\"room\",\"active\":"<<int(spatial)
        <<L",\"reply\":"<<int(reply)<<L",\"focus\":"<<workspace.focused()<<L",\"poses\":[";
    for(int i=0;i<2;++i) {
        const auto p=workspace.view(i);
        if(i) json<<L",";
        json<<L"["<<std::lround(1000*p.centre.x)<<L","<<std::lround(1000*p.centre.y)
            <<L","<<std::lround(1000*p.distance)<<L","<<std::lround(p.yaw)
            <<L","<<std::lround(1000*p.width)<<L"]";
    }
    const auto& eye=workspace.camera();
    json<<L"],\"camera\":["<<std::lround(eye.x*1000)<<L","<<std::lround(eye.y*1000)
        <<L","<<std::lround(eye.z*1000)<<L","<<std::lround(eye.yaw)<<L","
        <<std::lround(eye.pitch)<<L","<<std::lround(eye.roll)<<L"]}";
    return sender->PostWebMessageAsJson(json.str().c_str());
}

HRESULT message(ICoreWebView2* sender,ICoreWebView2WebMessageReceivedEventArgs* args) {
    LPWSTR url=nullptr;
    args->get_Source(&url);
    bool allowed=localPage(url);
    CoTaskMemFree(url);
    if (!allowed) return S_OK;
    LPWSTR raw=nullptr;
    if (FAILED(args->TryGetWebMessageAsString(&raw)) || !raw) return S_OK;
    std::wstring command(raw);
    CoTaskMemFree(raw);
    if (command==L"memory") {
        if(preview.active()) reportGraphics(sender);
        return reportMemory(sender);
    }
    if(command==L"source:cancel") {
        picker.clear();
        return S_OK;
    }
    if(spatial && command.starts_with(L"source:") && command.size()<64) {
        std::wistringstream input(command);
        std::wstring action;
        int index;
        wchar_t extra;
        if(!(input>>action>>index) || (index!=0 && index!=1)) return S_OK;
        if(action==L"source:list" && !(input>>extra))
            return sender->PostWebMessageAsJson(picker.list(index,!testing).c_str());
        if((action==L"source:control" || action==L"source:arrange") && !(input>>extra)) {
            preview.enableInput(index,action==L"source:control");
            return reportSources(sender);
        }
        HRESULT hr=S_OK;
        if(action==L"source:stop" && !(input>>extra)) {
            if(preview.active()) hr=preview.share(index,nullptr);
        } else if(action==L"source:start") {
            unsigned generation,choice;
            if(!(input>>generation>>choice) || (input>>extra)) return S_OK;
            HWND source=picker.take(index,generation,choice);
            if(!source || testing) return reportSources(sender,index);
            if(!preview.active()) {
                hr=preview.open(window,false,false);
                if(SUCCEEDED(hr)) hr=preview.layout(true,workspace);
                if(SUCCEEDED(hr)) reportGraphics(sender);
            }
            if(SUCCEEDED(hr)) hr=preview.share(index,source);
            if(SUCCEEDED(hr) && preview.capturing() && !SetTimer(window,captureTimer,33,nullptr)) hr=E_FAIL;
        } else return S_OK;
        if(!preview.capturing()) KillTimer(window,captureTimer);
        if(FAILED(hr)) {closePreview();return reportGraphics(sender,hr);}
        return reportSources(sender);
    }
    if(command==L"gpu:open" || (testing && command==L"gpu:warp")) {
        HRESULT hr=preview.open(window,testing,command==L"gpu:warp");
        if(SUCCEEDED(hr)) hr=preview.layout(spatial,workspace);
        if(FAILED(hr)) closePreview();
        return reportGraphics(sender,hr);
    }
    if(command==L"xr:stop") {
        preview.stopXR();
        return reportXR(sender,L"idle");
    }
    if(command==L"xr:start") {
        if(!spatial) return reportXR(sender,L"idle");
        if(testing && !wcsstr(GetCommandLineW(),L" --expect-no-xr")) return reportXR(sender,L"test");
        const auto status=preview.startXR(window,workspace,testing);
        if(!preview.active()) closePreview();
        reportGraphics(sender);
        return reportXR(sender,status);
    }
    if(command.starts_with(L"room:")) {
        if(command==L"room:on") spatial=true;
        if(command==L"room:off") {
            spatial=false;
            picker.clear();
            KillTimer(window,captureTimer);
            preview.stopXR();
            reportXR(sender,L"idle");
        }
        if(command==L"room:reset") workspace.resetPanels();
        if(command.starts_with(L"room:camera ") && command.size()<80) {
            std::wistringstream input(command.substr(12));
            int x,y,z,yaw,pitch,roll;
            wchar_t extra;
            if((input>>x>>y>>z>>yaw>>pitch>>roll) && !(input>>extra))
                workspace.setCamera({x/1000.f,y/1000.f,z/1000.f,float(yaw),float(pitch),float(roll)});
        }
        if(command.starts_with(L"room:pose ") && command.size()<120) {
            std::wistringstream input(command.substr(10));
            int focus;
            xoros::Surface poses[2];
            bool valid=bool(input>>focus) && (focus==0 || focus==1);
            for(auto& pose:poses) {
                int x,y,z,yaw,width;
                if(!(input>>x>>y>>z>>yaw>>width)) {valid=false;break;}
                pose={{x/1000.f,y/1000.f},width/1000.f,z/1000.f,float(yaw)};
            }
            // Validate both poses before committing a restored layout.
            auto next=workspace;
            wchar_t extra;
            if(valid && !(input>>extra) && next.setPose(1-focus,poses[1-focus]) &&
                next.setPose(focus,poses[focus])) workspace=next;
        }
        return reportRoom(sender,true);
    }
    if(command==L"gpu:close") {
        closePreview();
        return reportGraphics(sender);
    }
    if(command==L"gpu:buffer") {
        if(sharePixels(sender)) return S_OK;
        return sender->PostWebMessageAsJson(L"{\"type\":\"fallback\"}");
    }
    if(command.starts_with(L"motion:") && command.size()==15 && command[10]==L':' &&
       command.find_first_not_of(L"0123456789",11)==std::wstring::npos &&
       command.find_first_not_of(L"0123456789",7)==10) {
        const int rate=std::stoi(command.substr(7,3));
        const unsigned phase=std::stoul(command.substr(11));
        return reportGraphics(sender,preview.animate(rate,phase),3);
    }
    if(command.size()>=6 && command.starts_with(L"gpu:") && command[4]>=L'0' &&
       command[4]<=L'2' && command[5]==L':') {
        const unsigned slot=command[4]-L'0';
        const auto data=std::wstring_view(command).substr(6);
        BYTE* pixels=nullptr;
        if(data==L"shared" && (!transfer || FAILED(transfer->get_Buffer(&pixels))))
            return reportGraphics(sender,E_INVALIDARG,slot);
        HRESULT hr=preview.update(slot,data,pixels);
        if(FAILED(hr)) closePreview();
        return reportGraphics(sender,hr,slot);
    }
    if(testing && (command==L"gpu:verify" || command==L"gpu:stereo")) {
        const auto info=preview.stats();
        const bool ok=preview.verifyPixels(command==L"gpu:stereo");
        if(ok && info.warp) verifiedSoftware=true;
        if(ok && !info.warp && info.measured) verifiedHardware=true;
        return sender->PostWebMessageAsJson(ok?L"{\"type\":\"pixels\",\"ok\":true}":L"{\"type\":\"pixels\",\"ok\":false}");
    }
    if (command==L"volume-preset") {
        xoros::VolumeParams preset;
        preset.volume_width_t=40;
        preset.fill_color_t="#ffb454";
        const std::wstring color(preset.fill_color_t.begin(),preset.fill_color_t.end());
        wchar_t response[160];
        swprintf(response,160,L"{\"type\":\"volume\",\"params\":{\"volume_width_t\":%.0f,\"fill_color_t\":\"%ls\"}}",
                 preset.volume_width_t,color.c_str());
        return sender->PostWebMessageAsJson(response);
    }
    if (command==L"grow") workspace.scale(1.1f);
    else if (command==L"shrink") workspace.scale(1.f/1.1f);
    else if (command==L"reset") {
        const int i=workspace.focused();
        auto pose=workspace.view(i);
        pose.width=1.28f;
        workspace.setPose(i,pose);
    }
    else if (testing && command==L"verified") {
        result=verifiedSoftware && !preview.active()?0:8;
        if(std::wstring(GetCommandLineW()).find(L"--require-hardware")!=std::wstring::npos &&
           !verifiedHardware) result=9;
        PostMessageW(window,WM_CLOSE,0,0);
        return S_OK;
    } else if (command!=L"state") return S_OK;

    reportRoom(sender);
    const auto panel=workspace.view(workspace.focused());
    wchar_t json[160];
    swprintf(json,160,L"{\"type\":\"surface\",\"widthMm\":%d,\"heightMm\":%d}",
             int(panel.width*1000+.5f),int(panel.height()*1000+.5f));
    return sender->PostWebMessageAsJson(json);
}

void resize() {
    RECT bounds{};
    if(controller && GetClientRect(window,&bounds)) controller->put_Bounds(bounds);
}

HRESULT ready(HRESULT hr,ICoreWebView2Controller* ctrl) {
    if (FAILED(hr)||!ctrl) {fail(L"WebView2-Controller",hr);return S_OK;}
    controller=ctrl;
    controller->AddRef();
    resize();
    static Handler<ICoreWebView2NavigationStartingEventHandler,ICoreWebView2*,ICoreWebView2NavigationStartingEventArgs*>
        guard(L"{9adbe429-f36d-432b-9ddc-f8881fbd76e3}",navigation);
    static Handler<ICoreWebView2WebMessageReceivedEventHandler,ICoreWebView2*,ICoreWebView2WebMessageReceivedEventArgs*>
        bridge(L"{57213f19-00e6-49fa-8e07-898ea01ecbd2}",message);
    EventRegistrationToken token{};
    if (FAILED(hr=ctrl->get_CoreWebView2(&view)) ||
        FAILED(hr=view->add_NavigationStarting(&guard,&token)) ||
        FAILED(hr=view->add_WebMessageReceived(&bridge,&token)) ||
        FAILED(hr=view->Navigate(page.c_str()))) fail(L"Elementstudio laden",hr);
    return S_OK;
}

HRESULT environment(HRESULT hr,ICoreWebView2Environment* env) {
    if (SUCCEEDED(hr) && env) {
        IID iid{};
        IIDFromString(L"{d6eb91dd-c3d2-45e5-bd29-6dc2bc4de9cf}",&iid);
        env->QueryInterface(iid,reinterpret_cast<void**>(&processSource));
    }
    static Handler<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler,HRESULT,ICoreWebView2Controller*>
        completion(L"{6c4819f3-c9b7-4260-8127-c9f5bde7f68c}",ready);
    if (FAILED(hr)||!env||FAILED(hr=env->CreateCoreWebView2Controller(window,&completion)))
        fail(L"WebView2 initialisieren",hr);
    return S_OK;
}

LRESULT CALLBACK events(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    switch(msg) {
    case lumen::previewFocused:
        if(wp<2 && view && preview.inputState(unsigned(wp))==lumen::InputState::focused) {
            workspace.setPose(int(wp),workspace.view(int(wp)));
            reportRoom(view);
            reportSources(view);
        }
        return 0;
    case lumen::previewClosed:
        closePreview();
        if(view) reportGraphics(view);
        return 0;
    case WM_SIZE: resize(); break;
    case WM_MOVE: if(controller) controller->NotifyParentWindowPositionChanged(); break;
    case WM_SETFOCUS: if(controller) controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); break;
    case WM_TIMER:
        if(testing && wp==42) {result=2;DestroyWindow(hwnd);return 0;}
        if(wp==captureTimer && view) {
            bool changed=false;
            const auto hr=preview.pollSources(changed);
            if(FAILED(hr)) {closePreview();reportGraphics(view,hr);}
            else if(changed) reportSources(view);
            if(!preview.capturing()) KillTimer(window,captureTimer);
            return 0;
        }
        break;
    case WM_DESTROY:
        closePreview();
        if(controller) controller->Close();
        if(view) view->Release();
        if(controller) controller->Release();
        if(processSource) processSource->Release();
        processSource=nullptr;
        view=nullptr; controller=nullptr;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
}

int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR args,int show) {
    testing=std::wstring(GetCommandLineW()).find(L" --self-test") != std::wstring::npos;
    SetProcessDPIAware();
    wchar_t exe[MAX_PATH],local[MAX_PATH],uri[2048];
    DWORD size=2048;
    auto length=GetModuleFileNameW(nullptr,exe,MAX_PATH);
    auto n=GetEnvironmentVariableW(L"LOCALAPPDATA",local,MAX_PATH);
    if(!length||length>=MAX_PATH||!n||n>=MAX_PATH) return 3;
    PathRemoveFileSpecW(exe);
    auto file=std::wstring(exe)+L"\\web\\index.html";
    if(!PathFileExistsW(file.c_str())||FAILED(UrlCreateFromPathW(file.c_str(),uri,&size,0))) {
        if(!testing) MessageBoxW(nullptr,L"web\\index.html fehlt neben der EXE.",L"Lumen",MB_ICONERROR);
        return 4;
    }
    page=uri;
    if(testing) page+=L"?selftest=1";
    if(FAILED(RoInitialize(RO_INIT_SINGLETHREADED))) return 5;
    WNDCLASSW wc{};
    wc.hInstance=instance;wc.lpfnWndProc=events;wc.lpszClassName=L"XorosWebHost";
    wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
    if(!RegisterClassW(&wc)) return 6;
    window=CreateWindowW(wc.lpszClassName,L"Lumen | Elementstudio",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,1280,920,nullptr,nullptr,instance,nullptr);
    if(!window) return 7;
    if(testing) SetTimer(window,42,25000,nullptr);
    else ShowWindow(window,show);
    static Handler<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler,HRESULT,ICoreWebView2Environment*>
        completion(L"{4e8a3389-c9d8-4bd2-b6b5-124fee6cc14d}",environment);
    auto profile=std::wstring(local)+(testing?L"\\XOROS\\Test":L"\\XOROS\\WebView2");
    HRESULT hr=CreateCoreWebView2EnvironmentWithOptions(nullptr,profile.c_str(),nullptr,&completion);
    if(FAILED(hr)) fail(L"WebView2 Runtime starten",hr);
    MSG msg{};
    // The D3D immediate context stays on the UI thread. xrWaitFrame paces
    // active sessions. While waiting for READY, only poll events at 20 Hz.
    for(;;) {
        if(!preview.renderingXR())
            MsgWaitForMultipleObjectsEx(0,nullptr,preview.hasXR()?50:INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        for(int i=0;i<32 && PeekMessageW(&msg,nullptr,0,0,PM_REMOVE);++i) {
            if(msg.message==WM_QUIT) break;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if(msg.message==WM_QUIT) break;
        bool changed=false;
        if(const auto state=preview.tickXR(workspace,changed);state && view) reportXR(view,state);
        if(changed && view) reportRoom(view);
    }
    RoUninitialize();
    return testing ? result : 0;
}
