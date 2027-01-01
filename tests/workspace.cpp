#include <xoros/workspace.hpp>
#include <xoros/eye.hpp>
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { std::printf("Failed: %s\n", #expr); return 1; } } while (false)

int main() {
    xoros::Eye left{-.032f},right{.032f};
    const auto l=left.project({0,0,2}),r=right.project({0,0,2});
    CHECK(l.x==-r.x && l.x>0 && l.w==2 && l.z==1.9f);
    CHECK(l.x/l.w>left.project({0,0,4}).x/4);
    xoros::Eye eye;
    eye.left=-.5f;eye.up=1.5f;eye.z=-1;
    auto edge=eye.project({-.5f,1.5f,2});
    CHECK(edge.x==-1 && edge.y==1 && edge.w==1);
    CHECK(eye.project({0,0,1.05f}).z<0);
    eye={};
    eye.qy=eye.qw=std::sqrt(.5f);
    const auto turned=eye.project({-2,0,0});
    CHECK(eye.valid() && std::abs(turned.x)<.001f && std::abs(turned.w-2)<.001f);
    eye.right=eye.left;
    CHECK(!eye.valid());
    eye={};eye.qx=NAN;
    CHECK(!eye.valid());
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
    xoros::Surface pose{{0,0},1.6f,2.f,0};
    CHECK(w.setPose(0,pose) && w.focused()==0);
    auto corner=pose.corner(0);
    CHECK(std::abs(corner.x/corner.w+.4f)<.0001f && corner.y>0);
    pose.distance=4;
    CHECK(std::abs(pose.corner(0).x/pose.corner(0).w+.2f)<.0001f);
    pose.yaw=30;
    CHECK(pose.corner(0).w<pose.corner(1).w);
    CHECK(w.setPose(1,pose) && w.view(0).distance==2);
    pose.distance=NAN;
    CHECK(!w.setPose(1,pose) && w.view(1).distance==4);
    CHECK(!w.setPose(2,w.view(0)));
    CHECK(!w.setPose(0,{{0,0},3,1.4f,40}));
    CHECK(!w.setPose(0,{{0,0},1,2,-41}));
    CHECK(!w.setPose(0,{{0,0},1,2,NAN}));
    CHECK(!w.setPose(0,{{1.21f,0},1,2,0}));
    const auto old=w.view(1);
    CHECK(w.setCamera({.25f,.1f,.2f}));
    auto shifted=w.camera().toView({0,0,2});
    CHECK(shifted.x==-.25f && shifted.y==-.1f && shifted.z==1.8f);
    CHECK(w.view(1).yaw==old.yaw && w.view(1).distance==old.distance);
    CHECK(!w.setCamera({NAN}) && !w.setCamera({0,0,.5f}));
    CHECK(!w.setCamera({0,0,0,61}) && !w.setCamera({0,0,0,0,INFINITY}));
    CHECK(w.camera().x==.25f && !w.setCamera({0,0,0,0,0,31}));
    w.resetPanels();
    CHECK(w.camera().x==.25f);
    CHECK(w.setCamera({0,0,0,45}));
    CHECK(std::abs(w.camera().toView({2,0,2}).x)<.0001f);
    CHECK(w.setCamera({0,0,0,0,30}));
    CHECK(std::abs(w.camera().toView({0,1,std::sqrt(3.f)}).y)<.0001f);
    CHECK(w.setCamera({0,0,0,0,0,30}));
    CHECK(std::abs(w.camera().toView({1,0,2}).y-.5f)<.0001f);
    CHECK(w.setCamera({}) && w.view(0).corner(0,w.camera()).w==1.8f);
    std::puts("Workspace tests passed");
}
