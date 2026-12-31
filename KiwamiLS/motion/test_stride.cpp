// Feed the real stride controller its local tracks without loading the game.
#include "../runtime/stride.h"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <random>
#include <algorithm>
namespace {
using namespace engine;
Library bank;
constexpr float deg=Stride::rad;
std::array<int,512> hits{};
void report(const char* message,...){std::fputs(message,stderr);}
struct Sim {
    Stride s{};
    Vec3 position{};
    float face=0,maxSpeed=0;
    void tick(float camera,float target,float power,bool aim,int dt){
        Vec3 d{};
        int previous=s.id;
        s.update(bank,previous,face,camera,target,power,aim,dt,d);
        auto clip=bank.get(s.id);
        assert(clip&&s.frame>=0&&unsigned(s.frame)<clip->frames.size());
        hits[s.id]++;
        face=s.facing(bank);
        assert(std::isfinite(face)&&std::isfinite(d.x)&&std::isfinite(d.z)&&d.y==0);
        float speed=std::hypot(d.x,d.z)/dt;
        assert(speed<30);
        maxSpeed=std::max(speed,maxSpeed);
        position=detail::add(position,d);
    }
};
void straight(bool aim,int dt,float initial,float wish,int entry,int loop){
    Sim x;x.face=initial;
    for(int t=0;t<350;t+=dt){
        x.tick(initial,wish,1.f,aim,dt);
        if(!t)assert(x.s.id==entry);
    }
    assert(x.s.id==loop);
    float d=std::hypot(x.position.x,x.position.z);
    float heading=std::atan2(x.position.x,x.position.z);
    float err=std::fabs(wrap(heading-wish)/deg);
    float facing=std::fabs(wrap(x.face-(aim?initial:wish))/deg);
    assert(d>1300&&err<2&&facing<.5f);
    x.tick(initial,wish,0,aim,dt);
    assert(aim?Stride::aimStop(x.s.id):(x.s.id==34||x.s.id==35));
    for(int t=0;t<220;t+=dt)x.tick(initial,wish,0,aim,dt);
    assert(x.s.id==(aim?436:0));
    if(initial==0&&dt==2)
        std::printf("entry=%d loop=%d travel=%.3fcm error=%.3fdeg facing=%.3fdeg\n",
                    entry,loop,d,err,facing);
}
void arc(int sign,int dt){
    Sim x;
    for(int t=0;t<80;t+=dt)x.tick(0,0,1,false,dt);
    float min=10,max=-10,turn=0;
    int loops=0;
    for(int t=0;t<800;t+=dt){
        int last=x.s.frame;
        float heading=x.face;
        x.tick(0,wrap(heading+sign*45*deg),1,false,dt);
        assert(x.s.id==(sign>0?37:36));
        float d=wrap(x.face-heading)*sign/deg/dt;
        if(t&&x.s.frame<last)loops++;
        min=std::min(min,d);max=std::max(max,d);turn+=d*dt;
        assert(d>2.1f&&d<2.3f);
    }
    assert(loops>=3);
    std::printf("turn=%d dt=%d loops=%d yaw=%.2fdeg rate=%.4f..%.4fdeg/tick\n",
               sign,dt,loops,turn,min,max);
}
}
int main(){
    KlsBridge stub{};
    engine::api=&stub;stub.log=report;
    engine::dir=L"..\\";
    assert(bank.init()&&bank.count==std::size(engine::required));
    for(const auto& spec:engine::required){
        const auto* cl=bank.get(spec[0]);
        assert(cl&&int(cl->frames.size())==spec[1]);
    }
    for(int dt:{1,2}){
        for(float initial:{0.f,173.f*deg,-157.f*deg}){
            straight(false,dt,initial,initial,31,30);
            straight(false,dt,initial,wrap(initial-90*deg),32,30);
            straight(false,dt,initial,wrap(initial+90*deg),33,30);
            straight(true,dt,initial,initial,443,430);
            straight(true,dt,initial,wrap(initial+90*deg),444,431);
            straight(true,dt,initial,wrap(initial-90*deg),445,432);
            straight(true,dt,initial,wrap(initial+180*deg),446,433);
            straight(true,dt,initial,wrap(initial+45*deg),444,431);
            straight(true,dt,initial,wrap(initial-45*deg),443,430);
            straight(true,dt,initial,wrap(initial+135*deg),446,433);
            straight(true,dt,initial,wrap(initial-135*deg),445,432);
            for(int side:{-1,0,1}){
                Sim x;x.face=initial;
                const float goal=wrap(initial+side*150*deg);
                for(int t=0;t<160;t+=dt){
                    x.tick(goal,goal,0,true,dt);
                    if(!t)assert(x.s.id==(side==0?434:side>0?449:451));
                }
                assert(x.s.id==436&&std::fabs(wrap(x.face-goal))<.01f);
                x.tick(goal,goal,0,false,dt);
                assert(x.s.id==437);
            }
        }
        for(int sign:{1,-1})arc(sign,dt);
    }
    std::mt19937 rng{0x450};
    std::uniform_real_distribution<float> yaw{-3.14f,3.14f},speed{0.f,1.f};
    Sim free;
    for(int i=0;i<5000;++i){
        auto cam=yaw(rng),wish=yaw(rng),power=speed(rng);
        bool aim=(rng()&1)!=0;
        int hold=1+int(rng()%100);
        for(int t=0;t<hold;++t)free.tick(cam,wish,power,aim,1+int(rng()&1));
    }
    int count=0,ids=0;
    for(int n:hits){count+=n;ids+=n!=0;}
    assert(ids==24);
    std::printf("PASS %d calls over %d clips, peak random speed %.3f cm/tick\n",count,ids,free.maxSpeed);
}
