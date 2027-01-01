#pragma once
#include "workspace.hpp"
#include "pointer.hpp"
#include <algorithm>
#include <array>

namespace xoros {
// Local room coordinates, in metres. Only the two tips needed for a pinch
// leave the runtime adapter. A missing sample never means "released".
struct HandSample {
    using Position=Camera::ViewPoint;
    Position thumb{},index{};
    bool tracked=false;
    Position midpoint() const {
        return {(thumb.x+index.x)/2,(thumb.y+index.y)/2,(thumb.z+index.z)/2};
    }
    float gap() const {
        return std::hypot(thumb.x-index.x,thumb.y-index.y,thumb.z-index.z);
    }
};
struct HandFrame {
    Camera::ViewPoint head{};
    std::array<HandSample,2> hands{};
};

class Gestures {
    using Pos=Camera::ViewPoint;
    struct Finger {
        bool ready=false,closed=false;
        int target=-1;
        Point uv{};
    };
    Finger fingers[2]{};
    PointerGesture contact;
    PointerAction event{};
    int panel=-1,owner=-1;
    bool paired=false;
    Surface base{},candidate{};
    Pos anchor{};
    Point grip{};
    float gain=1,span=0,angle=0;

    static bool valid(Pos p) {
        return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
    }
    static Pos middle(Pos a,Pos b) {
        return {(a.x+b.x)/2,(a.y+b.y)/2,(a.z+b.z)/2};
    }
    // Intersect the ray from the midpoint of the eyes through the fingertips
    // with each panel's oriented plane. Equal depths follow the draw order.
    int pick(const Workspace& room,unsigned visible,Pos head,Pos hand,Point& uv) const {
        const float dx=hand.x-head.x,dy=hand.y-head.y,dz=hand.z-head.z;
        if(dz<.08f) return -1;
        float nearest=INFINITY;
        int hit=-1;
        for(int i:{room.focused(),1-room.focused()}) {
            if(!(visible&(1u<<i))) continue;
            const auto pose=view(room,i);
            const float a=pose.yaw*.01745329252f,c=std::cos(a),s=std::sin(a);
            const float denom=c*dz-s*dx;
            if(denom<=.001f) continue;
            const float t=(c*(pose.distance-head.z)-s*(pose.centre.x-head.x))/denom;
            if(t<=0 || t>=nearest) continue;
            const float u=c*(head.x+t*dx-pose.centre.x)+s*(head.z+t*dz-pose.distance);
            const float v=head.y+t*dy-pose.centre.y;
            if(std::abs(u)<=pose.width/2 && std::abs(v)<=pose.height()/2) {
                hit=i;
                nearest=t;
                uv={.5f+u/pose.width,.5f-v/pose.height()};
            }
        }
        return hit;
    }
    void startMove(Pos p,Pos head) {
        base=candidate;
        anchor=p;
        gain=std::clamp((base.distance-head.z)/(p.z-head.z),1.f,8.f);
    }
public:
    void cancel() { *this=Gestures{}; }
    PointerAction action() const { return event; }
    // Invert the desktop camera's rotation by transposing its orthonormal
    // basis. The room viewport is 2:1, with a 90 degree horizontal FOV.
    static int monitorPick(const Workspace& room,unsigned visible,Point viewport,Point& uv) {
        if(!(viewport.x>=0 && viewport.x<1 && viewport.y>=0 && viewport.y<1)) return -1;
        const auto& c=room.camera();
        const auto component=[&](Pos basis) {
            const auto v=c.toView(basis);
            return (2*viewport.x-1)*v.x+(.5f-viewport.y)*v.y+v.z;
        };
        const Pos eye{c.x,c.y,c.z};
        const Pos p{c.x+component({c.x+1,c.y,c.z}),c.y+component({c.x,c.y+1,c.z}),
                    c.z+component({c.x,c.y,c.z+1})};
        return Gestures{}.pick(room,visible,eye,p,uv);
    }
    int grabbed() const { return panel; }
    bool twoHands() const { return paired; }
    bool hovered(int i) const { return fingers[0].target==i || fingers[1].target==i; }
    Point pointer(int i,int hand) const {
        return fingers[hand].target==i?fingers[hand].uv:Point{-1,-1};
    }
    Surface view(const Workspace& room,int i) const {
        return i==panel?candidate:room.view(i);
    }

