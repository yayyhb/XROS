#pragma once
#include <windows.h>
#include <dwmapi.h>
#include <sstream>
#include <string>
#include <vector>

namespace lumen {
// A short-lived snapshot for one local picker. The WebView never supplies
// HWNDs and never receives pixels. A changed window requires a new selection.
class WindowList {
    struct Choice {
        HWND hwnd{};
        DWORD pid{},thread{};
        std::wstring title;
    };
    std::vector<Choice> entries;
    unsigned generation=0;
    int slot=-1;

    static bool describe(HWND hwnd,Choice& row) {
        row.hwnd=hwnd;
        row.thread=GetWindowThreadProcessId(hwnd,&row.pid);
        if(!row.thread || row.pid==GetCurrentProcessId() || hwnd==GetShellWindow() ||
           !IsWindowVisible(hwnd) || IsIconic(hwnd) || GetAncestor(hwnd,GA_ROOT)!=hwnd ||
           (GetWindowLongPtrW(hwnd,GWL_EXSTYLE)&WS_EX_TOOLWINDOW)) return false;
        DWORD cloaked=0;
        if(SUCCEEDED(DwmGetWindowAttribute(hwnd,DWMWA_CLOAKED,&cloaked,sizeof cloaked)) &&
           cloaked) return false;
        wchar_t title[1024]{};
        const int length=GetWindowTextW(hwnd,title,1024);
        if(length<=0 || length>=1023) return false;
        row.title.assign(title,length);
        return true;
    }
    static BOOL CALLBACK collect(HWND hwnd,LPARAM param) {
        auto& list=*reinterpret_cast<WindowList*>(param);
        Choice row;
        if(describe(hwnd,row)) list.entries.push_back(std::move(row));
        return TRUE;
    }
public:
    void clear() { entries.clear();slot=-1; }
    std::wstring list(int index,bool enumerate) {
        clear();
        slot=index;
        ++generation;
        if(enumerate) EnumWindows(collect,reinterpret_cast<LPARAM>(this));
        std::wostringstream json;
        json<<L"{\"type\":\"windows\",\"index\":"<<index<<L",\"generation\":"<<generation<<L",\"titles\":[";
        constexpr wchar_t hex[]=L"0123456789abcdef";
        for(size_t i=0;i<entries.size();++i) {
            if(i) json<<L",";
            json<<L"\"";
            for(wchar_t ch:entries[i].title)
                json<<L"\\u"<<hex[ch>>12]<<hex[(ch>>8)&15]<<hex[(ch>>4)&15]<<hex[ch&15];
            json<<L" (PID "<<entries[i].pid<<L")\"";
        }
        json<<L"]}";
        return json.str();
    }
    HWND take(int index,unsigned version,unsigned n) {
        if(slot!=index || generation!=version || n>=entries.size()) return nullptr;
        Choice old=std::move(entries[n]),current;
        clear();
        if(!describe(old.hwnd,current) || current.pid!=old.pid || current.thread!=old.thread ||
           current.title!=old.title) return nullptr;
        return current.hwnd;
    }
};
}
