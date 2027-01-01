#include "combat.h"
#include "../runtime/slope.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <type_traits>
#include <vector>
#include <random>
#include <iostream>

namespace kls {
struct TestAccess {
    static void spawn(Combat& c,int clip,int rank=0,float gauge=100,int variant=0){
        c.reset();
        c.setAura(rank);
        c.v.auraHoldFrames=0;  // Spawn in an established rank, not its promotion.
        c.v.gauge=rank==3?100:gauge;
        c.lastPassiveGain=300;
        if(clip>=232&&clip<=237)c.helmAura=rank;
        c.enter(clip,0,0,variant);
    }
    static void sampleStart(Combat& c,int clip,int gauge){
        int start=clip;
        if(clip==343||clip==344)start=342;
        if(clip==346||clip==347)start=345;
        if(clip==349||clip==351)start=348;
        if(clip==392||clip==393)start=391;
        spawn(c,start,0,float(gauge));
        if(start!=clip)c.enter(clip);
    }
    static void transfer(Combat& c,int clip){c.enter(clip);}
    static void setRank(Combat& c,int rank){c.setAura(rank);}
    static void resource(Combat& c,float amount){c.v.gauge=amount;c.lastPassiveGain=300;}
    static void duration(Combat& c,int f){c.v.auraFrames=f;c.v.auraHoldFrames=0;}
    static void meter(Combat& c,int val=100){c.v.boostMeter=val;}
    static void boost(Combat& c,int val){c.v.boostFrames=val;}
    static void ready(Combat& c){c.startCharge(0,0,true);}
    static void inspect(Combat& c,int f){
        c.v.frame=c.activeAge=f;
        c.updatePhase();
    }
    static void landHook(Combat& c,Token t){c.helm.add({t,5},c.v.overflows);}
    static void controlled(Combat& c,int clip,int rank,int f,unsigned key,bool frozenInput){
        spawn(c,clip,rank);
        inspect(c,f);
        if(clip==237)landHook(c,91);
        if(clip==237&&f>=15){c.setAura(rank-1);c.helmPaid=true;}
        resource(c,100);
        if(clip==226||clip==290||clip==252)c.v.countered=c.v.confirmed=true;
        if(frozenInput)c.freeze({key});
        else c.sample({key},true);
    }
};
} // namespace kls
using namespace kls;
using TA=kls::TestAccess;
static_assert(std::is_trivially_copyable<Combat>::value,"Must not retain engine state");
static_assert(sizeof(Combat)<32768,"Controller must be small enough to keep per player");