    // Only a deliberate opening commits. The host can discard the entire
    // preview on tracking loss without undoing unrelated layout changes.
    bool update(Workspace& room,const HandFrame& frame,unsigned visible,const InputTargets& targets={}) {
        event={};
        if(!valid(frame.head) || room.moving() || (panel>=0 && !(visible&(1u<<panel)))) {
            cancel();
            return false;
        }
        Pos p[2];
        bool pressed[2]{};
        for(int i=0;i<2;++i) {
            auto& f=fingers[i];
            const auto& sample=frame.hands[i];
            p[i]=sample.midpoint();
            if(!sample.tracked || !valid(sample.thumb) || !valid(sample.index) ||
               !valid(p[i]) || p[i].z-frame.head.z<.08f) {
                if((panel>=0 && (i==owner || paired)) || (contact.active() && i==owner)) {
                    cancel();
                    return false;
                }
                f={};
                continue;
            }
            f.target=pick(room,visible,frame.head,p[i],f.uv);
            const float gap=sample.gap();
            if(gap>=.035f) {f.ready=true;f.closed=false;}
            if(gap<=.020f && f.ready) {
                pressed[i]=true;
                f.ready=false;
                f.closed=true;
            }
        }
        if(contact.active()) {
            const auto& f=fingers[owner];
            Point image{};
            if(fingers[1-owner].closed || !targets.allows(f.target) ||
               !targets.area[f.target].map(f.uv,image)) {
                cancel();
                return false;
            }
            event=contact.move(f.target,image,!f.closed,targets);
            return false;
        }
        if(panel>=0 && (!fingers[owner].closed || (paired && !fingers[1-owner].closed))) {
            const bool accepted=room.setPose(panel,candidate);
            panel=owner=-1;
            paired=false;
            return accepted;
        }
        if(panel<0) {
            for(int i=0;i<2;++i) if(pressed[i] && fingers[i].target>=0) {
                owner=i;
                const int target=fingers[i].target;
                if(targets.allows(target)) {
                    Point image{};
                    if(!fingers[1-i].closed && targets.area[target].map(fingers[i].uv,image))
                        contact.begin(target,image,targets);
                    return false;
                }
                panel=fingers[i].target;
                grip=fingers[i].uv;
                candidate=room.view(panel);
                startMove(p[i],frame.head);
                break;
            }
            if(panel<0) return false;
        }
        const int other=1-owner;
        const float dx=p[1].x-p[0].x,dz=p[1].z-p[0].z;
        if(!paired && pressed[other] && fingers[other].target==panel && std::abs(dx)>=.06f) {
            paired=true;
            startMove(middle(p[0],p[1]),frame.head);
            span=std::hypot(dx,dz);
            angle=std::atan2(dz,dx);
        }
        const auto now=paired?middle(p[0],p[1]):p[owner];
        // Lock the grip at pinch onset. Crossing another handle mid-drag
        // does not change modes. UV bounds match the handles in panelColor.
        if(!paired && std::abs(grip.x-.5f)>=.40f) {
            const float side=grip.x>.5f?1.f:-1.f;
            if(std::abs(grip.y-.5f)>=.34f) {
                constexpr float aspect=9.f/16;
                const float a=base.yaw*.01745329252f;
                const float along=(now.x-anchor.x)*std::cos(a)+(now.z-anchor.z)*std::sin(a);
                const float up=(now.y-anchor.y)*(grip.y<.5f?1.f:-1.f);
                const float scale=2*gain*(side*along+aspect*up)/(1+aspect*aspect);
                candidate.width=std::clamp(base.width+scale,.3f,3.f);
                return false;
            }
            if(std::abs(grip.y-.5f)<=.12f) {
                candidate.yaw=std::clamp(base.yaw+side*(now.z-anchor.z)*180.f,-40.f,40.f);
                return false;
            }
        }
        candidate.centre.x=std::clamp(base.centre.x+gain*(now.x-anchor.x),-1.2f,1.2f);
        candidate.centre.y=std::clamp(base.centre.y+gain*(now.y-anchor.y),-.6f,.6f);
        candidate.distance=std::clamp(base.distance+gain*(now.z-anchor.z),1.5f,4.f);
        if(paired) {
            const float length=std::hypot(dx,dz);
            if(length<.035f) {cancel();return false;}
            const float delta=std::remainder(std::atan2(dz,dx)-angle,6.283185307f);
            candidate.width=std::clamp(base.width*length/span,.3f,3.f);
            candidate.yaw=std::clamp(base.yaw+delta*57.29578f,-40.f,40.f);
        }
        return false;
    }
};
}
