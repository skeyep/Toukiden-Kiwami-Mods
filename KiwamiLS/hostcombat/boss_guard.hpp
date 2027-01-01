#pragma once
#include "player.hpp"
#include "wound_once.hpp"

namespace tkls::host::recoil {
struct TargetCheck {
    Address actor=0,unit=0,status=0,table=0,current=0,movement=0;
    unsigned action=0,motion=0,hp=0,part=0,partHp=0;
    explicit operator bool() const noexcept { return actor!=0; }
};
inline Address command(Address table,unsigned id) noexcept {
    return table && id<500 ? ref(table,0x18+8*id):0;
}
// Resolve only the same eligible generation, batch and part. Never look
// for a nearby replacement if this site's hit shape disappears.
template<class BattleT>
TargetCheck inspect(Image game,BattleT& battle,Ticket ticket) noexcept {
    using namespace detail;
    if(!ticket || !Native::supports(game) || !battle.checkNative ||
       !soloBattle(game,battle.localActor())) return {};
    const Contact contact=battle.locate(ticket.token,ticket.joint);
    if(!contact || contact.token!=ticket.token || contact.sample!=ticket.sample ||
       contact.joint!=ticket.joint || !(contact.severed||contact.bodyOpening) ||
       contact.weak || !contact.hp || int(contact.hp)!=battle.hp(ticket.token)) return {};
    const Address a=contact.actor,u=ref(a,0x168),s=ref(u,0x90);
    if(!game.matches(ref(a),game.type->CActUnitBoss) || uintAt(a,0x178)!=0x19 ||
       !game.matches(ref(u),game.type->CUnitEnemy) || !(uintAt(u,0x128)&1u) ||
       (uintAt(u,0x54)&0x01601009u)!=1u || ref(s,0xe0)!=a || ref(s,0x1b0)!=u ||
       ref(a,0x688)!=s+0x160 || uintAt(s,0x228)!=contact.hp ||
       byteAt(ref(battle.localActor(),0x168),0x16)!=byteAt(u,0x16)) return {};
    if(!game.matches(ref(a,0x5d0),game.type->CActActionStatus) || ref(a,0x5d8)!=a ||
       uintAt(a,0x610)!=0xffff || uintAt(a,0x614)!=0) return {};
    const auto action=uintAt(a,0x60c),motion=uintAt(a,0xd0);
    const Address table=ref(a,0x5e0),row=command(table,action);
    if(!row || motion>=500) return {};
    const auto source=motionRow(a,int(motion));
    if(!source || (uintAt(source,0)&0x00c00018u)) return {};
    // Boss command 145 may advance 145 -> 146 -> 147 without changing
    // +60C. The native reaction predicates use the *live* motion at +D0.
    // Keep unrelated joins ineligible. Both rows of the observed attack
    // sequences share bit 25 and reaction level zero.
    const unsigned initial=read<unsigned short>(row,0xffff);
    if(initial!=motion) {
        const auto head=motionRow(a,int(initial));
        if(!head || !(uintAt(head,0)&uintAt(source,0)&0x02000000u) ||
           (uintAt(head,0)&0x00c00038u) || (uintAt(source,0)&0x20u) ||
           byteAt(head,0x6f) || byteAt(source,0x6f))return {};
    }
    if(contact.part>=uintAt(s,0x22c) || !ref(s,0x238)) return {};
    return {a,u,s,table,row,source,action,motion,contact.hp,contact.part,
            wordAt(ref(s,0x238),2*contact.part)};
}
struct Result {
    bool attempted=false,queued=false,unchanged=false;
    unsigned action=0xffff,motion=0xffff,kind=0,priority=0;
};
// Read back immediately around the reaction-only call. The real action
// change at 62237 must still be confirmed in a future native update.
template<class BattleT>
Result observe(BattleT& battle,Ticket ticket,const TargetCheck& hit,unsigned expected,unsigned type) noexcept {
    using namespace detail;
    Result out{};out.attempted=true;
    if(!hit || battle.hp(ticket.token)!=int(hit.hp) || ref(hit.actor,0x168)!=hit.unit ||
       ref(hit.unit,0x90)!=hit.status || ref(hit.status,0xe0)!=hit.actor ||
       !ref(hit.status,0x238) || wordAt(ref(hit.status,0x238),2*hit.part)!=hit.partHp) return out;
    out.unchanged=true;
    out.action=uintAt(hit.actor,0x610);
    out.kind=uintAt(hit.actor,0x614);
    out.priority=uintAt(hit.actor,0x618);
    const auto next=command(hit.table,out.action);
    if(next) out.motion=wordAt(next,0);
    out.queued=out.action==expected && out.action!=hit.action && out.motion<500 && out.kind==type;
    return out;
}
} // namespace tkls::host::recoil
