#pragma once
#include <cmath>

namespace xoros {
// Coordinates in metres relative to the wall's centre. Y points up.
struct Point {
    float x, y;
    bool valid() const { return std::isfinite(x) && std::isfinite(y); }
};

// Right, up, forward in metres. Angles in degrees, positive right/up/clockwise.
struct Camera {
    float x=0,y=0,z=0,yaw=0,pitch=0,roll=0;
    struct ViewPoint {float x,y,z;};
    bool valid() const {
        return std::abs(x)<=1 && std::abs(y)<=.6f && z>=-1 && z<=.4f &&
               std::abs(yaw)<=60 && std::abs(pitch)<=40 && std::abs(roll)<=30;
    }
    ViewPoint toView(ViewPoint p) const {
        constexpr float rad=.01745329252f;
        const auto turn=[](float& a,float& b,float angle) {
            const float c=std::cos(angle),s=std::sin(angle);
            const float first=a*c-b*s;
            b=a*s+b*c;
            a=first;
        };
        p.x-=x; p.y-=y; p.z-=z;
        turn(p.x,p.z,yaw*rad);
        turn(p.y,p.z,pitch*rad);
        turn(p.x,p.y,roll*rad);
        return p;
    }
};

struct Surface {
    Point centre;
    float width;
    float distance=1.8f;
    float yaw=0; // Degrees. Positive turns the right edge away from the viewer.
    struct Clip { float x,y,z,w; };
    float height() const { return width * 9 / 16; }
    Camera::ViewPoint worldCorner(int index) const {
        const float radians=yaw*0.01745329252f;
        const float u=(index&1 ? .5f : -.5f)*width;
        const float v=(index&2 ? -.5f : .5f)*height();
        const float depth=distance+u*std::sin(radians);
        return {centre.x+u*std::cos(radians),centre.y+v,depth};
    }
    // 90 degree horizontal field of view, 2:1 viewport, near plane at 10 cm.
    Clip corner(int index,const Camera& camera={}) const {
        const auto p=camera.toView(worldCorner(index));
        return {p.x,2*p.y,p.z-.1f,p.z};
    }
    bool contains(Point p) const {
        return std::abs(p.x - centre.x) <= width / 2 &&
               std::abs(p.y - centre.y) <= height() / 2;
    }
};

class Workspace {
    Camera eye;
    Surface panels[2] = {{{-.72f, 0}, 1.28f}, {{.72f, 0}, 1.28f}};
    int front = 0;
    bool dragging = false;
    Point offset{}, preview{};

public:
    const Camera& camera() const { return eye; }
    bool setCamera(Camera next) {
        if(!next.valid()) return false;
        eye=next;
        return true;
    }
    void resetPanels() {
        const auto saved=eye;
        *this=Workspace{};
        eye=saved;
    }
    int focused() const { return front; }
    bool moving() const { return dragging; }
    bool setPose(int i,Surface pose) {
        if (dragging || i<0 || i>1 || !pose.centre.valid() ||
            std::abs(pose.centre.x)>1.2f || std::abs(pose.centre.y)>.6f ||
            !(pose.width>=.3f && pose.width<=3.f && pose.distance>=1.5f &&
              pose.distance<=4.f && std::abs(pose.yaw)<=40.f)) return false;
        panels[i]=pose;
        front=i;
        return true;
    }
    Surface view(int i) const {
        Surface s = panels[i];
        if (dragging && i == front) s.centre = preview;
        return s;
    }
    bool grab(Point p) {
        if (dragging || !p.valid()) return false;
        if (!panels[front].contains(p)) {
            if (!panels[1-front].contains(p)) return false;
            front = 1-front;
        }
        preview = panels[front].centre;
        offset = {p.x - preview.x, p.y - preview.y};
        dragging = true;
        return true;
    }
    void move(Point p) {
        if (!dragging) return;
        if (!p.valid()) return cancel();
        preview = {p.x - offset.x, p.y - offset.y};
    }
    void release() {
        if (dragging) panels[front].centre = preview;
        dragging = false;
    }
    void cancel() { dragging = false; }
    void scale(float factor) {
        float width = panels[front].width * factor;
        if (!dragging && width >= .3f && width <= 3.f)
            panels[front].width = width;
    }
};
}
