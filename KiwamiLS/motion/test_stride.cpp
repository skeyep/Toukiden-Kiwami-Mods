// Feed the real stride controller its local tracks without loading the game.
#include "../runtime/stride.h"
#include "../runtime/controls.h"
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
    Vec3 position{},step{};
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
        step=d;maxSpeed=std::max(speed,maxSpeed);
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
float angleError(float a,float b){return fabsf(wrap(a-b))/deg;}
float tangent(Vec3 d){return atan2f(d.x,d.z);}
float length(Vec3 d){return hypotf(d.x,d.z);}
int circles=0,points=0;
float maxBody=0,maxPath=0;
void circle(int sign,int dt,int period,float power,bool aim){
    Sim x;
    const float camera=171.f*deg;
    x.face=camera;
    for(int t=0;t<130;t+=dt)x.tick(camera,camera,power,aim,dt);
    int clips=0;
    Sim straightRun=x;
    Vec3 origin=x.position;
    for(int t=0;t<period*3;t+=dt){
        const float wish=wrap(camera+sign*(2.f*Stride::pi*t/period));
        const float old=x.face;
        const int previous=x.s.id;
        x.tick(camera,wish,power,aim,dt);
        clips+=previous!=x.s.id;
        const float body=angleError(x.face,aim?camera:wish);
        const float path=angleError(tangent(x.step),wish);
        maxBody=std::max(maxBody,body);maxPath=std::max(maxPath,path);
        assert(body<.001f&&path<.001f&&length(x.step)>.1f);
        assert(aim||std::abs(length(x.step)-10.f*power*dt)<.001f);
        if(aim)assert(Stride::aimWalk(x.s.id)||Stride::aimStep(x.s.id));
        else{
            if(t)assert(sign*wrap(x.face-old)>0);
            straightRun.tick(camera,camera,power,false,dt);
            assert(x.s.id==30&&x.s.frame==straightRun.s.frame);
            assert(x.s.fraction==straightRun.s.fraction&&x.s.beat==straightRun.s.beat);
        }
        ++points;
    }
    if(!aim){
        assert(clips==0);
        if(period%dt==0)assert(length(detail::sub(x.position,origin))<.04f);
    }
    const float end=x.face;
    for(int t=0;t<8;t+=dt)x.tick(camera,end,power,aim,dt);
    if(!aim)assert(x.s.id==30);
    ++circles;
}
void reversal(int dt,float power){
    Sim x;
    for(int t=0;t<100;t+=dt)x.tick(0,0,power,false,dt);
    for(int n=0;n<8;++n){
        const float goal=wrap(x.face+(n&1?177.f:-178.f)*deg);
        if(n%3==0){
            x.tick(0,0,0,false,dt);
            assert(length(x.step)==0);
        }
        for(int t=0;t<12;t+=dt){
            const float old=x.face;
            x.tick(0,goal,power,false,dt);
            assert(x.s.id==30&&angleError(x.face,old)<24.01f*dt);
            assert(angleError(tangent(x.step),goal)<.001f);
            assert(fabsf(length(x.step)-10.f*dt*power)<.001f);
        }
        assert(angleError(x.face,goal)<.001f);
    }
    // A constant explicit world goal remains valid independently of the
    // view. The physical stick is tested against the rotating view below.
    const float world=x.face;
    for(int t=0;t<36;t+=dt){
        float camera=wrap(world+5.f*t*deg);
        x.tick(camera,world,power,false,dt);
        assert(angleError(x.face,world)<.001f);
        assert(angleError(tangent(x.step),world)<.001f);
    }
    for(int t=0;t<80;t+=dt){
        bool aim=t%16<8;
        x.tick(world,world,power,aim,dt);
        assert(x.s.id==(aim?430:30)&&length(x.step)>0);
    }
    x.tick(0,0,.245f,false,dt);
    assert(!x.s.moving()&&length(x.step)==0);
}
void followCamera(){
    const auto saved=*api;
    int samples=0;
    float worst=0;
    for(int dt:{1,2})for(int turn:{-179,-90,90,179})for(bool focus:{false,true})
    for(int direction:{-1,0,1})for(int magnitude:{11000,16384,32767})for(int lift:{-1,6}){
        *api={};api->connected=true;
        Controls controls;Sim x;
        const float base=170.f*deg;
        x.face=base;
        for(int j=-48;j<94;++j){
            const float theta=direction*6.f*deg*std::max(0,j-3);
            const float view=wrap(base+turn*deg*std::clamp(float(j)/8,0.f,1.f));
            auto& raw=api->pad.Gamepad;
            api->frame=unsigned(j+60);
            raw.wButtons=j==-2||j==-1?XINPUT_GAMEPAD_LEFT_SHOULDER:0;
            raw.bLeftTrigger=focus?255:0;
            raw.sThumbLX=SHORT(std::lround(magnitude*sinf(theta)));
            raw.sThumbLY=SHORT(std::lround(magnitude*cosf(theta)));
            if(lift>=0&&j==lift)raw.sThumbLX=raw.sThumbLY=0;
            api->route.update(raw,api->frame,controls.focus);
            if(j==0){assert(api->route.pendingCenter);api->route.pendingCenter=false;}
            const auto cmd=controls.sampleAt(view,x.face);
            const float expected=wrap(view-theta);
            const float wish=wrap(x.face+atan2f(-cmd.x,cmd.z));
            x.tick(view,wish,hypotf(cmd.x,cmd.z),focus,dt);
            if(lift>=0&&j==lift){assert(length(x.step)==0);continue;}
            if(j<0)continue;
            const float err=angleError(tangent(x.step),expected);
            worst=std::max(worst,err);
            if(length(x.step)==0||err>=.01f){
                std::fprintf(stderr,"dt %d turn %d LT %d dir %d mag %d lift %d j %d clip %d frame %d distance %.4f wish %.5f expected %.5f error %.5f\n",dt,turn,focus,direction,magnitude,lift,j,x.s.id,x.s.frame,length(x.step),wish,expected,err);
                std::exit(2);
            }
            if(!focus)assert(x.s.id!=36&&x.s.id!=37);
            if(!focus&&!direction&&j>=20)assert(angleError(x.face,expected)<.01f);
            ++samples;
        }
    }
    *api=saved;
    std::printf("PASS %d camera-relative travel samples, max error %.6f degrees, held, resumed, LT, circles and wrap\n",samples,worst);
}
void supportContinuity(){
    for(int id:{30,430,431,432,433,443,444,445,446}){
        const int end=Stride::aimStep(id)?85:int(bank.get(id)->frames.size())-1;
        for(int i=0;i<=end;++i)for(int to:{30,430,431,432,433}){
            const int at=Stride::loopFrame(id,i,to);
            assert(at>=0&&at<int(bank.get(to)->frames.size()));
            float delta=fabsf(Stride::support(id,i)-Stride::support(to,at));
            assert(std::min(delta,2.f-delta)<.04f);
        }
    }
    constexpr int exits[]={30,31,33,32,30,30};
    constexpr float yaw[]={180,0,90,-90,0,180};
    for(int id=60;id<=65;++id)for(int dt:{1,2})for(float power:{.5f,1.f}){
        Stride x;
        const float wish=yaw[id-60]*deg;
        float face=id==65?wish:0;
        for(int t=0;t<30;t+=dt){
            Vec3 d{1,0,0};
            x.update(bank,t?x.id:id,face,0,wish,power,false,dt,d);
            if(!t)assert(x.id==exits[id-60]);
            assert(angleError(x.heading,face)<10.01f*dt);
            d.x-=1; // Keep a substep already spent on the end of the roll.
            assert(length(d)>0&&angleError(tangent(d),wish)<.001f);
            face=x.heading;
        }
        assert(angleError(face,wish)<.001f);
    }
}
void rollGeometry(){
    int trials=0;
    float worst=0;
    constexpr int exits[]={79,38,45,45};
    for(float original:{0.f,177.f*deg,-173.f*deg})for(int angle=-180;angle<180;++angle){
        const float x=-sinf(angle*deg),z=cosf(angle*deg);
        const int id=z*z>x*x?(z>0?61:60):(x>0?63:62);
        const int frame=exits[id-60];
        const Vec3 root=bank.at(id,frame).root;
        for(float delay:{0.f,47.f*deg,-120.f*deg}){
            RollHeading h;
            h.begin(bank,id,wrap(original+delay),original,x,z);
            assert(angleError(h.facing(bank,id,frame),h.basis)<.001f);
            const Vec3 travel=rotate(root,h.basis);
            assert(fabsf(length(root)-length(travel))<.001f);
            const float error=angleError(tangent(travel),wrap(original+angle*deg));
            worst=std::max(worst,error);++trials;
        }
    }
    assert(worst<.001f);
    std::printf("PASS %d dodge directions including buffered yaw changes, max error %.6f deg\n",trials,worst);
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
        for(float p:{.32f,.5f,1.f}){
            reversal(dt,p);
            for(int sign:{1,-1})for(bool aim:{false,true})
                for(int period:{480,240,150,120,90,60,45,36,30,24,20,16})
                    circle(sign,dt,period,p,aim);
        }
    }
    supportContinuity();rollGeometry();followCamera();
    std::printf("PASS %d circle trials, %d polls, max heading %.6f, movement %.6f deg\n",
        circles,points,maxBody,maxPath);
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
    assert(ids==22&&!hits[36]&&!hits[37]);
    std::printf("PASS %d calls over %d clips, peak random speed %.3f cm/tick\n",count,ids,free.maxSpeed);
}
