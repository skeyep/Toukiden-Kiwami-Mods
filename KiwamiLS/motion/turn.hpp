#pragma once
#include <cmath>

namespace ki_motion {
// Angles in radians, positive is character left (+X, toward +Z at yaw 0).
// This selector only chooses the displayed pose. The caller keeps the
// effective player orientation and subtracts TurnPick::angle at render.
struct TurnPick {
    int clip=0,frame=0;
    float angle=0;
};
struct TurnSelector {
    static constexpr float pi=3.14159265358979323846f;
    static constexpr float rad=pi/180.f;
    int direction=0;
    float travelled=0.f;
    void reset() noexcept {direction=0;travelled=0.f;}
    static float signedAngle(float angle) noexcept {
        return std::isfinite(angle)?std::remainder(angle,2.f*pi):0.f;
    }
    static int focusEntry(float cameraMinusBody) noexcept {
        const float v=signedAngle(cameraMinusBody);
        return std::fabs(v)<90.f*rad?434:(v>0?449:451);
    }
    static int focusMove(float wishMinusCamera,int previous) noexcept {
        // Wp03Action.cAimWalk uses side-specific hysteresis.
        if(previous>=443&&previous<=446)previous-=13;
        const float v=signedAngle(wishMinusCamera);
        const bool left=v>0.f;
        const int side=left?431:432;
        const float a=std::fabs(v);
        const float front=(previous==side?(left?35.f:45.f):(left?40.f:60.f))*rad;
        const float back=(previous==433?(left?125.f:135.f):(left?130.f:140.f))*rad;
        if(a<=front)return 430;
        if(a>=back)return 433;
        return side;
    }
    template<class Bank>
    static TurnPick phase(Bank& bank,float signedTravel) noexcept {
        if(!std::isfinite(signedTravel)||signedTravel==0.f)return {};
        const int clip=signedTravel>0?247:248;
        // Both independently recorded turn tracks have a strictly increasing
        // absolute angle. Left ends at +359.98955 degrees, right at -360.
        const float end=std::fabs(bank.at(clip,360).angle);
        if(!std::isfinite(end)||end<6.25f||end>6.31f)return {};
        const float angle=std::fmod(std::fabs(signedTravel),end);
        int lo=0,hi=360;
        while(hi-lo>1){
            const int mid=(hi+lo)/2;
            if(std::fabs(bank.at(clip,mid).angle)<angle)lo=mid;
            else hi=mid;
        }
        const float a=bank.at(clip,lo).angle,b=bank.at(clip,hi).angle;
        if(!std::isfinite(a)||!std::isfinite(b))return {};
        return angle-std::fabs(a)<=std::fabs(b)-angle?TurnPick{clip,lo,a}:TurnPick{clip,hi,b};
    }
    // Call once per advancing 60 Hz pose tick. 'error' is target minus
    // pre-step facing; 'applied' is the actual limited angular step. An
    // interrupted hold must clear the selector without changing game yaw.
    template<class Bank>
    TurnPick iai(Bank& bank,bool enabled,float error,float applied) noexcept {
        if(!enabled||!std::isfinite(error)||!std::isfinite(applied)){reset();return {};}
        error=signedAngle(error);
        applied=signedAngle(applied);
        int sign=error>0?1:-1;
        // Preserve the selected side at the +/-pi boundary.
        if(direction&&std::fabs(error)>pi-.001f)sign=direction;
        if(sign!=direction)reset();
        const float demand=std::fabs(error);
        if(demand<=5.f*rad||(!direction&&demand<20.f*rad)){reset();return {};}
        if(!direction)direction=sign;
        if(applied*static_cast<float>(direction)>0.f)travelled+=applied;
        if(std::fabs(travelled)>=4.f*pi){
            const float end=std::fabs(bank.at(direction>0?247:248,360).angle);
            if(end>6.25f&&end<6.31f)travelled=std::fmod(travelled,end);
        }
        return phase(bank,travelled);
    }
};
} // namespace ki_motion
