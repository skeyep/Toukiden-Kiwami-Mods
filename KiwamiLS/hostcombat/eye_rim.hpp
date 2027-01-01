#pragma once
#include "hostcombat/gates.hpp"

// TW 5608987E. Render arguments only. The host owns the original function,
// current LT/V input and validated local actor. No eye state is latched here.
namespace tkls::eye {
using host::Image;
using host::Address;
using host::read;
using host::ref;
inline constexpr unsigned rimVtable=0x687968;
inline constexpr unsigned rimSlot=rimVtable+3*8;
inline constexpr unsigned rimTick=0x44230;
using RimTick=void(__fastcall*)(Address rim,float dt,bool nativeEye);

inline bool knownBuild(Image m) noexcept {
    return m && m.type->timestamp==0x5608987e && m.type->image_size==0x922000;
}
// Check once before installation, while the slot still has its original value.
inline bool supportsRim(Image m) noexcept {
    return knownBuild(m) && m.matches(ref(m.at(rimSlot)-8),0x44130) &&
        m.matches(ref(m.at(rimSlot)),rimTick) && m.matches(ref(m.at(rimSlot)+8),0x4bd10);
}
inline bool focusHeld(Image m,Address player,bool held) noexcept {
    return held && player && knownBuild(m) && host::soloBattle(m,player);
}
inline bool sameAreaBoss(Image m,Address player,Address boss) noexcept {
    if(!boss || !knownBuild(m) || !m.matches(ref(boss),m.type->CActUnitBoss)) return false;
    const auto u=ref(boss,0x168),self=ref(player,0x168);
    if(!self || !m.matches(ref(u),m.type->CUnitEnemy) || ref(ref(u,0x90),0xe0)!=boss ||
       (read<unsigned>(u+0x54,~0u)&0x100du)!=1u) return false;
    const auto area=read<std::uint8_t>(self+0x16,0xff);
    return area!=0xff && area==read<std::uint8_t>(u+0x16,0xff);
}
// Call the original exactly once, even on a rejected actor. On release the
// native layer manager removes type 4 without touching other rim lights.
inline bool eyeForRim(Image m,Address player,Address rim,bool nativeEye,bool held) noexcept {
    if(nativeEye || !focusHeld(m,player,held) || !m.matches(ref(rim),rimVtable))
        return nativeEye;
    const auto boss=ref(rim,8);
    return boss && boss+0x14f0==rim && sameAreaBoss(m,player,boss);
}
} // namespace tkls::eye
