#pragma once
#include "battle.hpp"

namespace tkls::host {
// Cleanup-only ownership check. HP, party, active scene and menu are
// deliberately irrelevant here. No new pose may be attached using this test.
// Separately allow cleanup of our own weapon attachment when the same
// actor's model has already returned to its native motion source. A different
// replacement, a detached/recycled model or a missing identity fails closed.
// The caller must also confirm the attachment still has our value.
inline bool ownsBoundModel(Image m,Address actor,Address expectedModel,
                           Address expectedUnit,Address expectedMotion=0) noexcept {
    if(!expectedModel || !expectedUnit || !detail::Native::supports(m) || !actor ||
       !m.tachi(ref(actor)) || read<int>(actor+0x178,-1)!=1 ||
       !m.matches(ref(actor,0x1980),m.type->CActTachiAction) || ref(actor,0x1988)!=actor ||
       ref(actor,0x168)!=expectedUnit || !m.matches(ref(expectedUnit),m.type->CUnitAlly) ||
       ref(actor,0xa0)!=expectedModel || ref(ref(expectedModel,0x40))!=expectedModel ||
       !m.matches(ref(expectedModel,0x90),m.type->CMotionBlender)) return false;
    const Address current=ref(expectedModel,0x98),source=ref(actor,0xd8);
    return current && source && m.matches(ref(source),0x6443b8) &&
        (current==source || (current==expectedMotion && ref(current)==ref(source)));
}
// The actual unbind is stricter than attachment cleanup. Restore only
// the motion we still own. Pass &bound->obj as expectedMotion, never &bound.
inline bool ownsBoundMotion(Image m,Address actor,Address expectedMotion,
                            Address expectedModel=0,Address expectedUnit=0) noexcept {
    if(!actor || !expectedMotion || !detail::Native::supports(m)) return false;
    if(!expectedModel) expectedModel=ref(actor,0xa0);
    if(!expectedUnit) expectedUnit=ref(actor,0x168);
    return ownsBoundModel(m,actor,expectedModel,expectedUnit,expectedMotion) &&
        ref(actor,0xd8)!=expectedMotion && ref(expectedModel,0x98)==expectedMotion;
}
struct PlayerState {
    Address actor=0,unit=0;
    int action=-1,nextAction=-1,motion=-1;
    float frame=0,hitstop=0;
    float hp=0,maxHp=0,stamina=0,maxStamina=0;
    Vec3 position{},groundNormal{};
    float floor=0,verticalSpeed=0,height=0;
    bool airborne=false,down=false,rising=false,hitstun=false;
    bool exhausted=false;
    float weaponGauge=0,maxWeaponGauge=0;
    bool weaponFull=false,zanshin=false,shadow=false;
    bool nativeSheathed=false,nativeRoll=false;
    int baseEvadeEnd=-1;  // Inclusive native sample threshold before skill modifiers.
    explicit operator bool() const noexcept {return actor!=0;}
    bool landedFrom(const PlayerState& previous) const noexcept {
        return actor && actor==previous.actor && previous.airborne && !airborne &&
               height<3.f && !down && !hitstun;
    }
};

namespace detail {
inline Address motionRow(Address p,int motion) noexcept {
    const Address r=ref(p,0x198),map=ref(r,0x40);
    if(!map || motion<0 || motion>=500) return 0;
    const int i=motion-int(wordAt(r,0x7c));
    if(i<0 || i>=wordAt(r,0x48)) return 0;
    const U16 row=wordAt(map,2*i);
    if(row>=wordAt(r,0x4a)) return 0;
    return tableEntry(ref(r,0x38),row,0x74);
}
inline int risingAction(int action,int motion) noexcept {
    if((action==47 || action==49) && motion==66) return 51;
    if((action==48 || action==50) && motion==67) return 52;
    if((action==462 || action==464) && motion==405) return 466;
    if((action==463 || action==465) && motion==406) return 467;
    return -1;
}
inline bool downPair(int action,int motion) noexcept {
    return risingAction(action,motion)>=0;
}
inline bool risingPair(int action,int motion) noexcept {
    return (action==51 && motion==70) || (action==52 && motion==71) ||
           (action==466 && motion==409) || (action==467 && motion==410);
}
// A knockdown can change action a tick before the animation is switched.
// This intermediate observation is still prone. Never allow it to request
// a wake, and never inherit a knockdown from a different actor or side.
inline bool keepsProne(const PlayerState& prev,const PlayerState& cur) noexcept {
    if(!prev.actor||prev.actor!=cur.actor||prev.motion!=cur.motion)return false;
    if(!((cur.action==51&&cur.motion==66)||(cur.action==52&&cur.motion==67)))return false;
    return prev.action==cur.action||risingAction(prev.action,prev.motion)==cur.action;
}
inline bool startsDrawnRise(const PlayerState& prev,const PlayerState& cur) noexcept {
    return cur.rising&&(cur.motion==70||cur.motion==71)&&prev.actor&&prev.actor==cur.actor&&
           prev.motion+4==cur.motion&&(prev.action==cur.action||risingAction(prev.action,prev.motion)==cur.action);
}
// At the opposite edge the camp target enters idle action 0 while its
// motion is still 70/71 for a frame. Only continue an already owned rise.
inline bool continuesDrawnRise(int action,int motion) noexcept {
    return (motion==70&&(action==51||action==0))||(motion==71&&(action==52||action==0));
}
inline bool reactionAction(int action) noexcept {
    // Include abnormal status and forced reaction chains for input lockout
    // only. They never satisfy the four prone loop pairs above.
    return (action>=35 && action<=68) || (action>=426 && action<=431) ||
           (action>=446 && action<=485) || action==492 || action==493;
}
} // detail

// Evaluate once on the native battle tick, before binding a replacement pose.
// The motion ID and action ID are different namespaces in the actor.
inline PlayerState playerState(Address base,Address p) noexcept {
    using namespace detail;
    PlayerState s{};
    if(!p || activeLocalTachi(base)!=p) return s;
    const Address u=ref(p,0x168);
    if(!u || (byteAt(u,0x54)&8)) return s;
    s.actor=p;s.unit=u;
    s.action=read<int>(p+0x60c,-1);s.nextAction=read<int>(p+0x610,-1);
    s.motion=read<int>(p+0xd0,-1);
    s.frame=read<float>(p+0xe0);s.hitstop=read<float>(p+0x6d8,-1);
    s.hp=read<float>(u+0xbc);s.maxHp=byteAt(u,0x286e)?1500.f:read<float>(u+0xb0);
    s.stamina=read<float>(u+0xc4);s.maxStamina=byteAt(u,0x286f)?1500.f:read<float>(u+0xc0);
    s.exhausted=!(s.stamina>0);
    s.weaponGauge=read<float>(u+0xcc);s.maxWeaponGauge=read<float>(u+0xc8);
    s.weaponFull=s.maxWeaponGauge>0 && s.weaponGauge>=s.maxWeaponGauge;
    const auto art=byteAt(p,0x630);
    s.zanshin=(art==1||art==2);s.shadow=(art==2);
    s.position=read<Vec3>(p+0x40);
    s.groundNormal=read<Vec3>(p+0x70);
    s.floor=read<float>(p+0x60);s.verticalSpeed=read<float>(p+0x8c);
    s.height=s.position.y-s.floor;
    const Address row=motionRow(p,s.motion);
    s.nativeSheathed=(uintAt(row,4)&0x20000000u)!=0;
    s.nativeRoll=(s.motion==6 || s.motion==35) && (uintAt(row,0)&0x200u);
    if(s.nativeRoll && wordAt(row,0x3c)) {
        const int start=wordAt(row,0x16);
        s.baseEvadeEnd=int(wordAt(row,0x3c))+(start==0xffff ? 0 : start);
    }
    // 0x48c90 gates gravity on motion flags 3/4. Static ground poses can
    // oscillate above a slope without leaving the collision surface.
    s.airborne=(uintAt(row,0)&0x18) && (s.height>1.f || s.verticalSpeed>0);
    s.down=downPair(s.action,s.motion);
    s.rising=risingPair(s.action,s.motion);
    s.hitstun=reactionAction(s.action) && (uintAt(row,8)&0x400400)==0x400400;
    return s;
}

// 0x10080 / 0x108C0 build and compare the native attack's reaction key.
// The verified tachi table at actor+680 has the same severity in its drawn
// and sheathed halves. Do not probe 0x101F0: it commits the selected action.
enum class ReactionGrade : std::uint8_t { Native,Flinch,Recoil,Launch };
inline ReactionGrade reactionGrade(Address row) noexcept {
    using namespace detail;
    if(!row || !wordAt(row,0xe) || byteAt(row,0x12)==4 ||
       (uintAt(row,4)&0x100002u)) return ReactionGrade::Native;
    switch(read<U8>(row+0x18,0xfe)) {
    case 3: case 0xff: // a35/36 (a450/451 sheathed). Fallback priority 1/2.
        // 0x14170 also applies vertical speed independently of action.
        if(byteAt(row,0x1b) && !(uintAt(row,4)&0x100u)) return ReactionGrade::Launch;
        // 0x10530: an attack with bit 9 beats native level-one armor.
        return uintAt(row,0)&0x200u ? ReactionGrade::Recoil : ReactionGrade::Flinch;
    case 0: case 4: // a37/38 or a42. End in neutral after a larger recoil.
        return ReactionGrade::Recoil;
    case 1: case 2: case 5: case 8: case 9: // knockdown or heavy stagger
        return ReactionGrade::Launch;
    default: // 6/7 lock into a482/484. Unknown keys stay native as well.
        return ReactionGrade::Native;
    }
}

// For the 0x14020 dispatch only, after HP, defense, status and part damage.
// Preserve KO, forced status reactions, special events and non-oni sources.
inline bool guardReaction(Address base,Address p,Address event,
                          bool superArmor,bool hyperArmor) noexcept {
    using namespace detail;
    if(!(superArmor || hyperArmor) || !p || !event || read<U32>(event,~0u)!=0 ||
       ref(event,0x10)!=p || byteAt(event,0x10e) || byteAt(event,0x111) ||
       byteAt(event,0x12e) || (wordAt(event,0x120)&0x05c2u)) return false;
    const auto row=ref(event,0x28);
    const auto grade=reactionGrade(row);
    if(grade==ReactionGrade::Native || (!hyperArmor && grade!=ReactionGrade::Flinch)) return false;
    const auto m=identify(base);
    if(!Native::supports(m) || !enemySource(m,ref(event,8),row,ref(event,0x58)) ||
       !soloTick(m,p) || localTachi(m,activeManager(m),p)!=p) return false;
    const auto u=ref(p,0x168);
    return !(byteAt(u,0x54)&8) && read<float>(u+0xbc)>0;
}
inline bool guardReaction(Address base,Address p,Address event,bool armor) noexcept {
    return guardReaction(base,p,event,false,armor);
}

// Game-thread adapters. The engine clamps resource costs and honors a native
// effect which exempts the hunter from expenditure. Supply positive amounts.
// Return the remaining stamina, or -1 for a rejected request.
inline float spendStamina(Address base,Address p,float amount) noexcept {
    if(!(amount>0 && amount<=1500) || !p || activeLocalTachi(base)!=p ||
       !soloTick(identify(base),p)) return -1;
    const Address u=ref(p,0x168);
    if(!u || (detail::byteAt(u,0x54)&8)) return -1;
    using Fn=void(__fastcall*)(Address,float);
    __try {
        reinterpret_cast<Fn>(base+0xd3270)(u,-amount);
        return read<float>(u+0xc4,-1);
    } __except(1) {return -1;}
}

namespace detail {
// Each stance has face-up and face-down loops. Validate the table's
// continuation, stance-matched idle and absence of a pending transition.
inline bool wakeAllowed(Image m,const PlayerState& s) noexcept {
    if(!s || !s.down || !s.hitstun || !downPair(s.action,s.motion) ||
       s.nextAction!=0xffff || !(s.hitstop<=0) || !soloBattle(m,s.actor)) return false;
    const Address status=s.actor+0x5d0,table=ref(status,0x10);
    if(!table || !m.matches(ref(status),m.type->CActActionStatus) ||
       ref(status,8)!=s.actor || read<int>(status+0x3c,-1)!=s.action ||
       read<int>(status+0x40,-1)!=0xffff) return false;
    const int rise=risingAction(s.action,s.motion);
    const bool sheathed=rise>=466;
    if(s.nativeSheathed!=sheathed) return false;
    const int goal=sheathed ? 220 : 0,pose=sheathed ? 480 : 0;
    const auto current=ref(table,0x18+s.action*8),idle=ref(table,0x18+goal*8);
    const auto neutral=motionRow(s.actor,pose);
    return current && idle && neutral && wordAt(current,0)==s.motion &&
        wordAt(current,8)==rise && wordAt(idle,0)==pose && wordAt(idle,8)==goal &&
        bool(uintAt(neutral,4)&0x20000000u)==sheathed && !wordAt(neutral,0x72);
}
// Only pair a settled idle / ordinary run cycle with its native equivalent.
// Never restart a directional lead-in, spend gauge or displace a pending roll.
inline int stanceAction(Image m,const PlayerState& s,bool drawn) noexcept {
    if(!s || !soloBattle(m,s.actor) || s.nextAction!=0xffff || !(s.hitstop<=0) ||
       !(s.frame>=0) || s.down || s.airborne || s.hitstun || s.nativeRoll ||
       s.nativeSheathed!=drawn) return -1;
    const int slot=s.action-(s.nativeSheathed ? 220 : 0);
    if((slot!=0 && slot!=5) || s.motion!=(s.nativeSheathed ? 480 : 0)+slot)
        return -1;
    const Address status=s.actor+0x5d0,table=ref(status,0x10);
    if(!table || !m.matches(ref(status),m.type->CActActionStatus) ||
       ref(status,8)!=s.actor || read<int>(status+0x3c,-1)!=s.action ||
       read<int>(status+0x40,-1)!=0xffff) return -1;
    const int goal=(drawn ? 0 : 220)+slot;
    const int goalMotion=(drawn ? 0 : 480)+slot;
    const Address current=ref(table,0x18+8*s.action),next=ref(table,0x18+8*goal);
    const Address row=motionRow(s.actor,goalMotion);
    if(!current || !next || !row || wordAt(current,0)!=s.motion ||
       wordAt(current,8)!=s.action || wordAt(next,0)!=goalMotion || wordAt(next,8)!=goal ||
       bool(uintAt(row,4)&0x20000000u)==drawn || wordAt(row,0x72)) return -1;
    return goal;
}
} // detail

// TW 791838. A at rest routes through common command 22 (sheathed)
// or 25 (drawn) before roll commands 26/27. The slot is already selected
// by the native range/facing query at 50896..509B5. Recheck its availability
// using 505E0 / 63A00, including the area's descriptor and remaining uses.
// Only for the local player. Under soloBattle, unit+28C8 bit0 makes D3330
// false, so the only remaining 4BA80 veto is the unit class at +8.
// Caller checks the *current* physical stick/keys, no active attack or
// buffered chord, and grants the unmodified A press until release. Do not
// infer stick intent from p+590, which still holds last tick at input time.
inline int interactionAction(Image m,Address p) noexcept {
    using namespace detail;
    if(!p || !Native::supports(m)) return -1;
    const auto slot=read<unsigned>(p+0xeb8,16);
    if(slot>=16 || !soloBattle(m,p)) return -1;
    const Address status=p+0x5d0,unit=ref(p,0x168),table=ref(status,0x10);
    const unsigned action=read<unsigned>(status+0x3c,500);
    if(!unit || !table || !m.matches(ref(status),m.type->CActActionStatus) ||
       ref(status,8)!=p || action>=500 || read<int>(status+0x40,-1)!=0xffff ||
       read<unsigned>(unit+8,0x38)-0x38u<4u) return -1;
    const Address current=ref(table,0x18+8*action);
    if(!current || wordAt(current,0)!=read<unsigned>(p+0xd0,500)) return -1;
    const unsigned groups=uintAt(current,0x14);
    const bool sheathed=(groups&(1u<<22))!=0;
    if(!sheathed && !(groups&(1u<<25))) return -1;
    const Address objects=ref(m.at(0x798ae8));
    const unsigned area=read<U8>(unit+0x16,0xff);
    if(!objects || area>=13) return -1;
    const Address entry=objects+0x400*area+0x40*slot,desc=ref(entry,0x20);
    if(!desc || !byteAt(entry,2) || !byteAt(desc,2)) return -1;
    const unsigned type=byteAt(desc,0),kind=byteAt(entry,1);
    if(kind>1 || ((type==2 || type==3 || type==5) && !(wordAt(desc,0x42)&0x200))) return -1;
    const unsigned goal=(sheathed?217u:30u)+kind;
    const Address target=ref(table,0x18+8*goal);
    return target && wordAt(target,0)==(sheathed?445u:40u)+kind ? int(goal) : -1;
}
inline bool nativeInteraction(Image m,Address p) noexcept {
    return interactionAction(m,p)>=0;
}

// Start only a verified, native continuation row from a grounded idle or
// walk while the adapter is yielding a real outgoing attack window. The
// action manager still owns animation, attack data, damage and transitions.
inline bool requestContinuation(Address base,const PlayerState& s,int action,int motion) noexcept {
    using namespace detail;
    if(!s||s.nextAction!=0xffff||s.hitstop>0||s.down||s.hitstun||s.rising||
       s.airborne||s.hp<=0||s.frame<0||!((s.action>=0&&s.action<=5)||
       (s.action>=220&&s.action<=229)))return false;
    if(!((action==102&&motion==102)||(action==103&&motion==104)||(action==104&&motion==106)||
         (action==122&&motion==122)||(action==123&&motion==124)))return false;
    const Image m=identify(base);
    const Address p=s.actor,status=p+0x5d0,table=ref(status,0x10);
    if(!soloBattle(m,p)||!m.tachi(ref(p))||!m.matches(ref(status),m.type->CActActionStatus)||
       ref(status,8)!=p||!table||read<int>(status+0x3c,-1)!=s.action||
       read<int>(status+0x40,-1)!=0xffff||read<int>(p+0xd0,-1)!=s.motion)return false;
    const auto target=ref(table,0x18+8*action),row=motionRow(p,motion);
    if(!target||!row||wordAt(target,0)!=motion||(uintAt(row,4)&0x20000000u))return false;
    using Fn=bool(__fastcall*)(Address,unsigned,unsigned);
    __try {return reinterpret_cast<Fn>(base+0x61f80)(status,unsigned(action),8);}
    __except(1){return false;}
}

// Acknowledged handoff from a known Tachi recovery. This uses the same
// native transition API as requestStance. Never modify the current action,
// write the next action ourselves or pre-empt an incoming hit / other request.
inline bool requestFollow(Address base,const PlayerState& s) noexcept {
    using namespace detail;
    if(!s||s.nextAction!=0xffff||s.hitstop>0||s.down||s.hitstun||s.rising||
       s.nativeSheathed||s.airborne||s.hp<=0||s.action<100||s.action>258||
       s.motion<100||s.motion>221||s.frame<0)return false;
    const Image m=identify(base);
    const Address p=s.actor,status=p+0x5d0,table=ref(status,0x10);
    if(!soloBattle(m,p)||!m.tachi(ref(p))||!m.matches(ref(status),m.type->CActActionStatus)||
       ref(status,8)!=p||!table||read<int>(status+0x3c,-1)!=s.action||
       read<int>(status+0x40,-1)!=0xffff||read<int>(p+0xd0,-1)!=s.motion)return false;
    const auto idle=ref(table,0x18),row=motionRow(p,0);
    if(!idle||!row||wordAt(idle,0)||wordAt(idle,8)||(uintAt(row,4)&0x20000000u))return false;
    using Fn=bool(__fastcall*)(Address,unsigned,unsigned);
    __try {return reinterpret_cast<Fn>(base+0x61f80)(status,0u,8);}
    __except(1){return false;}
}

// Call on an unpaused, neutral core tick with no roll / utility request.
// True means CActActionStatus accepted a pending transition. The game applies
// it itself. Read the next tick for confirmation, never overwrite the IDs.
inline bool requestStance(Address base,Address p,bool drawn) noexcept {
    const int goal=detail::stanceAction(identify(base),playerState(base,p),drawn);
    if(goal<0) return false;
    using Fn=bool(__fastcall*)(Address,unsigned,unsigned);
    __try {return reinterpret_cast<Fn>(base+0x61f80)(p+0x5d0,unsigned(goal),8);}
    __except(1) {return false;}
}

// Call only after the combat core accepts a wake-up sheath. Submit a native
// neutral request through CActActionStatus without overwriting a pending
// reaction or resurrection. Rejected requests can be retried next tick.
inline bool requestWake(Address base,Address p) noexcept {
    const auto s=playerState(base,p);
    if(!detail::wakeAllowed(identify(base),s)) return false;
    using Fn=bool(__fastcall*)(Address,unsigned,unsigned);
    __try {return reinterpret_cast<Fn>(base+0x61f80)(p+0x5d0,s.nativeSheathed ? 220u : 0u,8);}
    __except(1) {return false;}
}
} // tkls::host
