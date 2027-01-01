#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ki_lock {
// A saved mark is a key, never a position or an unvalidated pointer. Resolve
// it against the live actors in this area again before every use.
struct Mark {
    std::uintptr_t actor=0,unit=0,status=0,model=0;
    unsigned id=0,area=0;
    explicit operator bool() const {return actor!=0;}
    bool operator==(const Mark& b)const{
        return actor&&actor==b.actor&&unit==b.unit&&status==b.status&&
               model==b.model&&id==b.id&&area==b.area;
    }
};
struct Recent {
    Mark mark{};
    unsigned frame=0;
    void observe(Mark candidate,unsigned tick){
        if(candidate){mark=candidate;frame=tick;}
    }
    Mark get(unsigned tick,unsigned life)const{
        return tick-frame<=life?mark:Mark{};
    }
};
enum class Source { Home, Small, Boss, Preview, Pin };
struct Aim {
    Mark target{};
    Source source=Source::Home;
    float yaw=0,cost=0;
    explicit operator bool()const{return bool(target);}
    // A pin never changes to a nearer unmarked enemy during a tap.
    void consider(Mark who,bool boss,float dx,float dz,float camera,
                  bool pinned,const Mark& pin,const Mark& preview){
        if(!who||!std::isfinite(dx)||!std::isfinite(dz)||!std::isfinite(camera))return;
        if(pinned&&!(pin==who))return;
        const float length=std::hypot(dx,dz);
        if(!std::isfinite(length)||length<1.f)return;
        const auto kind=pinned?Source::Pin:preview==who?Source::Preview:boss?Source::Boss:Source::Small;
        if(kind<source||(kind<=Source::Boss&&length>15000.f))return;
        const float heading=std::atan2(dx,dz);
        const float score=length+1900.f*(1.f-std::cos(heading-camera));
        if(kind==source&&score>=cost)return;
        *this={who,kind,heading,score};
    }
};
// Keep only the target of this tap while Kiwami's own recenter is easing.
// No new button edge, no lock toggle, and no tracking after the native stop.
// A buffered right-stick command, menu, identity change or scope exit wins.
struct Center {
    static constexpr unsigned duration=8;
    static constexpr float tau=6.283185307179586f;
    Mark mark{};
    float yaw=0,first=0;
    unsigned start=0,last=0;
    void begin(const Aim& goal,unsigned now){
        mark=goal.target;
        yaw=first=goal.yaw;
        start=last=now;
    }
    void stop(){mark={};}
    bool check(unsigned now,bool native,bool interrupt){
        if(interrupt||!native||now-start>=duration||now-last>1)stop();
        return bool(mark);
    }
    bool adjust(const Aim& goal,unsigned now){
        if(!(mark==goal.target)){stop();return false;}
        if(last!=now){
            // A target crossing directly through the camera pivot must not
            // turn one LB tap into an involuntary spin. Preserve ±pi wrap.
            const float offset=std::remainder(goal.yaw-first,tau);
            if(std::abs(offset)>.87f){stop();return false;}
            const float step=std::remainder(goal.yaw-yaw,tau);
            yaw=std::remainder(yaw+std::clamp(step,-.21f,.21f),tau);
            last=now;
        }
        return true;
    }
};
} // namespace ki_lock
