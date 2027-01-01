#pragma once
#include "workspace.hpp"

namespace xoros {
// Right-handed eye pose in metres, looking down -Z. Frustum bounds are
// tangents of the four signed field-of-view angles, not full opening angles.
struct Eye {
    float x=0,y=0,z=0;
    float qx=0,qy=0,qz=0,qw=1;
    float left=-1,right=1,down=-1,up=1;

    bool valid() const {
        return std::isfinite(x) && std::isfinite(y) && std::isfinite(z) &&
            std::abs(qx*qx+qy*qy+qz*qz+qw*qw-1)<.001f &&
            std::isfinite(right-left) && right>left &&
            std::isfinite(up-down) && up>down;
    }

    Surface::Clip project(Camera::ViewPoint p) const {
        // Change basis once, then rotate by the conjugate of the eye orientation.
        const float a=p.x-x,b=p.y-y,c=-p.z-z;
        const float i=2*(qy*c-qz*b),j=2*(qz*a-qx*c),k=2*(qx*b-qy*a);
        const float u=a-qw*i+qy*k-qz*j;
        const float v=b-qw*j+qz*i-qx*k;
        const float d=-(c-qw*k+qx*j-qy*i);
        return {(2*u-(right+left)*d)/(right-left),
                (2*v-(up+down)*d)/(up-down),d-.1f,d};
    }
};
}
