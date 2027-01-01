// Real Combat -> Hunter orientation, motion and timing. Private fixture only.
#include "handoff_fixture.hpp"
#include <cstdlib>
namespace {
using namespace kls;
void message(const char*,...){}
constexpr float deg=Stride::rad;
constexpr int ends[]={79,38,45,45};
constexpr int protection[]={13,15,17,19,22,25};
constexpr float scale[]={1.f,1.1f,1.25f,1.4f};
int trials=0,links[2]={},repeats=0,binds=0;
float maxErr=0,maxChange=0;
float length(Vec3 d){return hypotf(d.x,d.z);}
float err(float a,float b){return fabsf(wrap(a-b))/deg;}
void check(bool ok,const char* what,float wish,int t,int clip,float actual,float expected){
    if(!ok){
        std::printf("FAIL %s wish=%.3f t=%d clip=%d actual=%.6f expected=%.6f\n",what,wish/deg,t,clip,actual,expected);
        std::exit(1);
    }
}
Input sample(float wish,float power,unsigned buttons,float yaw){
    Input in{};
    in.held=buttons;in.yaw=yaw;
    in.x=-power*sinf(wrap(wish-yaw));in.z=power*cosf(wrap(wish-yaw));
    in.stamina=100;return in;
}
View advance(Hunter& h,Input in){
    auto before=h.core.view();
    h.input=in;
    h.pose.delta={};
    h.core.step(in);
    const auto v=h.core.view();
    h.motionStep(before,v);
    return v;
}
void init(Hunter& h,float starting,int level){
    h.core={};h.core.options.replaceDodge=true;h.core.options.chordFrames=0;
    h.core.options.constitution=level;h.core.options.evadeWindow=level;
    h.core.options.evadeExtender=level%4;
    h.pose={};h.pose.yaw=starting;
}
void full(Hunter& h,float origin,int angle,float power,int level,int mode){
    init(h,origin,level);
    const float wish=wrap(origin+angle*deg);
    const float target=wrap(wish+(mode==2?Stride::pi:0.f));
    Vec3 sum{};
    const auto first=sample(wish,power,A,origin);
    const int expected=power<=.33f?61:first.z*first.z>first.x*first.x?(first.z>0?61:60):(first.x>0?63:62);
    const int exit=ends[expected-60];
    int link=0;
    if(expected==61&&mode!=1&&power>=.88f&&abs(angle)!=35&&abs(angle)!=145){
        const auto cmd=sample(target,power,0,origin);
        if(cmd.z*cmd.z>=.67101007f*power*power)link=cmd.z>=0?64:65;
    }
    for(int t=0;t<=exit+1;++t){
        auto in=sample(t?target:wish,power,t?(mode==1?unsigned(LT):0u):unsigned(A),h.pose.yaw);
        const auto v=advance(h,in);
        if(t<=exit){
            check(v.clip==expected&&v.frame==t,"clip/frame",wish,t,v.clip,float(v.frame),float(t));
            const int n=std::max(0,protection[level]-t);
            check(v.rollFrames==n&&v.invulnerable==(n>0),"invulnerability",wish,t,v.clip,float(v.rollFrames),float(n));
            float stamina=t?0.f:25.f-2.5f*level;
            check(v.staminaCost==stamina&&v.staminaLocked,"stamina",wish,t,v.clip,v.staminaCost,stamina);
            const int f=std::max(0,t-1);
            const Vec3 root=detail::sub(h.bank.at(expected,t).root,h.bank.at(expected,f).root);
            float change=fabsf(length(h.pose.delta)-length(root)*scale[level%4]);
            maxChange=std::max(maxChange,change);
            check(change<.001f,"root length",wish,t,v.clip,change,0);
            sum=detail::add(sum,h.pose.delta);
        }else{
            const float path=err(atan2f(sum.x,sum.z),wish);
            maxErr=std::max(maxErr,path);
            check(path<.001f,"stick angle",wish,t,v.clip,path,0);
            if(power>=.35f&&(abs(angle)==35||abs(angle)==145)){
                check(v.clip==0||v.clip==64||v.clip==65,"edge",wish,t,v.clip,float(v.clip),0);
                link=v.clip;
            }
            if(power<.35f)link=expected;
            check(v.clip==link,"move gate",wish,t,v.clip,float(v.clip),float(link));
            check(!v.rollFrames&&!v.staminaCost,"link resources",wish,t,v.clip,v.staminaCost,0);
        }
    }
    if(link==64||link==65){
        ++links[link-64];
        const float at=h.rollHeading.basis;
        const int end=link==64?24:25;
        for(int frame=6;frame<=end;++frame){
            const auto v=advance(h,sample(target,power,0,h.pose.yaw));
            check(v.clip==(frame==end?0:link),"link end",wish,frame,v.clip,float(v.clip),float(link));
            check(!v.invulnerable&&!v.staminaCost,"dash cost",wish,frame,v.clip,v.staminaCost,0);
            const int f=std::min(frame,end-1);
            const float expectedYaw=wrap(at+(link==65?h.bank.at(link,f).angle:0.f));
            check(err(h.pose.yaw,expectedYaw)<.001f,"dash yaw",wish,frame,v.clip,h.pose.yaw,expectedYaw);
        }
    }
    ++trials;
}
void chain(Hunter& h,int from,int to,bool paused){
    init(h,170*deg,0);
    constexpr int stop[]={80,65,46,46};
    constexpr float angle[]={161,22,62,-112};
    float origin=h.pose.yaw;
    const float first=wrap(origin+angle[from]*deg);
    auto v=advance(h,sample(first,1,A,origin));
    assert(v.clip==from+60);
    for(int t=1;t<35;++t)advance(h,sample(first,0,0,h.pose.yaw));
    const float press=wrap(h.pose.yaw+angle[to]*deg);
    const auto cmd=sample(press,1,A,h.pose.yaw);
    if(paused){advance(h,sample(0,0,0,h.pose.yaw));h.core.freeze(cmd);h.core.freeze({});}
    else advance(h,cmd);
    assert(h.core.view().pending);
    for(int t=36;t<=stop[from];++t){
        v=advance(h,sample(0,0,0,h.pose.yaw));
        if(t<stop[from])assert(v.clip==60+from&&!v.staminaCost);
    }
    assert(v.clip==60+to&&v.frame==0&&v.rollFrames==13&&v.staminaCost==25);
    assert(err(v.rollOrigin,cmd.yaw)<.001f);
    Vec3 root=h.bank.at(v.clip,ends[to]).root;
    Vec3 d=rotate(root,h.rollHeading.basis);
    assert(err(atan2f(d.x,d.z),press)<.001f);
    ++repeats;
}
void plants(Fixture& f){
    auto& h=*f.hunter;
    h.actor=f.player;h.enabled=h.ran=true;h.frozen=h.paused=false;
    int count=0;
    for(int from=37;from<=55;++from)for(int dt:{1,2})for(int first=1;first<=dt;++first)
    for(float power:{.246f,.35f,.5f,.62f,.85f,1.f}){
        h.stride.reset();h.before={};h.pose={61,from,1};h.count=1;
        h.samples[0]=h.pose;
        ++api->frame;h.bind(f.player);
        assert(h.bound==&h.bank.get(61)->motion);
        int age=0;
        while(age<12){
            h.before=h.pose;
            const int steps=age?dt:first;
            age+=steps;
            h.count=steps;
            Vec3 movement{};
            h.stride.update(h.bank,h.before.clip,0,0,0,power,false,steps,movement);
            h.stride.plant.advance(h.before.clip,h.before.frame,h.stride.id,steps);
            h.pose={h.stride.id,h.stride.frame,2};
            h.samples[0]=h.samples[1]=h.pose;
            ++api->frame;h.bind(f.player);
            assert(h.pose.clip==31&&!h.mix.active()&&movement.z>0);
            const int pick=h.stride.plant.sample(31,h.pose.frame);
            const int displayed=int(lroundf(read<float>(ref(f.player,0xa0)+0xa4)*60.f));
            if(age<10){
                assert(pick>=0&&pick<RollPlant::count&&h.bound==&h.bank.gait.rollRise);
                assert(displayed==pick);
                // A frozen render or an unrelated action may not consume a sample.
                h.stride.plant.advance(31,h.pose.frame,31,0);
                assert(h.stride.plant.sample(31,h.pose.frame)==pick);
                assert(h.stride.plant.sample(61,0)<0&&h.stride.plant.sample(200,0)<0);
            }else{
                assert(pick<0&&h.bound==&h.bank.get(31)->motion&&displayed==h.pose.frame);
            }
            ++count;
        }
    }
    for(int clip:{0,30,32,33,60,61,62,63,64,65,200,249,430})for(int frame:{36,37,38,55,56,79}){
        RollPlant x;
        x.advance(clip,frame,31,1);
        bool eligible=clip==61&&frame>=37&&frame<=55;
        assert((x.sample(31,0)>=0)==eligible);
        x.advance(31,0,200,1);
        assert(x.sample(31,0)<0);
    }
    std::printf("PASS %d forward roll presentation polls, rebound to run by tick 10\n",count);
}
void visual(Fixture& f){
    auto& h=*f.hunter;h.actor=f.player;h.enabled=h.ran=true;h.count=2;
    h.frozen=h.paused=false;
    for(int i:{32,33,36,37,449,451,65}){
        for(int frame=0;frame<int(h.bank.get(i)->frames.size());++frame){
            h.before=h.pose;h.pose={i,frame,1};
            h.samples[0]=h.samples[1]=h.pose;
            ++api->frame;
            h.bind(f.player,true);assert(h.bound==&h.bank.get(i)->motion);
            h.bind(f.player,false);assert(h.bound==h.bank.gait.visual(i));
            ++binds;
        }
    }
}
}
int main(){
    Fixture f;
    KlsBridge stub{};engine::api=&stub;stub.log=message;
    engine::dir=L"..\\";
    auto& h=*f.hunter;
    assert(h.bank.init());
    visual(f);plants(f);
    for(float origin:{0.f,177.f*deg,-159.f*deg}){
        for(int angle=-180;angle<180;++angle){
            for(float power:{.32f,.5f,1.f}){
                for(int mode:{0,1,2})full(h,origin,angle,power,(angle+180+mode)%6,mode);
            }
        }
    }
    for(int i=0;i<4;++i)for(int j=0;j<4;++j)for(bool paused:{false,true})chain(h,i,j,paused);
    std::printf("PASS %d runtime dodges, %d held dashes, %d reversals, %d pre-input chains, %d visuals.\n",trials,links[0],links[1],repeats,binds);
    std::printf("Peak final direction error %.7f degrees, max length drift %.7f cm per tick.\n",maxErr,maxChange);
}
