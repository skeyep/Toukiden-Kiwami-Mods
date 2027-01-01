#pragma once
#include "hunter.h"
#ifdef KLS_QA
#include "qa/filming.hpp"
#endif
namespace engine {
// Only offset the current local world view. Restore the input camera by the
// end of presentation, including the last frame of an interrupted cue.
struct Camera {
    unsigned start=0,impact=0,turn=0,modified=0;
    float strength=1.f;
    bool active=true;
#ifdef KLS_QA
    Filming filming{};
#endif
    Address view=0;
    Vec3 origEye{},origTarget{},newEye{},newTarget{};
    float prevAir=0,airZoom=0,falloff=0;
    void boost(){start=api->frame;}
    void clash(){impact=api->frame;}
    void counter(){turn=api->frame;}
    void restore(){
        if(!view)return;
        if(game.matches(ref(view),0x69d4b8)){
            auto& eye=field<Vec3>(view,0x10);auto& target=field<Vec3>(view,0x20);
            if(!memcmp(&eye,&newEye,sizeof eye))eye=origEye;
            if(!memcmp(&target,&newTarget,sizeof target))target=origTarget;
        }
        view=0;
    }
    void clear(){restore();start=impact=turn=0;prevAir=airZoom=falloff=0;}
    struct Offset{float side=0,vertical=0,push=0;};
    static void cue(Offset& o,unsigned frame,float duration,float amount,float shake){
        if(!frame)return;
        const float t=(float(api->frame-frame)+.45f)/30.f/duration;
        if(t>=1)return;
        float ramp=std::min(1.f,t/.13f);
        float power=(1.f-t)*(1.f-t)*ramp*ramp*(3.f-2.f*ramp);
        o.push+=power*amount;
        o.side+=power*shake*sinf(t*21.9911486f);
        o.vertical+=power*shake*.6f*cosf(t*21.9911486f);
    }
    void update(Address cam,Hunter& h){
        if(!active||!h.actor||h.controls.disabled||h.paused||ref(h.actor,0x588)!=cam||
            !game.matches(ref(cam),0x69d4b8)||h.actor!=localPlayer())return;
        if(view==cam)restore();
        Offset d{};
        cue(d,start,.30f,58,9);cue(d,turn,.16f,0,4);cue(d,impact,.34f,28,13);
        auto& e=field<Vec3>(cam,0x10);auto& a=field<Vec3>(cam,0x20);
        const Vec3 axis=detail::sub(a,e);
        float distance=detail::length(axis);
        if(!detail::position(a)||!detail::position(e)||distance<80||distance>4000)return;
        const float alt=std::max(0.f,h.pose.height);
        if(modified!=api->frame){
            // Ease out for 0.6 s after touchdown. Start opening the frame
            // before the airborne pose reaches its highest point.
            const bool ascending=h.pose.clip==232||h.pose.clip==233;
            float lead=ascending?std::min(210.f,alt*.66f+50.f):0;
            float requested=detail::clamp01((alt+lead)/725.f);
            airZoom=std::clamp(requested,airZoom-1.f/18,airZoom+.11f);
            if(alt>1||ascending)falloff=1.f;
            else falloff=std::max(0.f,falloff-1.f/18);
            prevAir+=std::clamp(alt-prevAir,-110.f,95.f);
            modified=api->frame;
        }
#ifdef KLS_QA
        filming.readKey(api->frame);
        if(!filming.active)
#endif
        if(d.push==0&&d.side==0&&d.vertical==0&&falloff<=0&&airZoom<=.001f)return;
        const float scale=std::clamp(strength,.0f,1.5f);
        const float push=std::min(.12f*distance,d.push*scale);
        Vec3 fw=detail::unit(axis);
        Vec3 side=detail::unit({-fw.z,0,fw.x});
        Vec3 shake=detail::mul(side,d.side*scale);
        shake.y=d.vertical*scale;
        float air=detail::clamp01(airZoom);
        if(falloff>0&&std::isfinite(h.host.floor)){
            const float target=read<float>(h.actor+0x60)+207.f+(.32f*prevAir+.68f*alt)*.53f;
            const float k=falloff*falloff*(3.f-2.f*falloff);
            shake.y+=std::clamp(target-a.y,-960.f,960.f)*k;
        }
        view=cam;origEye=e;origTarget=a;
        newTarget=detail::add(a,shake);
        const float pull=std::clamp(1570.f-distance,0.f,930.f)*air;
        newEye=detail::add(detail::add(e,shake),detail::mul(fw,push-pull));
        newEye.y+=air*118.f;
#ifdef KLS_QA
        if(filming.active){
            auto anchor=read<Vec3>(h.actor+0x20);anchor.y=read<float>(h.actor+0x60);
            filming.compose(newEye,newTarget,anchor,fw,air,alt);
        }
#endif
        e=newEye;a=newTarget;
#ifdef KLS_QA
        api->log("VIEW move %.1f jolt %.1f %.1f air%.1f dist %.1f -> %.1f eyeY %.1f targetY %.1f",push,shake.x,shake.y,alt,
                distance,detail::length(detail::sub(a,e)),e.y,a.y);
#endif
    }
};
} // namespace engine
