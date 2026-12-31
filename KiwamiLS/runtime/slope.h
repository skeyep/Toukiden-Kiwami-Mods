#pragma once
#include <cmath>

// Floor samples are from the previous settled actor update. Kiwami has
// walkable surfaces but no Wilds slope state. Require a stable downhill
// trajectory before giving Y/RT/A to the sliding motion set.
namespace engine {
struct Slope {
    int ticks=0;
    float ledge=0;
    bool update(float nx,float ny,float nz,float dx,float dz,float drop,bool free,bool moving,int delta=2) noexcept {
        ledge=0;
        const float l2=nx*nx+ny*ny+nz*nz,dist2=dx*dx+dz*dz;
        if(!free||!moving||!(dist2>=.25f&&dist2<85.f*85.f)||
           !(l2>=.95f&&l2<=1.05f)||!(ny>.44f&&ny<=1.01f)||!std::isfinite(drop)){
            ticks=0;return false;
        }
        const float along=nx*dx+nz*dz;
        const float predicted=along/ny;
        // A discontinuity, not the expected descent along a ramp.
        if(drop>32.f&&drop<260.f&&drop-predicted>28.f&&drop*drop>dist2*1.25f){
            ticks=0;ledge=drop*.01f;return false;
        }
        // Entry uses the 30-degree slope threshold, with a small release
        // margin. No down-slope speed is synthesized when standing still.
        if(ny*ny>(ticks>=12?.80f:.75f)*l2||drop<.1f||along<=0.f||
           along*along<.50f*(nx*nx+nz*nz)*dist2){
            ticks=0;return false;
        }
        if(delta>0&&ticks<12)ticks+=delta;
        return ticks>=12;
    }
};
}
