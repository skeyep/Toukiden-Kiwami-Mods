#pragma once
#include "display.h"
namespace engine {
// RB offers a temporary, unpinned target. All persistent selection and
// camera input live in the standalone KiwamiLock front end.
struct Sight {
    detail::Target goal{};
    Address owner=0;
    bool temporary=false;
    unsigned born=0;
    bool any()const{return temporary&&goal.actor;}
    void reset(){*this=Sight{};}
    static bool valid(Address mgr,Address player,const detail::Target& t){
        detail::Target now{};
        if(!t.actor||!detail::liveTarget(game,mgr,t.slot,now)||!t.same(now))return false;
        const auto area=detail::byteAt(ref(player,0x168),0x16);
        return area!=0xff&&area==detail::byteAt(t.unit,0x16)&&!(detail::uintAt(t.unit,0x54)&0x1000u);
    }
    void choose(Address mgr,Address p){
        const auto player=read<Vec3>(p+0x20);
        float yaw=cameraAngle(p);
        const Vec3 dir={sinf(yaw),0,cosf(yaw)};
        float best=1.e10f;goal={};
        for(unsigned slot=0;slot<23;++slot){
            detail::Target t{};
            if(!detail::liveTarget(game,mgr,slot,t)||!valid(mgr,p,t))continue;
            Vec3 delta=detail::sub(read<Vec3>(t.actor+0x20),player);
            if(!detail::position(delta))continue;
            delta.y=0;
            float d=detail::length(delta);
            if(d<1||d>15000)continue;
            const bool boss=game.matches(ref(t.actor),game.type->CActUnitBoss);
            float cost=d+1900.f*(1.f-detail::dot(dir,detail::unit(delta)))+(boss?0.f:20000.f);
            if(cost<best){best=cost;goal=t;}
        }
        if(goal.actor)born=api->frame;
    }
    void poll(Hunter& h){
        const auto p=h.actor;
        const auto& g=api->pad.Gamepad;
        const auto mgr=detail::activeManager(game);
        if(!p||!mgr||p!=localPlayer()||api->selected||h.controls.disabled||
           h.menu||h.paused||menuUp()||h.controls.menuFence||!h.controls.rawRB(g)||
           h.controls.focusRB||h.controls.focus||h.controls.key(h.controls.k.lt)||
           g.bLeftTrigger>30||h.controls.utility){reset();return;}
        if(owner!=p||!valid(mgr,p,goal)){owner=p;choose(mgr,p);}
        temporary=goal.actor!=0;
    }
    void paint(ink::Draw& d,const Hunter& h)const{
        using namespace ink;
        if(api->selected||!any()||!owner||h.actor!=owner||h.menu||h.paused||h.controls.disabled||
           !valid(detail::activeManager(game),owner,goal))return;
        auto target=read<Vec3>(goal.actor+0x20);
        const bool large=game.matches(ref(goal.actor),game.type->CActUnitBoss);
        target.y+=large?260.f:142.f;
        Point p{};
        const auto delta=detail::sub(target,read<Vec3>(owner+0x20));
        const float bearing=wrap(atan2f(delta.x,delta.z)-cameraAngle(owner));
        const bool onscreen=d.project(target,p)&&p.x>33.f&&p.x<d.width-33&&p.y>96&&p.y<658;
        if(!onscreen)p={bearing>0?34.f:d.width-34.f,355.f-35.f*cosf(bearing)};
        // A short pair of gold fletchings, with a dark edge for bright
        // terrain. Only R3 gets the game's four moving lock ornaments.
        const float age=std::min(1.f,float(api->frame-born)*.2f);
        const float span=10.f+4.f*(1.f-age)*(1.f-age);
        const float a=onscreen?1.57079633f:bearing>0.f?3.14159265f:0.f;
        const auto f=polar(a,1.f),u=polar(a-1.57079633f,1.f);
        p=p-f*(onscreen?12.f:0.f);
        auto barb=[&](float inset,float extent,float thickness,Color c,Color tip){
            Point end=p+f*inset;
            for(int side:{-1,1}){
                auto wing=end+(u*float(side)-f*.64f)*extent;
                d.tri(end+f*thickness,end-f*thickness,wing,c,c,tip);
            }
        };
        d.circle(p,span*1.7f,rgba(0x180e04,123),rgba(0x180e04,0),32);
        for(float offset:{0.f,-5.5f}){
            const bool front=offset==0;
            const float length=span*(front?1.f:.68f);
            barb(offset,length+2.f,front?3.5f:2.5f,rgba(0x2b1709,236),rgba(0x241401,145));
            barb(offset,length,front?2.2f:1.5f,rgba(front?0xffefbc:0xebb152),rgba(0xe3912d,221));
        }
    }
};
} // namespace engine
