#pragma once
#include "engine.hpp"

namespace tkls::host::detail {
// Read-only view of one body map. A descriptor index, a durability pool
// and a collision shape are different IDs. 5B510 indexes the live table
// by pool. 1B1E3 reuses base geometry when the current descriptor has bit 2.
struct WoundMap {
    Address status=0,links=0,descs=0,maximum=0,current=0;
    U32 count=0,descCount=0;
    template<class T> bool load(Image m,const T& t,Address player) noexcept {
        if(!m || !t.token || !m.matches(ref(t.actor),m.type->CActUnitBoss) ||
           !(uintAt(t.unit,0x128)&1u) || (uintAt(t.unit,0x54)&0x1009u)!=1 ||
           ref(t.actor,0x688)!=t.status+0x160 || ref(t.status,0x1b0)!=t.unit ||
           ref(t.unit,0x90)!=t.status || ref(t.status,0xe0)!=t.actor ||
           !ref(player,0x168) || byteAt(ref(player,0x168),0x16)!=byteAt(t.unit,0x16)) return false;
        status=t.status;links=ref(status,0x170);descs=ref(t.data,0x30);
        maximum=ref(status,0x230);current=ref(status,0x238);
        count=uintAt(status,0x22c);descCount=byteAt(t.data,0x19);
        if(!count || count>255 || !descCount || !links || !descs || !maximum || !current)
            return false;
        // Some states have fewer active shape slots than durability pools.
        // A hidden alias must not disable a different visible broken limb.
        const U32 mapped=byteAt(t.data,0x1e),slots=byteAt(t.actor,0x6e0);
        if(count>mapped) count=mapped;
        if(count>slots) count=slots;
        return count!=0;
    }
    Address desc(U32 pool,U32 field) const noexcept {
        if(pool>=count || field>2) return 0;
        const unsigned index=read<U8>(links+pool*3+field,0xff);
        if(index>=descCount) return 0;
        const auto p=descs+index*0x2au;
        return read<U8>(p+7,0xff)==pool ? p : 0;
    }
    U16 hp(U32 pool) const noexcept {
        return pool<count ? read<U16>(current+pool*2,0xffff) : 0xffff;
    }
    U16 cap(U32 pool) const noexcept {
        return pool<count ? read<U16>(maximum+pool*2) : 0;
    }
    // 5B4DC: a global opening allows body damage on *all* pools. Count
    // only the actual depleted core and its zero-linked aliases as one
    // focus target. On recovery aliases can be stale until the next hit.
    bool open() const noexcept {
        if(byteAt(status,0x221)!=1 || !cap(0) || hp(0)!=0) return false;
        const auto root=desc(0,2);
        return root && (wordAt(root,0)&0x1c0u)==0x100u && byteAt(root,8)==0xff;
    }
    bool closed() const noexcept {
        const unsigned n=hp(0);
        return read<U8>(status+0x221,0xff)==0 && n>0 && n<=cap(0);
    }
    bool breakable(U32 pool) const noexcept {
        const auto base=desc(pool,0);
        return pool && base && (wordAt(base,0)&0xc0u)==0x40u && cap(pool)>0;
    }
    bool severed(U32 pool) const noexcept {
        if(!breakable(pool) || hp(pool)>cap(pool)) return false;
        const auto base=desc(pool,0),active=desc(pool,2);
        return active && active!=base && (wordAt(active,0)&0xc0u)==0x80u;
    }
    bool exposedShape(U32 pool,Address shapePart) const noexcept {
        if(!shapePart || !severed(pool)) return false;
        const auto active=desc(pool,2);
        return (wordAt(active,0)&4u ? desc(pool,0) : active)==shapePart;
    }
    bool regenerated(U32 pool) const noexcept {
        return breakable(pool) && desc(pool,0)==desc(pool,2) &&
            hp(pool)>0 && hp(pool)<=cap(pool);
    }
    bool body(U32 pool,Address shapePart) const noexcept {
        if(!shapePart || !open() || hp(pool)!=0 || cap(pool)!=cap(0)) return false;
        const auto active=desc(pool,2);
        if(!active || (wordAt(active,0)&0x1c0u)!=0x100u) return false;
        const auto geometry=wordAt(active,0)&4u ? desc(pool,0) : active;
        return geometry==shapePart && (!pool || byteAt(active,8)==0);
    }
};

// One local claim per boss generation and naturally opened part. Only a
// positive, regenerated native pool clears it. A missing map or a paused
// tick cannot create a new opportunity. No game object retains this state.
struct WoundLedger {
    struct Bits {
        U32 mask[8]{};
        bool has(U32 i) const noexcept {return i<256 && (mask[i/32]&(1u<<(i%32)));}
        void set(U32 i) noexcept {if(i<256) mask[i/32]|=1u<<(i%32);}
        void clear(U32 i) noexcept {if(i<256) mask[i/32]&=~(1u<<(i%32));}
    };
    Bits opened{},spent{};
    bool mapped=false;
    template<class T> void refresh(Image m,const T& t,Address player,bool same) noexcept {
        opened={};
        if(!same) spent={};
        WoundMap data{};
        mapped=data.load(m,t,player);
        if(!mapped) return;
        if(data.open()) opened.set(0);
        else if(data.closed()) spent.clear(0);
        for(U32 i=1;i<data.count;++i) {
            if(data.severed(i)) opened.set(i);
            else if(spent.has(i) && data.regenerated(i)) spent.clear(i);
        }
    }
    template<class T> void inspect(Image m,const T& t,Address player,Address part,Contact& c) const noexcept {
        // The raw 13D50 break condition is still useful for minor oni.
        // A boss requires a tracked opening even during the zero-HP tick,
        // including when its map was incomplete at the start of the batch.
        if(!mapped && (!c.weak || (m && m.matches(ref(t.actor),m.type->CActUnitZako)))) return;
        c.weak=false;
        WoundMap data{};
        if(!mapped || !data.load(m,t,player)) return;
        if(opened.has(0) && data.body(c.part,part)) {
            c.bodyOpening=true;
            c.weak=!spent.has(0);
        } else if(data.breakable(c.part)) {
            // 13D50 marks the *instant* of break. In the next native tick
            // 5CED1 changes the descriptor and 5D252 refills durability.
            // Neither a momentary zero nor a full replacement pool alone
            // identifies a persisting exposed limb.
            c.severed=opened.has(c.part) && data.exposedShape(c.part,part);
            c.weak=c.severed && !spent.has(c.part);
        }
    }
    template<class T> bool spend(Image m,const T& t,Address player,const Contact& c) noexcept {
        if(!mapped || (!c.bodyOpening && !c.severed)) return false;
        const U32 key=c.focusJoint()>>16;
        if(!opened.has(key) || spent.has(key)) return false;
        WoundMap data{};
        const auto part=partDescriptor(t.data,c.shape);
        if(!data.load(m,t,player) ||
           !(c.bodyOpening ? data.body(c.part,part) : data.exposedShape(c.part,part))) return false;
        spent.set(key);
        return true;
    }
};
} // tkls::host::detail
