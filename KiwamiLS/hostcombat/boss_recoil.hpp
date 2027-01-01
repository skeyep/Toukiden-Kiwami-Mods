#pragma once
#include "key_check.hpp"

namespace tkls::host::recoil {
// Only the reaction-only game entry. Never call E180 (HP), E290 (part),
// 5E440 (body event) or 5CDC0 (limb event) to rehearse a reaction.
struct NativeReaction {
    bool operator()(Image game,const TargetCheck& hit,unsigned key) const noexcept {
        using Fn=void(__fastcall*)(Address,unsigned,bool,int,unsigned,unsigned);
        __try {
            reinterpret_cast<Fn>(game.at(0xE060))(hit.unit,hit.hp,false,-1,key,0);
            return true;
        } __except(1) {return false;}
    }
};

template<class BattleT,class Dispatch=NativeReaction>
Result trySimpleKey(Image game,BattleT& battle,Once& once,Dispatch send={}) noexcept {
    const auto ticket=once.take();
    if(!ticket) return {};
    const auto hit=inspect(game,battle,ticket);
    if(!hit) return {};
    // 19 of 185 TW Tachi attack rows specify key 20. Do not reuse any
    // hunter or minor-oni action ID. Require this boss's own explicit
    // key row and a proven, non-looping return before issuing a request.
    constexpr unsigned key=20;
    const auto choice=simpleKey(hit,key);
    if(!choice) return {};
    if(!send(game,hit,key)) return {true};
    auto result=observe(battle,ticket,hit,choice.action,4);
    result.queued=result.queued && result.motion==choice.motion && result.priority==choice.priority;
    return result;
}
} // namespace tkls::host::recoil
