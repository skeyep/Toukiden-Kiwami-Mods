// Synthetic sphere contacts with no game access. Exercise the very same
// resolver, including sweeps while the victim moves and target generation.
#include "combat.h"
#pragma warning(push,0)
#include "../runtime/release.h"
#pragma warning(pop)
#include <cstdio>
#include <cstdlib>
using namespace engine;
#define CHECK(x) do{if(!(x)){std::printf("line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)
namespace {
Contact ball(unsigned id,Vec3 p,float radius){
    Contact c{};
    c.actor=id;c.hp=1000;c.token=id;c.joint=4;
    c.center=c.point=p;c.radius=radius;
    return c;
}
struct World {
    Contact a{},b{};
    Contact attached(kls::Token id,unsigned j){
        for(auto c:{a,b})if(c&&id==c.token&&c.joint==j)return c;
        return {};
    }
    template<class F> void nearby(Vec3 center,float radius,F&& visit){
        CHECK(radius==30.f);
        for(auto c:{a,b}){
            if(!c)continue;
            c.distance=detail::length(detail::sub(center,c.center));
            if(c.distance<=radius+c.radius)visit(c);
        }
    }
};
struct Totals {int delivered=0,initial=0,retries=0,second=0;unsigned paid=0;};
Totals run(int mode,int epoch,float yaw,float size){
    Release wave{};
    World env{ball(1,{100,100,100},size),{}};
    if(mode==1)env.b=ball(2,{100,100,100},size);
    if(mode==2)env.b=ball(2,{375,140,100},10.f);
    auto& a=env.a;
    a.point.x-=12;
    wave.mark(a,epoch,0);
    a.point.x+=24;
    wave.mark(a,epoch,0);
    a.point=a.center;
    wave.start(epoch,yaw);
    Totals result{};
    for(int t=0;t<=79;++t){
        if(mode==3&&t==16){a.token=6;a.actor=6;}
        if(mode==4){a.point.x+=3;a.center.x+=3;}
        if(mode==5&&t==10){a.hp=0;}
        if(t%3==0&&t<=33){
            const int ix=t/3;
            kls::Damage d{};d.target=1;d.clip=295;d.phase=3+ix;d.epoch=epoch;d.shellSet=12+ix%4;
            CHECK(wave.submit(d)&&!wave.submit(d));
        }
        auto land=[&](const Contact& c,const kls::Damage& d,float){
            CHECK(c.token==1);CHECK(t==(d.phase-3)*3);
            CHECK(12+(d.phase-3)%4==d.shellSet);
            CHECK((result.paid&(1u<<d.phase))==0);result.paid|=1u<<d.phase;
            if(c.token==2)++result.second;
            ++result.delivered;
            return true;
        };
        auto trace=[&](const kls::Damage& d,Vec3 p,float angle,bool retry){
            CHECK(angle>4.62f&&angle<5.15f);
            if(retry){++result.retries;return;}
            ++result.initial;
            CHECK(t==(d.phase-3)*3);
            Vec3 offset=rotate(detail::sub(p,a.center),-yaw);
            CHECK(std::fabs(offset.x-(5.5f-(d.phase-3))*50.f)<.001f);
            CHECK(offset.y>=19.9999f&&offset.y<=60.0001f);
            CHECK(std::fabs(offset.z)<.001f);
        };
        wave.tick(env,mode==6&&t>=10?0:epoch,0,land,trace);
    }
    CHECK(result.delivered<=12);
    return result;
}
}
int main(){
    int cases=0, retries=0;
    for(int i=0;i<48;++i)for(float r:{12.f,70.f,120.f,180.f,300.f}){
        float yaw=i*6.28318530718f/48;
        for(int m:{0,1,4}){
            auto a=run(m,i+1,yaw,r);
            CHECK(a.initial==12&&a.delivered==12&&a.second==0);
            CHECK(a.retries==0);
            retries+=a.retries;++cases;
        }
        CHECK(run(3,i+1,yaw,r).delivered<=6);
        CHECK(run(5,i+1,yaw,r).delivered<=4);
        CHECK(run(6,i+1,yaw,r).delivered<=4);
        cases+=3;
    }
    auto space=run(2,1,0.f,35.f);
    CHECK(space.second==0&&space.delivered==12);
    std::printf("PASS %d release series, %d distinct miss retries, adjacent contacts %d, generation and death gates\n",
        cases+1,retries,space.second);
}
