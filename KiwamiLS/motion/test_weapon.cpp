#include "weapon.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
#include <cstring>
#include <limits>
using namespace tkls::host;
using namespace ki_motion;
struct Blade {Vec3 h,t;};

int main(){
    constexpr unsigned n=unsigned(sizeof(models)/sizeof(Weapon));static_assert(n==40);
    const Blade old{{10,15,32},{266.9f,15,32}};
    const Blade up{{10,15,32},{10,271.9f,32}};
    float mat[16]={0,1,0,0, -1,0,0,0, 0,0,1,0,10,15,32,1};
    for(const auto& m:models){
        auto v=identifyWeapon(m.lo,m.hi);
        assert(v.slot==m.slot&&v.sheath==m.sheath);
        auto model=visual(up,v,mat);
        assert(std::fabs(model.t.x-10+m.tip.y)<.001f&&std::fabs(model.t.y-15-m.tip.x)<.001f);
        assert(std::fabs(model.t.z-32-m.tip.z)<.001f&&std::fabs(model.h.y-15-m.guard.x)<.001f);
        auto line=visual(old,v);
        assert(std::fabs(line.t.x-10-m.tip.x)<.001f&&std::fabs(line.h.x-10-m.guard.x)<.001f);
        Vec3 bad=m.lo;bad.y+=.05f;assert(!identifyWeapon(bad,m.hi).slot);
    }
    assert(!identifyWeapon({},{1,2,3}).slot);
    assert(!identifyWeapon({},{std::numeric_limits<float>::quiet_NaN(),1,2}).slot);
    std::vector<unsigned char> mem(0x8000);
    const auto base=reinterpret_cast<Address>(mem.data());
    const Image game{base,&supported_types[0]};
    auto put=[](Address at,auto v){std::memcpy(reinterpret_cast<void*>(at),&v,sizeof(v));};
    auto player=base+256,wp=base+3000,ob=base+5000,part=base+6000,mod=base+7000;
    put(player,game.at(game.type->CActUnitPlayerTachi));put(player+0x690,wp);
    put(wp,game.at(game.type->CActWeapon));put(wp+0x168,player);put(wp+0xa0,ob);
    put(ob+0x30,part);put(part,game.at(0x692878));put(part+0x98,ob);
    put(part+0x6c,21);put(part+0x10,mod);put(mod,game.at(0x644370));
    for(const auto& m:models){
        put(mod+0x20,m.lo);put(mod+0x30,m.hi);assert(weapon(game,player).slot==m.slot);
    }
    put(part+0x6c,22);assert(!weapon(game,player).slot);put(part+0x6c,21);
    put(wp+0x168,Address(0));assert(!weapon(game,player).slot);
    assert(!weapon(game,0).slot);assert(!weapon({},player).slot);
    std::printf("%u tachi shapes passed\n",n);
}
