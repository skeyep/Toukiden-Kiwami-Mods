#pragma once
#include "hits.hpp"
#include "longsword.hpp"
#include "names/move_names.hpp"
#include "settings.hpp"
#include <atomic>
#include <intrin.h>

namespace kh {
using Addr=std::uintptr_t;
using Native=void(*)(Addr);
struct Version {
    const wchar_t* lang;
    unsigned timestamp, size, ally, oni, zako, boss, flush, frameEnd;
};
inline constexpr Version versions[]{
    {L"tw",0x5608987e,0x922000,0x68a778,0x693438,0x68a0f8,0x687458,0x3db2a0,0x3dc490},
    {L"en",0x560897f6,0x91e000,0x685148,0x68de08,0x684ac8,0x681e28,0x3e0240,0x3e1430},
    {L"ja",0x56089783,0x917000,0x683b38,0x68c7f8,0x6834b8,0x680818,0x3db720,0x3dc910},
};
inline const Version* version=nullptr;
inline Addr base=0;
using Prepare=void(*)(Addr,Addr);
inline Prepare realPrepare=nullptr;
inline Native realFinalize=nullptr,realFlush=nullptr;
inline std::atomic<bool> enabled{true},parts{true},tracing{false};
template<class T=Addr> inline T get(Addr addr, size_t offset=0) noexcept {
    T result{};
    if(addr>0xffff && addr<0x00007fffffff0000ull)
        std::memcpy(&result,reinterpret_cast<const void*>(addr+offset),sizeof(T));
    return result;
}
inline bool isGamePointer(Addr vt,unsigned rva) noexcept {return vt==base+rva;}
struct Sample {
    Addr unit{},status{},pool{};
    unsigned hp{}, cap{}, part{}, limb{}, core{};
    int action=-1,row=-1,logical=-1,clip=-1,mv=0;
    Hit hit{};
};
inline unsigned partIndex(Addr unit,unsigned joint) noexcept {
    auto data=get(unit,0x68);
    if(!get<BYTE>(data,8) || joint>=get<BYTE>(data,0x18)) return 0;
    auto shape=get(data,0x28);
    if(!shape) return 0;
    auto part=get<BYTE>(shape,joint*0x16+1);
    auto desc=get(data,0x30);
    if(!desc || part>=get<BYTE>(data,0x19)) return 0;
    return get<BYTE>(desc,part*0x2a+7);
}
inline bool sampleUnsafe(Addr calc, Sample& s) noexcept {
    // Only native contexts whose embedded back reference agrees with the layout.
    Addr e=calc-0x88;
    if (get(calc,0x70)!=e || get<unsigned>(e)>1) return false;
    Addr a=get(e,8), target=get(e,0x10), row=get(e,0x28);
    if(!a || !row || !target) return false;
    Addr u=get(a,0x168),v=get(target,0x168);
    if(get(calc)!=u || get(calc,8)!=v || get(calc,0x10)!=row ||
       !isGamePointer(get(u),version->ally) || !isGamePointer(get(v),version->oni) ||
       !(get<BYTE>(u,0x28c8)&1) || !(get<BYTE>(u,0x54)&1) || !(get<BYTE>(v,0x54)&1) ||
       (get<BYTE>(v,0x54)&8) || get(get(u,0x90),0xe0)!=a) return false;
    Addr vt=get(target);
    if(!isGamePointer(vt,version->zako) && !isGamePointer(vt,version->boss)) return false;
    const auto weapon=names::weapon(unsigned(get(a)-base),version->timestamp);
    if(weapon==names::Weapon::Unknown) return false;
    s.unit=v;
    s.status=get(v,0x90);
    if(!s.status || get(s.status,0xe0)!=target) return false;
    s.hp=get<unsigned>(s.status,0x228);
    s.cap=get<unsigned>(s.status,0x224);
    if(!s.hp || s.hp>s.cap || s.cap>0x7fffffffu) return false;
    unsigned n=get<unsigned>(s.status,0x22c);
    if(n && n<=256) {
        s.pool=get(s.status,0x238);
        s.part=partIndex(v,get<unsigned>(e,0x60));
        if(s.part>=n) s.part=0;
        if(s.pool) {
            s.limb=get<unsigned short>(s.pool,2*s.part);
            s.core=get<unsigned short>(s.pool);
        }
    }
    s.action=get<int>(a,0xd0);
    Addr resource=get(a,0x198), first=get(resource,0x50);
    unsigned count=get<unsigned short>(resource,0x62);
    if(first && row>=first && (row-first)%0x34==0 && (row-first)/0x34<count && count<=2048){
        s.row=int((row-first)/0x34);
        auto ids=get(resource,0x58);
        unsigned length=get<unsigned short>(resource,0x60);
        if(ids && length<=2048) {
            for(unsigned i=0;i<length;++i) if(i!=255 && get<unsigned short>(ids,i*2)==s.row){
                s.logical=int(i); break;
            }
        }
    }
    const wchar_t* title=nullptr;
    // The optional sword uses row 2 for normal strikes and 114 for its last
    // training lesson. Native sword attacks still use their own names.
    if(weapon==names::Weapon::Tachi && (s.logical==2 || s.logical==114))
        title=ls::match(a,s.clip);
    if(title && s.clip>=0 && s.logical==2){
        s.mv=ls::motionValue(get<float>(e,0x100),get<unsigned short>(row,0xe));
        title=ls::variant(s.clip,s.mv,title);
    }
    if(!title) title=names::move(weapon,s.action,s.row,s.logical);
    if(!title) title=names::label(weapon);
    auto p=get<World>(e,0x30);
    if(!valid(p) || get<float>(e,0x3c)!=1 || (p.x==0&&p.y==0&&p.z==0)) {
        p=get<World>(target,0x40);
        p.y+=110.f;
    }
    if(!valid(p)) return false;
    s.hit.point=p;
    s.hit.move=title;
    // Same single-byte result used for both the native critical multiplier and VFX.
    s.hit.critical=get<BYTE>(calc,0x28)==1;
    return true;
}
inline bool before(Addr calc, Sample* sample) noexcept {
    __try {return sampleUnsafe(calc,*sample);} __except(EXCEPTION_EXECUTE_HANDLER) {return false;}
}
inline bool finishUnsafe(Addr calc,Sample& s) noexcept {
    if(get(s.unit,0x90)!=s.status || get<unsigned>(s.status,0x224)!=s.cap) return false;
    unsigned after=get<unsigned>(s.status,0x228);
    Loss loss{Loss::delta(s.hp,after),0};
    if(!loss.hp && s.pool && s.pool==get(s.status,0x238) && s.part<get<unsigned>(s.status,0x22c)) {
        loss.part=std::max(Loss::delta(s.limb,get<unsigned short>(s.pool,s.part*2)),
                           Loss::delta(s.core,get<unsigned short>(s.pool)));
    }
    s.hit.partOnly=!loss.hp && loss.part;
    s.hit.damage=loss.amount(parts.load(std::memory_order_relaxed));
    s.hit.born=GetTickCount64();
    if(tracing.load(std::memory_order_relaxed)) {
        char name[144]{};
        WideCharToMultiByte(CP_UTF8,0,s.hit.move,-1,name,int(sizeof(name)),nullptr,nullptr);
        report("hit action=%d row=%d logical=%d clip=%d move=%s hp=%u->%u part=%u partLoss=%u amount=%u crit=%u pos=%.1f,%.1f,%.1f calc=%.3f mv=%d",
            s.action,s.row,s.logical,s.clip,name,s.hp,after,s.part,loss.part,s.hit.damage,
            unsigned(s.hit.critical),s.hit.point.x,s.hit.point.y,s.hit.point.z,
            get<float>(calc,0x30)*get<float>(calc,0x34),s.mv);
    }
    return s.hit.damage!=0;
}
inline bool after(Addr calc, Sample* sample) noexcept {
    __try { return finishUnsafe(calc,*sample); } __except(EXCEPTION_EXECUTE_HANDLER) {return false;}
}
struct Mailbox {
    SRWLOCK lock=SRWLOCK_INIT;
    Hit entries[64]{};
    unsigned count=0;
    void send(const Hit& hit) noexcept {
        AcquireSRWLockExclusive(&lock);
        if(count==64) {std::memmove(entries,entries+1,sizeof(Hit)*63);--count;}
        entries[count++]=hit;
        ReleaseSRWLockExclusive(&lock);
    }
    unsigned drain(Hit (&dst)[64]) noexcept {
        AcquireSRWLockExclusive(&lock);
        auto n=count;
        if(n) std::memcpy(dst,entries,n*sizeof(Hit));
        count=0;
        ReleaseSRWLockExclusive(&lock);
        return n;
    }
};
inline Mailbox mailbox;
// In both native damage paths, Prepare(calc,event), Commit(calc), Finalize(calc)
// are consecutive. Leave Commit to the game and KiwamiLS. Pair samples by
// thread and context, including nested calls. A mismatch discards stale state.
struct Window {
    struct Pending { Addr calc{}; bool capture{}; Sample sample{}; };
    static constexpr unsigned limit=8;
    Pending frames[limit]{};
    unsigned depth=0;
    void begin(Addr calc,Addr event) noexcept {
        if(depth++>=limit)return;
        auto& p=frames[depth-1];
        p={}; p.calc=calc;
        p.capture=enabled.load(std::memory_order_relaxed) &&
            event!=0 && calc==event+0x88 && before(calc,&p.sample);
    }
    void end(Addr calc) noexcept {
        if(!depth || --depth>=limit) return;
        auto& p=frames[depth];
        if(p.calc!=calc){depth=0;return;}
        if(p.capture && enabled.load(std::memory_order_relaxed) && after(calc,&p.sample))
            mailbox.send(p.sample.hit);
        p={};
    }
};
inline thread_local Window observation{};
inline void prepare(Addr calc,Addr event) {
    realPrepare(calc,event);
    observation.begin(calc,event);
}
inline void finalize(Addr calc) {
    observation.end(calc);
    realFinalize(calc);
}
} // namespace kh
