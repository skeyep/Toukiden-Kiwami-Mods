#pragma once
#include "library.h"

namespace engine {
// The direction button chooses the original dodge clip and all its gameplay
// clocks. Rotate its whole root path once, keeping length and lateral sway.
struct RollHeading {
    float initial=0,basis=0;
    static bool dodge(int i){return i>=60&&i<=63;}
    static bool link(int i){return i==64||i==65;}
    void begin(Library& bank,int i,float facing,float pressed,float x,float z){
        initial=basis=facing;
        if(!dodge(i)||x*x+z*z<=.245f*.245f)return;
        // Last root before the first authored Move exit, not a new window.
        // The lateral rolls lean a little behind their nominal +/-90 axes.
        constexpr int exitFrame[]={79,38,45,45};
        const Vec3 axis=detail::sub(bank.at(i,exitFrame[i-60]).root,bank.at(i,0).root);
        basis=wrap(pressed+atan2f(-x,z)-atan2f(axis.x,axis.z));
    }
    float facing(Library& bank,int i,int frame)const{
        if(link(i))return i==65?wrap(basis+bank.at(65,frame).angle):basis;
        // Let the shoulders catch up during the tuck, even for a buffered
        // dodge coming out of a turn. Travel follows the request from tick 1.
        const float angle=wrap(basis-initial);
        const float length=std::max(6.f,fabsf(angle)*3.6f);
        const float t=std::clamp((frame+1)/length,0.f,1.f);
        return wrap(initial+angle*t*t*(3.f-2.f*t));
    }
};
} // namespace engine
