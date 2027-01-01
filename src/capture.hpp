#pragma once
#include <windows.h>
#include <d3d11.h>
#include <memory>
#include "window_input.hpp"

namespace lumen {
enum class SourceState { svg, waiting, live, minimized, closed, unavailable, error };

// A source owns its Windows capture session and the most recent GPU copy.
// Both eyes and the desktop read this copy on the host's D3D thread.
class WindowCapture {
    struct Impl;
    std::unique_ptr<Impl> data;
    SourceState status=SourceState::svg;
    HRESULT error=S_OK;
public:
    WindowCapture();
    ~WindowCapture();
    WindowCapture(const WindowCapture&)=delete;
    WindowCapture& operator=(const WindowCapture&)=delete;
    HRESULT start(HWND window,ID3D11Device* device);
    void stop();
    bool active() const;
    SourceState state() const;
    HRESULT lastError() const { return error; }
    bool poll(ID3D11DeviceContext* context);
    ID3D11ShaderResourceView* image() const;
    float aspect() const;
    InputState inputState() const;
    void enableInput(bool enabled);
    void blur();
    bool dispatch(const xoros::PointerAction& action);
};
}
