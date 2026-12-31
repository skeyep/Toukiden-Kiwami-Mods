#pragma once
#include "library.h"
namespace engine {
// The original remembers a position on the struck part, never a moving
// target. RunUpStart uses (hit - actor) / WarpTime on the horizontal plane.
// Kiwami still owns ground contact, separation and walls.
struct Vault {
    int epoch=-1;
    Vec3 aim{},warp{};
    void remember(const Contact& c, int serial){
        if(serial==epoch||!detail::position(c.point))return;
        epoch=serial;aim=c.point;
    }
    void start(Vec3 p){
        if(epoch<0)return;
        warp=detail::sub(aim,p);warp.y=0;
        // Reject invalid discontinuities such as a host relocation.
        if(!detail::position(warp)||detail::length2(warp)>600.f*600.f){epoch=-1;warp={};}
    }
    Vec3 adjust(int id,int from,int to,float yaw,Vec3 delta) const {
        if(id==232&&epoch>=0){
            constexpr int steps=24; // _WarpTime 0.4 s at sixty animation ticks per second
            return detail::mul(warp,float(std::min(to,steps)-std::min(from,steps))/steps);
        }
        return rotate(delta,yaw);
    }
};
}
