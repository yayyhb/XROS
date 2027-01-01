#pragma once
#include <windows.h>
#include <dwmapi.h>
#include <xoros/pointer.hpp>

namespace lumen {
enum class InputState { off, enabled, focused, blocked, needsFocus };

struct SystemForeground {
    static HWND current() { return GetForegroundWindow(); }
    static void request(HWND window) { SetForegroundWindow(window); }
};

// Bind input to the capture item, never to a desktop position or a window
// selected by the WebView. The caller also checks the item's Closed event.
template<class Foreground>
class WindowInputRouter {
    HWND root;
    DWORD process,thread;
    InputState state=InputState::off;

    struct DpiScope {
        DPI_AWARENESS_CONTEXT previous;
        explicit DpiScope(DPI_AWARENESS_CONTEXT context)
            :previous(SetThreadDpiAwarenessContext(context)) {}
        ~DpiScope() { if(previous) SetThreadDpiAwarenessContext(previous); }
    };
    bool valid() const {
        DWORD pid=0,cloaked=0;
        return GetWindowThreadProcessId(root,&pid)==thread && pid==process &&
               IsWindowVisible(root) && IsWindowEnabled(root) && !IsIconic(root) &&
               SUCCEEDED(DwmGetWindowAttribute(root,DWMWA_CLOAKED,&cloaked,sizeof cloaked)) && !cloaked;
    }
    static bool matches(RECT r,int w,int h) {
        return r.right-r.left==w && r.bottom-r.top==h;
    }
    static bool fits(POINT p) {
        return p.x>=-32768 && p.x<=32767 && p.y>=-32768 && p.y<=32767;
    }
    // Windows Graphics Capture reports physical pixels. Reject mismatched
    // sizes during a resize rather than guessing at frame or DPI offsets.
    bool locate(xoros::Point image,int width,int height,HWND& dest,POINT& client,POINT& screen) const {
        if(!(image.x>=0 && image.x<1 && image.y>=0 && image.y<1)) return false;
        POINT physical{};
        {
            DpiScope dpi(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
            RECT rect{};
            if(!dpi.previous) return false;
            if(FAILED(DwmGetWindowAttribute(root,DWMWA_EXTENDED_FRAME_BOUNDS,&rect,sizeof rect)) ||
               !matches(rect,width,height)) {
                if(!GetWindowRect(root,&rect) || !matches(rect,width,height)) return false;
            }
            physical={rect.left+LONG(image.x*width),rect.top+LONG(image.y*height)};
        }
        dest=root;
        for(int depth=0;depth<32;++depth) {
            DWORD pid=0;
            if(!GetWindowThreadProcessId(dest,&pid) || pid!=process ||
               GetAncestor(dest,GA_ROOT)!=root || !IsWindowVisible(dest) || !IsWindowEnabled(dest))
                return false;
            DpiScope dpi(GetWindowDpiAwarenessContext(dest));
            screen=physical;
            if(!dpi.previous || !PhysicalToLogicalPointForPerMonitorDPI(dest,&screen)) return false;
            client=screen;
            RECT area{};
            if(!ScreenToClient(dest,&client) || !GetClientRect(dest,&area) || !PtInRect(&area,client))
                return false;
            HWND child=ChildWindowFromPointEx(dest,client,CWP_SKIPINVISIBLE|CWP_SKIPTRANSPARENT);
            if(!child) return false;
            if(child==dest) return fits(client);
            dest=child;
        }
        return false;
    }
public:
    WindowInputRouter(HWND window,DWORD pid,DWORD tid):root(window),process(pid),thread(tid) {}
    InputState mode() const { return state; }
    void enable(bool allow) { state=allow?InputState::enabled:InputState::off; }
    void blur() { if(state==InputState::focused) state=InputState::enabled; }
    void checkFocus() {
        if(state==InputState::focused && Foreground::current()!=root) blur();
    }
    bool dispatch(const xoros::PointerAction& action,int width,int height) {
        using enum xoros::PointerKind;
        if(state==InputState::off || action.kind==none) return false;
        const bool armed=state==InputState::focused;
        state=InputState::blocked;
        HWND dest{};
        POINT client{},screen{};
        if(!valid() || !locate(action.image,width,height,dest,client,screen)) return false;
        if(action.kind==focus) {
            if(Foreground::current()!=root) Foreground::request(root);
            if(Foreground::current()!=root) {
                state=InputState::needsFocus;
                return false;
            }
            state=InputState::focused;
            return true;
        }
        GUITHREADINFO info{sizeof(GUITHREADINFO)};
        if(!armed || !GetGUIThreadInfo(thread,&info) || info.hwndCapture ||
           (info.flags&(GUI_INMENUMODE|GUI_INMOVESIZE|GUI_POPUPMENUMODE|GUI_SYSTEMMENUMODE)) ||
           !valid() || Foreground::current()!=root || GetAncestor(dest,GA_ROOT)!=root) return false;
        if(action.kind==wheel) {
            if(!fits(screen) || !action.steps || std::abs(action.steps)>3 ||
               !PostMessageW(dest,WM_MOUSEWHEEL,MAKEWPARAM(0,action.steps*WHEEL_DELTA),
                             MAKELPARAM(screen.x,screen.y))) return false;
        } else if(action.kind==click) {
            const LPARAM pos=MAKELPARAM(client.x,client.y);
            if(!PostMessageW(dest,WM_LBUTTONDOWN,MK_LBUTTON,pos) ||
               !PostMessageW(dest,WM_LBUTTONUP,0,pos)) return false;
        } else return false;
        state=InputState::focused;
        return true;
    }
};
using WindowInput=WindowInputRouter<SystemForeground>;
}
