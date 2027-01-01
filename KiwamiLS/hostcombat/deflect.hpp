#pragma once
#include "battle.hpp"

// Native measurements are centimetres. Both WP03 Mikiri shells map to
// request 0, shape group 0. Life and invulnerability belong to Combat.
namespace tkls::host::counter {
using namespace detail;
struct Axis { Vec3 low{},high{}; };
inline Axis guard(Vec3 feet,float yaw) noexcept {
    const Vec3 p=add(feet,{50.f*std::sin(yaw),45.f,50.f*std::cos(yaw)});
    return {p,add(p,{0,30,0})};
}
inline Axis segment(const Hull& h) noexcept {
    const auto d=mul(h.axis,h.half);
    return {sub(h.center,d),add(h.center,d)};
}
// Only compare portions of the same host tick. For sphere/capsule attacks
// place the guard at rest and move BOTH foe endpoints in the relative frame.
// Rapid swings crossing the entire player in 1/30s can miss both end poses.
inline bool crossing(Axis a,Axis b,const Hull& old,const Hull& now,
                     float t0,float t1,Impact& out) noexcept {
    if(!(t0>=0&&t1>=t0&&t1<=1) || old.form!=now.form)return false;
    if(now.form==Form::Sphere||now.form==Form::Capsule){
        const auto p=segment(old),q=segment(now);
        Hull still{};still.form=Form::Capsule;still.axis={0,1,0};
        still.center={0,15,0};still.half=15;still.radius=150;
        Sweep s{sub(lerp(p.low,q.low,t0),a.low),sub(lerp(p.high,q.high,t0),a.low),
                sub(lerp(p.low,q.low,t1),b.low),sub(lerp(p.high,q.high,t1),b.low),now.radius};
        if(!swept(s,still,out))return false;
        out.point=add(out.point,lerp(a.low,b.low,out.time));return true;
    }
    // Translate the guard into the current attack frame. Split rotation
    // into short arcs with a common, time-aligned sampling parameter.
    const bool rotating=length2(sub(now.axis,old.axis))>.00001f||
                        length2(sub(now.v,old.v))>.00001f||length2(sub(now.w,old.w))>.00001f;
    const int steps=rotating?12:1;
    for(int j=0;j<steps;++j){
        const float f=float(j)/steps,g=float(j+1)/steps;
        const float l=t0+(t1-t0)*f,r=t0+(t1-t0)*g,m=.5f*(l+r);
        Hull shape=now;shape.center=lerp(old.center,now.center,m);
        if(rotating){
            if(shape.form==Form::Triangle){
                shape.axis=lerp(old.axis,now.axis,m);shape.v=lerp(old.v,now.v,m);
            }else{
                shape.axis=unit(lerp(old.axis,now.axis,m));
                if(shape.form==Form::Box){
                    shape.v=unit(lerp(old.v,now.v,m));shape.w=unit(lerp(old.w,now.w,m));
                }
            }
        }
        const auto x=mul(sub(now.center,old.center),.5f*(r-l));
        Sweep s{add(lerp(a.low,b.low,f),x),add(lerp(a.high,b.high,f),x),
                sub(lerp(a.low,b.low,g),x),sub(lerp(a.high,b.high,g),x),150.f};
        if(swept(s,shape,out)){
            out.point=add(out.point,mul(x,2.f*out.time-1.f));out.time=f+(g-f)*out.time;return true;
        }
    }
    return false;
}

struct Source {
    std::uint64_t token=0;
    Address history=0,row=0,volume=0;
    U32 action=0,joint=0,index=0;
    Hull shape{};
    bool same(const Source& p) const noexcept {
        if(!token||token!=p.token||history!=p.history||row!=p.row||volume!=p.volume||
           action!=p.action||joint!=p.joint||index!=p.index||shape.form!=p.shape.form)return false;
        if(std::fabs(shape.radius-p.shape.radius)>1 || std::fabs(shape.half-p.shape.half)>1)return false;
        // Don't connect respawns, teleports or unrelated shape resources.
        return length2(sub(shape.center,p.shape.center))<=800.f*800.f;
    }
};
// A volume must still be capable of hitting the actual local actor. Use
// the same predicate as 173FB on a private snapshot of hit history. No
// native damage entry, hit mark, HP or invulnerability flag is written.
inline bool available(Image m,Address batch,Address source,Address row,Address history,
                      Address player,U32 shape) noexcept {
    if(!history||!player||shape>=256)return false;
    alignas(16) U8 snapshot[0x180]{};
    using Test=bool(__fastcall*)(Address,Address,Address,void*,Address,U32);
    __try {
        std::memcpy(snapshot,reinterpret_cast<const void*>(history),sizeof snapshot);
        return reinterpret_cast<Test>(m.at(0x18170))(batch,source,row,snapshot,player,shape);
    } __except(1) {return false;}
}
struct Frame {
    Source items[96]{};
    unsigned count=0;
    const Source* previous(const Source& b) const noexcept {
        for(unsigned i=0;i<count;++i)if(b.same(items[i]))return &items[i];
        return nullptr;
    }
};
struct Tracker {
    Frame frames[2]{};
    unsigned side=0;
    Address owner=0;
    std::uint64_t last=0;
    void clear() noexcept {frames[0].count=frames[1].count=0;owner=0;last=0;}
    // After 21DC0 the consumed registration chain has moved from +98
    // to +A0. 16690 stores &batch.attacks[i] at record+28, +20 is the
    // shape list. Ignore hurtboxes, contact-only meshes and allies.
    template<class Trace> void capture(Image m,Battle& battle,Address q,Address p,
                                      std::uint64_t batch,bool armed,Trace trace) noexcept {
        if(p!=owner||batch!=last+1)clear();
        last=batch;owner=p;side^=1;
        auto& dst=frames[side];dst.count=0;
        const Address pool=ref(ref(m.at(0x798a30)),0xc8),start=ref(pool,0x80);
        const auto used=ref(pool,0x88),capacityBytes=ref(pool,0x90);
        const auto entries=uintAt(q,0x748);
        if(!q||!p||!pool||!start||used>capacityBytes||capacityBytes>0x100000||
           used<0x40||!entries||entries>58||ref(pool,0xb0))return;
        auto inside=[&](Address addr,unsigned bytes){
            return addr>=start&&addr-start<=used&&bytes<=used-(addr-start)&&!(addr&15);
        };
        Address head=ref(pool,0xa0);
        U32 receive=0xffffffffu;
        for(int i=0;i<192&&inside(head,0x40);++i,head=ref(head,0x30)){
            if(ref(head,0x28)!=p||byteAt(head,0x3c)!=0)continue;
            Address body=ref(head,0x20);
            for(int j=0;j<256&&inside(body,0x80);++j,body=ref(body,8)){
                if((wordAt(body,0x14)&0x10)&&uintAt(body,0x10)<256){
                    receive=uintAt(body,0x10);break;
                }
            }
            if(receive<256)break;
        }
        head=ref(pool,0xa0);
        for(int i=0;i<192&&inside(head,0x40);++i,head=ref(head,0x30)){
            const Address attack=ref(head,0x28);
            if(attack<q+8||attack>=q+8+entries*32ull||((attack-q-8)&31u))continue;
            const Address foe=ref(attack),volume=ref(attack,8),history=ref(attack,0x10),row=ref(attack,0x18);
            if(!enemySource(m,foe,row,volume)||!history)continue;
            const std::uint64_t token=battle.liveToken(foe);
            if(!token)continue;
            Address shape=ref(head,0x20);
            const U32 kind=byteAt(head,0x3c);
            for(unsigned j=0;j<128&&inside(shape,0x80);++j,shape=ref(shape,8)){
                const bool dangerous=wordAt(row,0xe)>0&&byteAt(row,0x12)!=4&&!(uintAt(row,0)&0x08000040u);
                const bool reaches=kind==4 && (wordAt(head,0x38)&1) && (wordAt(shape,0x14)&1);
                Hull hull{};
                const bool valid=decode(m,shape,hull);
                const bool can=valid&&dangerous&&reaches&&receive<256&&
                    (!armed||available(m,q,foe,row,history,p,receive));
                trace(foe,head,shape,receive,row,hull,can);
                if(!can||dst.count>=96)continue;
                dst.items[dst.count++]={token,history,row,volume,uintAt(foe,0x60c),uintAt(shape,0x10),j,hull};
            }
        }
    }
    std::uint64_t first(Axis a,Axis b,float start,float end,Impact& best) const noexcept {
        const auto& current=frames[side];const auto& prev=frames[side^1];
        std::uint64_t token=0;best={};
        for(unsigned i=0;i<current.count;++i){
            const auto& attack=current.items[i];
            const auto* old=prev.previous(attack);
            Impact hit{};
            if(crossing(a,b,old?old->shape:attack.shape,attack.shape,start,end,hit)&&hit.time<best.time){
                best=hit;token=attack.token;
            }
        }
        return token;
    }
};
} // tkls::host::counter
