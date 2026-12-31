#include "types.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
using namespace tkls::host;
int main(){
    assert(!lookup_types(0,0));
    assert(!Image{}.tachi(0));
    assert(!Image{}.oni(0));
    for(const auto& t:supported_types){
        const Image g{0x012340000000,&t};
        assert(g);
        assert(!g.tachi(0));
        assert(!g.oni(0));
        assert(g.tachi(g.at(t.CActUnitPlayerTachi)));
        assert(!g.tachi(g.at(t.CActUnitHumanTachi)));
        assert(!g.tachi(g.at(t.CActUnitPlayerCamp)));
        assert(!g.tachi(g.at(t.CActTachiAction)));
        assert(!g.tachi(g.at(t.CActUnitBoss)));
        assert(!g.tachi(g.at(t.CActUnitZako)));
        assert(g.oni(g.at(t.CActUnitBoss))&&g.oni(g.at(t.CActUnitZako)));
        assert(!g.oni(g.at(t.CActUnitPlayerTachi)));
        assert(!g.oni(g.at(t.CActUnitMonster)));
        assert(!g.oni(g.at(t.CUnitEnemy)));
        assert(lookup_types(t.timestamp,t.image_size)==&t);
        assert(!lookup_types(t.timestamp,t.image_size+1));
        assert(!lookup_types(t.timestamp+1,t.image_size));
        assert(g.at(0)==0 && g.at(t.image_size)==0);
#ifdef _MSC_VER
        std::vector<unsigned char> buf(t.image_size);
        const auto b=reinterpret_cast<Address>(buf.data());
        auto put=[&](size_t off,auto v){std::memcpy(&buf[off],&v,sizeof(v));};
        put(0,0x5a4d);put(0x3c,0x100);put(0x100,0x4550);put(0x104,0x8664);put(0x118,0x20b);
        put(0x108,t.timestamp);put(0x150,t.image_size);
        assert(!identify(b));
        put(t.CActUnitPlayerTachi,b+0x8b250);put(t.CActUnitPlayerTachi+161*8,b+0x855f0);put(t.CActUnitPlayerTachi+162*8,b+0x855f0);
        assert(identify(b).type==&t);
        put(0x108,0);
        assert(!identify(b));
#endif
    }
    std::puts("PASS: build identities, actor type gates, unknown/excluded actors, invalid images");
}
