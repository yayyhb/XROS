#define NOMINMAX
#include <windows.h>
#include <shlwapi.h>
#include <psapi.h>
#include <WebView2.h>
#include <xoros/workspace.hpp>
#include <string>
#include <cwchar>
#include "volume.hpp"
#include "preview.hpp"

namespace {
HWND window;
ICoreWebView2Controller* controller;
ICoreWebView2* view;
ICoreWebView2Environment8* processSource;
xoros::Workspace workspace;
std::wstring page;
bool testing;
lumen::Preview preview;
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

HRESULT navigation(ICoreWebView2*,ICoreWebView2NavigationStartingEventArgs* args) {
    LPWSTR url=nullptr;
    args->get_Uri(&url);
    bool allowed=localPage(url);
    CoTaskMemFree(url);
    if(allowed) preview.close();
    return args->put_Cancel(!allowed);
}

HRESULT reportGraphics(ICoreWebView2* sender,HRESULT hr=S_OK) {
    const auto g=preview.stats();
    wchar_t response[480];
    swprintf(response,480,
        L"{\"type\":\"graphics\",\"active\":%d,\"warp\":%d,\"textures\":%u,\"slots\":%u,"
        L"\"bytes\":%u,\"uploads\":%u,\"measured\":%d,\"local\":%llu,\"nonlocal\":%llu,\"error\":%lu}",
        int(preview.active()),int(g.warp),g.textures,g.slots,g.bytes,g.uploads,int(g.measured),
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
    if(command==L"gpu:open" || (testing && command==L"gpu:warp"))
        return reportGraphics(sender,preview.open(window,testing,command==L"gpu:warp"));
    if(command==L"gpu:close") {
        preview.close();
        return reportGraphics(sender);
    }
    if(command.size()>=6 && command.starts_with(L"gpu:") && command[4]>=L'0' &&
       command[4]<=L'2' && command[5]==L':') {
        HRESULT hr=preview.update(command[4]-L'0',std::wstring_view(command).substr(6));
        if(FAILED(hr)) preview.close();
        return reportGraphics(sender,hr);
    }
    if(testing && command==L"gpu:verify") {
        const auto info=preview.stats();
        const bool ok=preview.verifyPixels();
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
    else if (command==L"reset") workspace={};
    else if (testing && command==L"verified") {
        result=verifiedSoftware && !preview.active()?0:8;
        if(std::wstring(GetCommandLineW()).find(L"--require-hardware")!=std::wstring::npos &&
           !verifiedHardware) result=9;
        PostMessageW(window,WM_CLOSE,0,0);
        return S_OK;
    } else if (command!=L"state") return S_OK;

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
    case lumen::previewClosed:
        preview.close();
        if(view) reportGraphics(view);
        return 0;
    case WM_SIZE: resize(); break;
    case WM_MOVE: if(controller) controller->NotifyParentWindowPositionChanged(); break;
    case WM_SETFOCUS: if(controller) controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); break;
    case WM_TIMER: if(testing && wp==42) {result=2;DestroyWindow(hwnd);} break;
    case WM_DESTROY:
        preview.close();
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
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) return 5;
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
    while(GetMessageW(&msg,nullptr,0,0)>0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    CoUninitialize();
    return testing ? result : 0;
}
