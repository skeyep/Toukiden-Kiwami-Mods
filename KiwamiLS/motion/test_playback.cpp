// Probe the real actor/pose dispatch, with no running game.
#include "handoff_fixture.hpp"
namespace {
void message(const char*,...){}
void tick(Fixture& f,bool raw=false){
    auto& h=*f.hunter;
    ++api->frame;
    h.settleTurn();
    h.afterPos(f.player);
    h.bind(f.player,raw);
    f.assertGear(4,22);
}
void run(Fixture& f,int id,int at,int phase,int dt){
    auto& h=*f.hunter;
    h.actor=f.player;h.ran=h.enabled=true;
    h.paused=h.frozen=false;
    h.count=2;
    h.before={};
    h.pose={id,at,1};
    h.samples[0]=h.samples[1]=h.pose;
    field<float>(f.player,0x60)=1100;
    tick(f,true);
    assert(h.bound==&h.bank.get(id)->motion);
    assert(!h.mix.active());
    tick(f);
    assert(h.bound==&h.bank.present(id)->motion);
    assert(h.bound!=&h.bank.get(id)->motion&&h.bound->obj.samples==361);
    assert(!h.mix.active());
    ki_motion::TurnExit refExit{};
    refExit.start(id,at,phase);
    for(int age=dt;age<=31;age+=2){
        h.before=h.pose;
        h.pose={250,(phase+age-1)%143,1};
        h.samples[0]=h.samples[1]=h.pose;
        if(age==1)h.samples[0]=h.before;
        tick(f);
        assert(h.bound==&h.bank.get(250)->motion);
        assert(h.poseTicks()==(age==1?1:2));
        assert(h.blend.elapsed()==std::min(30,age));
        assert(h.mix.active()==(age<30));
        assert(h.pose.height==refExit.height(age));
        assert(read<float>(f.player+0x24)==1100+h.pose.height);
        if(age>=30)assert(!h.turnExit.active());
    }
}
void steer(Fixture& f,int sign,float start,int target){
    auto& h=*f.hunter;
    h.pose={250,0,20};h.pose.yaw=start;h.heading=h.reference=start;
    h.rotating=false;h.sheathTurn.reset();
    kls::View a{},b{};
    a.clip=250;a.epoch=20;b=a;
    const float desired=wrap(start+sign*target*Stride::rad);
    int turns=0;
    for(int j=0;j<40;++j){
        const float delta=wrap(desired-h.pose.yaw);
        h.input.x=-sinf(delta);h.input.z=cosf(delta);
        b.frame=j+1;
        const float old=h.pose.yaw;
        h.pose.delta={};
        h.motionStep(a,b);
        if(Hunter::turning(h.pose.clip)){
            ++turns;
            assert(h.pose.clip==(sign>0?247:248));
            assert(h.pose.frame>=0&&h.pose.frame<=360);
        }
        assert(std::fabs(wrap(h.pose.yaw-old))<=7.501f*Stride::rad);
        const auto idle=detail::sub(h.bank.at(250,b.frame).root,h.bank.at(250,a.frame).root);
        const auto deltaError=detail::sub(h.pose.delta,rotate(idle,h.pose.yaw));
        assert(std::fabs(deltaError.x)<.001f&&std::fabs(deltaError.z)<.001f);
        a=b;
    }
    if(target<20){assert(!turns&&h.pose.yaw==start);}
    else {assert(turns&&std::fabs(wrap(desired-h.pose.yaw))<=5.001f*Stride::rad);}
    assert(h.pose.clip==250);
}
}
int main(){
    Fixture f;
    KlsBridge stub{};
    engine::api=&stub;stub.log=message;
    engine::dir=L"..\\";
    assert(f.hunter->bank.init());
    for(int sign:{-1,1})for(float origin:{0.f,177.f*Stride::rad,-171.f*Stride::rad})
        for(int target:{1,19,21,25,45,90,135,160,179})steer(f,sign,origin,target);
    std::puts("54 controller direction trials passed");
    int trials=0;
    for(int id:{247,248})for(int at=0;at<=360;++at)
        for(int phase=0;phase<143;++phase)for(int dt:{1,2}){
            run(f,id,at,phase,dt);++trials;
        }
    std::printf("PASS %d canonical-vs-facing selections and 30-tick runtime exits\n",trials);
}
