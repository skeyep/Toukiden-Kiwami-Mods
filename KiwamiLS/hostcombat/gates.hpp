#pragma once
#include "types.hpp"

namespace tkls::host {
// Use only observed gameplay fields. No connection, platform or account APIs.
// A missing, unknown or transitional scene never owns controls or damage.
enum class PlayGate : unsigned {
    Ready=0, Build, Scene, Frame, Mode, Transition, Camp, Party, Player, Menu
};
// On the TW client the top menu still advances the world (0x8040).
// The explicit pause entry sets bit 0x10 and stops simulation (0x8050).
// Only in-flight effects can use this path. Inputs always use the strict gate.
inline bool runningMenu(int index,unsigned flags) noexcept {
    return index==0 && (flags&0x852u)==0x40u;
}
// Camera accepts weapon actors after an additional exact vtable check.
inline bool battleFrame(Image m,Address table) noexcept {
    if(!m)return false;
    if(m.matches(table,m.type->CBattleFrame))return true;
    // R26 copies the game's frame dispatch table to present an extra image.
    // Only the two rendering slots change. All combat ownership checks below
    // still use the game's own objects, including the offline mission gate.
    if(!m.renderR26 || table!=m.renderR26+0x182d0)return false;
    const auto stock=m.at(m.type->CBattleFrame);
    if(!stock)return false;
    for(int i=0;i<18;++i){
        const auto expected=i==3?m.renderR26+0x2810:i==4?m.renderR26+0x3dd0:ref(stock,8*i);
        if(!expected||ref(table,8*i)!=expected)return false;
    }
    return true;
}
inline PlayGate checkedGate(Image m,Address actor,bool allowMenu,bool simulate,Address expected) noexcept {
    if(!m || m.type->timestamp!=0x5608987e || m.type->image_size!=0x922000) return PlayGate::Build;
    const auto& t=*m.type;
    const Address scene=ref(m.at(0x8473d8));
    if(!m.matches(ref(scene),t.CBattleMain) || read<int>(scene+8,-1)!=7) return PlayGate::Scene;
    const Address frame=ref(scene,0x30),menu=ref(frame,0x28);
    if(!battleFrame(m,ref(frame)) ||
       !m.matches(ref(menu),t.CBattlePauseWin)) return PlayGate::Frame;
    const Address mission=ref(m.at(0x798b60)),state=ref(m.at(0x798ad8));
    // The native damage/reaction path uses the first byte to branch to
    // shared-party handling. The next byte gates mission-only actor data.
    if(!mission || read<std::uint16_t>(mission,0xffff)!=0x0100) return PlayGate::Mode;
    if(!state || read<int>(state+0x30,-1)!=7) return PlayGate::Transition;
    // The player-control path at 0x574f0 clears requests under the script
    // lock. Preserve a suspended hunter only while a real pause menu is open.
    const auto flags=read<unsigned>(state,~0u);
    const int page=read<int>(menu+0x4b98,-1);
    const bool menuUp=page!=13;
    if((flags&2u) || ((flags&0x800u) && !(allowMenu && menuUp))) return PlayGate::Transition;
    const Address world=ref(m.at(0x798a30)),mgr=ref(world,0x70);
    if(!mgr || read<unsigned>(world+0x68,1) || read<std::uint8_t>(mgr,1) ||
       !m.matches(ref(mgr,0x480),t.CActUnitLinkList)) return PlayGate::Camp;
    const Address allies=ref(m.at(0x798b18));
    if(!m.matches(ref(allies),t.CUnitAllyManager)) return PlayGate::Party;
    if(!actor || !expected || ref(actor)!=expected) return PlayGate::Player;
    const auto weapon=read<int>(actor+0x178,-1);
    // The lock controller checks a whitelist of player vtables before
    // calling this gate. The sword adapter still accepts only type 1.
    if(m.matches(expected,t.CActUnitPlayerTachi)?weapon!=1:(weapon<2||weapon>9))return PlayGate::Player;
    Address slots[4]{};
    bool local=false;
    for(unsigned i=0;i<4;++i) {
        const Address u=allies+0x10+0x2a20*i;
        const auto role=read<unsigned>(u+0x54,~0u);
        if(role&0x1000u) return PlayGate::Party;
        if(!(role&1)) continue;
        if(!m.matches(ref(u),t.CUnitAlly)) return PlayGate::Party;
        const Address status=ref(u,0x90),p=ref(status,0xe0),alg=ref(status,0xe8);
        if(!p || !alg || ref(p,0x168)!=u || ref(p,0x170)!=alg ||
           ref(alg,8)!=u || ref(alg,0x10)!=p) return PlayGate::Party;
        // D5DDF sets slot zero's player bit for solo play. D5895 tags
        // the local hunter, D6079 tags companion slots from bit five up.
        const auto players=read<unsigned>(u+0x28c8,~0u)&0x1fu;
        slots[i]=p;
        if(p==actor) {
            if(local || players!=3 || (role&8) || !(read<float>(u+0xbc)>0) ||
               !m.matches(ref(alg),t.CAlgUnitPlayer)) return PlayGate::Player;
            local=true;
        } else if(players || !m.matches(ref(alg),t.CAlgUnitNpc)) return PlayGate::Party;
    }
    if(!local) return PlayGate::Player;
    bool linked=false;
    for(unsigned i=0;i<4;++i) {
        const Address p=ref(mgr,0xe0+8*i);
        if(!p) continue;
        bool matched=false;
        for(auto& slot:slots) if(p==slot) {matched=true;slot=0;break;}
        if(!matched) return PlayGate::Party;
        if(p==actor) linked=true;
    }
    if(!linked) return PlayGate::Player;
    if(!allowMenu && menuUp && !(simulate&&runningMenu(page,flags))) return PlayGate::Menu;
    return PlayGate::Ready;
}
inline PlayGate playGate(Image m,Address actor,bool allowMenu=false,bool simulate=false) noexcept {
    return m ? checkedGate(m,actor,allowMenu,simulate,m.at(m.type->CActUnitPlayerTachi)) : PlayGate::Build;
}
inline bool soloTick(Image m,Address actor) noexcept {
    return playGate(m,actor,false,true)==PlayGate::Ready;
}
inline bool soloBattle(Image m,Address actor,bool allowMenu=false) noexcept {
    return playGate(m,actor,allowMenu)==PlayGate::Ready;
}
} // tkls::host