namespace {
const char* group="init";
int checks=0;
[[noreturn]] void fail(const char* check,int line,const View& v){
    std::fprintf(stderr,"FAIL %s at line %d: %s, clip=%d frame=%d phase=%d variant=%d gauge=%.2f aura=%d epoch=%d\n",
        group,line,check,v.clip,v.frame,v.phase,v.variant,v.gauge,v.aura,v.epoch);
    std::exit(2);
}
#define CHECK(q) do { ++checks; if(!(q))fail(#q,__LINE__,c.view()); }while(false)
#define SECTION(n) do{group=(n);std::printf("  %s\n",group);}while(false)
Combat strict(){
    Combat c{};
    c.options.chordFrames=c.options.spiritLagFrames=0;
    c.options.ascendance=false;
    c.options.auraDamage=false;
    return c;
}
void wait(Combat& c,int n,Input a={}){
    for(int k=0;k<n;++k)c.step(a);
}
void to(Combat& c,int f,Input a={}){
    const auto start=c.view();
    CHECK(start.frame<=f);
    for(int k=0;c.view().frame<f;++k){
        c.step(a);
        CHECK(k<480&&c.view().clip==start.clip);
    }
    CHECK(c.view().frame==f);
}
void fresh(Combat& c,unsigned held,float x=0,float z=0){
    c.step({held,x,z});
}
void strike(Combat& c,int frame,int mv,Token target=100,std::uint32_t joint=2){
    to(c,frame);
    CHECK(c.view().phase>=0);
    CHECK(c.view().mv==mv);
    CHECK(c.hit(target,joint)==mv);
    CHECK(c.hit(target,joint+1)==-1);
}
void expect(Combat& c,int clip,int f=0){
    CHECK(c.view().clip==clip);
    CHECK(c.view().frame==f);
}
void before(Combat& c,int f){
    const auto v=c.view();
    CHECK(v.frame<f);
    for(int k=0;k<=f;++k){
        auto next=c;
        next.step({});
        if(next.view().epoch!=v.epoch||next.view().frame>=f)return;
        c=next;
    }
    CHECK(false);
}
void pre(Combat& c,int p,unsigned keys,int exec,int target,float x=0,float z=0){
    const auto source=c.view().clip;
    before(c,p);
    fresh(c,keys,x,z);
    CHECK(c.view().clip==(p==exec?target:source));
    if(p<exec){
        before(c,exec);
        c.step({});
    }
    expect(c,target,source==195&&(target==200||target==201)?10:0);
}

void recoveries(){
    SECTION("Natural weapon-out recoveries: prone, supine, release before attack, no shortcut");
    auto c=strict();c.options.ascendance=true;
    Input down{};down.down=true;
    for(int posture:{161,165})for(int side=0;side<4;side++){
        const int id=posture+side;
        const int open=id==165?70:80;
        const int early=open-10;
        Input rise{};rise.naturalRise=posture;
        if(side==1)rise.z=1.f;
        if(side>=2){rise.x=side==2?.5f:-.5f;rise.z=-.8f;}
        for(int rank:{0,1,2,3}){
            TA::spawn(c,0,rank);c.step(down);c.step(rise);expect(c,id);
            for(int f=0;f<=74;++f){
                expect(c,id,f);
                CHECK(c.view().invulnerable==(f<74)&&!c.view().counterWindow);
                CHECK(c.view().noHitFrames==74-f&&!c.view().armor);
                CHECK(c.incoming()==(f<74)&&!c.view().countered);
                CHECK(c.hit(43)==-1);
                if(f<74)c.step({});
            }
            for(auto mask:{1u,2u,3u,4u,5u}){
                int dest=mask==Y?(rank==3?285:200):mask==B?209:mask==(Y|B)?202:mask==RT?208:230;
                TA::spawn(c,0,rank);c.step(down);c.step(rise);to(c,early-2);
                fresh(c,mask);CHECK(!c.view().pending);
                to(c,early);CHECK(!window(id,early,Track::All).generic);
                CHECK(window(id,early,Track::All).pre);
                CHECK(window(id,open,Track::All).generic);
                TA::spawn(c,0,rank);c.step(down);c.step(rise);
                pre(c,early,mask,open,dest);
                CHECK(c.link().source==id&&c.link().press==early&&c.link().dispatch==open);
            }
            TA::spawn(c,0,rank);c.step(down);c.step(rise);
            pre(c,early+1,Y|B,open,220,1,0);
            TA::spawn(c,0,rank);c.step(down);c.step(rise);
            pre(c,early+2,Y|B,open,221,-1,0);
            TA::spawn(c,0,rank);c.step(down);c.step(rise);
            to(c,early);fresh(c,RT|A);CHECK(!c.view().pending);to(c,open-1);
            fresh(c,RT|B);CHECK(c.view().clip!=249&&c.view().clip!=226&&c.view().clip!=290);
        }
        TA::spawn(c,0,0);down.held=RT|A;c.step(down);
        CHECK(!c.wakeRequested());down.held=0;c.step(rise);expect(c,id);
        c.interrupt();CHECK(!c.view().invulnerable&&!c.view().pending);
        c.step(rise);expect(c,0); // the host cannot start a rise in neutral
    }
    for(int base:{161,165})for(int side:{1,2,3}){
        TA::spawn(c,base);
        const int next=base+side;
        fresh(c,0,side==1?0.0f:side==2?1.f:-1.f,side==1?1.f:-1.f);
        expect(c,next,transition(base,next,Plain,1).startFrame);
    }
}

void windows(){
    SECTION("Frozen interval boundaries, raw and effective overrides");
    auto c=strict();
    CHECK(last_frame(200)==150&&last_frame(9999)==0);
    CHECK(!window(212,34,Track::Sheath).pre&&window(212,35,Track::Sheath).pre);
    CHECK(window(212,50,Track::Sheath).execute&&window(212,54,Track::Sheath).execute);
    CHECK(!window(212,55,Track::Sheath).execute&&!window(212,55,Track::Sheath).pre);
    CHECK(!window(212,74,Track::Sheath).pre&&window(212,75,Track::Sheath).pre);
    CHECK(!window(212,95,Track::Sheath).execute&&window(212,96,Track::Sheath).execute);
    CHECK(!window(212,109,Track::Spirit).execute&&window(212,110,Track::Spirit).execute);
    CHECK(!window(210,44,Track::Spirit).execute&&window(210,44,Track::Thrust).execute);
    CHECK(window(213,79,Track::Sheath).execute&&!window(213,80,Track::Sheath).execute);
    CHECK(!window(213,159,Track::Sheath).generic&&window(213,160,Track::Sheath).generic);
    CHECK(!window(213,-1,Track::All).generic&&!window(213,176,Track::All).generic);
    CHECK(window(237,0,Track::Release).pre&&!window(237,24,Track::Release).execute);
    CHECK(window(237,25,Track::Release).execute&&window(237,20,Track::Sheath).execute);
    CHECK(window(237,5,Track::Sheath).pre&&!window(237,4,Track::Sheath).pre);
    CHECK(!window(249,64,Track::Draw).pre&&window(249,65,Track::Draw).pre);
    CHECK(!window(249,74,Track::IaiSpirit).execute&&window(249,75,Track::IaiSpirit).execute);
    CHECK(!window(285,33,Track::Spirit).execute&&window(285,34,Track::Spirit).execute);
    CHECK(window(286,38,Track::Sheath,true).execute&&!window(286,38,Track::Sheath,false).execute);
    CHECK(window(287,46,Track::Normal,true).execute&&!window(287,46,Track::Normal,false).execute);
    for(int i:{286,287}){
        TA::spawn(c,i,3);
        strike(c,14,33);strike(c,32,16);
        to(c,39);CHECK(c.view().phase==-1);
        c.options.useOverrides=false;
        TA::spawn(c,i,3);
        if(i==286){strike(c,16,11);strike(c,34,22);}
        else {strike(c,26,30);strike(c,46,18);strike(c,73,55);}
        c.options.useOverrides=true;
    }

    SECTION("Pre-input press, release, short cancel pockets, closure");
    for(int p:{34,35,49,50,54,55,74,75,95,96}){
        TA::spawn(c,212);
        to(c,p-1);fresh(c,RT|A);
        const int exec=p<35||p==55||p==74?-1:p<50?50:p<=54?p:96;
        if(exec<0){
            to(c,111);expect(c,212,111);
        }else{
            wait(c,exec-p);
            expect(c,249);
        }
    }
    for(int p:{29,30,49,50,79,80,159,160}){
        TA::spawn(c,213);to(c,p-1);fresh(c,RT|A);
        if(p==29||p==80||p>=159){to(c,165);expect(c,213,165);}
        else{if(p<50)wait(c,50-p);expect(c,249);}
    }
    TA::spawn(c,210);
    pre(c,24,RT|B,44,226);
    TA::spawn(c,210);
    pre(c,45,A,62,0);CHECK(c.view().dodge);
    c.step({});CHECK(!c.view().dodge);
    TA::spawn(c,210);to(c,52);fresh(c,RT);CHECK(c.view().pending);c.step({});expect(c,212);
    TA::spawn(c,210);pre(c,54,RT,54,212);
    TA::spawn(c,212);pre(c,55,RT|B,110,226);
    TA::spawn(c,212);to(c,34);fresh(c,RT|A);c.interrupt();wait(c,85);expect(c,0);
}

void hitClock(bool trace=false){
    if(!trace)SECTION("Q16 hit slowdown, recovery, native overlap and a live buffered combo");
    else std::puts("clip,phase,request_set,stop_id,duration_permille,native_ticks,wall_ticks,active_steps,zero_ticks,double_ticks,integrated_frames,estimated_pause");
    auto c=strict();
    HitStop stop;
    CHECK(!stop.active()&&!stop.trigger(c.view()));
    CHECK(stop.advance()==1&&stop.advance(true)==0&&stop.advance()==1);
    CHECK(hitstopRateQ16(0,1)==65536&&hitstopRateQ16(7272,-1)==65536);
    CHECK(hitstopRateQ16(7272,0,0)==65536&&hitstopRateQ16(7272,0,1000,0)==65536);
    CHECK(hitstopRateQ16(7272,88,1)==65536&&hitstopRateQ16(7272,20)==65536);
    CHECK(hitstopRateQ16(17089,24)==0);
    bool realRecovery=false;
    for(int clip=1;clip<=999;++clip){
        if(!last_frame(clip))continue;
        TA::sampleStart(c,clip,100);
        int previous=-1;
        for(int frame=0;frame<=last_frame(clip);++frame){
            TA::inspect(c,frame);
            View v=c.view();
            if(v.phase<0||v.phase==previous)continue;
            previous=v.phase;
            auto profile=collision(v);
            stop.reset();
            if(!profile.hitStopFrames||!v.mv){
                CHECK(!stop.trigger(v));continue;
            }
            for(int scale:{1,500,600,1000,2000}){
                int unblocked=0;
                for(int native:{0,3,8,100}){
                    stop.reset();
                    stop.durationPermille=scale;
                    CHECK(stop.trigger(v)&&stop.active()&&!stop.trigger(v));
                    const int span=(profile.hitStopFrames*scale+999)/1000;
                    CHECK(stop.remaining()==span&&stop.id()==profile.hitStopId);
                    int steps=0,skips=0,extras=0,integral=0;
                    for(int f=0;f<span;++f){
                        CHECK(stop.active()&&stop.remaining()==span-f);
                        const int q=hitstopRateQ16(profile.hitStopId,f,scale);
                        CHECK(q>=0&&q<=131072);
                        integral+=q;
                        int n=stop.advance(f<native);
                        CHECK(n>=0&&n<=2);
                        if(f<native)CHECK(n==0&&stop.rate()==0);
                        if(!native)CHECK(stop.rate()==q/65536.f);
                        steps+=n;
                        skips+=n==0;extras+=n==2;
                        if(f==span/2)CHECK(!stop.trigger(v));
                    }
                    CHECK(!stop.active()&&!stop.trigger(v)&&stop.advance()==1);
                    const double expected=span-profile.equivalentPauseFrames*scale/1000.;
                    CHECK(std::fabs(integral/65536.-expected)<.005);
                    if(!native){
                        CHECK(steps==int(expected+.5));
                        unblocked=steps;
                        realRecovery|=extras>0;
                    }else{
                        CHECK(steps<=unblocked+1);
                        CHECK(steps<=((span>native)?span-native:0));
                        CHECK(steps>=unblocked-native);
                        if(native>=span)CHECK(!steps);
                    }
                    if(trace&&(scale==600||scale==1000)&&(native==0||native==3))
                        std::printf("%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.6f,%.6f\n",clip,v.phase,v.requestSet,
                            profile.hitStopId,scale,native,span,steps,skips,extras,integral/65536.,span-integral/65536.);
                    stop.reset();CHECK(stop.trigger(v));
                    for(int f=0;f<span;++f)CHECK(stop.advance(false,1)<=1);
                    CHECK(!stop.active()&&stop.advance(false,1)==1);
                }
            }
        }
    }
    CHECK(realRecovery);
    for(int native:{0,2,4,8}){
        TA::spawn(c,200);strike(c,55,24);
        stop.reset();stop.durationPermille=1000;
        CHECK(stop.trigger(c.view()));
        int ticks=0;
        while(c.view().clip==200){
            int samples=stop.advance(ticks<native);
            Input key{ticks==1?Y:0u};
            if(!samples)c.freeze(key);
            for(int j=0;j<samples;++j)c.step(key);
            CHECK(++ticks<40);
        }
        CHECK(c.view().clip==201&&c.view().frame<=1);
        CHECK(ticks>=15+native&&ticks<=19+native);
    }
    TA::spawn(c,251);strike(c,11,18);
    stop.reset();CHECK(stop.trigger(c.view()));
    CHECK(stop.advance()==0);
    c.freeze({RT|A});CHECK(!stop.trigger(c.view()));
    to(c,30);
    CHECK(stop.trigger(c.view()));
    stop.reset();CHECK(!stop.active());
    TA::spawn(c,317);strike(c,37,14,10);
    CHECK(stop.trigger(c.view()));const int current=stop.id();
    wait(c,10);expect(c,216,37);
    CHECK(c.hit(11)==14&&!stop.trigger(c.view())&&stop.id()==current);
    strike(c,42,26,10);CHECK(stop.trigger(c.view())&&stop.id()!=current);
}

void branchClock(bool trace=false){
    if(trace)std::puts("route,scale_permille,native_per_hit,wall_ticks,logic_steps,freeze_ticks,double_ticks,hits,accepted_at_step,clip,variant,gauge,aura");
    else SECTION("Wall-time comparison, real contacts, source hitstop and earliest legal follow-up");
    struct Case {const char* label; int src,buff,variant,key,start,dest,steps;};
    const Case routes[]={
        {"foresight",226,0,Plain,RT,70,213,90},
        {"red_success",290,0,Plain,RT,50,292,80},
        {"red_failure",290,-1,Plain,RT,50,214,80},
        {"red_boost_tap",290,1,Plain,RT,15,222,41},
        {"red_boost_hold",290,2,Plain,RT,15,281,41},
        {"red_boost_focus",290,3,Plain,RT|LT,15,292,80},
        {"red_boost_frozen",290,4,Plain,RT,15,222,41},
        {"split_forward_II",317,0,Plain,RT|A,38,249,62},
        {"double",251,0,Double,RT,49,252,63},
        {"double_forward",251,0,DoubleForward,RT,74,252,88},
        {"blue_iai",252,0,BlueIai,RT|A,50,249,70},
    };
    for(const auto& route:routes)for(int mode:{0,600,1000})for(int native:{0,3}){
        if(route.buff==4&&mode==0&&!native)continue;
        auto c=strict();
        c.options.ascendance=route.src==290||route.variant!=Plain;
        c.options.boostEnabled=route.src==290||route.buff>0;
        TA::spawn(c,route.src,route.src==290?3:0,100,route.variant);
        if(route.buff>0)TA::boost(c,800);
        HitStop stop{};stop.durationPermille=mode;
        if(route.src==226||route.src==252)CHECK(c.incoming(87));
        int ticks=0,steps=0,hits=0,zero=0,doubled=0,blocked=0,accepted=-1;
        bool entered=false,freezeTap=false;
        while(!entered&&ticks<240){
            ++ticks;
            int n=stop.advance(blocked>0);
            if(blocked>0)--blocked;
            if(n==0){
                const bool tap=route.buff==4&&!freezeTap&&c.view().frame>=15&&c.view().frame<40;
                c.freeze({(tap||route.buff==2)?unsigned(RT):0u});
                if(tap){freezeTap=true;CHECK(c.view().pending);accepted=steps;}
                ++zero;
            }
            if(n==2)++doubled;
            for(int j=0;j<n&&!entered;++j){
                ++steps;
                unsigned key=0;
                if(route.buff!=4&&(steps==route.start||(route.buff==2&&steps>route.start)))key=route.key;
                c.step({key});
                const View v=c.view();
                if(v.pending&&accepted<0)accepted=steps;
                if(v.clip==route.dest){entered=true;break;}
                if(route.src==290&&v.frame==5&&route.buff>=0)CHECK(c.incoming(87));
                if(v.phase>=0&&c.hit(87)>0){
                    ++hits;stop.trigger(v);blocked=native;
                }
                Damage d{};while(c.pop(d))c.confirmDamage(d);
            }
        }
        if(trace)std::printf("%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.2f,%d\n",route.label,mode,native,ticks,steps,
            zero,doubled,hits,accepted,c.view().clip,c.view().variant,c.view().gauge,c.view().aura);
        CHECK(entered&&steps==route.steps);
        CHECK(route.buff==4?(accepted>=15&&accepted<40):accepted==route.start);
        CHECK(ticks>=steps);
        CHECK(hits==(route.src==226||route.src==252?1:2));
        CHECK(route.buff!=4||freezeTap);
    }
}

void contextRules(){
    SECTION("MotionConnect starts and entry collision, per-action steering, dynamic capsule selection");
    auto c=strict();
    CHECK(transition(200,201).sourceFrames==10&&transition(209,249).safeFrames==10);
    CHECK(transition(249,250).safeFrames==30);
    CHECK(transition(249,251,Double).safeFrames==6&&transition(251,249,ReturnBlue).safeFrames==0);
    CHECK(transition(195,200).startFrame==10&&transition(195,201).startFrame==10);
    CHECK(transition(212,213).safeFrames==3&&transition(215,213).safeFrames==10);
    CHECK(transition(213,279,Plain,59).startFrame==18&&transition(213,279,Plain,60).startFrame==0);
    CHECK(transition(235,237).safeFrames==0&&transition(236,237).safeFrames==3);
    CHECK(transition(230,232,Plain,94).safeFrames==2&&transition(232,233).safeFrames==0);
    CHECK(transition(230,232,Plain,89).safeFrames==10);
    CHECK(transition(209,226).safeFrames==0&&transition(209,290).safeFrames==0);
    CHECK(transition(249,252).safeFrames==0&&!transition(0,666).matched);
    CHECK(turn(200).speedDeg==450&&turn(200).comboFrames==24&&turn(200).maxDeg==10);
    CHECK(turn(212).maxDeg==45&&turn(214).maxDeg==45&&turn(230).maxDeg==30);
    CHECK(turn(290).comboFrames==6&&turn(226).maxDeg==60&&turn(233).comboFrames==12);
    CHECK(turn(252).middleDeg==30&&turn(251).comboFrames==24&&turn(252).comboFrames==12);
    CHECK(turn(250).startDeg==20&&turn(250).endDeg==5&&turn(278).speedDeg==100);
    CHECK(turn(213,39).speedDeg==150&&turn(213,63).speedDeg==0&&turn(292,62).speedDeg==0);
    CHECK(turn(293,40).speedDeg==360&&turn(294,52).speedDeg==0&&turn(473,0).speedDeg==0);
    CHECK(turn(3,7).speedDeg==50&&turn(3,14).speedDeg==100&&turn(3,50).speedDeg==250);
    TA::spawn(c,467);to(c,13);CHECK(c.view().rootForwardRate==1.28f);
    to(c,31);CHECK(c.view().rootForwardRate==1.35f);to(c,47);CHECK(c.view().rootForwardRate==1.f);
    c.interrupt();CHECK(c.view().rootForwardRate==1.f);
    TA::spawn(c,468);to(c,44);CHECK(c.view().rootForwardRate==1.153333f);
    TA::spawn(c,469);to(c,44);CHECK(c.view().rootForwardRate==1.153333f);
    TA::spawn(c,200);CHECK(c.view().aimRate==2);
    to(c,66);CHECK(c.view().aimRate==0&&!c.view().aimTurn);
    CHECK(c.view().requestSet==-1&&collision(c.view()).count==0);
    TA::spawn(c,295);to(c,81);
    auto vol=collision(c.view());CHECK(vol.group==1&&vol.count==1&&vol.resolved);
    CHECK(vol.caps[0].startCm==0&&vol.caps[0].endCm==250&&vol.caps[0].radiusCm==60);
    TA::spawn(c,230);to(c,84);vol=collision(c.view());
    CHECK(vol.group==2&&vol.count==2&&vol.caps[0].startCm==100&&vol.caps[0].radiusCm==120);
    CHECK(vol.caps[1].startCm==3&&vol.caps[1].endCm==250&&vol.caps[1].radiusCm==50);
    CHECK(c.hit(1)==19&&c.hit(1)==-1);
    vol=collision_set(0);
    CHECK(vol.hitStopId==7272&&vol.hitStopFrames==20&&std::fabs(vol.equivalentPauseFrames-2.04889f)<.0002f);
    CHECK(vol.caps[0].startCm==3&&vol.caps[0].endCm==240&&vol.caps[0].radiusCm==50);
    vol=collision_set(37);CHECK(vol.group==4&&vol.count==2&&vol.caps[0].endCm==300);
    CHECK(collision_set(38).count==2&&!collision_set(38).resolved);
    CHECK(!collision_set(-5).count&&!collision_set(9999).count);
    CHECK(collision_set(26).hitStopFrames==0&&collision_set(26).equivalentPauseFrames==0);
    for(int rank=0;rank<4;++rank){
        TA::spawn(c,252,rank);to(c,17);CHECK(c.view().requestSet==29+rank);
        CHECK(c.incoming()&&c.hit(44)>0&&c.view().requestSet==29+rank);
        CHECK(collision(c.view()).group==0&&c.view().partsBreakRate==1.5f&&c.view().counterPartsBonus==1.3f);
    }
    for(int source=0;source<=999;++source){
        if(source&&!last_frame(source))continue;
        for(int target=1;target<=999;++target){
            if(!last_frame(target))continue;
            const auto rule=transition(source,target,Plain,0);
            TA::spawn(c,source,1);
            TA::inspect(c,0);
            TA::transfer(c,target);
            CHECK(rule.matched&&rule.startFrame>=0&&rule.startFrame<=last_frame(target));
            CHECK(rule.safeFrames>=0&&rule.safeFrames<=rule.sourceFrames);
            CHECK(c.view().frame==rule.startFrame&&c.view().activeFrames==0);
            if(recovery(target)){
                CHECK(c.view().phase<0&&!c.view().counterWindow&&c.view().invulnerable==(rule.startFrame<74));
                CHECK(rule.safeFrames==rule.sourceFrames);
            }else CHECK(!rule.safeFrames||(!c.view().invulnerable&&c.view().phase<0));
        }
    }
    TA::spawn(c,235,3);strike(c,25,0,37,82);c.step({0,0,0,true});
    expect(c,237,6);to(c,19);fresh(c,RT|A);expect(c,249);CHECK(c.view().aura==2);
    Damage d{};wait(c,9);CHECK(!c.pop(d));c.step({});
    CHECK(c.pop(d)&&d.target==37&&d.rawMv==23&&d.phase==1);
}

void playbackAudit(bool trace=false){
    if(!trace)SECTION("Per-track speeds, neutral versus moving, all four aura ranks");
    else std::puts("clip,aura,logical_tick,source_frame,tenths,next_tenths,phase,armor,physical_ticks_30hz");
    auto c=strict();
    for(int rank=0;rank<=3;++rank){
        for(int id:{208,211,230,222,223,224,225,210,212,213,235,237,295}){
            TA::spawn(c,id,rank);
            int clock=0, first=-1;
            const int n=(id==230||id==208||id==211)?107:22;
            for(int tick=0;tick<=n;++tick){
                const int f=clock/10;
                const int rate=id==208&&f<43?13:id==211&&f<137?11:id==230&&f<94?15:10;
                auto v=c.view();
                CHECK(v.clip==id&&v.frame==f);
                CHECK(std::fabs(v.speed-rate*.1f)<.00001f);
                if(id==230){
                    CHECK(v.hyperArmor==(tick<40));
                    CHECK((v.phase>=0)==(tick>=56&&tick<67));
                }
                if(v.phase>=0&&first<0)first=tick;
                if(trace)std::printf("%d,%d,%d,%d,%d,%d,%d,%d,%d\n",id,rank,tick,f,clock%10,rate,v.phase,int(v.armor),(tick+1)/2);
                clock+=rate;
                c.step({});
            }
            if(id==208)CHECK(first==37);
            if(id==211)CHECK(first==19);
            if(id==230)CHECK(first==56);
        }
        TA::spawn(c,208,rank);
        before(c,36);c.step({B});
        expect(c,208,36);CHECK(c.view().pending);
        wait(c,17);expect(c,208,55);
        c.step({});expect(c,209);
        TA::spawn(c,208,rank);wait(c,26);expect(c,208,33);
        c.step({B});expect(c,208,35);CHECK(!c.view().pending);
        wait(c,19);expect(c,208,56);
        TA::spawn(c,230,rank);wait(c,55);expect(c,230,82);
        for(int i=0;i<8;++i)c.freeze({});
        expect(c,230,82);c.step({});expect(c,230,84);
        CHECK(c.hit(10)>0);
        wait(c,7);expect(c,230,94);c.step({});
        expect(c,rank?232:230,rank?0:95);
    }
}
void normal(){
    SECTION("Natural Y Y Y, thrust, moving fade and spirit step");
    auto c=strict();
    fresh(c,Y);expect(c,200);CHECK(c.hit(12)==-1);
    strike(c,55,24);CHECK(c.hit(13)==24&&c.view().gauge==26);
    to(c,66);CHECK(c.view().phase==-1&&c.hit(14)==-1);
    pre(c,68,Y,70,201);
    strike(c,51,18);CHECK(c.view().gauge==56);
    pre(c,52,Y,70,195);
    strike(c,34,32);CHECK(c.view().gauge==79);
    pre(c,35,Y,51,200);
    pre(c,50,B,70,211);
    pre(c,22,B,42,209);
    pre(c,18,B,38,211);
    pre(c,30,Y|B,42,220,1,0);
    strike(c,27,22);CHECK(c.view().gauge==100);
    pre(c,72,RT,72,214);
    CHECK(c.view().gauge==80);
    strike(c,31,28);pre(c,58,RT,58,212);
    CHECK(c.view().gauge==55);
    c.reset();fresh(c,B);expect(c,209);pre(c,18,Y|B,38,221,-1,0);
    c.reset();fresh(c,Y|B,0,-1);expect(c,202);
    pre(c,56,Y|B,76,209);
    c.reset();fresh(c,RT|B);expect(c,0);
    c.reset();fresh(c,RT|A);expect(c,0);
    c.reset();fresh(c,RT);expect(c,208);strike(c,47,14);CHECK(c.view().gauge==10);
    to(c,55);fresh(c,RT);expect(c,208,56);
    c.reset();fresh(c,RT|Y);expect(c,230);strike(c,84,13);
    wait(c,20);expect(c,230,107);
}

void spiritChain(){
    SECTION("Phase-2 re-press vs phase-3, frozen input, chords, hold forecast");
    {
        auto c=strict();
        for(const int f:{35,36,53,54,55,56}){
            for(int frozen:{0,1}){
                TA::spawn(c,208);
                if(frozen){TA::inspect(c,f);c.freeze({RT});c.freeze({});}
                else {TA::inspect(c,f-1);fresh(c,RT);}
                if(f<56||frozen)CHECK(c.view().pending==(f>=36));
                while(c.view().clip==208&&c.view().frame<60)c.step({});
                if(f<36)expect(c,208,60);
                else expect(c,210);
            }
        }
        for(const auto pair:{std::pair<unsigned,int>{B,226},{A,249},{Y,230}}){
            TA::spawn(c,208);TA::inspect(c,53);fresh(c,RT);
            CHECK(c.view().pending);fresh(c,RT|pair.first);CHECK(c.view().pending);
            c.step({});expect(c,pair.second);
        }
        TA::spawn(c,208);TA::inspect(c,53);wait(c,4,{RT});
        expect(c,208,57);CHECK(c.view().pending);
        c.step({});expect(c,210);
        for(int id:{200,209,251,210,212}){
            TA::spawn(c,id);TA::inspect(c,id==200?50:id==209?18:id==251?24:id==210?24:90);
            const auto v=c.holdCharge();CHECK(v.clip==(id==212?283:279));
            wait(c,v.inFrames+1,{RT});CHECK(c.view().clip==v.clip);
        }
        TA::spawn(c,210);TA::inspect(c,53);
        CHECK(!c.holdCharge().clip);fresh(c,RT);expect(c,212);
    }
    SECTION("Powered spirit I-II-III-round, real aura gain, inserted thrusts");
    auto c=strict();
    TA::resource(c,100);fresh(c,RT);
    expect(c,208);CHECK(c.view().gauge==90);
    strike(c,47,31);pre(c,56,RT,56,210);CHECK(c.view().gauge==75);
    strike(c,33,30);pre(c,54,RT,54,212);CHECK(c.view().gauge==50);
    strike(c,15,14);strike(c,32,19);strike(c,87,34);
    pre(c,110,RT,110,213);CHECK(c.view().gauge==30&&c.view().aura==0);
    strike(c,25,38);CHECK(c.view().aura==1&&c.view().auraFrames==11700);
    CHECK(c.hit(999)==38&&c.view().aura==1);
    pre(c,30,RT|A,50,249);
    TA::spawn(c,208);pre(c,36,B,56,209);pre(c,18,B,38,211);pre(c,42,RT,43,210);
    pre(c,24,B,44,211);pre(c,22,B,42,209);pre(c,38,RT,38,212);
    pre(c,90,B,110,211);pre(c,42,RT,43,213);
    TA::spawn(c,212,0,44);to(c,109);fresh(c,RT);expect(c,212,110);
    TA::spawn(c,212,3);pre(c,110,RT,110,292);CHECK(c.view().gauge==100);
    strike(c,28,42);CHECK(c.view().aura==3);
    pre(c,31,RT,36,294,0,-1);
    strike(c,39,60);
    TA::spawn(c,292,3);pre(c,24,RT,36,293,1,0);
    TA::spawn(c,213,2);strike(c,25,38);CHECK(c.view().aura==3);
    pre(c,30,RT|B,50,290);
    TA::spawn(c,213,2);to(c,29);fresh(c,RT|B);to(c,55);expect(c,213,55);

    SECTION("Directional spirit, split forward II de-duplication and red slash ring");
    for(auto d:std::vector<std::vector<int>>{{1,0,224,206},{-1,0,223,205},{0,1,222,317},{0,-1,225,207}}){
        c.reset();TA::resource(c,100);
        fresh(c,RT,float(d[0]),float(d[1]));expect(c,d[2]);
        wait(c,60);fresh(c,RT,float(d[0]),float(d[1]));expect(c,d[3],d[3]==317?10:0);
        CHECK(c.view().gauge==75);
        if(d[3]==317){
            strike(c,37,14);wait(c,10);expect(c,216,37);
            CHECK(c.view().gauge==75);
            CHECK(c.hit(100)==-1&&c.hit(101)==14);
            strike(c,42,26);
            pre(c,62,RT,62,212);CHECK(c.view().gauge==50);
        }
    }
    TA::spawn(c,0,3);fresh(c,Y,0,-1);expect(c,287);
    pre(c,32,Y,46,288);
    pre(c,42,Y,57,289);
    pre(c,66,Y,96,286,0,1);
    pre(c,32,Y,46,288);
    TA::spawn(c,0,3);fresh(c,Y);expect(c,285);
    pre(c,34,RT,34,208);
    TA::spawn(c,289,3);pre(c,28,RT|B,28,290);
    TA::spawn(c,289,3);pre(c,38,RT|B,47,290);
}

void counters(){
    SECTION("Foresight detection 24f, evade protection 45f, Iai 18f, red refund, SA and HA");
    auto c=strict();
    for(int f=0;f<=55;++f){
        TA::spawn(c,226);to(c,f);
        CHECK(c.view().invulnerable==(f<45)&&c.view().counterWindow==(f<24));
        CHECK(c.incoming()==(f<45));
        CHECK(c.view().countered==(f<24));
        CHECK(!c.view().confirmed);
        TA::spawn(c,226,0,0);to(c,f);CHECK(c.incoming()==(f<13)&&!c.view().countered);
        TA::spawn(c,252);to(c,f);CHECK(c.incoming()==(f<18));
        TA::spawn(c,290,3);to(c,f);CHECK(c.incoming()==(f<45));
        CHECK(c.view().countered==(f>=5&&f<29));
    }
    for(int level=0;level<=5;++level){
        c.options.evadeWindow=level;
        const int duration=45+2*level;
        for(int i:{226,290}){
            const int start=i==290?5:0;
            TA::spawn(c,i,i==290?3:0);to(c,start+24);
            CHECK(!c.view().counterWindow&&c.view().noHitFrames==duration-start-24);
            CHECK(c.incoming()&&!c.view().countered);
            to(c,duration-1);CHECK(c.incoming()&&!c.view().countered);
            c.step({});CHECK(!c.incoming()&&!c.view().confirmed&&!c.view().armor);
            if(i==226){strike(c,70,18);CHECK(c.view().gauge==0);}
        }
        constexpr int normal[]={13,15,17,19,22,25};
        TA::spawn(c,226,0,0);
        for(int f=0;f<normal[level];++f){
            CHECK(!c.view().counterWindow&&c.view().noHitFrames==normal[level]-f);
            CHECK(c.incoming()&&!c.view().countered);c.step({});
        }
        CHECK(!c.incoming()&&!c.view().invulnerable);
        TA::spawn(c,0);fresh(c,A);
        CHECK(c.view().dodge&&c.view().rollFrames==normal[level]&&c.view().staminaCost==0);
        for(int f=0;f<normal[level];++f){
            CHECK(c.view().noHitFrames==normal[level]-f&&c.incoming()&&!c.view().countered);
            c.freeze({});CHECK(c.view().rollFrames==normal[level]-f);
            c.step({});
        }
        CHECK(!c.incoming()&&!c.view().invulnerable);
    }
    c.options.evadeWindow=0;
    TA::spawn(c,0);fresh(c,A);c.rejectDodge();CHECK(!c.incoming()&&!c.view().dodge);
    c.options.foresightNoHitFrames=24;
    TA::spawn(c,226);to(c,24);CHECK(!c.incoming()&&!c.view().invulnerable);
    c.options.foresightNoHitFrames=-1;
    TA::spawn(c,226,0,35);CHECK(c.view().gauge==0);
    CHECK(c.incoming()&&c.view().armor&&c.view().armorFrames==60);
    to(c,23);CHECK(c.incoming()&&c.view().armorFrames==37);
    to(c,24);CHECK(c.incoming()&&!c.view().counterWindow&&c.view().armor);
    to(c,45);CHECK(!c.incoming()&&c.view().armor);
    to(c,60);CHECK(!c.view().armor);
    strike(c,70,23);
    CHECK(c.view().confirmed&&c.view().gauge==100);
    pre(c,71,RT,90,213);
    TA::spawn(c,226);CHECK(c.incoming());to(c,69);fresh(c,RT);to(c,90);
    CHECK(!c.view().confirmed&&c.view().clip==226);
    TA::spawn(c,226);strike(c,70,18);to(c,89);fresh(c,RT);expect(c,226,90);
    TA::spawn(c,226,0,0);strike(c,70,11);
    CHECK(c.view().gauge==10&&!c.view().countered&&c.hit(102)==11&&c.view().gauge==10);
    TA::spawn(c,226,0,1);strike(c,70,18);CHECK(c.view().gauge==0);
    TA::spawn(c,290,3);CHECK(c.view().auraFrames==2220);
    to(c,5);CHECK(c.incoming());strike(c,15,29);
    CHECK(!c.view().confirmed);
    strike(c,40,17);CHECK(c.view().confirmed&&c.view().auraFrames==2420);
    pre(c,50,RT,80,292);
    TA::spawn(c,290,3);pre(c,50,RT,80,214);
    TA::spawn(c,290,3);pre(c,50,B,80,211);
    TA::spawn(c,226);pre(c,25,RT|A,40,249);
    TA::spawn(c,226);to(c,46);fresh(c,RT|A);to(c,91);expect(c,226,91);
}

void iai(){
    SECTION("Iai draw, regeneration, shell confirmation both event orders, exact follow-up");
    auto c=strict();
    TA::spawn(c,249,0,0);pre(c,65,Y,75,251);
    strike(c,11,18);CHECK(c.view().regenFrames==900);
    strike(c,30,13);CHECK(c.view().regenFrames==881);
    wait(c,881);CHECK(c.view().regenFrames==0&&std::fabs(c.view().gauge-100)<.001f);
    TA::spawn(c,249);pre(c,65,Y,75,251);
    pre(c,45,RT,45,210);
    TA::spawn(c,249);to(c,63);fresh(c,RT);to(c,75);expect(c,249,75);
    to(c,129);c.step({});expect(c,250);
    fresh(c,RT|A);expect(c,250,1);
    c.step({});fresh(c,RT);expect(c,252);
    TA::spawn(c,249);wait(c,130+269);expect(c,250,126);
    c.step({});expect(c,253);CHECK(c.view().forceSheathe);
    const int physical[]={17,19,31,39}, delayed[]={55,72,86,86};
    for(int rank=0;rank<4;++rank)for(bool incomingFirst:{false,true}){
        TA::spawn(c,252,rank,0);
        to(c,17);
        if(incomingFirst)CHECK(c.incoming());
        CHECK(c.hit(771,5)==physical[rank]);
        if(!incomingFirst)CHECK(c.incoming());
        CHECK(c.view().confirmed&&c.view().aura==(rank==3?3:rank+1));
        CHECK(c.view().gauge==100);
        CHECK(c.hit(771,6)==-1&&c.hit(772,7)==physical[rank]);
        CHECK(c.view().armorFrames==120);
        Damage d{};
        wait(c,29);CHECK(!c.pop(d));
        c.step({});CHECK(c.pop(d)&&d.target==771&&d.joint==5&&d.mv==delayed[rank]&&d.clip==252);
        CHECK(!c.confirmDamage(d));
        CHECK(c.pop(d)&&d.target==772&&d.joint==7&&!c.pop(d));
        CHECK(d.partsBreakRate==1.5f&&d.counterPartsBonus==1.3f&&d.shellSet==6+d.aura);
        to(c,69);fresh(c,RT);
        expect(c,212);
    }
    TA::spawn(c,252,0,25);CHECK(c.incoming());strike(c,17,17);pre(c,70,RT,70,212);
    TA::spawn(c,252,1,25);strike(c,17,19);to(c,49);fresh(c,RT|A);to(c,70);expect(c,252,70);
    CHECK(c.view().aura==1&&!c.view().confirmed);
    c.step({});fresh(c,RT);expect(c,252,72);
    TA::spawn(c,252);CHECK(c.incoming());strike(c,17,17);
    c.interrupt();wait(c,30);Damage d{};
    CHECK(c.pop(d)&&d.target==100&&!c.pop(d));
    TA::spawn(c,252);CHECK(c.incoming());strike(c,17,17);c.reset();wait(c,60);CHECK(!c.pop(d));
}



void helm(){
    SECTION("Thrust/helm touchdown, 7x pulses, aura snapshot and charge protection");
    auto c=strict();
    for(int rank=1;rank<=3;++rank){
        TA::spawn(c,0,rank);
        fresh(c,RT|Y);expect(c,230);
        strike(c,84,19);TA::duration(c,16);
        CHECK(!c.view().rootScale);to(c,94);CHECK(c.view().auraFrames==9);
        c.step({});expect(c,232);CHECK(c.view().rootScale==1&&c.view().auraFrames==8);
        to(c,46);c.step({});expect(c,233);
        CHECK(c.view().aura==rank&&c.view().auraFrames==1);
        pre(c,4,Y,35,235,0,1);
        to(c,24);CHECK(c.hit(1)==-1);
        strike(c,25,0,1,11);CHECK(c.hit(2,12)==0&&c.view().aimTurn);
        to(c,29);
        fresh(c,0,0,-1);
        CHECK(c.view().aimTurn&&c.view().directionZ==-1);
        fresh(c,0,0,1);
        CHECK(!c.view().aimTurn&&c.view().directionZ==-1);
        c.step({0,0,0,true});expect(c,237,6);
        CHECK(c.view().activeFrames==0&&c.hit(1,1)==0);
        to(c,20);CHECK(c.view().aura==rank);
        c.step({});CHECK(c.view().aura==rank-1);
        if(rank==3)CHECK(c.view().gauge==0);
        Damage d{};int count=0;
        constexpr int nominal[]={0,15,20,23};
        for(int f=16;f<=50;f++){
            c.step({});
            while(c.pop(d)){
                CHECK(d.clip==237&&d.aura==rank&&d.mv==nominal[rank]);
                CHECK(d.phase==count+1&&f==24+3*(d.phase-1));
                CHECK(d.partsBreakRate==(rank<=2&&d.phase<7?.9f:1.f));
                CHECK(d.shellSet==2*rank-int(d.phase<7));
                CHECK(d.target==Token(count==1?2:1)&&d.joint==std::uint32_t(count==0?11:count==1?12:1));
                auto forged=d;++forged.target;
                CHECK(!c.confirmDamage(forged));
                CHECK(c.confirmDamage(d));
                CHECK(!c.confirmDamage(d));
                ++count;
            }
        }
        CHECK(count==7);
        if(rank==3)CHECK(c.view().gauge==7);
    }
    SECTION("Thrust contact gate, PHASE_2 at F94 and late entries");
    for(int frame=84;frame<98;++frame){
        TA::spawn(c,230,3);TA::inspect(c,frame);CHECK(c.view().rootScale==1&&c.hit(1)==19);
        int sub=0;
        for(int n=frame;n<94;n+=sub/10,sub%=10){
            CHECK(c.view().rootScale==0&&c.hit(1)==-1&&c.view().frame==n);
            c.step({});sub+=15;
        }
        c.step({});expect(c,232);CHECK(c.view().rootScale==1);
    }
    c.options.thrustExitMinFrame=0;
    TA::spawn(c,230,3);strike(c,84,19);c.step({});expect(c,232);c.options.thrustExitMinFrame=94;
    TA::spawn(c,230,3);strike(c,84,19);c.interrupt();wait(c,10);expect(c,0);CHECK(c.view().aura==3);
    SECTION("Pulse delivery commits gauge once, rejects stale contacts and does not credit failed strikes");
    TA::spawn(c,237,3);TA::landHook(c,23);TA::landHook(c,24);
    wait(c,24);Damage missing{},second{};
    CHECK(c.pop(missing)&&missing.target==23);wait(c,3);
    CHECK(c.pop(second)&&second.target==24&&!c.confirmDamage(missing));
    CHECK(c.view().gauge==0&&c.confirmDamage(second)&&c.view().gauge==1);
    wait(c,3);CHECK(c.pop(second)&&second.target==24&&!c.pop(missing));
    CHECK(c.view().gauge==1&&!c.confirmDamage(second));
    wait(c,3);CHECK(c.pop(missing));c.reset();CHECK(!c.confirmDamage(missing));
    TA::spawn(c,230,3);TA::duration(c,1);wait(c,57);
    CHECK(c.view().aura==2);expect(c,230,85);
    TA::spawn(c,233,3);pre(c,2,A,35,0);CHECK(c.view().forceSheathe&&c.view().aura==3);
    TA::spawn(c,233,3);wait(c,92);expect(c,234);fresh(c,RT);expect(c,235);
    wait(c,75);expect(c,236);c.step({0,0,0,true});expect(c,237);
    wait(c,50);Damage empty{};CHECK(!c.pop(empty));
    TA::spawn(c,233,2);c.options.virtualFlight=true;wait(c,87);expect(c,237,0);c.options.virtualFlight=false;
    TA::spawn(c,233,2);wait(c,50);c.step({0,0,0,true});expect(c,237);
    TA::spawn(c,233,2);wait(c,92);c.step({0,0,0,true});expect(c,237);
    TA::spawn(c,237,3);TA::landHook(c,52);pre(c,5,RT|A,20,249);wait(c,30);
    int shots=0;while(c.pop(empty)){CHECK(empty.target==52);++shots;}CHECK(shots==7);
    TA::spawn(c,237,3);TA::landHook(c,53);to(c,16);c.interrupt();wait(c,60);CHECK(!c.pop(empty));

    SECTION("Automatic discharge waits for the real sheath link and preserves landed pulses");
    for(int i:{232,233,234,235,236}){
        TA::spawn(c,i,3);CHECK(!c.dischargeReady());
    }
    for(int rank=1;rank<=3;++rank)for(bool trigger:{false,true}){
        TA::spawn(c,237,rank);TA::landHook(c,72);
        for(int k=0;k<20;++k){CHECK(!c.dischargeReady());c.step({});}
        CHECK(c.view().frame==20&&c.dischargeReady());
        int cuts=0;
        for(int k=0;k<60;++k){
            c.hostStep(0,0,trigger);
            while(c.pop(empty)){
                CHECK(trigger&&empty.clip==237&&empty.phase==cuts+1&&empty.aura==rank);
                CHECK(empty.target==72&&c.confirmDamage(empty)&&!c.confirmDamage(empty));++cuts;
            }
        }
        CHECK(cuts==(trigger?7:0)&&c.view().aura==rank-1);
        CHECK(c.afterZanshin(RT|A));expect(c,250);
    }
    SECTION("Spirit helm landing: RT+B F60 -> F80, real hits determine counter resource");
    for(const bool hooked:{false,true}){
        TA::spawn(c,237,3);
        if(hooked)TA::landHook(c,54);
        int accepted=0;
        for(int f=1;f<60;++f){
            c.step({});
            Damage p{};while(c.pop(p)){
                CHECK(p.clip==237&&p.target==54&&c.confirmDamage(p));++accepted;
            }
        }
        CHECK(accepted==(hooked?7:0)&&c.view().aura==2&&c.view().gauge==float(accepted));
        pre(c,60,RT|B,80,226);CHECK(c.view().counterWindow==hooked);
        CHECK(c.incoming()&&c.view().countered==hooked);
    }
    SECTION("Red landing, immediate pre-input at F6, F25 release, 12 hit target leases");
    TA::spawn(c,235,3);
    strike(c,25,0,1,17);
    c.step({RT,0,0,true});expect(c,237,6);
    to(c,24);CHECK(c.view().aura==2);
    c.step({});expect(c,295);
    to(c,8);CHECK(c.view().aura==2);c.step({});CHECK(c.view().aura==2);
    CHECK(!c.collect(2));
    strike(c,23,5,2,22);CHECK(c.view().releaseQuery&&c.collect(3,99));
    CHECK(!c.collect(3,21)&&!c.collect(2,22));
    CHECK(c.collect(2,22,true)&&c.releaseAnchor()==2&&!c.collect(3,21));
    strike(c,37,5,2,22);CHECK(c.collect(2,23,true)&&!c.collect(4,7,true));
    int helmShots=0;
    while(c.pop(empty)){CHECK(empty.clip==237&&empty.target==1);++helmShots;}CHECK(helmShots==7);
    to(c,80);CHECK(!c.pop(empty));
    int count[4]={},sum[4]={};int frames[12]={};
    for(int f=81;f<=116;++f){
        c.step({});
        CHECK(c.view().aura==(f<89?2:1));
        if(f==81){
            CHECK(c.view().phase==2);
            CHECK(c.hit(2,22)==5);
        }
        while(c.pop(empty)){
            const auto& d=empty;
            CHECK(d.clip==295&&d.target>=2&&d.target<=3);
            int k=int(d.target);
            CHECK(d.phase==3+count[k]);
            CHECK(d.shellSet==12+count[k]%4&&d.partsBreakRate==(count[k]%4==3?3.f:1.5f));
            constexpr int order[]={10,15,22,35};
            CHECK(d.rawMv==order[count[k]%4]&&f==81+count[k]*3);
            frames[count[k]]=f;
            CHECK(d.joint==std::uint32_t(k==1?17:k==2?22:99));
            CHECK(c.confirmDamage(d)&&k==2);
            CHECK(c.view().gauge==float(count[k]>=9?100:(count[k]+1)*10));
            sum[k]+=d.mv;
            ++count[k];
        }
    }
    CHECK(count[1]==0);
    CHECK(count[2]==12&&sum[2]==246&&count[3]==0);
    CHECK(frames[0]==81&&frames[1]==84&&frames[11]==114);
    TA::spawn(c,237,3);fresh(c,RT);to(c,26);expect(c,237,26);
    TA::spawn(c,295,2);strike(c,23,5);to(c,79);c.interrupt();CHECK(c.view().aura==1);
    wait(c,70);CHECK(c.view().aura==1&&!c.pop(empty));
    TA::spawn(c,295,2);strike(c,23,5);to(c,116);CHECK(!c.pop(empty)&&c.view().aura==1);
    TA::spawn(c,237,2);fresh(c,RT);to(c,26);expect(c,237,26);
    TA::spawn(c,295,2);to(c,100);CHECK(!c.pop(empty));
    SECTION("Release replacement, late contact, spatial miss and deferred awards");
    TA::spawn(c,295,2);to(c,81);CHECK(c.collect(11));to(c,120);CHECK(!c.pop(empty));
    TA::spawn(c,295,2,0);to(c,23);CHECK(c.collect(11,12,true));to(c,37);
    CHECK(c.collect(22,23,false,true)&&c.releaseAnchor()==22);
    to(c,81);Damage early{},later{};CHECK(c.pop(early)&&early.target==22&&!c.pop(empty));
    to(c,84);CHECK(c.pop(later)&&later.target==22);CHECK(c.view().gauge==0);
    CHECK(c.confirmDamage(later)&&!c.confirmDamage(later));CHECK(c.view().gauge==10);
    CHECK(c.confirmDamage(early)&&c.view().gauge==20);
    to(c,87);CHECK(c.pop(later));c.interrupt();CHECK(!c.confirmDamage(later));

}

void flight(bool trace=false){
    if(!trace)SECTION("Ballistic flight, no-button descent, early plunge, airborne sheath and ground contact");
    else std::puts("mode,tick,clip,frame,vertical_m,velocity_mps,forward_delta_m,total_m,phase,aura,force_sheathe");
    auto c=strict();
    c.options.virtualFlight=true;
    for(int mode=0;mode<6;++mode){
        const bool attack=mode<3;
        const bool plunge=mode==1||mode==2;
        const bool cancel=mode>=3;
        const int touchdown=plunge?68:87;
        const int launch=plunge?60:86;
        TA::spawn(c,0,3);
        fresh(c,RT|Y);strike(c,84,19);to(c,94);
        c.step({});expect(c,232);
        float prev=0,forward=0;
        int registered=0;
        for(int n=-47;n<=touchdown;++n){
            const auto v=c.view();
            forward+=v.forwardDeltaMeters;
            CHECK(v.verticalMeters>=0&&v.verticalMeters<6.83f&&v.forwardDeltaMeters>=0);
            CHECK(v.aura==3);
            if(trace)std::printf("%d,%d,%d,%d,%.6f,%.6f,%.6f,%.6f,%d,%d,%d\n",mode,n,v.clip,v.frame,
                v.verticalMeters,v.verticalVelocity,v.forwardDeltaMeters,forward,v.phase,v.aura,int(v.forceSheathe));
            if(n<0){
                expect(c,232,n+47);CHECK(v.verticalMeters>=prev&&forward==0);
            }else if(n==0){
                expect(c,233);CHECK(v.verticalMeters==prev&&std::fabs(v.verticalVelocity-10.5f)<.0001f);
            }else if(n<touchdown){
                if(n<=launch){
                    const double t=n*1.3/60;
                    CHECK(std::fabs(v.verticalMeters-(2.41236+t*(10.5-6.25*t)))<.0002);
                    CHECK(std::fabs(v.verticalVelocity-(10.5-12.5*t))<.0002);
                    CHECK(forward==0&&v.airWorldX==0&&v.airWorldZ==0);
                }else{
                    const double t=(n-launch)*1.5/60;
                    const double air=launch*1.3/60.;
                    CHECK(std::fabs(v.verticalMeters-(2.41236+air*(10.5-6.25*air)-t*(30+6*t)))<.0002);
                    CHECK(std::fabs(v.verticalVelocity-(-30-12*t))<.0002);
                    CHECK(v.forwardDeltaMeters==0);
                }
                if(n==35&&plunge)expect(c,235);
                if(n==49&&mode==0)expect(c,233,49);
                if(n==78&&mode==0)expect(c,233,78);
                if(n==35&&mode==3)CHECK(v.variant==AirSheathe);
                if(v.phase>=0){
                    CHECK(v.clip==235&&v.frame>=25&&attack);
                    if(c.hit(73,7)==0)++registered;
                }
                if(n==38){
                    c.freeze({});CHECK(c.view().forwardDeltaMeters==0);
                    CHECK(c.view().verticalMeters==v.verticalMeters&&c.view().frame==v.frame);
                }
            }else{
                expect(c,cancel?0:237,plunge?6:0);
                CHECK(v.forceSheathe==cancel&&v.verticalMeters==0&&v.verticalVelocity==0);
                CHECK(registered==int(plunge));
                if(!mode){strike(c,3,0,73,7);++registered;}
                CHECK(registered==int(attack));
                break;
            }
            prev=v.verticalMeters;
            unsigned key=0;
            if(n==3&&plunge)key=mode==1?Y:RT;
            if(n==3&&mode==3)key=A;
            if(n==51&&mode==4)key=RB;
            if(n==70&&mode==5)key=X;
            fresh(c,key);
            if(n==3&&key)CHECK(c.view().pending);
        }
        wait(c,44);CHECK(c.view().aura==(attack?2:3));
        Damage d{};int hits=0;
        while(c.pop(d)){CHECK(d.target==73&&d.joint==7&&d.rawMv==23);++hits;}
        CHECK(hits==(attack?7:0));
    }
    if(!trace)SECTION("GU stick steering, neutral no drift, inertial turn, 235 F26 horizontal lock");
    TA::spawn(c,233,3);
    wait(c,5,{0,0,.38f});CHECK(c.view().forwardDeltaMeters==0);
    float expected=0;
    for(int n=0;n<30;++n){
        c.step({0,0,1});
        expected+=(2.f-expected)*.3f;
        CHECK(std::fabs(c.view().forwardDeltaMeters-expected*1.3f/60.f)<.00001f);
        CHECK(c.view().lateralDeltaMeters==0);
    }
    fresh(c,Y,0,1);expect(c,235);
    constexpr float right=1.57079632679f;
    Input face{};face.yaw=right;face.x=1;
    for(int n=1;n<26;++n){
        c.step(face);
        const auto v=c.view();CHECK(v.frame==n);
        CHECK(std::fabs(v.airWorldX)<.00001f&&v.airWorldZ>.043f);
        CHECK(std::fabs(v.forwardDeltaMeters)<.00001f&&v.lateralDeltaMeters<-.043f);
    }
    c.step(face);expect(c,235,26);CHECK(c.view().airWorldX==0&&c.view().airWorldZ==0);
    TA::spawn(c,233,3);fresh(c,0,1,0);
    CHECK(std::fabs(c.view().airWorldX+.013f)<.00001f&&c.view().airWorldZ==0);
    c.freeze({});CHECK(c.view().airWorldX==0);
    c.step({});CHECK(std::fabs(c.view().airWorldX+.0091f)<.00001f);
    TA::spawn(c,233,3);c.options.steerFromStick=false;
    wait(c,30);CHECK(std::fabs(c.view().forwardDeltaMeters-2.f*1.3f/60)<.00001f);
    c.options.steerFromStick=true;
    c.options.autoDrop=false;
    TA::spawn(c,233,3);wait(c,87);expect(c,0);
    CHECK(c.view().forceSheathe&&c.view().aura==3);
    c.options.autoDrop=true;
    TA::spawn(c,233,3);wait(c,87);expect(c,237);
    c.options.autoDrop=false;c.options.climbMeters=15;
    TA::spawn(c,233,3);wait(c,92);expect(c,234);
    c.options.autoDrop=true;
    c.step({0,0,0,true});expect(c,237);
    TA::spawn(c,233,3);wait(c,39);c.interrupt();expect(c,0);
    CHECK(c.view().verticalMeters==0&&c.view().verticalVelocity==0&&c.view().forwardDeltaMeters==0);
}

void chords(){
    SECTION("Default real key arbitration, both orders 1-4F, no rollover from stale keys");
    Combat c{};
    c.options.ascendance=false;
    for(const auto b:{A,B,Y})for(const auto lead:{RT,b})for(int lag=1;lag<=4;++lag){
        TA::spawn(c,200,2);
        to(c,70);fresh(c,lead);
        wait(c,lag-1,{unsigned(lead)});
        fresh(c,RT|b);
        expect(c,b==A?249:b==B?226:230);
        CHECK(!c.view().dodge);
        const int n=c.view().epoch;
        wait(c,12,{unsigned(RT|b)});
        CHECK(c.view().epoch==n&&!c.view().dodge);
    }
    TA::spawn(c,210);to(c,23);
    fresh(c,A);fresh(c,A|RT);
    to(c,43);c.step({});expect(c,249);
    TA::spawn(c,200);to(c,70);fresh(c,A);fresh(c,0);
    CHECK(c.view().dodge&&c.view().clip==0);
    fresh(c,RT);CHECK(!c.view().dodge);fresh(c,0);expect(c,208);
    TA::spawn(c,200);to(c,69);fresh(c,RT|B|Y);c.step({});expect(c,200,71);
    TA::spawn(c,200);to(c,49);fresh(c,RT|A);fresh(c,RT|A|B);to(c,70);expect(c,200,70);
    TA::spawn(c,249);wait(c,65,{RT|A});fresh(c,0);fresh(c,RT|A);to(c,100);expect(c,249,100);
    TA::spawn(c,212);to(c,49);fresh(c,A);CHECK(!c.view().dodge);wait(c,4,{A});CHECK(c.view().dodge);
    TA::spawn(c,200);to(c,49);fresh(c,Y);c.step({});wait(c,19);expect(c,201);
    TA::spawn(c,200);to(c,49);fresh(c,RT|A);wait(c,20);expect(c,249);
    TA::spawn(c,200);to(c,69);fresh(c,RT|A);expect(c,249);
    TA::spawn(c,200);to(c,70);c.sync(RT|A);fresh(c,RT|A);expect(c,200,71);
    c.step({});fresh(c,RT|A);expect(c,249);

    SECTION("Hitstop edges, pause and active-frame timing");
    TA::spawn(c,212);to(c,54);
    c.freeze({RT|A});c.freeze({});expect(c,212,54);
    c.step({});expect(c,249);
    TA::spawn(c,212);to(c,35);
    c.freeze({RT|A});c.freeze({});expect(c,212,35);
    wait(c,15);expect(c,249);
    TA::spawn(c,252);wait(c,17);CHECK(c.incoming());
    strike(c,17,17);
    for(int n=0;n<100;++n)c.freeze({});
    CHECK(c.view().frame==17&&c.view().armorFrames==120&&c.view().invulnerable);
    Damage d{};CHECK(!c.pop(d));wait(c,30);CHECK(c.pop(d)&&d.rawMv==55);
    TA::spawn(c,249);to(c,65);c.freeze({RT});c.freeze({});wait(c,10);expect(c,252);
    TA::spawn(c,0);c.freeze({RT});wait(c,35,{RT});CHECK(c.view().clip==208);
    c.step({RT});expect(c,279);
    TA::spawn(c,235,3);to(c,26);c.freeze({0,0,0,true});c.freeze({});c.step({});expect(c,237,6);
    c.options.ascendance=true;
    c.options.boostEnabled=true;
    TA::spawn(c,0);TA::meter(c);c.freeze({Boost});c.freeze({});
    CHECK(c.view().pending&&!c.view().boosted);
    c.step({});CHECK(c.view().boosted&&c.view().boostEvent==1);
    TA::spawn(c,0);TA::meter(c);c.freeze({Y|B|RB});c.freeze({});
    c.step({});expect(c,249);CHECK(c.view().variant==RadianceHold);
    TA::spawn(c,0);TA::meter(c);c.freeze({LS|RS});c.sync(0);
    c.step({});CHECK(!c.view().boosted&&!c.view().pending);
}

void charging(){
    SECTION("Held RT charge, charge tiers, preservation, directions and cancel boundaries");
    Combat c{};
    c.options.ascendance=false;
    wait(c,35,{RT});CHECK(c.view().clip==208);
    fresh(c,RT);expect(c,279);CHECK(c.view().charge==2&&c.view().gauge==0);
    for(int t=1;t<=300;++t){
        c.step({RT});
        const int f=t<=30?t:30+(t-30)*11/10;
        if(t<=210)expect(c,279,f);else expect(c,281,t-211);
        CHECK(c.view().charge==(t<90?2:t<161?3:4));
        CHECK(c.view().chargeReady==(t>=161));
        CHECK(std::fabs(c.view().speed-(t>=30&&t<210?1.1f:1.f))<.00001f);
        CHECK(std::fabs(c.view().gauge-t/6.f)<.001f);
    }
    c.step({});expect(c,213);CHECK(std::fabs(c.view().gauge-(301/6.f-20))<.001f);
    for(int tail=-1;tail<=51;++tail){
        TA::spawn(c,0,0,0);wait(c,36+161+tail,{RT});
        CHECK(c.view().chargeReady==(tail>=0));
        c.step({});expect(c,213);
    }
    TA::spawn(c,0,0,0);wait(c,36+161,{RT});c.step({RT,1,0});expect(c,277);
    c.step({RT});expect(c,281);CHECK(c.view().chargeReady);
    TA::spawn(c,0,0,0);wait(c,36+20,{RT});c.step({RT,1,0});expect(c,277);
    c.step({RT});expect(c,281);CHECK(!c.view().chargeReady);
    wait(c,67,{RT});CHECK(c.view().charge==2);c.step({RT});CHECK(c.view().charge==3);
    wait(c,71,{RT});CHECK(c.view().chargeReady);
    TA::spawn(c,0,0,100);wait(c,36,{RT});expect(c,279);
    wait(c,31,{RT,1,0});CHECK(c.view().clip==277);
    wait(c,24,{RT,0,-1});CHECK(c.view().clip==278&&c.view().charge==2);
    fresh(c,0,1,0);expect(c,206);
    TA::spawn(c,0,0,100);wait(c,36,{RT});wait(c,5,{RT});fresh(c,RT|A);
    to(c,19,{RT|A});fresh(c,RT|A);expect(c,249);
    TA::spawn(c,0,0,100);wait(c,36,{RT});wait(c,49,{RT});fresh(c,RT|A);
    CHECK(c.view().clip==279);
    TA::spawn(c,0,0,100);wait(c,36,{RT});c.step({});wait(c,29);expect(c,210);
    SECTION("Stationary charge F0..19 pre, F20..49 live, F50 close; walk and full-hold gates");
    for(int f:{0,1,8,12,18,19,20,21,30,38,47,48,49,50,51,159}){
        const auto counter=window(279,f,Track::Counter);
        const auto sheath=window(279,f,Track::Sheath);
        CHECK(counter.pre==(f<50)&&counter.execute==(f>=20&&f<50));
        CHECK(counter.pre==sheath.pre&&counter.execute==sheath.execute);
    }
    for(int press:{8,12,20,30,38,47,48,49,150}){
        TA::spawn(c,0,0,0);wait(c,36,{RT});wait(c,press-1,{RT});
        c.step({RT|B});
        if(press<20){CHECK(c.view().pending);wait(c,20-press,{RT});}
        if(press<49){expect(c,226);CHECK(c.view().counterWindow&&c.view().staminaCost==50);}
        else CHECK(c.view().clip==279&&!c.view().pending);
    }
    for(int i=275;i<=278;++i){
        CHECK(window(i,0,Track::Counter).execute&&window(i,last_frame(i),Track::Sheath).execute);
    }
    CHECK(!window(281,0,Track::Counter).execute&&!window(281,0,Track::Sheath).execute);
    SECTION("Dry charge 50%, forward split carry, paid and unpaid threshold, red release HA and damage rate");
    for(int g:{0,9,10,11,14,15,16}){
        TA::spawn(c,0,0,float(g));wait(c,36,{RT});c.step({});wait(c,29);expect(c,210);
        CHECK(c.view().powered==(g>=10));
        CHECK(c.view().attackRate==(g>=10?1.f:.5f));
        CHECK(std::fabs(c.view().gauge-float(g<10?g+5:g-10))<.001f);
        strike(c,33,g>=10?30:15);
        CHECK(c.view().rawMv==30&&!c.view().armor&&c.view().damageTakenRate==1.f);
    }
    TA::spawn(c,0,0,0);wait(c,36,{RT});wait(c,29,{});c.step({0,0,1});expect(c,317,10);
    strike(c,37,7);wait(c,10);expect(c,216,37);
    CHECK(c.hit(100)==-1&&c.view().attackRate==.5f);
    strike(c,42,13);TA::transfer(c,200);CHECK(c.view().attackRate==1.f);
    TA::spawn(c,208,0,0);strike(c,47,14);CHECK(c.view().attackRate==1.f);
    for(int hold:{0,48,96,174}){
        TA::spawn(c,0,3);wait(c,36+hold,{RT});CHECK(!c.view().armor);
        c.step({});if(!hold)wait(c,29);
        expect(c,hold==174?292:hold==96?212:210);
        for(int frame=0;frame<=31;++frame){
            CHECK(c.view().armor==(frame<30)&&!c.incoming());
            CHECK(c.view().armorFrames==(frame<30?30-frame:0));
            CHECK(c.view().damageTakenRate==(frame<30?.3f:1.f));
            c.freeze({});CHECK(c.view().damageTakenRate==(frame<30?.3f:1.f));
            c.step({});
        }
    }
    TA::spawn(c,0,3);wait(c,36,{RT});wait(c,30);c.interrupt();
    CHECK(!c.view().armor&&c.view().damageTakenRate==1.f);
    TA::spawn(c,208);to(c,18);wait(c,38,{RT});CHECK(c.view().clip==279&&c.view().charge==2);
    TA::spawn(c,210);to(c,16);wait(c,38,{RT});CHECK(c.view().clip==279&&c.view().charge==3);
    CHECK(c.view().frame>=25&&c.view().speed==1.3f);
    while(c.view().frame<30)c.step({RT});
    CHECK(std::fabs(c.view().speed-1.43f)<.00001f);c.step({});expect(c,212);
    SECTION("No-hit timer resets on contact and drains one step every 300 unfrozen ticks");
    TA::spawn(c,0,0,17);wait(c,299);CHECK(c.view().gauge==17);
    c.freeze({});CHECK(c.view().gauge==17);c.step({});CHECK(c.view().gauge==12);
    wait(c,299);CHECK(c.view().gauge==12);c.step({});CHECK(c.view().gauge==7);
    wait(c,600);CHECK(c.view().gauge==0);
    TA::spawn(c,0,0,90);wait(c,240);TA::transfer(c,208);strike(c,47,31);
    const float rest=c.view().gauge;
    wait(c,299);CHECK(c.view().gauge==rest);c.step({});CHECK(c.view().gauge==rest-5);
    SECTION("Full draw from Kijin III has its own entry and twenty-one frame cancels");
    for(int f:{0,1,19,20,21,22,70}){
        CHECK(window(283,f,Track::Counter).execute==(f<21));
        CHECK(window(283,f,Track::Sheath).execute==(f<21));
        CHECK(window(283,f,Track::Spirit).execute);
    }
    TA::spawn(c,212);to(c,73);wait(c,37,{RT});CHECK(c.view().clip==283&&c.view().charge==4);
    c.step({});expect(c,213);
    TA::spawn(c,212);to(c,89);fresh(c,B);wait(c,20);expect(c,211);
    wait(c,42,{RT});CHECK(c.view().clip==283&&c.view().charge==4);
    to(c,70,{RT});c.step({RT});expect(c,281);
}

void passiveHost(){
    SECTION("Native takeover, confirmed Iai, invalidated helm/release, roll, aura and held edges");
    auto c=strict();c.options.ascendance=true;
    TA::spawn(c,252);CHECK(c.incoming());strike(c,17,17);
    Damage d{};
    for(int f=1;f<=30;++f){
        c.hostStep(RT|A);expect(c,0);
        CHECK(!c.view().pending&&!c.view().armor&&!c.view().invulnerable);
        const bool done=c.pop(d);
        CHECK(done==(f==30));
        if(done)CHECK(d.clip==252&&d.target==100&&d.mv==55);
    }
    c.step({RT|A});expect(c,0);
    TA::spawn(c,237,3);TA::landHook(c,22);to(c,16);
    for(int f=0;f<60;++f){c.hostStep(RT);CHECK(!c.pop(d));}
    CHECK(c.view().aura==2&&c.view().gauge==0);
    TA::spawn(c,295,2);strike(c,23,5);to(c,80);
    for(int f=0;f<60;++f){c.hostStep(Y);CHECK(!c.pop(d));}
    CHECK(c.view().aura==1);
    c.step({Y});expect(c,0);
    TA::spawn(c,200);to(c,50);c.freeze({RT|A});CHECK(c.view().pending);
    c.hostStep(RT|A);CHECK(!c.view().pending);wait(c,75,{RT|A});expect(c,0);
    c.options.wakeSheath=true;c.options.boostEnabled=true;
    TA::spawn(c,0,3);TA::duration(c,2);TA::boost(c,3);
    c.hostStep(0);CHECK(c.view().aura==3&&c.view().boostFrames==2);
    c.hostStep(0);CHECK(c.view().aura==2&&c.view().boostFrames==1);
    c.hostStep(0);CHECK(c.view().auraFrames==8099&&!c.view().boosted);
    TA::spawn(c,251,0,0);strike(c,11,18);
    for(int n=0;n<450;++n)c.hostStep(0);
    CHECK(std::fabs(c.view().gauge-50)<.001f&&c.view().regenFrames==450);
    TA::spawn(c,0);fresh(c,A);CHECK(c.view().rollFrames==13);
    for(int f=1;f<=13;++f){
        c.hostStep(A);CHECK(!c.view().dodge&&c.view().rollFrames==13-f);
        CHECK(c.incoming()==(f<13)&&!c.view().countered);
    }
    c.step({A});CHECK(!c.view().dodge);
    c.options.staminaRecoveryDelay=2;
    TA::spawn(c,226);c.hostStep(RT|B);CHECK(c.view().staminaLocked&&c.view().staminaCost==0);
    c.hostStep(RT|B);CHECK(c.view().staminaLocked);
    c.hostStep(RT|B);CHECK(!c.view().staminaLocked);
    c.step({RT|A,0,0,false,true});CHECK(c.wakeRequested());
    c.hostStep(RT|A);CHECK(!c.wakeRequested()&&!c.view().pending);
    c.step({RT|A});expect(c,0);
}
void stamina(){
    SECTION("Source stamina per logical tick, frozen edges, depletion, and optional recovery delay");
    auto c=strict();
    for(int i:{226,290}){
        TA::spawn(c,i,i==290?3:0);
        CHECK(c.view().staminaCost==50&&c.view().staminaLocked);
        c.freeze({});CHECK(c.view().staminaCost==0&&c.view().staminaLocked);
        c.step({});CHECK(!c.view().staminaCost&&!c.view().staminaLocked);
    }
    for(int delay:{0,1,15}){
        c.options.staminaRecoveryDelay=delay;
        TA::spawn(c,0,0,100);
        wait(c,35,{RT});CHECK(c.view().staminaCost==0&&!c.view().staminaLocked);
        float total=0;
        for(int t=0;t<180;++t){
            c.step({RT});
            CHECK(c.view().staminaCost==5.f/60.f&&c.view().staminaLocked);
            total+=c.view().staminaCost;
            c.freeze({RT});CHECK(c.view().staminaCost==0&&c.view().staminaLocked);
        }
        CHECK(std::fabs(total-15.f)<.0001f);
        c.step({});expect(c,213);
        for(int k=0;k<=delay;++k){
            CHECK(!c.view().staminaCost&&c.view().staminaLocked==(k<delay));c.step({});
        }
    }
    c.options.staminaRecoveryDelay=0;
    TA::spawn(c,0);wait(c,96,{RT});Input empty{RT};empty.exhausted=true;
    c.step(empty);expect(c,210);CHECK(!c.view().staminaCost&&!c.view().staminaLocked);
}
void passives(){
    SECTION("Quick Sheathe, Power Prolonger, Constitution and Marathon Runner, all levels and bounds");
    auto c=strict();
    constexpr int rates[]={10,11,12,14};
    constexpr float burn[]={5.f,4.25f,3.5f,2.5f};
    for(int level:{-1,0,1,2,3,4,5,6}){
        c.options.quickSheathe=c.options.powerProlonger=level;
        c.options.constitution=c.options.marathonRunner=level;
        const int idx=level<0?0:level>3?3:level;
        const int rate=rates[idx], open=(750+rate-1)/rate;
        for(int clip:{2,3,249}){
            TA::spawn(c,clip);wait(c,10);expect(c,clip,rate);
            CHECK(c.view().speed==rate/10.f);
        }
        TA::spawn(c,249);
        wait(c,open-1);CHECK(c.view().frame<75);
        c.step({});CHECK(c.view().frame>=75);
        while(c.view().clip==249)c.step({});
        expect(c,250);wait(c,269);expect(c,250,126);c.step({});expect(c,253);
        c.options.ascendance=true;
        TA::spawn(c,249,0,100,BlueSheath);
        wait(c,open-3);fresh(c,RT);CHECK(c.view().pending);
        wait(c,2);expect(c,252);CHECK(c.view().variant==BlueIai);
        TA::spawn(c,249,0,100,ReturnBlue);wait(c,23);
        CHECK(!c.view().blue);c.step({});expect(c,249,75);CHECK(c.view().blue);
        c.options.ascendance=false;
        TA::spawn(c,213,2);strike(c,25,38);
        CHECK(c.view().aura==3&&c.view().auraMaxFrames==270*rate);
        CHECK(c.view().auraFrames==270*rate&&c.view().auraHoldFrames==30*rate);
        wait(c,300*rate-1);CHECK(c.view().aura==3&&c.view().auraFrames==1);
        c.step({});CHECK(c.view().aura==2&&c.view().auraMaxFrames==810*rate);
        wait(c,810*rate);CHECK(c.view().aura==1&&c.view().auraMaxFrames==1170*rate);
        wait(c,1170*rate);CHECK(c.view().aura==0&&!c.view().auraMaxFrames);
        for(int i:{226,290}){
            TA::spawn(c,i,i==290?3:0);
            CHECK(c.view().staminaCost==50-5*(level<0?0:level>5?5:level));
        }
        TA::spawn(c,0);wait(c,35,{RT});
        float total=0;
        for(int n=0;n<60;++n){c.step({RT});total+=c.view().staminaCost;}
        CHECK(std::fabs(total-burn[idx])<.00002f);
    }
    constexpr float expectedDistance[]={1.f,1.1f,1.25f,1.4f};
    for(int level=0;level<4;++level){
        c.options.evadeExtender=level;
        TA::spawn(c,226);
        const int radius=c.view().noHitFrames;
        for(int f=0;f<=82;++f){
            CHECK(c.view().rootScale==(f<=80?expectedDistance[level]:1.f));
            CHECK(c.view().noHitFrames==(f<radius?radius-f:0));c.step({});
        }
        TA::spawn(c,290,3);
        for(int f=0;f<=82;++f){CHECK(c.view().rootScale==1.f);c.step({});}
        TA::spawn(c,0);fresh(c,A);
        CHECK(c.view().dodge&&c.view().rollDistanceRate==expectedDistance[level]);
    }
    c.options.redFrames=0x7fffffff;
    TA::spawn(c,0,3);CHECK(c.view().auraMaxFrames==1503238552);
}
void focusJump(){
    SECTION("Focus strike real wound gate, per-part tracking and landing continuity");
    auto c=strict();
    fresh(c,LT|RB);expect(c,460);
    to(c,34);CHECK(c.hit(21,3)==26);to(c,60);expect(c,460,60);CHECK(c.view().aura==0);
    c.reset();fresh(c,LT|RB,-1,0);expect(c,461);
    to(c,34);CHECK(c.hit(21,3,true)==26&&c.view().woundConfirmed);
    CHECK(c.hit(21,3,true)==-1);
    wait(c,16);expect(c,466);
    strike(c,8,10);CHECK(c.view().aura==1);
    to(c,83);fresh(c,0,1,0);expect(c,469);
    strike(c,10,40);strike(c,33,40);pre(c,60,RT,60,212);
    c.reset();fresh(c,LT|RB,1,0);expect(c,462);
    to(c,34);CHECK(c.hit(21,3,true)==26);CHECK(c.hit(21,4,true)==-1);
    wait(c,16);expect(c,465);
    strike(c,44,10);to(c,125);CHECK(c.view().aura==2);
    to(c,129);fresh(c,0,0,-1);expect(c,473);
    c.options.jointPartShift=16;
    c.reset();fresh(c,LT|RB);to(c,34);
    CHECK(c.hit(21,0x30004,true)==26&&c.hit(21,0x30005,true)==-1);
    wait(c,16);expect(c,466);wait(c,84);expect(c,467);
    to(c,13);CHECK(c.view().aura==1&&c.hit(21,0x30005,true)==40&&c.view().aura==1);
    CHECK(c.hit(21,0x40005,true)==-1&&c.view().aura==2);
    CHECK(c.hit(21,0x40006,true)==-1&&c.view().aura==2);
    to(c,24);CHECK(c.hit(21,0x40006,true)==40&&c.view().aura==2);
    CHECK(c.hit(22,0x40006,true)==40&&c.view().aura==3);
    CHECK(c.openingCount()==3);
    // Different monsters may expose the same part number. Keep attached
    // damage on the first, grant levels to true contacts only, including
    // flurry phases 465.44/67/95 and the 466.8 break.
    c.reset();fresh(c,LT|RB);to(c,34);
    CHECK(c.hit(51,0x30001,true)==26);c.rememberFocus(51,9);
    CHECK(c.thrustPoint()==51&&c.pointValue(51,9)==26);
    CHECK(!c.confirmPoint(52,9)&&!c.confirmPoint(51,0)&&c.confirmPoint(51,9));
    CHECK(!c.thrustPoint()&&!c.confirmPoint(51,9));
    CHECK(!c.canClaimOpening(51,0x30007)&&c.canClaimOpening(52,0x30001));
    CHECK(c.hit(52,0x30001,true)==26);c.rememberFocus(52,77);
    CHECK(c.openingCount()==2&&c.view().aura==0);
    wait(c,16);expect(c,465);
    to(c,44);CHECK(c.hit(52,0x50001,true)==10&&c.view().aura==0);
    CHECK(!c.canClaimOpening(52,0x50002)&&c.openingCount()==3);
    to(c,67);CHECK(c.hit(52,0x50001,true)==10&&c.openingCount()==3);
    to(c,95);CHECK(c.hit(51,0x40003,true)==10&&c.openingCount()==4);
    to(c,125);CHECK(c.view().aura==3);to(c,129);fresh(c,0);expect(c,467);
    to(c,13);CHECK(c.followTarget()==51&&c.followJoint()==9);
    CHECK(c.hit(52,0x60002,true)==40&&c.openingCount()==5&&c.view().aura==3);
    // An ordinary plate can brush the blade 14 frames before its tip
    // intersects the wound. A point is then distinct from that plate, but
    // it never ticks twice or leaks into the flurry/finisher.
    for(int start:{460,461,462}){
        TA::spawn(c,start);to(c,34);
        CHECK(c.hit(97,0x70007)==26&&!c.thrustPoint());
        to(c,48);CHECK(c.hit(97,0x40003,true)<0);
        c.rememberFocus(97,0x40003);CHECK(c.pointValue(97,0x40003)==26);
        CHECK(!c.pointValue(97,0x70007)&&!c.pointValue(7,0x40003));
        CHECK(c.confirmPoint(97,0x40003)&&!c.confirmPoint(97,0x40003));
        to(c,49);CHECK(c.hit(97,0x60003,true)<0);
        c.step({});expect(c,465);
        for(int f:{44,67,95}){
            to(c,f);CHECK(!c.thrustPoint()&&c.followTarget()==97);
            const auto g=c.view().gauge;
            CHECK(c.hit(97,0x40003)==10&&c.hit(97,0x60003)<0);
            c.retryFocus(97);
            CHECK(c.hit(97,0x40003)==10&&c.hit(97,0x60003)<0&&c.view().gauge==g);
        }
        to(c,125);CHECK(c.view().aura==2);
    }
    // Replay the boss path where set 37 clips armor first, then sweeps
    // two different openings. Only the second of them crosses set 100.
    for(int start:{460,461,462}){
        TA::spawn(c,start);to(c,34);
        CHECK(!c.pointCandidates()&&c.hit(9,0x40002)==26);
        to(c,47);CHECK(c.hit(9,0x60004,true)<0);c.rememberFocus(9,0x60004);
        to(c,48);CHECK(c.hit(9,0x90007,true)<0);c.rememberFocus(9,0x90007);
        CHECK(c.pointCandidates()==2&&c.pointJoint(0)==0x60004&&c.pointJoint(1)==0x90007);
        CHECK(c.pointJoint(2)==~0u&&!c.confirmPoint(9,0x40002)&&!c.confirmPoint(9,0x90004));
        CHECK(c.pointValue(9,0x90007)==26&&c.confirmPoint(9,0x90007));
        CHECK(!c.pointCandidates()&&!c.confirmPoint(9,0x60004)&&!c.confirmPoint(9,0x90007));
        wait(c,2);expect(c,465);to(c,44);CHECK(c.followTarget()==9&&c.followJoint()==0x60004);
        CHECK(c.openingCount()==2&&c.hit(9,0x40002)==10);
    }
    TA::spawn(c,465);to(c,44);CHECK(!c.followTarget()&&c.view().rawMv==0);
    c.reset();fresh(c,LT|RB);to(c,34);CHECK(c.hit(7,0x40003,true)==26);
    wait(c,16);expect(c,466);to(c,8);CHECK(c.view().aura==1);
    CHECK(c.hit(7,0x50001,true)==10&&c.view().aura==2);
    CHECK(c.hit(7,0x50009,true)==-1&&c.view().aura==2);
    CHECK(c.hit(7,0x60001,true)==-1&&c.view().aura==3);
    CHECK(!c.canClaimOpening(0,1));
    c.interrupt();CHECK(!c.followTarget()&&!c.canClaimOpening(52,0x70000));
    TA::spawn(c,467);to(c,13);CHECK(c.hit(21,0x30005,true)==40&&c.view().aura==0);
    c.reset();fresh(c,LT|RB);to(c,34);
    CHECK(c.hit(21,0x30004,true)==26&&c.hit(21,0x40004,true)==-1);
    wait(c,16);expect(c,465);
    c.options.jointPartShift=0;
    TA::spawn(c,200);pre(c,50,LT|RB,70,460);
    c.reset();c.step({Y,0,0,false,false,true});expect(c,340);
    strike(c,18,18);wait(c,57);expect(c,341);CHECK(c.hit(100)==-1);
    c.step({0,0,0,true});expect(c,350,58);CHECK(c.hit(100)==-1);
    for(int rank=0;rank<=3;++rank){
        TA::spawn(c,0,rank);
        c.step({RT,0,0,false,false,true});
        expect(c,rank==3?348:rank?345:342);
        const int strikeFrame=rank==3?54:rank?25:20;
        strike(c,strikeFrame,rank==3?24:rank?26:30);
        c.step({0,0,0,true});expect(c,rank==3?351:rank?347:344,rank==3?58:5);
        CHECK(c.hit(100)==-1);
    }
    c.reset();Input downhill{Y};downhill.sliding=true;c.step(downhill);expect(c,390);strike(c,15,20);
    TA::spawn(c,0);downhill.held=RT;c.step(downhill);expect(c,391);strike(c,57,48);
    c.step({0,0,0,true});expect(c,393);CHECK(c.hit(100)==-1);
    pre(c,10,RT,15,213);
    TA::spawn(c,351,3);pre(c,70,RT,70,212);
    TA::spawn(c,344);pre(c,10,RT,10,210);
    TA::spawn(c,347,2);pre(c,14,RT,14,212);
    SECTION("Downhill trajectory, ledge and launch triggers, ballistic landing and interruption");
    {
        engine::Slope slope{};
        for(int f=0;f<50;++f){
            CHECK(!slope.update(0,1,0,0,15,0,true,true));
            CHECK(!slope.update(.6f,.8f,0,-18,0,-13.5f,true,true));
            CHECK(!slope.update(.6f,.8f,0,0,18,.5f,true,true));
            CHECK(!slope.update(.6f,.8f,0,0,0,0,true,true));
        }
        for(int f=1;f<=12;++f)CHECK(slope.update(.6f,.8f,0,18,0,13.5f,true,true)==(f>=6));
        CHECK(!slope.update(.6f,.8f,0,18,0,13.5f,false,true));
        CHECK(!slope.update(0,1,0,0,18,150,true,true)&&slope.ledge==1.5f);
        CHECK(!slope.update(0,1,0,0,18,400,true,true)&&slope.ledge==0);
        CHECK(!slope.update(0,1,0,0,503,150,true,true)&&slope.ledge==0);
        c.options.virtualFlight=true;
        Input slide{A};slide.sliding=true;
        TA::spawn(c,0);c.step(slide);expect(c,91);wait(c,48);CHECK(c.view().verticalMeters>0);
        c.step({});expect(c,0);CHECK(c.view().verticalMeters==0);
        TA::spawn(c,0);c.step(slide);wait(c,8);fresh(c,X);expect(c,253);
        wait(c,40);expect(c,0);CHECK(c.view().forceSheathe);
        TA::spawn(c,0);Input ledge{};ledge.stepDown=1.5f;c.step(ledge);
        expect(c,90);CHECK(c.view().verticalMeters==1.5f);
        fresh(c,Y);expect(c,340);CHECK(c.view().verticalMeters>1.49f);
        wait(c,33);CHECK(c.view().clip==350);
        for(int rank=0;rank<=3;++rank){
            TA::spawn(c,0,rank);slide.held=Y;c.step(slide);wait(c,4);
            CHECK(c.view().verticalMeters==0);c.step({});CHECK(c.view().verticalMeters>.15f);
            pre(c,20,RT,40,rank==3?348:rank?345:342);
            CHECK(c.view().verticalMeters>2.f);
            for(int i=0;i<120&&c.view().verticalMeters>0;++i)c.step({});
            CHECK(c.view().clip==(rank==3?351:rank?347:344));
            TA::spawn(c,0,rank);slide.held=RT;c.step(slide);wait(c,11);
            CHECK(c.view().verticalMeters==0);c.step({});CHECK(c.view().verticalMeters>.13f);
            wait(c,73);CHECK(c.view().verticalMeters>0);c.step({});expect(c,393);
            TA::spawn(c,0,rank);slide.held=A;c.step(slide);wait(c,10);c.interrupt();
            CHECK(c.view().verticalMeters==0&&c.view().clip==0);
            fresh(c,A);CHECK(c.view().clip!=91);
        }
        c.options.virtualFlight=false;
    }
    SECTION("Slope uppercut, wound cancel priority, post-release draw window");
    for(int rank=0;rank<=3;++rank){
        Input slide{Y};slide.sliding=true;
        TA::spawn(c,0,rank);c.step(slide);expect(c,390);
        pre(c,20,Y,40,340);
        TA::spawn(c,0,rank);c.step(slide);expect(c,390);
        pre(c,20,RT,40,rank==3?348:rank?345:342);
        TA::spawn(c,0,rank);slide.held=RT;c.step(slide);expect(c,391);
        TA::spawn(c,390,rank);to(c,18);fresh(c,RT);to(c,40);expect(c,390,40);
    }
    TA::spawn(c,465);pre(c,100,RT|A,130,249);
    TA::spawn(c,465);pre(c,100,RT|B,130,226);
    TA::spawn(c,465);pre(c,130,RT,130,212);
    TA::spawn(c,465);pre(c,100,B,130,211);
    TA::spawn(c,465);pre(c,100,Y|B,130,202);
    TA::spawn(c,465);to(c,98);fresh(c,RT|A);wait(c,31);expect(c,467);
    TA::spawn(c,295,2);pre(c,180,Y,220,1);
    TA::spawn(c,295,2);pre(c,180,RT,220,208);
    TA::spawn(c,295,2);to(c,178);fresh(c,Y);to(c,220);expect(c,295,220);
}

void lingyue(){
    SECTION("Ascendance opt-out, B double -> blue sheathe, wakeup and one-second blue expiry");
    auto c=strict();
    TA::spawn(c,249);to(c,74);fresh(c,B);expect(c,249,75);
    c.step({RT|A,0,0,false,true});c.step({});expect(c,0);
    TA::meter(c);fresh(c,Boost);CHECK(!c.view().boosted);
    c.options.ascendance=true;
    for(int offset:{0,25}){
        TA::spawn(c,249,0,0);pre(c,65,B,75,251,0,offset?1.f:0.f);
        CHECK(c.view().variant==(offset?DoubleForward:Double));
        float travelled=0,lateral=0;
        for(int f=0;f<=38+offset;++f){
            auto v=c.view();const int cut=f-offset;
            const int phase=cut>=13&&cut<19?0:cut>=33&&cut<38?1:-1;
            CHECK(v.phase==phase&&v.activeFrames==f);
            CHECK(v.rootScale==0);
            travelled+=v.forwardDeltaMeters;
            lateral+=v.lateralDeltaMeters;
            if(phase==0)CHECK(v.frame>=11&&v.frame<21);
            if(phase==1)CHECK(v.frame>=30&&v.frame<40);
            if(offset&&f==25)CHECK(std::fabs(travelled-2.6373f)<.001f);
            if(cut==13||cut==33)CHECK(c.hit(20)==(phase==0?18:13));
            else CHECK(c.hit(20)==-1);
            c.step({});
        }
        CHECK(std::fabs(travelled-(offset?3.05978f:-.13270f))<.0001f);
        expect(c,249);CHECK(c.view().variant==ReturnBlue&&c.view().gauge==20);
        for(int k=1;k<=24;++k){
            c.step({});
            CHECK(c.view().rootScale==0);
            if(k==8)expect(c,249,19);
            if(k==20)expect(c,249,57);
            if(k==23)expect(c,249,70);
            travelled+=c.view().forwardDeltaMeters;
            lateral+=c.view().lateralDeltaMeters;
        }
        expect(c,249,75);
        CHECK(std::fabs(travelled-(offset?3.06856f:-.12392f))<.0001f);
        CHECK(std::fabs(lateral-.05816f)<.0001f);
        CHECK(c.view().blue&&c.view().blueFrames==60);
        wait(c,59);CHECK(c.view().blue&&c.view().blueFrames==1);
        c.step({});CHECK(!c.view().blue);
    }
    TA::spawn(c,249);pre(c,65,B,75,251);wait(c,39);expect(c,249);
    wait(c,10);fresh(c,RT);wait(c,13);expect(c,252);CHECK(c.view().variant==BlueIai);
    strike(c,17,19);
    c.options.wakeSheath=true;
    c.reset();c.step({0,0,0,false,true});c.step({RT|A,0,0,false,true});
    c.step({});expect(c,249);CHECK(c.view().variant==BlueSheath);
    to(c,75);CHECK(c.view().blue);
    fresh(c,RT);expect(c,252);CHECK(c.view().variant==BlueIai);
    CHECK(c.incoming());strike(c,17,19);pre(c,50,RT|A,70,249);CHECK(c.view().variant==BlueSheath);
    c.reset();c.step({0,0,0,false,true});c.step({});fresh(c,RT|A);expect(c,249);
    c.reset();c.step({0,0,0,false,true});c.step({});wait(c,45);fresh(c,RT|A);expect(c,0);
    c.reset();c.step({RT|A,0,0,false,true});wait(c,50,{0,0,0,false,true});c.step({});expect(c,0);

    SECTION("Blue Iai keeps 18f shell, 17..36 blade, no penalty on failure and one 30f follow-up");
    for(int rank=0;rank<4;++rank)for(int f=0;f<19;++f)for(bool boosted:{false,true}){
        c.options.boostEnabled=boosted;
        TA::spawn(c,252,rank,0,BlueIai);
        if(boosted)TA::boost(c,1000);
        to(c,f);
        const bool success=f<18;
        CHECK(c.view().counterWindow==success&&c.incoming()==success);
        CHECK(c.view().countered==success&&c.view().aura==rank);
        if(f<17){CHECK(c.hit(81)==-1);to(c,17);}
        CHECK(c.view().requestSet==960+rank&&collision(c.view()).count==collision_set(29+rank).count);
        const int base[]={19,21,33,41},pulse[]={58,75,89,89};
        const int rate=boosted?105:100;
        CHECK(c.hit(81)==(base[rank]*rate+50)/100);
        CHECK(c.view().confirmed==success);
        const int selected=success&&rank<3?rank+1:rank;
        CHECK(c.view().aura==selected);
        CHECK(c.hit(81,3)==-1);
        wait(c,29);Damage delayed{};CHECK(!c.pop(delayed));
        c.step({});CHECK(c.pop(delayed)==success);
        if(success){
            CHECK(delayed.mv==(pulse[rank]*rate+50)/100&&delayed.target==81&&delayed.aura==selected);
            CHECK(delayed.shellSet==121+selected&&delayed.partsBreakRate==1.5f);
            CHECK(!c.pop(delayed));
        }
        CHECK(c.view().aura==selected);
    }
    c.options.boostEnabled=false;
    TA::spawn(c,252,2,0,BlueIai);to(c,36);CHECK(c.hit(55)==33);c.step({});
    CHECK(c.hit(56)==-1&&c.view().aura==2&&!c.view().countered);
    SECTION("Front-step double source 0.2 stick threshold, insertion input ownership and hold gate");
    for(float axis:{-.5f,-.2001f,-.2f,0.f,.2f,.2001f,.5f}){
        TA::spawn(c,249);pre(c,65,B,75,251,axis,0);
        CHECK(c.view().variant==(std::fabs(axis)>.2f?DoubleForward:Double));
    }
    for(int offset:{0,25}){
        for(int press=0;press<=24;++press)for(unsigned key:{unsigned(RT),unsigned(Y),unsigned(B),unsigned(A)}){
            TA::spawn(c,251,0,0,offset?DoubleForward:Double);
            wait(c,38+offset+press);fresh(c,key);
            wait(c,24-press);
            if(key==RT){expect(c,252);CHECK(c.view().variant==BlueIai);}
            if(key==Y){expect(c,251);CHECK(c.view().variant==Plain);}
            if(key==B){expect(c,251);CHECK(c.view().variant==Double);}
            if(key==A){if(press==24)CHECK(c.view().dodge);else CHECK(!c.view().dodge&&!c.view().pending&&c.view().blue);}
        }
        TA::spawn(c,251,0,0,offset?DoubleForward:Double);
        wait(c,37+offset);fresh(c,RT);wait(c,25);expect(c,249,75);CHECK(!c.view().pending);
        TA::spawn(c,251,0,0,offset?DoubleForward:Double);
        wait(c,40+offset);fresh(c,RT);c.step({});fresh(c,A);wait(c,20);expect(c,249,75);
        CHECK(!c.view().pending&&!c.view().dodge);
    }
    SECTION("Native knockdown request requires a fresh, exact and unexpired RT+A");
    Input down{RT|A};down.down=true;
    c.reset();c.sync(RT|A);c.step(down);CHECK(!c.wakeRequested());
    c.step({});CHECK(!c.wakeRequested());expect(c,0);
    c.reset();down.held=RT|Y|A;c.step(down);CHECK(!c.wakeRequested());
    down.held=RT|A;c.step(down);CHECK(!c.wakeRequested());
    down.held=RT;c.step(down);down.held=RT|A;c.freeze(down);CHECK(c.wakeRequested());
    wait(c,44,down);CHECK(c.wakeRequested());c.step(down);CHECK(!c.wakeRequested());
    c.reset();c.step(down);CHECK(c.wakeRequested());
    c.options.wakeSheath=false;CHECK(!c.wakeRequested());c.step({});expect(c,0);
    c.options.wakeSheath=true;c.reset();c.step(down);CHECK(c.wakeRequested());
    c.step({});CHECK(!c.wakeRequested());expect(c,249);
    c.reset();c.options.ascendance=false;c.step(down);CHECK(!c.wakeRequested());
    c.options.ascendance=true;c.step({});expect(c,0);
    c.options.boostEnabled=true;
    SECTION("Boost reserve, independent activation, manual cancel, special charged follow-ups");
    c.reset();wait(c,60);CHECK(c.view().boostMeter==1);
    fresh(c,Boost);CHECK(!c.view().boosted);
    TA::spawn(c,200);to(c,55);
    for(int j=1;j<=10;++j)CHECK(c.hit(j)==24);
    CHECK(c.view().boostMeter==120);
    c.interrupt();fresh(c,LS|RS);CHECK(!c.view().boosted&&c.view().boostMeter==120);
    c.step({});fresh(c,Boost);CHECK(c.view().boostFrames==1500&&c.view().boostMeter==20);
    c.step({});fresh(c,Boost);CHECK(!c.view().boosted);
    TA::spawn(c,249);TA::meter(c);fresh(c,Boost);CHECK(c.view().boosted);
    to(c,75);CHECK(c.view().blue);
    TA::spawn(c,0);TA::meter(c);fresh(c,Boost);wait(c,1499);CHECK(c.view().boostFrames==1);
    c.step({});CHECK(!c.view().boosted);
    TA::spawn(c,289,3);pre(c,67,RT,67,292);
    TA::spawn(c,210);TA::boost(c,800);pre(c,54,RT,54,196);CHECK(c.view().variant==Dividing);
    strike(c,52,70);
    TA::spawn(c,0);TA::meter(c,300);fresh(c,RB|Y|B);expect(c,249);
    CHECK(c.view().staminaDrain&&c.view().boostMeter==200);
    wait(c,39,{RB});CHECK(c.view().boostFrames==1500);c.step({});expect(c,252);
    CHECK(c.view().variant==RadianceFlash);
    wait(c,7);CHECK(!c.incoming());c.step({});CHECK(c.incoming());
    CHECK(c.view().aura==1&&c.view().confirmed);
    CHECK(c.hit(50)>0&&c.view().gauge==100);
    wait(c,16);CHECK(!c.incoming());fresh(c,Y);expect(c,251);CHECK(c.view().variant==Pursuit);
    strike(c,11,63);strike(c,30,126);pre(c,43,RT,45,288);
    CHECK(c.view().variant==Flurry);
    for(int n=0;n<150&&c.view().variant==Flurry;++n){
        if(c.view().phase>=0)c.hit(101);
        fresh(c,RT);
    }
    for(int n=0;n<200&&c.view().variant!=ReturnBlue;++n)c.step({});
    CHECK(c.view().variant==ReturnBlue);
    Damage d{};CHECK(c.pop(d)&&d.target==101&&d.phase==2&&d.mv>0);
    TA::spawn(c,0);TA::meter(c);TA::ready(c);fresh(c,B);
    CHECK(c.view().variant==RadianceFlash);
}



void ascendanceLinks(){
    SECTION("Boosted red counter press versus hold, repeated chords and verified target rank");
    auto c=strict();c.options.ascendance=true;c.options.boostEnabled=true;
    auto begin=[&](bool enhanced){
        TA::spawn(c,290,3);
        if(enhanced)TA::boost(c,600);
        to(c,5);CHECK(c.incoming());
    };
    begin(true);to(c,14);fresh(c,RT,1,0);CHECK(c.view().pending);
    strike(c,40,18);CHECK(c.view().confirmed);c.step({});expect(c,224);
    begin(true);to(c,14);wait(c,26,{RT});
    CHECK(c.hit(1)==18&&c.view().confirmed);
    fresh(c,RT);expect(c,281);CHECK(c.view().charge==4&&c.view().chargeReady);
    c.step({});expect(c,292);
    begin(true);to(c,14);fresh(c,LT|RT);strike(c,40,18);
    wait(c,39);expect(c,290,79);c.step({});expect(c,292);
    begin(false);strike(c,40,17);to(c,49);fresh(c,RT);
    wait(c,30);expect(c,292);
    begin(false);strike(c,40,17);to(c,75);wait(c,10,{RT});
    CHECK(c.view().pending);fresh(c,RT);expect(c,281);
    begin(true);to(c,14);fresh(c,RT);wait(c,65);expect(c,290,80);
    begin(true);to(c,49);fresh(c,RT);wait(c,30);expect(c,214);

    c.options.chordFrames=4;c.options.spiritLagFrames=6;
    for(int lead=1;lead<=4;++lead){
        for(unsigned key:{unsigned(RB),unsigned(Y|B),unsigned(Y),unsigned(B),unsigned(Boost)}){
            TA::spawn(c,0);TA::meter(c,100);
            wait(c,lead,{key,0,1});
            const unsigned finish=key==Boost?Boost:RB;
            fresh(c,finish|Y|B,0,1);
            CHECK(c.view().variant==RadianceHold&&c.view().boostEvent==1&&c.view().boostMeter==0);
        }
        for(unsigned key:{unsigned(LT),unsigned(RB)}){
            TA::spawn(c,0);
            Input in{key,0,1};in.sheathed=false;
            wait(c,lead,in);CHECK(c.view().pending==(key==RB));
            in.held=LT|RB;c.step(in);expect(c,460);
        }
    }
    TA::spawn(c,0);wait(c,5,{RB,0,1});expect(c,3);
    TA::spawn(c,0);Input closed{LT};closed.sheathed=true;wait(c,5,closed);expect(c,0);
    TA::spawn(c,0);TA::meter(c,100);wait(c,5,{Y|B});expect(c,202);
    TA::spawn(c,0);TA::meter(c,200);
    fresh(c,RB|Y|B);c.step({});fresh(c,RB|Y|B);
    CHECK(c.view().boostMeter==100&&c.view().boostEvent==1);

    c.options.auraDamage=true;
    TA::spawn(c,252,0,0);
    CHECK(c.incoming(5,false));strike(c,17,17,5);
    wait(c,30);Damage d{};CHECK(c.pop(d)&&d.aura==1&&d.rawMv==55&&d.mv==58);
}

void ascendanceCommands(){
    SECTION("RB boost after a successful evade or full charge, including hitstop and focus priority");
    auto c=strict();c.options.ascendance=true;c.options.boostEnabled=true;
    for(int clip:{226,290})for(bool freeze:{false,true})for(bool dodged:{false,true}){
        TA::spawn(c,clip,clip==290?3:0);TA::meter(c,200);
        wait(c,5);if(dodged)CHECK(c.incoming(7));
        if(freeze){c.freeze({RB});CHECK(!c.view().boosted);c.step({});}
        else fresh(c,RB);
        CHECK(c.view().boosted==dodged&&c.view().boostMeter==(dodged?100:200));
        CHECK(c.view().clip==clip);
        c.step({});fresh(c,RB);CHECK(c.view().boostMeter==(dodged?100:200));
    }
    TA::spawn(c,226);TA::meter(c,200);CHECK(c.incoming());
    wait(c,90);fresh(c,LT|RB);CHECK(!c.view().boosted&&c.view().boostMeter==201);
    TA::spawn(c,0);TA::meter(c);wait(c,194,{RT});fresh(c,RT|RB);
    CHECK(!c.view().boosted&&!c.view().chargeReady);
    wait(c,10,{RT});CHECK(c.view().chargeReady);
    fresh(c,RT|RB);CHECK(c.view().boosted&&c.view().boostMeter==3&&c.view().chargeReady);
    fresh(c,RT|B);CHECK(c.view().variant==RadianceFlash);
    SECTION("Radiance moving hold, hysteresis, freeze, no duplicate meter, A finish and Y sustain");
    TA::spawn(c,0);TA::meter(c,200);fresh(c,Y|B|RB);
    wait(c,29,{RB,0,1});CHECK(!c.view().forwardDeltaMeters);
    c.step({RB,0,.38f});CHECK(!c.view().forwardDeltaMeters);
    c.step({RB,0,1});CHECK(c.view().forwardDeltaMeters>0.f&&c.view().rootScale==0.f);
    wait(c,25,{RB,0,1});CHECK(c.view().forwardDeltaMeters==6.5f/60.f);
    c.freeze({RB,0,1});CHECK(!c.view().forwardDeltaMeters);
    wait(c,100,{RB,0,1});CHECK(c.view().clip==250&&c.view().forwardDeltaMeters==6.5f/60.f);
    wait(c,20,{RB,0,.35f});CHECK(c.view().forwardDeltaMeters>.03f);
    wait(c,20,{RB,0,.33f});CHECK(!c.view().forwardDeltaMeters);
    fresh(c,0);CHECK(c.view().variant==RadianceFlash&&c.view().boostMeter==100);
    fresh(c,0);fresh(c,RT);CHECK(c.view().pending&&c.view().activeFrames==2);
    wait(c,26);CHECK(c.view().pending&&c.view().activeFrames==28);
    c.step({});expect(c,288);CHECK(c.view().variant==Flurry);
    wait(c,100,{Y});CHECK(c.view().variant==Flurry);
    c.freeze({A});c.freeze({});CHECK(c.view().variant==Flurry);
    c.step({});CHECK(c.view().variant==DashOut&&c.view().fullArmor&&!c.view().dodge);
    wait(c,40);CHECK(c.view().variant==DashBack&&c.view().fullArmor);
    wait(c,40);CHECK(c.view().variant==ReturnBlue);
    wait(c,28);CHECK(c.view().blue);
    TA::spawn(c,252,3,100,RadianceFlash);TA::boost(c,600);
    wait(c,28);fresh(c,RT);expect(c,288);
    wait(c,5,{RT});fresh(c,A);CHECK(c.view().variant==DashOut&&c.view().fullArmor);
    for(int clip:{293,294})for(bool contact:{false,true}){
        TA::spawn(c,clip,3);TA::boost(c,600);
        while(c.view().frame<40)c.step({});
        if(contact)CHECK(c.hit(17)==75);
        fresh(c,RT);wait(c,27);
        CHECK((c.view().variant==Flurry)==contact);
    }
}
void dashMotion(){
    SECTION("Measured outbound displacement, slide against walls, fallback and repeated yaw changes");
    for(float yaw:{-3.05f,-1.57f,-.3f,0.f,.5f,2.f,3.14159f})for(int wall:{0,1,2,3,4,5}){
        auto c=strict();c.options.ascendance=true;c.options.boostEnabled=true;
        TA::spawn(c,288,3,100,Flurry);TA::boost(c,300);
        Input in{A};in.yaw=yaw;
        in.positionKnown=wall!=0;in.positionX=83;in.positionZ=-94;
        c.step(in);CHECK(c.view().dashFacing&&c.view().variant==DashOut);
        in.held=0;
        for(int t=1;t<=108;++t){
            const auto before=c.view().variant;
            if(t==39&&wall==5)in.positionX+=100.f;
            c.step(in);
            const auto v=c.view();
            CHECK(v.rootScale==0&&v.dashFacing);
            const float sn=std::sin(in.yaw),cs=std::cos(in.yaw);
            const float dx=cs*v.lateralDeltaMeters+sn*v.forwardDeltaMeters;
            const float dz=cs*v.forwardDeltaMeters-sn*v.lateralDeltaMeters;
            CHECK(std::hypot(dx,dz)<=.5625f);
            if(t%5==1){c.freeze(in);CHECK(!c.view().forwardDeltaMeters&&!c.view().lateralDeltaMeters);}
            if(before!=DashOut||wall!=1){
                if(!(before==DashOut&&(wall==2||wall==3)&&t>10))in.positionX+=dx;
                if(!(before==DashOut&&wall==2&&t>10))in.positionZ+=dz;
            }
            if(t==39){
                const float radius=std::hypot(in.positionX-83.f,in.positionZ+94.f);
                if(wall==0||wall==4)CHECK(std::fabs(radius-12.f)<.0001f);
                if(wall==1)CHECK(radius==0.f);
                if(wall==2)CHECK(radius>2.7f&&radius<2.9f);
            }
            if(t>=40&&wall==5)CHECK(dx==0.f&&dz==0.f);
            in.yaw=v.dashYaw;
            if(t==40)CHECK(v.variant==DashBack);
            if(t==80)CHECK(v.variant==ReturnBlue);
        }
        CHECK(c.view().blue&&std::fabs(in.yaw-yaw)<.00001f);
        if(wall!=5)CHECK(std::hypot(in.positionX-83.f,in.positionZ+94.f)<.0002f);
        c.step(in);CHECK(!c.view().dashFacing);
    }
}
void protection(){
    SECTION("Packed hyper-armor and light-flinch tracks, without accidental immunity");
    auto c=strict();
    struct Range { int clip,end; };
    constexpr Range ranges[]={{230,60},{251,7},{290,21},{295,172},{466,90},
        {467,50},{468,62},{469,61},{473,51}};
    for(const auto r:ranges){
        TA::spawn(c,r.clip,3);
        for(int f=0;f<=last_frame(r.clip);++f){
            TA::inspect(c,f);
            CHECK(c.view().hyperArmor==(f<r.end));
            CHECK(c.view().fullArmor==(f<r.end));
            CHECK(c.view().armor==(f<(r.clip==230?191:r.end)));
            if(r.clip!=290)CHECK(!c.incoming());
        }
    }
    TA::spawn(c,200);
    CHECK(c.view().superArmor&&!c.view().armor&&!c.incoming());
    to(c,146);CHECK(c.view().superArmor);
    c.step({});CHECK(!c.view().superArmor);
    for(int i=232;i<=236;++i){
        TA::spawn(c,i,3);
        for(int f=0;f<=last_frame(i);++f){
            TA::inspect(c,f);CHECK(c.view().superArmor&&c.view().armor&&!c.view().fullArmor);
        }
    }
    TA::spawn(c,237,2);to(c,105);CHECK(c.view().superArmor&&c.view().armor&&!c.view().fullArmor);
    c.step({});CHECK(!c.view().superArmor&&!c.view().armor);
    TA::spawn(c,251,0,0,Double);
    CHECK(c.view().hyperArmor&&!c.view().armor);
    TA::spawn(c,460);to(c,34);CHECK(c.hit(8,6,true)>0&&c.view().armor);
    wait(c,16);expect(c,466);CHECK(c.view().armor);
    wait(c,84);expect(c,467);CHECK(c.view().armor);
    to(c,50);CHECK(!c.view().armor);
}

void dodgeCommands(bool trace=false){
    if(trace)std::puts("clip,evade_level,invulnerable_ticks,entry_substep,protected_30hz_batches,extra_unresolved_steps,pre,chain,normal_pre,normal,thrust_pre,thrust,focus_pre,focus,move,stamina_lock");
    else SECTION("Drawn roll direction, paired 30 Hz boundaries, stamina and true follow-up masks");
    auto c=strict();c.options.replaceDodge=true;
    struct Row{int clip;float x,z;int chain,attackPre,attack,thrustPre,thrust,focusPre,move,off,end;};
    constexpr Row rows[]={
        {60,0,-1,80,35,76,35,76,35,80,80,81},
        {61,0,1,65,15,35,26,42,26,39,48,66},
        {62,-1,0,46,30,42,35,42,30,46,46,63},
        {63,1,0,46,30,42,30,42,30,46,46,63}};
    for(const auto r:rows){
        CHECK(turn(r.clip).speedDeg==200&&transition(0,r.clip).safeFrames==0);
        for(int lvl=0;lvl<6;++lvl){
            constexpr int frames[]={13,15,17,19,22,25};
            c.options.evadeWindow=lvl;
            c.options.constitution=lvl;
            TA::spawn(c,0);fresh(c,A,r.x,r.z);expect(c,r.clip);
            CHECK(!c.view().dodge&&c.view().staminaCost==25.f-2.5f*lvl);
            int protectedFrames=0;
            for(int f=0;f<=r.end;++f){
                const bool protect=f<frames[lvl];
                CHECK(c.view().staminaLocked==(f<r.end));
                CHECK(c.view().invulnerable==protect&&!c.view().counterWindow&&!c.view().armor);
                CHECK(c.view().rollFrames==(protect?frames[lvl]-f:0));
                CHECK(c.incoming(8)==protect&&!c.view().countered);
                protectedFrames+=int(protect);
                c.freeze({});CHECK(!c.view().staminaCost&&c.view().invulnerable==protect);
                c.step({});CHECK(!c.view().staminaCost);
            }
            CHECK(protectedFrames==frames[lvl]);
            for(int edge:{0,1}){
                TA::spawn(c,0);
                int accepted=0,partial=0;
                for(int n=0;n<20;++n){
                    int hits=0;
                    for(int j=0;j<2;++j){
                        if(n==0&&j==edge)fresh(c,A,r.x,r.z);else c.step({});
                        if(c.incoming(12))++hits;
                    }
                    if(hits)++accepted;
                    if(hits==1)++partial;
                }
                CHECK(accepted==(edge+frames[lvl]+1)/2);
                CHECK(partial==accepted*2-frames[lvl]);
                if(trace)std::printf("%d,%d,%d,%d,%d,%d,35,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
                    r.clip,lvl,frames[lvl],edge,accepted,partial,r.chain,r.attackPre,r.attack,
                    r.thrustPre,r.thrust,r.focusPre,r.thrust,r.move,r.end);
            }
        }
        c.options.evadeWindow=c.options.constitution=0;
        for(unsigned k:{unsigned(Y),unsigned(B),unsigned(Y|B),unsigned(RT|Y),unsigned(LT|RB),unsigned(A),unsigned(X)}){
            const int p=k==A?35:k==X?1:k==(RT|Y)?r.thrustPre:k==(LT|RB)?r.focusPre:r.attackPre;
            const int t=k==A?r.chain:k==X?r.off:k==(RT|Y)||k==(LT|RB)?r.thrust:r.attack;
            const int toClip=k==A?61:k==X?2:k==Y?200:k==B?209:k==(Y|B)?202:k==(RT|Y)?230:460;
            TA::spawn(c,r.clip);pre(c,p,k,t,toClip);
            if(k==A)CHECK(c.view().staminaCost==25&&c.incoming());
            if(p>1){
                TA::spawn(c,r.clip);to(c,p-2);fresh(c,k);
                CHECK(!c.view().pending);to(c,t);expect(c,r.clip,t);
            }
        }
        for(int dest=0;dest<4;++dest){
            const auto d=rows[dest];
            TA::spawn(c,r.clip);to(c,35);c.freeze({A,d.x,d.z});c.freeze({});
            CHECK(c.view().pending);wait(c,r.chain-35);
            expect(c,d.clip);CHECK(c.view().staminaCost==25&&c.incoming());
        }
        TA::spawn(c,r.clip);to(c,r.attack-1);fresh(c,RT);
        expect(c,r.clip==62?62:208,r.clip==62?r.attack:0);
        TA::spawn(c,r.clip);to(c,34);fresh(c,A);
        Input exhausted{};exhausted.exhausted=true;
        wait(c,r.chain-35,exhausted);expect(c,r.clip,r.chain);CHECK(!c.view().staminaCost);
    }
    TA::spawn(c,0);fresh(c,A);expect(c,61);
    for(int i:{64,65}){
        const float dir=i==64?1.f:-1.f;
        CHECK(transition(61,i).startFrame==5&&transition(61,i).safeFrames==0);
        CHECK(turn(i).speedDeg==350);
        TA::spawn(c,61);wait(c,39,{0,0,dir});expect(c,i,5);
        CHECK(!c.view().invulnerable&&!c.view().staminaCost);
        c.step({A,1,0});CHECK(c.view().pending);
        wait(c,(i==64?7:25)-6);expect(c,63);
        TA::spawn(c,61);wait(c,39,{0,0,dir});expect(c,i,5);
        wait(c,(i==64?24:25)-5);expect(c,0);CHECK(!c.view().forceSheathe);
    }
    TA::spawn(c,61);wait(c,39,{0,0,.8f});expect(c,0);
    TA::spawn(c,61);wait(c,39,{0,1,0});expect(c,0);
    TA::spawn(c,61);wait(c,34,{0,0,1});fresh(c,A,1,0);wait(c,30,{0,0,1});expect(c,63);
    TA::spawn(c,61);wait(c,34);fresh(c,RT|A);CHECK(!c.view().pending);
    TA::spawn(c,0);Input closed{A};closed.sheathed=true;c.step(closed);
    CHECK(c.view().dodge&&c.view().clip==0&&!c.view().staminaCost);c.rejectDodge();CHECK(!c.incoming());
    TA::spawn(c,0);Input empty{A};empty.exhausted=true;c.step(empty);
    CHECK(!c.view().dodge&&!c.view().clip&&!c.view().staminaCost&&!c.incoming());
    TA::spawn(c,0);c.options.chordFrames=4;fresh(c,A);expect(c,61);
    TA::spawn(c,0);c.options.replaceDodge=false;fresh(c,A);c.step({});
    CHECK(!c.view().clip&&c.view().dodge&&c.view().rollFrames==13);
}
void basicSheathe(){
    SECTION("Standing and running sheathe, unsheathed attack and priority of RT/Focus/Radiance");
    auto c=strict();
    Input closed{};closed.sheathed=true;
    closed.held=X;c.step(closed);expect(c,0);CHECK(!c.view().pending);
    closed.held=0;c.step(closed);closed.held=Y;c.step(closed);expect(c,1);
    pre(c,50,X,60,2);to(c,59);c.step({});expect(c,0);CHECK(c.view().forceSheathe);
    c.reset();fresh(c,X);expect(c,2);pre(c,30,Y,52,1);
    c.reset();fresh(c,X,0,1);expect(c,3);pre(c,20,Y,50,1);
    c.reset();fresh(c,RB,0,1);expect(c,3);to(c,89,{RB,0,1});
    fresh(c,RB,0,1);expect(c,0);CHECK(c.view().forceSheathe);
    c.reset();fresh(c,RB);expect(c,0);fresh(c,RB,1,0);expect(c,3);
    wait(c,60);expect(c,0);CHECK(c.view().forceSheathe);
    c.reset();fresh(c,RB|LT,1,0);expect(c,462);
    c.reset();fresh(c,RT|Y,1,0);expect(c,230);
    c.reset();fresh(c,X);pre(c,30,RT,52,208);
    c.reset();fresh(c,X);pre(c,30,A,52,0);CHECK(c.view().dodge&&c.view().forceSheathe);
    c.reset();fresh(c,X);to(c,28);fresh(c,Y);to(c,52);expect(c,2,52);
    TA::spawn(c,200);to(c,90);fresh(c,X);expect(c,200,91);
    TA::spawn(c,226);pre(c,70,X,90,2);
    TA::spawn(c,251);to(c,45);fresh(c,X);expect(c,251,46);
    TA::spawn(c,213);to(c,159);fresh(c,X,0,1);expect(c,213,160);
    SECTION("Opening draw, buffered re-draw and seated roundslash use the same rank");
    for(int r:{0,1,2,3}){
        for(auto entry:std::vector<std::vector<int>>{{0,0,1},{1,0,285},{-1,0,285},{0,1,286},{0,-1,287}}){
            const float x=float(entry[0]),z=float(entry[1]);
            const int target=(!x&&!z)?1:r==3?entry[2]:200;
            TA::spawn(c,0,r);
            Input start{Y,x,z};start.sheathed=true;
            c.step(start);expect(c,target);
            TA::spawn(c,2,r);pre(c,30,Y,52,target,x,z);
            TA::spawn(c,3,r);pre(c,20,Y,50,target,x,z);
            for(int i:{213,292}){
                TA::spawn(c,i,r);to(c,159);fresh(c,Y,x,z);expect(c,target);
            }
        }
    }
    TA::spawn(c,0,3);Input slash{Y,0,1};slash.sheathed=true;c.step(slash);expect(c,286);
    pre(c,32,Y,46,288);pre(c,42,Y,57,289);
    TA::spawn(c,0);closed.held=Y;c.step(closed);expect(c,1);
    TA::spawn(c,0);closed.held=B;c.step(closed);expect(c,0);
    TA::spawn(c,0);closed.held=RT;c.step(closed);expect(c,208);
    TA::spawn(c,0);closed.held=LT|RB;c.step(closed);expect(c,0);
    TA::spawn(c,0);closed.held=RB;closed.z=1;c.step(closed);expect(c,0);
    c.options.ascendance=true;
    c.options.boostEnabled=true;
    TA::spawn(c,0);TA::meter(c);fresh(c,RB|Y|B,0,1);
    CHECK(c.view().variant==RadianceHold);
    TA::spawn(c,0);fresh(c,RB|Y|B,0,1);expect(c,0);
}

void boostHud(bool trace=false){
    if(trace)std::puts("route,clip,frame,age,variant,state,stock,boosted,link,can_link,link_frames,can_start,start_frames,can_shortcut,can_clash,clash_frames,flash_in,pursue,flurry,finish,can_queue,queued,start_in,held_by_rb,release_pending");
    else SECTION("Public RB prompts vs actual input, ignition and flash windows, masks and depletion");
    auto c=strict();c.options.ascendance=true;c.options.boostEnabled=true;
    auto record=[&](const char* route){
        const auto b=c.boostInfo();
        const auto v=c.view();
        CHECK(b.clip==v.clip&&b.frame==v.frame&&b.activeFrames==v.activeFrames&&b.variant==v.variant);
        CHECK(b.canStart==(b.startFrames!=0));
        CHECK(b.canLink==(b.link&&b.canShortcut));
        CHECK(b.clashFrames==v.clashFrames);
        if(trace)std::printf("%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
            route,b.clip,b.frame,b.activeFrames,b.variant,b.state,v.boostMeter,v.boosted,b.link,b.canLink,
            b.linkFrames,b.canStart,b.startFrames,b.canShortcut,b.canClash,b.clashFrames,b.flashIn,
            b.canPursue,b.canFlurry,b.canFinish,b.canQueue,b.queued,b.startIn,b.heldByRB,b.releasePending);
        return b;
    };
    TA::spawn(c,200);TA::meter(c,200);to(c,49);CHECK(!record("queue").canQueue);
    for(int f=50;f<=70;++f){
        c.step({f==50?unsigned(RB|Y|B):unsigned(RB)});
        const auto b=record("queue");
        CHECK(b.startIn==70-f&&b.queued==(f<70)&&b.canQueue==(f<70));
        if(f<70)CHECK(!b.canStart&&!b.canClash);
        else CHECK(b.state==1&&b.canClash&&b.heldByRB);
    }
    TA::spawn(c,0);TA::meter(c,300);CHECK(!c.options.stickBoost&&record("idle").canStart);
    fresh(c,LS|RS);CHECK(!c.view().boosted&&c.view().boostMeter==300);
    c.freeze({});c.freeze({LS|RS});c.step({});CHECK(!c.view().boosted);
    c.step({RB|Y|B});
    for(int age=0;age<30;++age){
        const auto b=record("ignition");
        CHECK(b.state==1&&b.canClash==(age<2)&&!b.canLink&&!b.canStart);
        CHECK(!c.incoming(23,false));
        c.step({});
    }
    for(int age=0;age<=29;++age){
        const auto b=record("flash");
        CHECK(b.state==2&&b.canClash==(age>=8&&age<24));
        CHECK(b.flashIn==(age<8?8-age:0)&&b.canFlurry==(age>=2));
        CHECK(!b.canPursue);
        if(age==29)break;
        c.step({});
    }
    fresh(c,RT);CHECK(record("rapid").canFinish);
    fresh(c,A);CHECK(record("exit").state==5);wait(c,40);CHECK(record("return").state==6);
    wait(c,40);CHECK(record("seat").state==7);
    TA::spawn(c,0);TA::meter(c);fresh(c,RB|Y|B);
    CHECK(c.incoming(39)&&!c.boostInfo().canClash&&!c.incoming(42));
    wait(c,38);CHECK(c.view().variant==RadianceFlash&&c.boostInfo().canPursue);
    fresh(c,Y);wait(c,15);CHECK(record("pursuit").state==3);
    for(int clip:{226,290}){
        for(bool stock:{false,true}){
            TA::spawn(c,clip,clip==290?3:0);TA::meter(c,stock?100:0);
            wait(c,7);CHECK(!c.boostInfo().canLink&&c.incoming(11));
            for(int n=0;n<=24;++n){
                auto b=record(clip==226?"evade":"red");
                CHECK(b.link==(n<24?(clip==226?1:2):0)&&b.linkFrames==24-n);
                CHECK(b.canLink==(stock&&n<24));
                auto probe=c;
                probe.freeze({RB});probe.freeze({});probe.step({});
                CHECK(probe.view().boosted==b.canLink);
                if(b.canLink){
                    CHECK(probe.boostInfo().canClash&&probe.incoming(11));
                    CHECK(probe.view().clashEvent==1&&!probe.boostInfo().canClash);
                }
                c.step({});
            }
            fresh(c,RB);CHECK(!c.view().boosted);
        }
        TA::spawn(c,clip,clip==290?3:0);TA::meter(c);wait(c,8);
        CHECK(c.incoming(19));fresh(c,LT|RB);CHECK(!c.view().boosted);
        fresh(c,0);fresh(c,RB);CHECK(c.view().boosted&&record("boosted").state==8);
    }
    TA::spawn(c,0);TA::meter(c);TA::ready(c);
    CHECK(record("charged").link==3&&c.boostInfo().canFlash&&c.boostInfo().canLink);
    fresh(c,RT|RB);CHECK(c.view().chargeReady&&c.view().boosted);
    fresh(c,RT|B);CHECK(c.view().variant==RadianceFlash&&!c.view().boostMeter);
    TA::spawn(c,237,3);TA::meter(c);wait(c,19);
    CHECK(!c.boostInfo().canStart);fresh(c,RT|Y);
    CHECK(c.view().clip==237&&!c.view().boosted&&record("landing").canStart);
    c.step({});fresh(c,RB|Y|B);CHECK(c.view().variant==RadianceHold);
    TA::spawn(c,0);TA::meter(c);c.options.ascendance=false;
    fresh(c,RB|Y|B);CHECK(!c.view().boosted&&!record("disabled").canStart);
    c.options.ascendance=true;
    for(int i=1;i<1000;++i)if(last_frame(i)){
        for(int f=0;f<=last_frame(i);++f){
            TA::spawn(c,i,i==290?3:1);TA::meter(c);TA::inspect(c,f);
            const auto b=c.boostInfo();
            auto p=c;p.freeze({RB|Y|B});p.freeze({});p.step({});
            CHECK((p.view().boostEvent==1)==(b.canStart||b.startIn==1));
            CHECK(b.canQueue==(b.startIn>0)&&!(b.canQueue&&b.canStart));
            if(b.canQueue){
                wait(p,b.startIn-1);CHECK(p.view().variant==RadianceHold&&p.view().boostEvent==1);
            }
            if(b.canStart)CHECK(p.view().variant==RadianceHold);
            auto g=c;g.freeze({Boost});g.freeze({});g.step({});
            CHECK((g.view().boostEvent==1)==b.canShortcut);
        }
    }
}
void twoExtras(bool trace=false){
    if(trace)std::puts("route,elapsed,clip,frame,age,variant,blue,remaining,rt_ready,rt_pre,rt_delay,rt_target,rt_variant,b_ready,b_pre,b_delay,b_variant");
    else SECTION("Legacy fixture only: blade seating, 60-tick Blue Iai, double follow-up and no Boost or wake shortcut");
    Combat c{};c.options.chordFrames=c.options.spiritLagFrames=0;c.options.auraDamage=false;
    CHECK(!c.options.ascendance&&!c.options.boostEnabled&&!c.options.wakeSheath);
    c.options.ascendance=true;
    auto record=[&](const char* route,int elapsed){
        const auto v=c.view();
        const auto rt=c.suggest(RT),b=c.suggest(B);
        CHECK(!v.boosted&&!v.boostMeter&&!v.boostFrames&&!v.clashWindow&&!v.clashEvent&&!v.boostEvent);
        if(trace)std::printf("%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",route,
            elapsed,v.clip,v.frame,v.activeFrames,v.variant,v.blue,v.blueFrames,rt.execute,rt.pre,rt.inFrames,
            rt.clip,rt.variant,b.execute,b.pre,b.inFrames,b.variant);
    };
    for(int route=0;route<4;++route){
        const char* const names[]={"ordinary","counter","double","forward"};
        if(route<2){
            if(!route){TA::spawn(c,200);pre(c,50,RT|A,70,249);}
            else {
                TA::spawn(c,252,1);CHECK(c.incoming(131));strike(c,17,19,131);
                pre(c,50,RT|A,70,249);
            }
        }else{
            TA::spawn(c,249);pre(c,65,B,75,251,0,route==2?0.f:1.f);
        }
        const int seat=route<2?75:route==2?63:88;
        for(int f=0;f<=seat+64;++f){
            record(names[route],f);
            const auto v=c.view();
            const bool expectBlue=route&&f>=seat&&f<seat+60;
            CHECK(v.blue==expectBlue&&v.blueFrames==(expectBlue?seat+60-f:0));
            auto now=c.suggest(RT);
            const bool preStart=f>=(route<2?65:seat-24)&&f<seat;
            CHECK(now.execute==(f>=seat)&&now.pre==preStart);
            if(now.execute||now.pre){
                CHECK(now.clip==252&&now.inFrames==(preStart?seat-f:0));
                CHECK(now.variant==((expectBlue||(route&&preStart))?BlueIai:Plain));
                auto actual=c;
                actual.freeze({RT});actual.freeze({});actual.step({});
                if(preStart)wait(actual,seat-f-1);
                CHECK(actual.view().clip==252&&actual.view().variant==now.variant);
            }
            if(expectBlue){
                c.freeze({});CHECK(c.view().blueFrames==v.blueFrames);
            }
            if(f==seat+60)CHECK(v.variant==Plain);
            c.step({});
        }
        while(c.view().clip==249||c.view().clip==250){
            CHECK(!c.view().blue&&!c.view().blueFrames);
            c.step({});
        }
        expect(c,253);
    }
    if(trace)return;
    for(int windowF:{1,2,31,60,90}){
        c.options.blueWindowFrames=windowF;
        TA::spawn(c,251,0,0,Double);wait(c,63);
        CHECK(c.view().blueFrames==windowF);
        wait(c,windowF-1);CHECK(c.view().blue&&c.view().blueFrames==1);
        c.step({});CHECK(!c.view().blue&&c.suggest(RT).variant==Plain);
    }
    c.options.blueWindowFrames=60;
    c.options.blueOnIaiCounter=false;
    TA::spawn(c,252,1);CHECK(c.incoming());strike(c,17,19);pre(c,50,RT|A,70,249);
    to(c,75);CHECK(!c.view().blue);
    c.options.blueOnIaiCounter=true;
    TA::spawn(c,252,1);CHECK(c.incoming());to(c,49);fresh(c,RT|A);
    wait(c,20);expect(c,252,70);CHECK(!c.view().confirmed&&!c.view().pending);
    TA::spawn(c,252,1);strike(c,17,19);fresh(c,RT|A);to(c,70);
    CHECK(!c.view().confirmed&&!c.view().blue);
    c.options.enhancedFinishers=true;
    c.options.stickBoost=true;
    auto off=[&](){
        auto v=c.view();auto b=c.boostInfo();
        CHECK(!v.boosted&&!v.boostMeter&&!v.boostFrames&&!v.clashWindow&&!v.clashEvent);
        CHECK(!v.boostEvent&&!v.flashEvent&&!v.clashFrames&&!v.clashTarget&&!v.clashStagger);
        CHECK(!b.clip&&!b.variant&&!b.canPursue&&!b.canQueue&&!b.queued&&!b.canClash);
        CHECK(!b.canStart&&!b.canShortcut&&!b.canLink&&!b.canFlash&&!b.state&&!b.link&&!b.startIn);
    };
    c.reset();wait(c,2500);off();
    TA::spawn(c,200);to(c,55);
    for(int n=1;n<=16;++n)CHECK(c.hit(n,200,true)==24);
    off();CHECK(!c.incoming(234));CHECK(!c.confirmStagger(234,1));
    for(unsigned key:{unsigned(Boost),unsigned(LS|RS),unsigned(RB),unsigned(RB|Y|B),unsigned(Boost|Y|B)}){
        for(bool frozenInput:{false,true})for(bool preset:{false,true}){
            TA::spawn(c,0);TA::meter(c,300);
            if(preset)TA::boost(c,1500);
            off();CHECK(!c.suggest(key).boost);
            if(frozenInput){c.freeze({key});c.freeze({});off();c.step({});}
            else fresh(c,key);
            off();expect(c,0);CHECK(!c.view().pending&&!c.incoming(57));
            TA::spawn(c,226);TA::meter(c,300);
            CHECK(c.incoming(17));fresh(c,key);off();CHECK(c.view().clip==226);
        }
    }
    TA::spawn(c,0);Input down{RT|A};down.down=true;c.step(down);
    CHECK(!c.wakeRequested());c.step({});expect(c,0);fresh(c,RT|A);expect(c,0);
    TA::spawn(c,210,3);TA::boost(c,1000);pre(c,54,RT,54,212);off();
    TA::spawn(c,289,3);TA::boost(c,1000);pre(c,67,RT,67,208);off();
    TA::spawn(c,290,3);TA::meter(c,300);to(c,5);CHECK(c.incoming(5));
    strike(c,40,17);to(c,49);wait(c,31,{RT});expect(c,292);off();
    TA::spawn(c,0);TA::meter(c,300);TA::ready(c);fresh(c,RT|B);off();
    CHECK(c.view().variant!=RadianceFlash);
    TA::spawn(c,237,3);TA::landHook(c,1);TA::meter(c,300);TA::boost(c,1500);
    CHECK(c.view().attackRate==1.f);pre(c,1,RT,25,295);off();
    CHECK(c.view().attackRate==1.f);
    TA::spawn(c,252,0,0,BlueIai);TA::boost(c,1500);off();CHECK(c.view().attackRate==1.f);
    TA::spawn(c,0);c.options.boostEnabled=true;TA::meter(c,300);fresh(c,RB|Y|B);
    CHECK(c.view().boosted&&c.incoming(76));c.options.boostEnabled=false;
    off();CHECK(!c.confirmStagger(76,1)&&!c.incoming(76));
    c.freeze({});expect(c,0);off();CHECK(!c.view().fullArmor);
    c.options.boostEnabled=true;TA::spawn(c,0);TA::meter(c);c.freeze({Boost});
    c.options.boostEnabled=false;c.step({});expect(c,0);off();
}
void boostControls(){
    SECTION("Native RB stance and pursuit, frozen release, charge hold, command exclusivity");
    auto c=strict();c.options.ascendance=true;c.options.boostEnabled=true;
    for(bool hitstop:{false,true})for(bool secondY:{false,true})for(int age:{3,29,30,88,143}){
        TA::spawn(c,0);TA::meter(c,200);
        fresh(c,RB|Y|B);wait(c,age,{RB});
        CHECK(c.boostInfo().heldByRB&&!c.boostInfo().releasePending);
        CHECK(c.view().variant==RadianceHold&&c.view().boostFrames==1500);
        Input fire{secondY?unsigned(RB|Y):0u};
        if(hitstop){
            c.freeze(fire);c.freeze({RB});
            CHECK(c.boostInfo().releasePending);
            c.step({RB});
        }else c.step(fire);
        if(age<29){
            CHECK(c.boostInfo().releasePending);
            wait(c,29-age,{RB});
        }
        expect(c,252);
        CHECK(c.view().variant==RadianceFlash&&c.view().flashEvent==1);
        CHECK(!c.boostInfo().heldByRB&&!c.boostInfo().releasePending);
        wait(c,8);CHECK(c.incoming(755));CHECK(c.boostInfo().canPursue);
        Input follow{secondY?unsigned(Y):unsigned(RB)};
        if(hitstop){c.freeze(follow);c.freeze({});}
        else c.step(follow);
        CHECK(c.view().pending);
        while(c.view().variant==RadianceFlash&&c.view().activeFrames<24)c.step({});
        expect(c,251);CHECK(c.view().variant==Pursuit);
    }
    for(int i:{249,250}){
        TA::spawn(c,i);TA::meter(c,200);CHECK(!c.boostInfo().canStart&&c.boostInfo().canShortcut);
        fresh(c,RB|Y|B);CHECK(c.view().clip==i&&!c.view().boosted&&!c.view().pending);
        fresh(c,Boost);CHECK(c.view().boosted);
        c.options.boostFromSheath=true;TA::spawn(c,i);TA::meter(c);
        fresh(c,RB|Y|B);CHECK(c.view().variant==RadianceHold&&c.boostInfo().heldByRB);
        c.options.boostFromSheath=false;
    }
    for(int i:{226,290}){
        TA::spawn(c,i,i==290?3:1);TA::meter(c,100);wait(c,7);CHECK(c.incoming(98));
        fresh(c,RB|B);CHECK(!c.view().boosted&&c.view().boostMeter==100);
        c.step({});fresh(c,RB);CHECK(c.view().boosted);
        c.options.shortcutBoost=false;
        TA::spawn(c,i,i==290?3:1);TA::meter(c);wait(c,7);CHECK(c.incoming(92));
        CHECK(!c.boostInfo().canShortcut&&c.boostInfo().canLink);
        fresh(c,Boost);CHECK(!c.view().boosted);fresh(c,RB);CHECK(c.view().boosted);
        c.options.shortcutBoost=true;
    }
    for(bool keep:{false,true}){
        c.options.pauseBoostOnCharge=keep;
        TA::spawn(c,0);TA::meter(c);TA::ready(c);fresh(c,RT|RB);
        CHECK(c.view().boosted&&c.view().chargeReady);
        wait(c,100,{RT});
        CHECK(c.view().boostFrames==(keep?1500:1400));fresh(c,RT|B);
        CHECK(c.view().variant==RadianceFlash);
    }
    TA::spawn(c,200);TA::meter(c,200);to(c,49);CHECK(!c.boostInfo().canQueue);
    c.step({RB|Y|B});CHECK(c.boostInfo().queued&&c.boostInfo().startIn==20);
    c.step({A});CHECK(!c.boostInfo().queued);wait(c,25);
    CHECK(!c.view().boosted&&c.view().boostMeter>=200);
    TA::spawn(c,200);TA::meter(c,200);to(c,49);
    c.options.bufferBoost=false;
    c.step({RB|Y|B});CHECK(!c.boostInfo().queued&&!c.boostInfo().canQueue);
    wait(c,23);CHECK(!c.view().boosted&&c.boostInfo().canStart);
    c.options.bufferBoost=true;
    TA::spawn(c,200);TA::meter(c,200);to(c,51);c.freeze({RB|Y|B});CHECK(c.boostInfo().queued);
    c.sync(0);CHECK(!c.boostInfo().queued);wait(c,20);CHECK(!c.view().boosted);
    TA::spawn(c,200);TA::meter(c,200);to(c,51);c.freeze({RB|Y|B});c.freeze({});
    CHECK(c.boostInfo().queued);wait(c,18);expect(c,200,69);
    c.step({});expect(c,249);CHECK(c.view().variant==RadianceHold&&c.view().boostMeter==101);
    c.options.holdBoostWithRB=false;
    TA::spawn(c,0);TA::meter(c,100);fresh(c,RB|Y|B);wait(c,35,{Y});
    CHECK(c.view().variant==RadianceHold&&!c.boostInfo().heldByRB);
    c.step({});CHECK(c.view().variant==RadianceFlash);
}
void previews(){
    SECTION("Read-only move suggestions vs real key timing and weapon closing flags");
    auto c=strict();c.options.ascendance=true;c.options.virtualFlight=true;c.options.replaceDodge=true;c.options.boostEnabled=true;
    CHECK(!*moveName(-1));CHECK(!*moveName(9999));
    for(int i=0;i<1000;++i)if(!i||last_frame(i))CHECK(*moveName(i));
    for(int i=1;i<=AirSheathe;++i)CHECK(*moveName(0,i));
    for(int clip:{213,292}){
        CHECK(weaponOffFrame(clip)==150);
        for(int f:{149,150,159,175}){
            TA::spawn(c,clip,3);to(c,f-1);c.step({0,0,1});
            if(f<150)expect(c,clip,f);
            else{expect(c,0);CHECK(c.view().forceSheathe==(f>=150));}
        }
        TA::spawn(c,clip,3);to(c,175);c.step({});expect(c,0);CHECK(c.view().forceSheathe);
        TA::spawn(c,clip,3);to(c,159);fresh(c,A);expect(c,0);CHECK(c.view().dodge&&c.view().forceSheathe);
        TA::spawn(c,clip,3);TA::meter(c);to(c,160);
        for(unsigned key:{RT|A,RT|B,unsigned(X)}){
            CHECK(!c.suggest(key).execute&&!c.suggest(key).pre);
        }
        CHECK(!c.suggest(B).clip&&c.suggest(Y).clip==1&&!c.suggest(LT).clip);
        CHECK(c.suggest(RT).clip==208&&!c.suggest(RT|Y).clip&&!c.suggest(LT|RB).clip);
        CHECK(!c.boostInfo().canStart);
    }
    TA::spawn(c,250);TA::meter(c);
    CHECK(c.suggest(B).execute&&c.suggest(B).clip==251&&c.suggest(B).variant==Double);
    CHECK(c.suggest(B,0,1).variant==DoubleForward);
    CHECK(c.suggest(RT).clip==252&&!c.suggest(RT|A).execute&&!c.suggest(RT|A).pre);
    CHECK(!c.suggest(RB|Y|B).execute&&c.suggest(Boost).boost);
    TA::spawn(c,0);TA::meter(c);TA::ready(c);
    CHECK(c.suggest(RT|RB).execute&&c.suggest(RT|RB).boost);
    CHECK(c.suggest(B).variant==RadianceFlash);
    TA::spawn(c,237,3);TA::landHook(c,1);TA::meter(c);to(c,6);
    CHECK(c.suggest(RT).pre&&c.suggest(RT).clip==295&&c.suggest(RT).inFrames==19);
    CHECK(c.suggest(RT|A).pre&&c.suggest(RT|A).clip==249&&c.suggest(RT|A).inFrames==14);
    CHECK(c.suggest(RB|Y|B).pre&&c.suggest(RB|Y|B).inFrames==14);
    CHECK(!c.suggest(RT|Y).execute&&!c.suggest(RT|Y).pre);
    to(c,25);CHECK(c.suggest(RT).execute&&c.suggest(RT).clip==295);
    TA::spawn(c,237,2);to(c,25);CHECK(!c.suggest(RT).pre&&!c.suggest(RT).execute);
    TA::spawn(c,233,3);to(c,35);CHECK(c.suggest(Y).clip==235);
    CHECK(c.suggest(RB).variant==AirSheathe);
    TA::spawn(c,200);to(c,54);c.freeze({RT|B});CHECK(c.view().pending);
    unsigned char bytes[sizeof(Combat)]{};
    std::memcpy(bytes,&c,sizeof c);
    for(unsigned k=0;k<1024;++k)(void)c.suggest(k,0.f,1.f);
    CHECK(!std::memcmp(&c,bytes,sizeof c));
    c.step({});CHECK(c.view().pending);
    c.options.virtualFlight=false;
    const unsigned pad[]={Y,B,RT,A,X,RT|A,RT|Y,RT|B,LT|RB,Y|B,RB|Y|B,Boost,RB};
    for(bool legacy:{false,true}){
    c.options.boostEnabled=legacy;
    int tested=0,queued=0,immediate=0;
    for(int i=1;i<1000;++i){
        if(!last_frame(i)||(i>=230&&i<237)||(i>=275&&i<=283)||(i>=340&&i<460)||i==465||i==466)continue;
        for(int rank:{1,3})for(int f=1;f<=last_frame(i);f+=3){
            TA::spawn(c,i,rank);TA::meter(c,200);TA::inspect(c,f-1);
            auto idle=c;idle.step({});
            if(idle.view().clip!=i||idle.view().frame!=f)continue;
            std::memcpy(bytes,&idle,sizeof idle);
            for(unsigned key:pad){
                ++tested;
                const auto hint=idle.suggest(key);
                CHECK(!std::memcmp(&idle,bytes,sizeof idle));
                auto actual=c;
                actual.step({key});
                CHECK(!(hint.execute&&hint.pre));
                if(!hint.execute&&!hint.pre){
                    CHECK(actual.view().epoch==c.view().epoch&&actual.view().boostEvent==0);
                    continue;
                }
                if(hint.pre){
                    CHECK(hint.inFrames>0&&actual.view().pending);
                    ++queued;
                    for(int n=1;n<hint.inFrames;++n){
                        actual.step({});
                        CHECK(actual.view().epoch==c.view().epoch);
                    }
                    actual.step({});
                }else{CHECK(!hint.inFrames);++immediate;}
                const auto a=actual.view();
                CHECK(a.clip==hint.clip&&a.frame==hint.frame&&a.variant==hint.variant);
                CHECK((a.boostEvent!=0)==hint.boost&&a.dodge==hint.nativeDodge);
            }
        }
    }
    std::printf("  command predictions legacy=%u: %d, ready=%d, buffer=%d, rejected=%d\n",
        unsigned(legacy),tested,immediate,queued,tested-queued-immediate);
    }
}
void offsets(){
    SECTION("Boost ignition and flash clashes, owner lock, physical eligibility, stagger acknowledgement");
    Combat c{};c.options.ascendance=true;c.options.boostEnabled=true;
    for(unsigned key:{unsigned(Boost),unsigned(LS|RS)}){
        c.options.stickBoost=key==(LS|RS);
        TA::spawn(c,0);TA::meter(c,300);
        fresh(c,key);
        CHECK(c.view().boostEvent==1&&c.view().boosted&&c.view().clashEvent==0);
        for(int f=0;f<=16;++f){
            const auto v=c.view();
            CHECK(v.clashWindow==(f<16)&&v.clashFrames==16-f);
            CHECK(!c.incoming(5,false));
            CHECK(c.incoming(5,true)==(f<16));
            CHECK(!c.incoming(6,true));
            CHECK(c.view().clashEvent==1&&c.view().clashTarget==5);
            CHECK(c.view().clashStagger&&c.view().clashLimit==1&&c.view().clashStock==1);
            if(f<16)CHECK(c.view().armor);
            c.step({});
        }
        CHECK(!c.confirmStagger(5,0)&&!c.confirmStagger(6,1));
        CHECK(c.confirmStagger(5,1)&&!c.confirmStagger(5,1));
        CHECK(c.view().clashLimit==151&&!c.view().clashStagger);
        auto next=[&](Token id){
            fresh(c,key);CHECK(!c.view().boosted&&!c.view().clashWindow);
            c.step({});TA::meter(c,300);fresh(c,key);
            CHECK(c.incoming(id));
            c.step({});
        };
        next(5);CHECK(c.view().clashStock==90&&!c.view().clashStagger);
        next(5);CHECK(c.view().clashStock==151&&c.view().clashStagger);
        next(5);CHECK(c.view().clashStock==151&&c.view().clashStagger);
        CHECK(c.confirmStagger(5,c.view().clashEvent)&&c.view().clashLimit==301);
        next(6);CHECK(c.view().clashLimit==1&&c.view().clashStagger);
        next(5);CHECK(c.view().clashLimit==301&&c.view().clashStock==90);
        for(int n=0;n<18;++n){
            next(5);
            if(c.view().clashStagger)CHECK(c.confirmStagger(5,c.view().clashEvent));
        }
        CHECK(c.view().clashLimit==601);
        c.reset();CHECK(!c.view().clashWindow&&c.view().clashEvent==0&&c.view().boostEvent==0);
    }
    c.options.stickBoost=false;
    c.options.boostStartupFrames=0;TA::meter(c);fresh(c,Boost);
    CHECK(c.view().boosted&&!c.incoming(1));
    c.options.boostStartupFrames=16;
    TA::spawn(c,0);TA::meter(c);fresh(c,Boost);wait(c,750);
    fresh(c,Boost);CHECK(c.view().boostMeter==50&&!c.view().boosted);
    TA::spawn(c,0);TA::meter(c);fresh(c,Boost);fresh(c,Boost|B|Y);
    CHECK(c.view().variant==RadianceHold&&c.view().boostEvent==1&&c.view().boostMeter==0);
    CHECK(c.view().clashWindow&&c.view().clashFrames==2);
    fresh(c,Boost|B|Y);CHECK(c.incoming(10)&&c.view().clashFrames==1);
    fresh(c,Boost|B|Y);CHECK(!c.incoming(10)&&c.view().clashFrames==0);
    wait(c,28);CHECK(c.view().variant==RadianceFlash&&c.view().flashEvent==1);
    CHECK(c.view().aura==1&&c.view().countered);
    for(int f=0;f<=24;++f){
        CHECK(c.view().clashWindow==(f>=8&&f<24));
        CHECK(!c.incoming(21,false));
        CHECK(c.incoming(21)==(f>=8&&f<24));
        if(f==8)CHECK(c.view().armorFrames==14&&c.view().clashEvent==2);
        CHECK(c.view().aura==1);
        c.step({});
    }
    TA::spawn(c,0);TA::meter(c);fresh(c,Boost);wait(c,20);
    TA::ready(c);fresh(c,B);CHECK(c.view().variant==RadianceFlash&&c.view().boostMeter==0);
    TA::spawn(c,0);TA::meter(c);fresh(c,Boost);wait(c,15);
    CHECK(c.incoming(22)&&c.view().armorFrames==14);
    c.freeze({});CHECK(c.view().clashFrames==1&&c.view().armorFrames==14);
    c.step({});CHECK(!c.incoming(22)&&c.view().armor);
    wait(c,13);CHECK(!c.view().armor);
    TA::spawn(c,0);TA::meter(c);fresh(c,Boost);c.interrupt();
    CHECK(c.view().boosted&&!c.view().clashWindow&&!c.incoming(22));
}

void transfers(){
    SECTION("Execution-time rank, late promotions and early helm exits");
    auto c=strict();
    struct Fin {int clip,pre,ready;};
    for(const auto row:{Fin{213,30,50},Fin{292,30,50},Fin{293,39,69},Fin{294,34,64},Fin{213,49,50}}){
        for(int before=0;before<4;++before)for(int after=0;after<4;++after){
            TA::spawn(c,row.clip,before);
            to(c,row.pre-1);fresh(c,RT|B);
            to(c,row.ready-1);TA::setRank(c,after);
            c.step({});
            if(after==3)expect(c,290);
            else expect(c,row.clip,row.ready);
        }
    }
    for(bool hit:{false,true}){
        TA::spawn(c,213,2);to(c,29);fresh(c,RT|B);
        to(c,34);if(hit)CHECK(c.hit(75)==38);
        wait(c,16);
        if(hit)expect(c,290);else expect(c,213,50);
    }
    for(int clip:{232,233,234,235,236,237}){
        TA::spawn(c,clip,3);
        c.interrupt();
        CHECK(c.view().aura==(clip>=235?2:3));
        c.interrupt();CHECK(c.view().aura==(clip>=235?2:3));
    }
    for(int frame:{14,15,16,23,24,45}){
        TA::spawn(c,237,3);to(c,frame);c.interrupt();
        CHECK(c.view().aura==2);
    }
    TA::spawn(c,236,3);wait(c,361);expect(c,0);CHECK(c.view().aura==2);
    TA::spawn(c,213,2);strike(c,25,38);
    CHECK(c.view().aura==3&&c.view().auraHoldFrames==300&&c.view().auraFrames==2700);
    wait(c,300);CHECK(c.view().auraHoldFrames==0&&c.view().auraFrames==2700);
    wait(c,2699);CHECK(c.view().aura==3&&c.view().auraFrames==1);
    c.step({});CHECK(c.view().aura==2&&c.view().auraFrames==8100);
    TA::spawn(c,292,3);TA::duration(c,1000);strike(c,28,42);
    CHECK(c.view().auraFrames==1572&&c.view().auraHoldFrames==300);
    TA::transfer(c,293);strike(c,37,60);
    CHECK(c.view().auraFrames==1872&&c.view().auraHoldFrames==263);
    TA::transfer(c,294);strike(c,39,60);CHECK(c.view().auraFrames==2052);
    TA::transfer(c,292);strike(c,28,42);CHECK(c.view().auraFrames==2052);
    TA::spawn(c,290,3);TA::duration(c,1);c.step({});CHECK(c.view().aura==2&&c.view().auraFrames==8100);
    TA::spawn(c,0,3);TA::duration(c,1);c.step({});CHECK(c.view().aura==2&&c.view().auraFrames==8100);
    CHECK(c.view().gauge==0);
    wait(c,8100);CHECK(c.view().aura==1&&c.view().auraFrames==11700);
    wait(c,11700);CHECK(c.view().aura==0&&c.view().auraFrames==0);

    SECTION("Actor-generation reset, actual victim identity, bounded capacity");
    TA::spawn(c,252,0,0);CHECK(c.incoming());to(c,17);
    CHECK(c.hit(0)==-1&&!c.view().confirmed);
    CHECK(c.hit(0xaaaa00000001ull,14)==17&&c.hit(0xbbbb00000001ull,14)==17);
    const int epoch=c.view().epoch;
    for(int k=0;k<30;++k)CHECK(c.hit(k+1,2)==17);
    CHECK(c.hit(999)==-1&&c.view().overflows==1);
    wait(c,30);Damage d{};int victims=0;
    while(c.pop(d)){CHECK(d.clip==252&&d.epoch==epoch&&d.mv==55);++victims;}
    CHECK(victims==32);
    c.reset();
    CHECK(c.view().epoch!=epoch&&!c.view().overflows&&!c.pop(d));
    CHECK(!c.incoming()&&c.hit(1)==-1);
}

// Every case starts at a real source sample and uses the normal input decoder.
// The caller derives the expected outcome and elapsed ticks independently.
int dispatchAudit(){
    std::ios_base::sync_with_stdio(false);
    std::cin.tie(nullptr);
    int clip,over,f,rank;
    unsigned key;
    while(std::cin>>clip>>over>>f>>rank>>key){
        for(bool freeze:{false,true}){
            Combat state=strict(),extras=strict();
            state.options.useOverrides=extras.options.useOverrides=over!=0;
            extras.options.ascendance=true;
            TA::controlled(state,clip,rank,f,key,freeze);
            TA::controlled(extras,clip,rank,f,key,freeze);
            int delay=0;
            while(state.view().clip==clip&&state.view().pending&&delay<=400){
                state.step({});extras.step({});
                ++delay;
            }
            View out=state.view();
            const auto shell=extras.view();
            if(shell.clip!=out.clip||shell.frame!=out.frame||shell.pending!=out.pending||
               shell.boostMeter||shell.boosted||shell.clashWindow||shell.boostEvent)return 3;
            const int target=out.clip==clip?-1:out.clip;
            // A reservation taken during hitstop commits on resume, even if
            // the source frame already allowed immediate execution.
            std::cout<<target<<' '<<(target==-1?-1:delay)<<(freeze?'\n':' ');
        }
    }
    return std::cin.eof()?0:2;
}

void dumpContext(){
    for(int target=1;target<=999;++target){
        if(!last_frame(target))continue;
        for(int source=0;source<=999;++source){
            if(source&&!last_frame(source))continue;
            for(int f:{0,59,60,61}){
                if(f&&!(source==213&&target==279))continue;
                const auto b=transition(source,target,Plain,f);
                std::printf("B,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",source,target,f,b.startFrame,
                    b.sourceFrames,b.curve,b.mode,b.safeFrames,int(b.matched));
            }
        }
    }
    // A raw contact on a surviving victim. Clear gauge before each pulse
    // to measure per-pulse recovery even if the starting level was full.
    for(int clip:{237,252,295}){
        for(int rank=1;rank<=(clip==295?1:3);++rank){
            auto c=strict();
            TA::spawn(c,clip,clip==237?rank:clip==252?rank-1:2);
            if(clip==237)strike(c,3,0);
            if(clip==252){to(c,17);CHECK(c.incoming()&&c.hit(55)>0);}
            if(clip==295){strike(c,23,5);CHECK(c.collect(100,2));}
            for(int tick=0;tick<120;++tick){
                c.step({});
                Damage d{};
                while(c.pop(d)){
                    TA::resource(c,0);c.confirmDamage(d);
                    std::printf("S,%d,%d,%d,%d,%d,%d,%d\n",clip,rank,d.phase,d.shellSet,d.rawMv,
                        int(d.partsBreakRate*1000+.5f),int(c.view().gauge+.5f));
                }
            }
        }
    }
    std::vector<int> profiles;
    for(int s=0;s<=999;++s){
        auto c=collision_set(s);
        bool seen=false;
        for(auto id:profiles)if(id==c.hitStopId)seen=true;
        if(c.hitStopFrames&&!seen){
            profiles.push_back(c.hitStopId);
            for(int scale:{600,1000,1717}){
                const int span=(c.hitStopFrames*scale+999)/1000;
                for(int t=0;t<span;++t)
                    std::printf("R,%d,%d,%d,%d\n",c.hitStopId,scale,t,hitstopRateQ16(c.hitStopId,t,scale));
            }
        }
        if(!c.count)continue;
        for(int j=0;j<c.count;++j){
            const auto p=c.caps[j];
            std::printf("C,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",s,c.group,j,int(p.startCm),int(p.endCm),
                int(p.radiusCm),c.hitStopId,c.hitStopFrames,int(c.resolved),int(10000*c.equivalentPauseFrames+.5f),int(c.partsBreakRate*1000+.5f));
        }
    }
}
void dumpNumeric(){
    std::puts("clip,override,frame,phase,raw,powered,pre,execute,generic,invulnerable,sa,ha,request,turn_milli,aim_milli,forward_milli,counter_window,no_hit_remaining");
    for(int i=1;i<=999;++i){
        if(!last_frame(i))continue;
        for(int o=(i==286||i==287)?0:1;o<=1;++o){
            Combat a=strict(),b=strict();
            a.options.useOverrides=b.options.useOverrides=o!=0;
            TA::sampleStart(a,i,0);TA::sampleStart(b,i,100);
            for(int f=0;f<=last_frame(i);++f){
                TA::inspect(a,f);TA::inspect(b,f);
                unsigned preBits=0,execBits=0;
                bool all=false;
                for(unsigned t=0;t<unsigned(Track::Count);++t){
                    const auto w=window(i,f,Track(t),o!=0);
                    if(w.pre)preBits|=1u<<t;
                    if(w.execute)execBits|=1u<<t;
                    all|=w.generic;
                }
                const View va=a.view(),vb=b.view();
                std::printf("%d,%d,%d,%d,%d,%d,%u,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",i,o,f,va.phase,va.rawMv,vb.rawMv,
                    preBits,execBits,int(all),int(vb.invulnerable),int(vb.superArmor),int(vb.hyperArmor),vb.requestSet,int(turn(i,f).speedDeg*1000+.5f),
                    int(vb.aimRate*1000+.5f),int(vb.rootForwardRate*1000+.5f),int(vb.counterWindow),vb.noHitFrames);
            }
        }
    }
}

struct Record {Input input;unsigned incoming,contact,request;};
std::uint64_t run(const std::vector<Record>& stream,int groupSize,bool ext,bool rolls,bool prior){
    Combat c{};
    c.options.ascendance=ext;c.options.virtualFlight=true;c.options.replaceDodge=rolls;
    c.options.boostEnabled=c.options.wakeSheath=prior;
    std::uint64_t hash=14695981039346656037ull;
    const auto fold=[&hash](std::uint64_t x){hash=(hash^x)*1099511628211ull;};
    for(std::size_t at=0;at<stream.size();at+=groupSize){
        // A 30 Hz host presents one state sample for two source substeps.
        const Input in=stream[at].input;
        for(int f=0;f<groupSize;++f){
            const auto& event=stream[at+f];
            if((event.request&32767)==1)c.reset();
            if((event.request&4095)==42)c.interrupt();
            if((event.request&63)==3)c.freeze(in);
            else c.step(in);
            if(event.incoming%41==0){
                const bool immune=c.view().invulnerable;
                const bool parry=c.incoming();
                CHECK(immune==parry);
                if(!parry&&!c.view().armor&&event.incoming%5==0)c.interrupt();
            }
            auto v=c.view();
            if(v.phase>=0&&event.contact%4){
                Token t=1+event.contact%4;
                const int mv=c.hit(t,event.contact%10,(event.contact&16)!=0);
                CHECK(c.hit(t)==-1);
                fold(std::uint64_t(mv+1));
            }
            Damage d{};
            while(c.pop(d)){
                CHECK(d.mv>0&&d.target!=0&&d.aura>=0&&d.aura<=3);
                if(event.contact%11!=0)fold(c.confirmDamage(d));
                fold(d.target);fold(d.mv);fold(d.phase);fold(d.epoch);
            }
            v=c.view();
            CHECK(v.clip==0||last_frame(v.clip)>0);
            CHECK(v.frame>=0&&v.frame<=v.lastFrame&&v.activeFrames>=0);
            CHECK(v.gauge>=0&&v.gauge<=100.001f&&v.aura>=0&&v.aura<=3);
            CHECK((v.aura==0)==(v.auraFrames==0));
            CHECK(v.boostMeter>=0&&v.boostMeter<=300&&v.boostFrames>=0);
            CHECK(v.blueFrames>=0&&v.blueFrames<=60&&v.charge<=4&&v.charge>=0);
            CHECK(!v.overflows&&v.mv>=0&&v.rawMv>=0&&v.epoch>=0);
            CHECK(!v.invulnerable||v.clip==226||v.clip==290||v.clip==252||v.clashWindow||v.rollFrames||(recovery(v.clip)&&v.frame<74));
            CHECK(!v.counterWindow||v.invulnerable);
            CHECK(v.phase>=0||v.mv==0);
            CHECK(v.damageTakenRate==1.f||(v.damageTakenRate==.3f&&v.fullArmor));
            CHECK(!v.fullArmor||v.armor);
            CHECK(!v.armor||v.fullArmor||v.superArmor);
            CHECK(v.verticalMeters>=0&&v.verticalMeters<7&&v.rootScale>=0);
            if(v.dashFacing){
                CHECK(std::hypot(v.forwardDeltaMeters,v.lateralDeltaMeters)<=.5625f&&std::isfinite(v.dashYaw));
                CHECK(v.rootScale==0&&v.variant!=Flurry);
            }else CHECK(v.forwardDeltaMeters>=-.15f);
            fold(unsigned(v.verticalMeters*10000));fold(unsigned((v.forwardDeltaMeters+1.f)*10000));
            fold(v.pending);fold(v.clashEvent);fold(v.boostEvent);fold(v.clashFrames);
            if(!ext)CHECK(!v.blue&&!v.boosted&&v.boostMeter==0);
            if(!prior)CHECK(!v.boosted&&!v.boostMeter&&!v.clashEvent&&!v.boostEvent&&!v.clashWindow);
            fold(v.clip);fold(v.frame);fold(v.epoch);fold(v.phase+1);
            fold(v.aura);fold(v.auraFrames);fold(v.auraHoldFrames);fold(unsigned(v.gauge*100));
            fold(v.boostMeter);fold(v.boostFrames);fold(v.variant);fold(v.activeFrames);
            fold(v.confirmed);fold(v.countered);fold(v.dodge);fold(v.blue);fold(v.mv);
        }
    }
    return hash;
}
void stress(){
    SECTION("Reproducible 60 Hz versus 30 Hz double-substep randomized replay");
    Combat c{};
    unsigned keys[]={0,0,0,Y,B,RT,RT,RT,A,X,Y|B,RT|A,RT|B,RT|Y,LT|RB,LS|RS,Boost,RB|Y|B,RT|Y|B};
    std::mt19937 random(0x123a736fu);
    std::vector<Record> stream;
    stream.reserve(320000);
    Input in{};
    for(int n=0;n<160000;++n){
        if(random()%4==0)in.held=keys[random()%(sizeof(keys)/sizeof(unsigned))];
        if(random()%15==0){
            in.x=float(int(random()%5)-2)*.5f;
            in.z=float(int(random()%5)-2)*.5f;
        }
        in.down=random()%2000==0;
        in.airborne=random()%80==0;
        in.landed=random()%80==0;
        in.exhausted=random()%19==0;
        in.sliding=random()%100==0;
        in.sheathed=random()%4==0;
        for(int f=0;f<2;++f)stream.push_back({in,unsigned(random()),unsigned(random()),unsigned(random())});
    }
    for(bool ext:{false,true})for(bool rolls:{false,true})for(bool prior:{false,true}){
        if(prior&&!ext)continue;
        const auto h60=run(stream,1,ext,rolls,prior),h30=run(stream,2,ext,rolls,prior);
        std::printf("  Ascendance=%u, replaceDodge=%u, legacy=%u, %zu logical frames, 60 Hz=%016llx, 30 Hz=%016llx\n",
            unsigned(ext),unsigned(rolls),unsigned(prior),stream.size(),static_cast<unsigned long long>(h60),static_cast<unsigned long long>(h30));
        CHECK(h60==h30);
    }
}


} // namespace
int main(int argc,char** argv){
    if(argc==2&&!std::strcmp(argv[1],"--iai")){twoExtras(true);return 0;}
    if(argc==2&&!std::strcmp(argv[1],"--boost")){boostHud(true);return 0;}
    if(argc==2&&!std::strcmp(argv[1],"--dodge")){dodgeCommands(true);return 0;}
    if(argc==2&&!std::strcmp(argv[1],"--slowdown")){hitClock(true);return 0;}
    if(argc==2&&!std::strcmp(argv[1],"--branches")){branchClock(true);return 0;}
    if(argc==2&&!std::strcmp(argv[1],"--context")){dumpContext();return 0;}
    if(argc==2&&!std::strcmp(argv[1],"--numeric")){dumpNumeric();return 0;}
    if(argc==2&&!std::strcmp(argv[1],"--dispatch"))return dispatchAudit();
    if(argc==2&&!std::strcmp(argv[1],"--flight")){flight(true);return 0;}
    if(argc==2&&!std::strcmp(argv[1],"--rates")){playbackAudit(true);return 0;}
    playbackAudit();windows();recoveries();contextRules();hitClock();branchClock();normal();spiritChain();counters();iai();helm();flight();chords();charging();stamina();passives();passiveHost();focusJump();lingyue();ascendanceLinks();ascendanceCommands();dashMotion();protection();dodgeCommands();basicSheathe();twoExtras();boostHud();boostControls();previews();offsets();transfers();stress();
    std::printf("PASS %d checks, sizeof(Combat)=%zu\n",checks,sizeof(Combat));return 0;
}
