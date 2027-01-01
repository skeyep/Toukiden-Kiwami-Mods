#pragma once
#include "eye_rim.hpp"
#include <cmath>

namespace tkls::eye {
inline constexpr unsigned hudTick=0x17ca50;
using HudTick=void(__fastcall*)(Address ui);
inline constexpr unsigned anchorFn=0x49c90,projectFn=0x17bf00,gaugeFn=0x1828a0;
struct alignas(16) Float4 { float x,y,z,w; };

// Only check this before installation. The module's ordinary HUD, part anchor
// and projector must still match the known TW build.
inline bool supportsHud(Image m) noexcept {
    return knownBuild(m) &&
        read<std::uint64_t>(m.at(hudTick))==0x5508488948c48b48ull &&
        m.matches(ref(m.at(m.type->CActUnitBoss),0x3a0),anchorFn) &&
        m.matches(ref(m.at(m.type->CActUnitBoss),0x390),0x49d20) &&
        m.matches(ref(m.at(m.type->CUnitEnemy),0x78),0xdc870) &&
        m.matches(ref(m.at(m.type->CUnitEnemy),0x80),0xdc890) &&
        read<std::uint64_t>(m.at(projectFn))==0x83485708245c8948ull &&
        read<std::uint64_t>(m.at(gaugeFn))==0x80ec814853c48b48ull;
}
struct Gauge {
    unsigned maxHp,hp,maxPool,pool;
    float scale,padding[3];
    Float4 screen;
};
struct NativeGauge {
    using Anchor=bool(__fastcall*)(Address,Float4*,unsigned*,bool);
    using Project=bool(__fastcall*)(Address,Address,const Float4*,const Float4*,Float4*);
    using Enqueue=void(__fastcall*)(Address,const Float4*,unsigned,unsigned,unsigned,unsigned,float);
    static bool anchor(Image m,Address actor,Float4& root) noexcept {
        // Use the full native list so a missing anchor 0 falls back to the
        // first valid part just as in the stock display. Count is a byte.
        Float4 positions[256];
        unsigned count=0;
        if(!reinterpret_cast<Anchor>(m.at(anchorFn))(actor,positions,&count,true)
           || !count || count>255) return false;
        root=positions[0];
        return true;
    }
    static bool project(Image m,Address cam,const Float4& world,const Float4& bounds,
                        Float4& screen) noexcept {
        // 17BF0A replaces RCX with the local output for the transform.
        return reinterpret_cast<Project>(m.at(projectFn))(0,cam+0x270,&world,&bounds,&screen);
    }
    static void enqueue(Image m,Address ui,const Gauge& g) noexcept {
        reinterpret_cast<Enqueue>(m.at(gaugeFn))(ui,&g.screen,g.maxHp,g.hp,g.maxPool,g.pool,g.scale);
    }
};

// Call immediately after the original hudTick on its own thread. The stock
// submit pass at 17ED55 consumes and clears these records later in the frame.
template<class Renderer=NativeGauge>
inline unsigned bossGauges(Image m,Address player,Address ui,bool held) noexcept {
    if(!focusHeld(m,player,held) || !ui || ref(m.at(0x7999b0))!=ui ||
       read<unsigned>(ref(m.at(0x798ad8)),~0u)&0x600000u ||
       read<int>(ui+0x6094,-1)!=0 || read<int>(ui+0x6098,-1)!=0 ||
       read<std::uint8_t>(ui+0x12620,1)) return 0;
    const auto mgr=ref(ref(m.at(0x798a30)),0x70),cam=ref(m.at(0x799bb0));
    if(!cam || !mgr) return 0;
    const int w=read<int>(cam+0x2b8),h=read<int>(cam+0x2bc);
    if(w<1 || h<1) return 0;
    const Float4 bounds{0,float(w),0,float(h)};
    const auto eye=read<Float4>(cam+0x90);
    unsigned queued=0;
    for(unsigned slot=20;slot<23;++slot) {
        const auto actor=ref(mgr,0x100+slot*8);
        if(!sameAreaBoss(m,player,actor)) continue;
        const auto u=ref(actor,0x168),s=ref(u,0x90),d=ref(u,0x68);
        if(!(read<unsigned>(u+0x54)&0x80u) || read<unsigned>(u+8)-0x62u>0x3cu ||
           !s || !d || !ref(actor,0xa0) || ref(actor,0x688)!=s+0x160 ||
           !read<std::uint8_t>(d+8) || !read<std::uint8_t>(d+0x1e) ||
           !ref(d,0x38) || !ref(s,0x170) || !ref(s,0x180)) continue;
        Gauge g{};
        g.maxHp=read<unsigned>(s+0x224);
        g.hp=read<unsigned>(s+0x228);
        if(!g.hp || g.hp>g.maxHp || g.maxHp>0x7fffffffu) continue;
        if(read<unsigned>(s+0x22c)) {
            const auto maximum=ref(s,0x230),current=ref(s,0x238);
            if(!maximum || !current) continue;
            g.maxPool=read<std::uint16_t>(maximum);
            g.pool=read<std::uint16_t>(current);
        }
        Float4 world{};
        if(!Renderer::anchor(m,actor,world) ||
           !Renderer::project(m,cam,world,bounds,g.screen) ||
           !(g.screen.z>=0.f && g.screen.z<.996f) ||
           !std::isfinite(g.screen.x) || !std::isfinite(g.screen.y)) continue;
        g.screen.z-=.05f;
        const float dx=world.x-eye.x,dz=world.z-eye.z;
        const float distance=std::sqrt(dx*dx+dz*dz)-3000.f;
        if(!std::isfinite(distance)) continue;
        const float clamped=distance<0.f?0.f:(distance>7000.f?7000.f:distance);
        g.scale=1.f-(clamped/7000.f)*.5f;
        if(read<unsigned>(ui+0x6094,~0u)>=5) break;
        Renderer::enqueue(m,ui,g);
        ++queued;
    }
    return queued;
}
} // namespace tkls::eye
