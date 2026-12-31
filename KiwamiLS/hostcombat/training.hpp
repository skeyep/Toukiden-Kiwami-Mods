#pragma once
#include "engine.hpp"
#include "../guide/lesson.hpp"

namespace tkls::host::detail {
// The tachi instructor's single target has seven shapes sharing pool zero.
// That pool has no durability. A focus thrust may practice the one-wound
// follow-up after at least a quarter of this specific target's HP is gone.
// This predicate never changes the attack, part descriptor or quest state.
inline bool damagedPracticeTarget(Image m,Address player,const Contact& c) noexcept {
    if(!player || !c || c.weak || c.part!=0 || c.shape>=7 || c.joint!=c.shape ||
       c.maxHp!=420 || c.hp==0 || c.hp>315 || !m ||
       !m.matches(ref(c.actor),m.type->CActUnitZako) ||
       uintAt(c.actor,0x178)!=24 || uintAt(c.actor,0x160)!=1) return false;
    const Address owner=ref(player,0x168),target=ref(c.actor,0x168);
    const Address status=ref(target,0x90),body=ref(target,0x68);
    const auto flags=uintAt(target,0x54);
    if(!owner || !target || !status || !body || byteAt(owner,0x16)!=6 ||
       byteAt(target,0x16)!=6 || wordAt(target,0x10)!=4 ||
       (flags!=0x00200081u && flags!=0x00400081u) ||
       !m.matches(ref(target),m.type->CUnitEnemy) || ref(status,0xe0)!=c.actor ||
       uintAt(status,0x224)!=420 || uintAt(status,0x228)!=c.hp ||
       byteAt(body,0x18)!=7 || byteAt(body,0x19)!=1 || uintAt(status,0x22c)!=1)
        return false;
    const Address part=partDescriptor(body,c.shape);
    if(!part || uintAt(part,0)!=0x23 || byteAt(part,7)!=0 ||
       read<U16>(ref(status,0x230),0xffffu)!=0 ||
       read<U16>(ref(status,0x238),0xffffu)!=0) return false;
    const int step=ki_guide::trainingStep(m);
    const int page=ki_guide::currentRow(m,ref(m.at(ki_guide::managerRva)));
    if(unsigned(step)>=5) return false;
    if(flags==0x00200081u) return page==ki_guide::prompt[step];
    const Address checker=ref(ref(m.at(0x798a30)),0xe0);
    return step==4 && page==11 && checker &&
        ((wordAt(checker,0x28)|wordAt(checker,0x40))&1);
}

// Only the last tachi lesson asks for a fully charged Oni strike. BA37
// preserves 1 HP when enemy bit 0x400000 is set and the attack row lacks
// 0x8000. The ordinary charge spender (motion 190/192) satisfies this.
// No mission flags, actor action IDs, enemy state or shared rows are edited.
inline Address trainingAttack(Image m,Address player,Address enemy) noexcept {
    if(!player || !enemy || !soloBattle(m,player) ||
       !m.matches(ref(enemy),m.type->CActUnitZako) ||
       uintAt(enemy,0x178)!=24 || uintAt(enemy,0x160)!=1 ||
       ki_guide::currentRow(m,ref(m.at(ki_guide::managerRva)))!=11 ||
       ki_guide::trainingStep(m)!=4) return 0;
    const Address checker=ref(ref(m.at(0x798a30)),0xe0);
    if(!checker || !((wordAt(checker,0x28)|wordAt(checker,0x40))&1)) return 0;
    const Address owner=ref(player,0x168),target=ref(enemy,0x168);
    const Address status=ref(target,0x90),body=ref(target,0x68);
    if(!owner || !target || !status || !body || byteAt(owner,0x16)!=6 ||
       byteAt(target,0x16)!=6 || uintAt(target,0x54)!=0x00400081u ||
       ref(status,0xe0)!=enemy || uintAt(status,0x224)!=420 ||
       !uintAt(status,0x228) || uintAt(status,0x228)>420 ||
       byteAt(body,0x18)!=7 || byteAt(body,0x19)!=1) return 0;
    // 66FA2 compares the live weapon gauge at CC against its cap at C8.
    const float maximum=read<float>(owner+0xc8),charge=read<float>(owner+0xcc);
    if(maximum!=1000.f || charge!=maximum) return 0;
    const Address resource=ref(player,0x198),map=ref(resource,0x40);
    if(!map || wordAt(resource,0x7c)!=0 || wordAt(resource,0x48)<=192 ||
       wordAt(resource,0x60)<=114 || !ref(resource,0x58)) return 0;
    for(unsigned motion=190;motion<=192;motion+=2) {
        const auto n=wordAt(map,motion*2);
        if(n>=wordAt(resource,0x4a)) return 0;
        const auto act=tableEntry(ref(resource,0x38),n,0x74);
        if(!act || byteAt(act,0x5c)!=114 || uintAt(act,8)!=0x08000242u) return 0;
    }
    const auto index=wordAt(ref(resource,0x58),2*114);
    if(index!=100 || index>=wordAt(resource,0x62)) return 0;
    const Address row=tableEntry(ref(resource,0x50),index,0x34);
    if(!row || uintAt(row,0)!=0x22038082u || uintAt(row,4)!=0xa0u ||
       wordAt(row,0xe)!=250 || byteAt(row,0x12)!=0) return 0;
    return row;
}

// The charge reset is an inline store at 50C7A, part of a much larger
// original action teardown. Calling that teardown would cancel the new pose.
// Mirror only the resource cost for the one successfully dispatched strike.
inline bool finishTrainingCharge(Image m,Address player,Address owner) noexcept {
    if(!m || !player || !owner || !m.tachi(ref(player)) ||
       !m.matches(ref(owner),m.type->CUnitAlly) || ref(player,0x168)!=owner ||
       ref(ref(owner,0x90),0xe0)!=player || read<float>(owner+0xc8)!=1000.f)
        return false;
    __try {
        *reinterpret_cast<float*>(owner+0xcc)=0.f;
        return true;
    } __except(1) {return false;}
}
} // tkls::host::detail
