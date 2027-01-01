#pragma once
#include "workspace.hpp"
#include <algorithm>
#include <array>
#include <cstdint>

namespace xoros {
// Full image extent in panel UVs. Rendering and picking share the same fit.
struct ImageArea {
    float width{},height{};
    static ImageArea fit(float aspect) {
        if(!(aspect>0 && std::isfinite(aspect))) return {};
        constexpr float w=.97525f,h=.956f;
        const float ratio=aspect/((16.f/9)*w/h);
        return {w*std::min(1.f,ratio),h*std::min(1.f,1/ratio)};
    }
    bool map(Point uv,Point& image) const {
        if(!(width>0 && height>0)) return false;
        image={(uv.x-.5f)/width+.5f,(uv.y-.5f)/height+.5f};
        return image.x>=0 && image.x<1 && image.y>=0 && image.y<1;
    }
};

enum class PointerKind { none, focus, click, wheel };
struct PointerAction {
    PointerKind kind=PointerKind::none;
    int slot=-1;
    Point image{};
    int steps=0;
};
struct InputTargets {
    std::array<ImageArea,2> area{};
    unsigned enabled=0;
    int focused=-1;
    std::uint64_t millis=0;
    bool allows(int i) const { return i>=0 && i<2 && (enabled&(1u<<i)); }
};

// A tap is decided on release. No OS button is ever held down during a
// pinch. Moving beyond the tap threshold permanently disqualifies the tap.
class PointerGesture {
    int index=-1;
    Point origin{};
    float scrollY=0;
    bool focusOnly=false,tap=false;
    std::uint64_t start=0;
public:
    bool active() const { return index>=0; }
    void cancel() { index=-1; }
    void begin(int slot,Point image,const InputTargets& targets) {
        index=slot;
        origin=image;
        scrollY=image.y;
        start=targets.millis;
        focusOnly=slot!=targets.focused;
        tap=true;
    }
    PointerAction move(int slot,Point image,bool released,const InputTargets& targets) {
        if(slot!=index || !targets.allows(slot) || !image.valid() ||
           focusOnly!=(targets.focused!=index) || targets.millis<start) {
            cancel();
            return {};
        }
        const float dx=std::abs(image.x-origin.x),dy=std::abs(image.y-origin.y);
        if(dx>.015f || dy>.02f || targets.millis-start>450) tap=false;
        if(released) {
            cancel();
            if(tap) return {focusOnly?PointerKind::focus:PointerKind::click,slot,origin};
            return {};
        }
        if(!focusOnly && dx<.08f) {
            // Moving the hand up moves the page up (negative wheel delta).
            constexpr float step=.055f;
            const int ticks=int((image.y-scrollY)/step);
            if(ticks) {
                scrollY+=ticks*step;
                tap=false;
                return {PointerKind::wheel,slot,origin,std::clamp(ticks,-3,3)};
            }
        }
        return {};
    }
};
}
