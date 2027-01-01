#include <xoros/gestures.hpp>
#include <cstdio>

#define CHECK(test) do { if(!(test)) { std::printf("Gesture check failed: %s\n",#test); return 1; } } while(false)

int main() {
    xoros::Workspace room;
    xoros::Gestures gestures;
    xoros::HandFrame frame;
    auto& left=frame.hands[0];
    auto& right=frame.hands[1];
    const auto hand=[](float x,float gap,float z=.5f,float y=0.f) {
        return xoros::HandSample{{x,y-gap/2,z},{x,y+gap/2,z},true};
    };
    const auto step=[&](unsigned mask=3){return gestures.update(room,frame,mask);};
    const auto near=[](float a,float b){return std::abs(a-b)<.0001f;};
    // A hand already closed when tracking begins must not grab anything.
    right=hand(.2f,.01f);
    CHECK(!step() && gestures.grabbed()==-1);
    right=hand(.2f,.04f);
    CHECK(!step() && gestures.hovered(1));
    right=hand(.2f,.01f);
    CHECK(!step() && gestures.grabbed()==1);
    right=hand(.25f,.028f,.55f,.05f);
    CHECK(!step() && gestures.grabbed()==1 && room.focused()==0);
    const auto moved=gestures.view(room,1);
    CHECK(near(moved.centre.x,.9f) && near(moved.distance,1.98f) && near(moved.centre.y,.18f));
    right=hand(.25f,.04f,.55f,.05f);
    CHECK(step() && room.focused()==1 && near(room.view(1).centre.x,.9f));
    CHECK(!step() && gestures.grabbed()==-1);

    // Interrupted tracking restores the committed pose. Reacquisition while
    // pinched, a non-finite fingertip or removing the texture cannot commit.
    right=hand(.25f,.01f);
    CHECK(!step() && gestures.grabbed()==1);
    right=hand(.1f,.01f);
    CHECK(!step() && gestures.view(room,1).centre.x<.5f);
    right.tracked=false;
    CHECK(!step() && gestures.grabbed()==-1 && near(room.view(1).centre.x,.9f));
    right.tracked=true;
    CHECK(!step() && gestures.grabbed()==-1);
    right=hand(.2f,.04f);step();
    right=hand(.2f,.01f);step();
    CHECK(gestures.grabbed()==1 && !step(1) && gestures.grabbed()==-1);
    right=hand(.2f,.04f);step();
    right=hand(.2f,.01f);step();
    right.index.y=NAN;
    CHECK(!step() && gestures.grabbed()==-1);

    // A second pinch on the same panel promotes the current preview without
    // a jump. Pulling the right hand away in depth rotates the panel.
    room.resetPanels();
    left=hand(-.28f,.05f);right=hand(-.12f,.05f);step();
    left=hand(-.28f,.01f);step();
    CHECK(gestures.grabbed()==0 && !gestures.twoHands());
    right=hand(-.12f,.01f);step();
    CHECK(gestures.twoHands() && near(gestures.view(room,0).width,1.28f));
    left=hand(-.32f,.01f,.46f);right=hand(-.08f,.01f,.54f);
    CHECK(!step() && gestures.twoHands());
    auto resized=gestures.view(room,0);
    CHECK(near(resized.width,1.28f*std::sqrt(2.5f)) && near(resized.yaw,18.43495f));
    CHECK(near(resized.centre.x,-.72f) && room.view(0).yaw==0);
    left=hand(-.32f,.05f,.46f);
    CHECK(step() && near(room.view(0).yaw,resized.yaw) && gestures.grabbed()==-1);

    // Losing the assisting hand is a cancellation, even when the owner opens.
    right=hand(-.12f,.05f);left=hand(-.28f,.05f);step();
    right=hand(-.12f,.01f);left=hand(-.28f,.01f);step();
    CHECK(gestures.twoHands());
    right.tracked=false;left=hand(-.28f,.05f);
    CHECK(!step() && gestures.grabbed()==-1 && near(room.view(0).width,resized.width));

    // The rotated panel crosses the flat one. Depth at the actual hit, not
    // centre depth or current focus, decides which surface is grabbed.
    CHECK(room.setPose(0,{{0,0},2,2,30}));
    CHECK(room.setPose(1,{{0,0},2,2,0}));
    left=hand(-.12f,.05f);step();
    CHECK(gestures.hovered(0) && !gestures.hovered(1));
    left=hand(.12f,.05f);step();
    CHECK(!gestures.hovered(0) && gestures.hovered(1));
    CHECK(!step(1) && gestures.hovered(0));
    left=hand(.12f,.01f);
    CHECK(!step(0) && gestures.grabbed()==-1);

    // Both sides can be operated with either hand. A corner drag changes
    // width around the centre, a side grip moves only the yaw.
    gestures.cancel();
    room.resetPanels();
    frame={};
    left=hand(-.36f,.05f,.5f,.09f);step();
    const auto uv=gestures.pointer(0,0);
    CHECK(uv.x>0 && uv.x<.1f && uv.y>0 && uv.y<.16f);
    left=hand(-.36f,.01f,.5f,.09f);step();
    left=hand(-.41f,.01f,.5f,.12f);step();
    CHECK(gestures.view(room,0).width>1.6f && near(gestures.view(room,0).centre.x,-.72f));
    left=hand(-.41f,.05f,.5f,.12f);
    CHECK(step() && room.view(0).width>1.6f);
    left={};
    right=hand(.36f,.05f);step();
    right=hand(.36f,.01f);step();
    right=hand(.36f,.01f,.60f);step();
    CHECK(near(gestures.view(room,1).yaw,18) && near(gestures.view(room,1).distance,1.8f));
    right=hand(.36f,.01f,.85f);step();
    right=hand(.36f,.05f,.85f);
    CHECK(step() && room.view(1).yaw==40 && room.view(1).width==1.28f);
    std::puts("Gesture tests passed");
}
