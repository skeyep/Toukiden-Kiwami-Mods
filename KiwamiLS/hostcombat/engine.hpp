#pragma once
#include "gates.hpp"
#include "parts.hpp"
#include "geometry.hpp"
#include <cstring>

namespace tkls::host {
// Kiwami stores the selected art, not a boolean: 1 = normal, 2 = shadow.
// Leave capacity, stack strength, stamina and detonation to CActTachiAction.
inline bool storesCut(unsigned art) noexcept {return art==1||art==2;}
struct Contact {
    std::uint64_t token=0;
    std::uint32_t joint=0;  // part<<16 | shape. Valid only with the same target token.
    bool weak=false;
    Address actor=0;
    Vec3 point{};
    std::uint32_t hp=0,maxHp=0,part=0,shape=0,partHp=0,maxPartHp=0;
    Vec3 center{};
    float radius=0,half=0,time=0,distance=0;
    std::uint64_t sample=0;  // Direct contacts expire at the end of a physics batch.
    // Only focus-cut wound bookkeeping uses this key. A native hit and
    // every delayed strike keep the real pool/shape in joint.
    bool bodyOpening=false,severed=false;
    std::uint32_t focusJoint() const noexcept {return bodyOpening ? shape : joint;}
    explicit operator bool() const noexcept {return token && actor;}
};
// These are observed native lethal gates, not an override. A protected
// target may still take nonlethal damage. The resolver remains authoritative.
struct TargetState {
    std::uint32_t unitFlags=0,hp=0,maxHp=0;
    bool preventsKill=false,needsOniStrike=false,needsUnitedStrike=false;
    bool canHit=false,trainingReady=false;
    explicit operator bool() const noexcept {return hp>0;}
};
struct Incoming {
    Address source=0,target=0,row=0,history=0,bullet=0;
    std::uint32_t kind=0,joint=0;
    Vec3 point{};
    std::uint64_t token=0;
    bool eligible=false;  // Live direct melee source, never an orphaned projectile.
};
using ImpactResolver=void(__fastcall*)(Address);
struct ArmorResult {
    bool applied=false;
    float raw=0,scaled=0,hpBefore=-1,hpAfter=-1;
};
struct ClashResult {
    bool sent=false,staggered=false,pushed=false,interrupted=false;
    int hpBefore=-1,hpAfter=-1,nextAction=-1;
    float speedBefore=0,speedAfter=0;
};
struct StrikeResult {
    bool sent=false;
    int hpBefore=-1,hpAfter=-1;
    float scale=0;
    bool finisher=false,chargeSpent=false,inscribed=false;
    float stopBefore=-1,stopAfter=-1;
    bool stopRestored=false,partsApplied=false;
    int partBefore=-1,partAfter=-1;
    bool damaged() const noexcept {return sent && hpAfter>=0 && hpAfter<hpBefore;}
};
struct FilterResult { int total=0,removed=0,dodged=0,incoming=0,marked=0; };
namespace detail {
using U8=std::uint8_t;
using U16=std::uint16_t;
using U32=std::uint32_t;
inline U8 byteAt(Address p,std::size_t offset) noexcept {return p ? read<U8>(p+offset) : 0;}
inline U16 wordAt(Address p,std::size_t offset) noexcept {return p ? read<U16>(p+offset) : 0;}
inline U32 uintAt(Address p,std::size_t offset) noexcept {return p ? read<U32>(p+offset) : 0;}
// A foreign projectile never borrows an enemy body for parries or armor.
// Keep the attack's original owner and row, including for indirect shots.
inline bool ownedVolume(Address source,Address row,Address volume) noexcept {
    return source && row && (!volume || (ref(volume,0xb0)==source && ref(volume,0x90)==row));
}
inline bool enemySource(Image m,Address source,Address row,Address volume) noexcept {
    if(!m || !m.oni(ref(source)) || !ownedVolume(source,row,volume)) return false;
    const auto unit=ref(source,0x168);
    return m.matches(ref(unit),m.type->CUnitEnemy) && ref(ref(unit,0x90),0xe0)==source &&
        (uintAt(unit,0x54)&0x1001u)==1;
}
// 16E50..16E57 enqueues an optional volume. Its first three floats
// are position, not a vtable. 35E00..35ED1 recomputes attached volumes
// (descriptor bit 11) from the live actor's pose. 310A0..310BF instead
// integrates free projectiles, which cannot be parried as body contacts.
inline bool directIncoming(const Incoming& hit) noexcept {
    if(!hit.source || !hit.row || !wordAt(hit.row,0xe) || byteAt(hit.row,0x12)==4 ||
       (uintAt(hit.row,0)&0x08000040u)) return false;
    if(!hit.bullet) return true;
    return ownedVolume(hit.source,hit.row,hit.bullet) &&
        (uintAt(ref(hit.bullet,0x88),0)&0x800u)!=0;
}
inline Address tableEntry(Address base,unsigned i,unsigned step) noexcept {
    return base ? base+Address(i)*step : 0;
}
inline Address shapeDescriptor(Address data,unsigned joint) noexcept {
    if (!byteAt(data,8) || joint>=byteAt(data,0x18)) return 0;
    return tableEntry(ref(data,0x28),joint,0x16);
}
inline Address partDescriptor(Address data,unsigned joint) noexcept {
    const Address desc=shapeDescriptor(data,joint);
    if(!desc) return 0;
    const unsigned i=byteAt(desc,1);
    return i<byteAt(data,0x19) ? tableEntry(ref(data,0x30),i,0x2a) : 0;
}
inline Address stockStrike(Address actor,bool finisher=false) noexcept {
    // Immutable regular light or finisher, using the live table row so
    // retained references remain valid across hitstop.
    const Address resource=ref(actor,0x198);
    const unsigned attackId=finisher ? 5u : 2u;
    const int slot=(finisher ? 107 : 101)-int(wordAt(resource,0x7c));
    if(slot<0 || slot>=wordAt(resource,0x48)) return 0;
    const Address map=ref(resource,0x40);
    if(!map) return 0;
    const unsigned index=wordAt(map,slot*2);
    if(index>=wordAt(resource,0x4a)) return 0;
    const Address action=tableEntry(ref(resource,0x38),index,0x74);
    if(!action || byteAt(action,0x5c)!=attackId || wordAt(resource,0x60)<=attackId) return 0;
    const Address attacks=ref(resource,0x58);
    if(!attacks) return 0;
    const unsigned row=wordAt(attacks,attackId*2);
    if(row>=wordAt(resource,0x62)) return 0;
    const Address p=tableEntry(ref(resource,0x50),row,0x34);
    if(!p || wordAt(p,0xe)!=(finisher ? 27 : 20) || byteAt(p,0x12)!=0 ||
       uintAt(p,0)!=0x02210000u || (finisher && byteAt(p,0x1a)!=25)) return 0;
    return p;
}
struct alignas(16) Vec4 { Vec3 v; float w; };
struct alignas(16) EventInput {
    Address attacker,defender,unit;
    U32 joint,reserved;
    Address row,bullet;
    Vec4 point,direction;
    U8 special,unused[7];
    Address effect;
    U32 hits;
};
static_assert(sizeof(EventInput)==0x70 && offsetof(EventInput,row)==0x20 &&
              offsetof(EventInput,point)==0x30 && offsetof(EventInput,hits)==0x60);
struct alignas(16) Pool {
    U8 reserved[0x80];
    Address start;
    std::size_t used,capacity;
    Address head,last,next,writing,pad;
};
static_assert(offsetof(Pool,head)==0x98 && offsetof(Pool,writing)==0xb0);
struct alignas(16) Register { Address vt,mask; U8 flags[16]; };
struct alignas(16) Scratch { U8 data[0x40+256*0xb0]; };
struct alignas(16) Event { U8 data[0x140]; };
inline void scaleDamage(Event& event,float scale) noexcept {
    // +0x100 multiplies all three computed damage channels. +0x104 independently
    // scales the attacker's base stats. Applying MV to both squares the ratio.
    std::memcpy(event.data+0x100,&scale,sizeof scale);
}
struct alignas(16) HitEntry {
    Address attack,target;
    U32 joint,unknown;
    Address unused;
    Vec4 point;
    float metric;
    U32 kind;
    U8 pad[8];
};
static_assert(sizeof(HitEntry)==0x40 && offsetof(HitEntry,kind)==0x34);
constexpr unsigned countOff=0x15d0,entriesOff=0x750,capacity=(countOff-entriesOff)/sizeof(HitEntry);
static_assert(capacity==58);
inline bool setCount(Address queue,unsigned n) noexcept {
    if(n>capacity) return false;
    __try { *reinterpret_cast<unsigned*>(queue+countOff)=n; return true; }
    __except(1) {return false;}
}
inline bool moveEntry(Address dst,Address src) noexcept {
    __try {std::memmove(reinterpret_cast<void*>(dst),reinterpret_cast<const void*>(src),sizeof(HitEntry));return true;}
    __except(1) {return false;}
}
// 116B1 assigns a hit's stop to the attacker independently from 122C7
// (defender). The native duration can grow with hit type and part break.
// Only restore this synchronous event's assignment on the same local owner.
// A prior positive stop, including another game's hit this tick, is retained.
inline bool restoreAttackerStop(Image m,Address actor,Address owner,Address row,
                                float before,float after) noexcept {
    if(!m || !actor || !owner || !row || !m.tachi(ref(actor)) ||
       !m.matches(ref(owner),m.type->CUnitAlly) || ref(actor,0x168)!=owner ||
       ref(ref(owner,0x90),0xe0)!=actor || !(byteAt(row,4)&0x40) ||
       !byteAt(row,0x2c) || !std::isfinite(before) || !(after>0) ||
       !std::isfinite(after) || before==after) return false;
    __try {
        auto p=reinterpret_cast<volatile float*>(actor+0x6d8);
        if(*p!=after) return false;
        *p=before;
        return true;
    } __except(1) {return false;}
}
// These calls are restricted to the original, synchronous physics batch on the
// game thread. They never keep pointers to stack events or change shared rows.
struct Native {
    static bool supports(Image m) noexcept {
        return m && m.type->timestamp==0x5608987e && m.type->image_size==0x922000 &&
            ref(m.at(m.type->CActDmgCollRegister),8)==m.at(0x19cb0) &&
            ref(m.at(m.type->CActDmgCollRegister),16)==m.at(0x19d80);
    }
    // The event has already resolved. Only the private copy is marked as
    // Zanshin-capable. The game's selector uses actual damage for Shadow's
    // extra-cut roll, checks the victim and resolves the original joint.
    // No second damage submission or change to any shared attack row.
    static bool inscribe(Image m,Address player,Address target,unsigned part,const Event& paid) noexcept {
        constexpr unsigned fn=0x8ace0;
        const auto h=reinterpret_cast<Address>(&paid);
        const auto row=ref(h,0x28);
        const auto data=ref(ref(target,0x168),0x68);
        const auto desc=partDescriptor(data,byteAt(h,0x60));
        if(!supports(m)||!m.tachi(ref(player))||!m.oni(ref(target))||
           !m.matches(ref(player,0x1980),m.type->CActTachiAction)||ref(player,0x1988)!=player||
           !storesCut(byteAt(player,0x630))||part>=255||uintAt(target,0x160)>=58||
           ref(h,8)!=player||ref(h,0x10)!=target||!row||row!=stockStrike(player)||
           !desc||byteAt(desc,7)!=part||
           uintAt(m.at(fn),0)!=0x24748948u||uintAt(m.at(fn),0x32)!=0x05e8c141u||
           uintAt(m.at(fn),0x14a)!=0x0001a1e8u) return false;
        using Fn=void(__fastcall*)(Address,Event*);
        Event local=paid;
        alignas(16) U8 marked[0x34]{};
        const auto link=reinterpret_cast<Address>(marked);
        __try {
            std::memcpy(marked,reinterpret_cast<const void*>(row),sizeof marked);
            marked[0]|=0x20;
            std::memcpy(local.data+0x28,&link,sizeof link);
            reinterpret_cast<Fn>(m.at(fn))(player+0x1980,&local);
            return true;
        } __except(1){return false;}
    }
    static bool shapes(Image m,Address actor,Pool& pool) noexcept {
        Register reg{m.at(m.type->CActDmgCollRegister),0,{}};
        using Fn=void(__fastcall*)(Register*,Pool*,Address);
        __try {
            reinterpret_cast<Fn>(m.at(0x1ad90))(&reg,&pool,actor);
            return pool.head && !pool.writing && pool.used<=pool.capacity;
        } __except(1) {return false;}
    }
    static bool eligible(Image m,Address batch,Address source,Address row,Address target,U32 shape) noexcept {
        // Same test that precedes a regular native hit. A clean local history
        // lets the combat core own repetition across distinct attack phases.
        alignas(16) U8 history[0x180]{};
        using Fn=bool(__fastcall*)(Address,Address,Address,void*,Address,U32);
        __try {return reinterpret_cast<Fn>(m.at(0x18170))(batch,source,row,history,target,shape);}
        __except(1) {return false;}
    }
    static bool mark(Image m,Address history,U32 id,U32 part) noexcept {
        if(!history || id>=58) return false;
        using Fn=void(__fastcall*)(Address,U32,U32);
        __try {reinterpret_cast<Fn>(m.at(0x9e80))(history,id,part);return true;}
        __except(1) {return false;}
    }
    static bool react(Image m,const EventInput& init) noexcept {
        // Build the regular reaction context, then consult the game's own
        // immunity predicate BEFORE calling its movement/stagger dispatcher.
        // The downstream HP/damage resolver is deliberately never invoked.
        using Build=void(__fastcall*)(Event*,const EventInput*);
        using Context=void(__fastcall*)(void*,const Event*);
        using CanReact=bool(__fastcall*)(void*);
        using React=void(__fastcall*)(Event*);
        Event event{};
        alignas(16) U8 context[0x50]{};
        __try {
            reinterpret_cast<Build>(m.at(0x11210))(&event,&init);
            reinterpret_cast<Context>(m.at(0x10080))(context,&event);
            if(!reinterpret_cast<CanReact>(m.at(0x104b0))(context)) return false;
            reinterpret_cast<React>(m.at(0x14020))(&event);
            return true;
        } __except(1) {return false;}
    }
    static bool submit(Image m,const EventInput& init,float scale,PartRequest& part,Event& event) noexcept {
        using Build=void(__fastcall*)(Event*,const EventInput*);
        __try {
            reinterpret_cast<Build>(m.at(0x11210))(&event,&init);
            scaleDamage(event,scale);
            resolveEvent(reinterpret_cast<ResolveEvent>(m.at(0x115d0)),&event,part);
            return true;
        } __except(1) {return false;}
    }
};
inline bool decode(Image m,Address shape,Hull& body) noexcept {
    const Address vt=ref(shape);
    body={};
    body.center=read<Vec3>(shape+0x60);
    if(!position(body.center)) return false;
    if(m.matches(vt,0x686410)) {
        body.form=Form::Sphere;
        body.radius=read<float>(shape+0x70);
    } else if(m.matches(vt,0x6863f8) || m.matches(vt,0x6863b0)) {
        body.form=m.matches(vt,0x6863f8) ? Form::Capsule : Form::Cylinder;
        body.axis=read<Vec3>(shape+0x70);
        if(!(std::fabs(length2(body.axis)-1)<.05f)) return false;
        body.axis=unit(body.axis);
        body.half=read<float>(shape+0x80);
        body.radius=read<float>(shape+0x84);
    } else if(m.matches(vt,0x6863c8)) {
        body.form=Form::Triangle;
        body.axis=read<Vec3>(shape+0x70);
        body.v=read<Vec3>(shape+0x80);
        return position(body.axis) && position(body.v);
    } else if(m.matches(vt,0x6863e0)) {
        body.form=Form::Box;
        body.axis=read<Vec3>(shape+0x70);
        body.v=read<Vec3>(shape+0x80);
        body.w=read<Vec3>(shape+0x90);
        body.extent=read<Vec3>(shape+0xa0);
        return std::fabs(length2(body.axis)-1)<.05f && std::fabs(length2(body.v)-1)<.05f &&
            std::fabs(length2(body.w)-1)<.05f && position(body.extent) &&
            body.extent.x>0 && body.extent.y>0 && body.extent.z>0;
    } else return false;
    return body.radius>0 && body.radius<1e4f && body.half>=0 && body.half<1e4f;
}
} // detail
} // tkls::host
