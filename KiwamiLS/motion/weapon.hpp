#pragma once
#include "../hostcombat/geometry.hpp"
#include "../hostcombat/types.hpp"
#include <cmath>

namespace ki_motion {
// Cosmetic only. The number identifies the first local archive entry with
// matching geometry, never an equipment ID or a texture/color selection.
struct Weapon {
    unsigned slot=0;
    bool sheath=true;
    tkls::host::Vec3 lo{},hi{},guard{42.f,0.f,1.67f},tip{256.9f,0.f,0.f};
};
inline constexpr Weapon models[]={
#include "weapon_profiles.inc"
};
inline Weapon identifyWeapon(tkls::host::Vec3 lo,tkls::host::Vec3 hi) noexcept {
    auto same=[](tkls::host::Vec3 a,tkls::host::Vec3 b){
        return std::fabs(a.x-b.x)<.002f&&std::fabs(a.y-b.y)<.002f&&std::fabs(a.z-b.z)<.002f;
    };
    for(const auto& m:models)if(same(m.hi,hi)&&same(m.lo,lo))return m;
    return {};
}
#ifdef _MSC_VER
inline Weapon weapon(tkls::host::Image game,tkls::host::Address player) noexcept {
    using namespace tkls::host;
    if(!game||game.type->timestamp!=0x5608987eu||game.type->image_size!=0x922000u||
       !player||!game.tachi(ref(player)))return {};
    auto equip=ref(player,0x690);
    if(!equip||!game.matches(ref(equip),game.type->CActWeapon)||ref(equip,0x168)!=player)return {};
    auto obj=ref(equip,0xa0),part=ref(obj,0x30);
    if(!part||!game.matches(ref(part),0x692878)||ref(part,0x98)!=obj||
       read<int>(part+0x6c)!=21)return {};
    auto model=ref(part,0x10);
    if(!model||!game.matches(ref(model),0x644370))return {};
    return identifyWeapon(read<Vec3>(model+0x20),read<Vec3>(model+0x30));
}
#endif

// Pass the matching live W21 matrix for a curved blade's true tip.
// A sample without that matrix contains only the +X direction, so use
// distances along the original X ray. Never feed the result to hit tests.
template<class Blade> inline Blade visual(const Blade& source,const Weapon& profile,const float* matrix=nullptr) noexcept {
    using namespace tkls::host;
    if(matrix){
        const Vec3 x{matrix[0],matrix[1],matrix[2]};
        const Vec3 y{matrix[4],matrix[5],matrix[6]};
        const Vec3 z{matrix[8],matrix[9],matrix[10]};
        const Vec3 p{matrix[12],matrix[13],matrix[14]};
        if(detail::position(p)&&detail::length2(detail::sub(p,source.h))<1.f&&
           std::fabs(detail::length2(x)-1.f)<.04f&&std::fabs(detail::length2(y)-1.f)<.04f&&
           std::fabs(detail::length2(z)-1.f)<.04f){
            auto world=[&](Vec3 local){
                return detail::add(p,detail::add(detail::mul(x,local.x),
                    detail::add(detail::mul(y,local.y),detail::mul(z,local.z))));
            };
            return {world(profile.guard),world(profile.tip)};
        }
    }
    const auto ray=detail::sub(source.t,source.h);
    const auto len=detail::length(ray);
    if(!(len>1.f&&len<1e4f))return source;
    return {detail::add(source.h,detail::mul(ray,profile.guard.x/len)),
            detail::add(source.h,detail::mul(ray,profile.tip.x/len))};
}
} // namespace ki_motion
