#pragma once
#include "weapon.hpp"
#include "visibility.hpp"
#include <array>
#include <algorithm>
#include <cstdint>
namespace ki_motion {
// Cross sections used exclusively for drawing the light pass.
struct AuraProfile {
    static constexpr unsigned intervals=32;
    struct Ring {std::int16_t y,z,ry,rz;};
    unsigned slot;
    Ring ring[intervals+1];
};
inline constexpr AuraProfile lightProfiles[]={
#include "aura_profiles.inc"
};
constexpr bool matchingProfiles(){
    if(std::size(models)!=std::size(lightProfiles))return false;
    for(unsigned i=0;i<std::size(models);++i)
        if(models[i].slot!=lightProfiles[i].slot)return false;
    return true;
}
static_assert(matchingProfiles(),"guard and light profile order must agree");
inline const AuraProfile* lightProfile(unsigned slot){
    for(const auto& p:lightProfiles)if(p.slot==slot)return &p;
    return nullptr;
}
inline float exposure(int clip,int frame,bool drawn,bool attached,bool onScreen) noexcept {
    if(!attached||!onScreen)return 0.f;
    auto m=mask(clip,frame);
    if(!(m&1)||(!drawn&&clip<=0))return 0.f;
    // A half-drawn blade intersects the mouth of its sheath. Turn down the
    // whole pass until the separate bare blade is actually clear of it.
    if(m==9)return 0.f;
    int fadeIn=0,fadeOut=0;
    switch(clip){
    case 1:fadeIn=23;break;
    case 2:case 3:fadeOut=26;break;
    case 213:case 292:fadeOut=144;break;
    case 249:fadeOut=16;break;
    case 251:fadeIn=14;break;
    case 252:fadeIn=24;break;
    case 295:fadeOut=101;break;
    default:break;
    }
    return fadeIn?std::clamp((frame-fadeIn+1)/5.f,0.f,1.f):
           fadeOut?std::clamp((fadeOut-frame)/7.f,0.f,1.f):1.f;
}
} // ki_motion
