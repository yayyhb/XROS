#pragma once
#include <cmath>

namespace xoros {
// Coordinates in metres relative to the wall's centre. Y points up.
struct Point {
    float x, y;
    bool valid() const { return std::isfinite(x) && std::isfinite(y); }
};

struct Surface {
    Point centre;
    float width;
    float height() const { return width * 9 / 16; }
    bool contains(Point p) const {
        return std::abs(p.x - centre.x) <= width / 2 &&
               std::abs(p.y - centre.y) <= height() / 2;
    }
};

class Workspace {
    Surface panels[2] = {{{-.72f, 0}, 1.28f}, {{.72f, 0}, 1.28f}};
    int front = 0;
    bool dragging = false;
    Point offset{}, preview{};

public:
    int focused() const { return front; }
    bool moving() const { return dragging; }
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
