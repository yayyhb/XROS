#include <xoros/gestures.hpp>
#include <cstdio>

#define CHECK(test) do { if(!(test)) { std::printf("Pointer check failed at %d: %s\n",__LINE__,#test); return 1; } } while(false)

int main() {
    using enum xoros::PointerKind;
    xoros::Workspace room;
    xoros::HandFrame frame;
    xoros::Gestures g;
    xoros::InputTargets targets;
    targets.area.fill(xoros::ImageArea::fit(16.f/9));
    targets.enabled=3;
    auto sample=[](float x,float y,float gap) {
        return xoros::HandSample{{x,y-gap/2,.5f},{x,y+gap/2,.5f},true};
    };
    const auto step=[&](float gap,float y=0.f,float x=.2f) {
        frame.hands[1]=sample(x,y,gap);
        targets.millis+=16;
        g.update(room,frame,3,targets);
        return g.action();
    };
    const float open=.045f,pinch=.01f;
    CHECK(step(open).kind==none && step(pinch).kind==none && g.grabbed()==-1);
    auto first=step(open);
    CHECK(first.kind==focus && first.slot==1 && std::abs(first.image.x-.5f)<.001f);
    CHECK(step(open).kind==none);
    room.setPose(1,room.view(1));
    targets.focused=1;
    CHECK(step(pinch).kind==none && step(open).kind==click && step(open).kind==none);
    CHECK(step(pinch).kind==none);
    auto down=step(pinch,.018f);
    CHECK(down.kind==wheel && down.steps==-1 && down.slot==1);
    CHECK(step(pinch,.018f).kind==none && step(pinch,0).steps==1);
    CHECK(step(open).kind==none);
    step(pinch);
    targets.millis+=500;
    CHECK(step(open).kind==none);
    step(pinch);
    targets.focused=-1;
    CHECK(step(open).kind==none);
    targets.focused=1;
    step(pinch);
    frame.hands[1].tracked=false;
    g.update(room,frame,3,targets);
    CHECK(g.action().kind==none && step(pinch).kind==none && step(open).kind==none);
    frame.hands[0]=sample(.18f,0,open);
    step(pinch);
    frame.hands[0]=sample(.18f,0,pinch);
    step(pinch);
    CHECK(step(open).kind==none);
    frame.hands[0]={};
    step(open);step(pinch);
    CHECK(step(open,0,-.2f).kind==none);
    step(open);step(pinch);
    targets.enabled=0;
    CHECK(step(open).kind==none);
    for(int i=0;i<10;++i) {
        const float x=i%2?.2f:-.2f;
        step(open,0,x);
        CHECK(step(pinch,0,x).kind==none && g.grabbed()==i%2);
        CHECK(step(open,0,x).kind==none);
    }

    // The matte on a portrait window must reject hits, even if a pinch
    // starts there and is subsequently moved into the live image.
    targets.enabled=3;
    targets.area[1]=xoros::ImageArea::fit(.5f);
    step(open,0,.32f);step(pinch,0,.32f);
    CHECK(g.grabbed()==-1 && step(open).kind==none);
    xoros::Point uv{},image{};
    CHECK(!targets.area[1].map({.2f,.5f},image));
    CHECK(targets.area[1].map({.5f,.5f},image) && image.x==.5f && image.y==.5f);
    CHECK(!xoros::ImageArea::fit(3).map({.5f,.13f},image));
    CHECK(!xoros::ImageArea::fit(0).map({.5f,.5f},image));

    // Project a point on a turned surface with all six camera parameters,
    // then invert the preview projection at that point.
    CHECK(room.setCamera({.08f,-.04f,.05f,10,5,-12}));
    CHECK(room.setPose(1,{{.25f,.2f},1.6f,2,30}));
    const auto a=room.view(1).corner(0,room.camera()),b=room.view(1).corner(3,room.camera());
    xoros::Point screen{.5f+.5f*(a.x+b.x)/(a.w+b.w),.5f-.5f*(a.y+b.y)/(a.w+b.w)};
    CHECK(xoros::Gestures::monitorPick(room,3,screen,uv)==1);
    CHECK(std::abs(uv.x-.5f)<.001f && std::abs(uv.y-.5f)<.001f);
    CHECK(xoros::Gestures::monitorPick(room,0,screen,uv)==-1);
    std::puts("Pointer tests passed");
}
