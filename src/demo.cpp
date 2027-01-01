#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <cstdio>
#include <initializer_list>
#include <xoros/workspace.hpp>

static xoros::Workspace room;

struct Wall {
    int w, h;
    float unit;
    explicit Wall(HWND window) {
        RECT r{};
        GetClientRect(window, &r);
        w = r.right; h = r.bottom;
        unit = 1 + std::fmin(w / 3.4f, h / 2.2f);
    }
    xoros::Point point(LPARAM p) const {
        return {(GET_X_LPARAM(p)-w/2)/unit, (h/2-GET_Y_LPARAM(p))/unit};
    }
};

void fill(HDC dc, RECT r, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
}

void label(HDC dc, RECT r, const char* text, int size, COLORREF color) {
    auto font = CreateFontA(-size,0,0,0,FW_MEDIUM,0,0,0,DEFAULT_CHARSET,0,0,
                            CLEARTYPE_QUALITY,0,"Segoe UI");
    auto old = SelectObject(dc, font);
    SetTextColor(dc, color);
    DrawTextA(dc,text,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    SelectObject(dc,old);
    DeleteObject(font);
}

void paint(HWND hwnd, Wall a) {
    PAINTSTRUCT ps{};
    auto dest = BeginPaint(hwnd,&ps);
    auto dc = CreateCompatibleDC(dest);
    auto bmp = CreateCompatibleBitmap(dest,a.w,a.h);
    auto prev = SelectObject(dc,bmp);
    SetBkMode(dc,TRANSPARENT);
    fill(dc,{0,0,a.w,a.h},RGB(12,18,30));
    for(int x=a.w/2%32;x<a.w;x+=32)
        for(int y=a.h/2%32;y<a.h;y+=32)
            fill(dc,{x,y,x+2,y+2},RGB(38,51,70));
    auto white = RGB(235,243,255), mint = RGB(88,234,201);
    label(dc,{0,10,a.w,70},"Lumen    /    STUDIO  01",19,mint);
    SYSTEMTIME now{};
    GetLocalTime(&now);
    char clock[32];
    std::snprintf(clock,sizeof clock,"%02d:%02d:%02d",now.wHour,now.wMinute,now.wSecond);
    for(int i : {1-room.focused(),room.focused()}) {
        auto s = room.view(i);
        int x=a.w/2+int(a.unit*s.centre.x), y=a.h/2-int(a.unit*s.centre.y);
        int u=int(a.unit*s.width/2), v=int(a.unit*s.height()/2);
        RECT r{x-u,y-v,x+u,y+v};
        auto accent = i ? RGB(173,155,255) : mint;
        fill(dc,r,i==room.focused()?accent:RGB(63,77,102));
        InflateRect(&r,-2,-2);
        fill(dc,r,i?RGB(35,32,58):RGB(19,43,51));
        label(dc,{x-u,y-v,x+u,y-v/3},i?"02   /   ENTWICKLUNG":"01   /   LIVE",v/6,accent);
        label(dc,{x-u,y-v/2,x+u,y+v},i?"< hello, Lumen />":clock,i?v/4:v/2,white);
    }
    label(dc,{0,a.h-65,a.w,a.h-10},"Ziehen   /   Mausrad: Fokus skalieren   /   Esc: Abbrechen   /   R: Reset",16,white);
    BitBlt(dest,0,0,a.w,a.h,dc,0,0,SRCCOPY);
    SelectObject(dc,prev);
    DeleteObject(bmp);
    DeleteDC(dc);
    EndPaint(hwnd,&ps);
}

LRESULT CALLBACK handle(HWND hwnd,UINT msg,WPARAM key,LPARAM p) {
    Wall wall(hwnd);
    switch(msg) {
    case WM_CREATE: SetTimer(hwnd,1,200,nullptr); break;
    case WM_TIMER: break;
    case WM_PAINT: paint(hwnd,wall); return 0;
    case WM_LBUTTONDOWN:
        if(room.grab(wall.point(p))) SetCapture(hwnd);
        break;
    case WM_MOUSEMOVE:
        if(!room.moving()) return 0;
        room.move(wall.point(p)); break;
    case WM_LBUTTONUP:
        room.move(wall.point(p)); room.release(); ReleaseCapture(); break;
    case WM_CAPTURECHANGED: room.cancel(); break;
    case WM_MOUSEWHEEL: room.scale(GET_WHEEL_DELTA_WPARAM(key)>0?1.1f:1/1.1f); break;
    case WM_KEYDOWN:
        if(key==VK_ESCAPE || key=='R') {
            room.cancel(); ReleaseCapture();
            if(key=='R') room={};
        }
        break;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    default: return DefWindowProcA(hwnd,msg,key,p);
    }
    InvalidateRect(hwnd,nullptr,FALSE);
    return 0;
}

int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR,int show) {
    WNDCLASSA wc{};
    wc.lpfnWndProc=handle;
    wc.hInstance=instance;
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    wc.lpszClassName="XorosStudio";
    if(!RegisterClassA(&wc)) return 1;
    auto hwnd=CreateWindowA(wc.lpszClassName,"Lumen | Wand-Simulation",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,1050,680,nullptr,nullptr,instance,nullptr);
    if(!hwnd) return 2;
    ShowWindow(hwnd,show);
    MSG msg{};
    while(GetMessage(&msg,nullptr,0,0)>0) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 0;
}

