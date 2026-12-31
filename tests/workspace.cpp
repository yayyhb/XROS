#include <xoros/workspace.hpp>
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { std::printf("Failed: %s\n", #expr); return 1; } } while (false)

int main() {
    xoros::Workspace w;
    CHECK(!w.grab({0, 0}));
    CHECK(w.grab({.82f, 0}));
    CHECK(w.focused() == 1);
    w.move({1, .5f});
    CHECK(std::abs(w.view(1).centre.x - .9f) < .001f);
    w.cancel();
    w.release();
    CHECK(w.view(1).centre.x == .72f);
    CHECK(w.grab({.72f, 0}));
    w.move({-.72f, 0});
    w.release();
    CHECK(w.view(1).centre.x == -.72f);
    CHECK(w.grab({-.72f, 0}) && w.focused() == 1);
    w.move({NAN, 1});
    CHECK(!w.moving() && w.view(1).centre.y == 0);
    w.scale(1.5f);
    auto scaled = w.view(1);
    CHECK(scaled.width > 1.9f && scaled.height() == scaled.width * 9 / 16);
    w.scale(-1);
    CHECK(w.view(1).width == scaled.width && w.view(0).width == 1.28f);
    std::puts("Workspace tests passed");
}
