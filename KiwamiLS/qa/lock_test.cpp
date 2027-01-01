// Deterministic XInput packet replays and camera target selection. No DLL load, live controller or game.
#include "lock/pad.h"
#include "lock/center.h"
#include <cstdio>
#include <cstdlib>
using namespace ki_lock;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL %d %s\n",__LINE__,#x);std::exit(2);}}while(0)
static constexpr WORD R3=0x80,L3=0x40,LB=0x100,RB=0x200,START=0x10;
static XINPUT_GAMEPAD g(WORD flags,int x=0,int y=0){
    XINPUT_GAMEPAD v{};v.wButtons=flags;v.sThumbLX=SHORT(x);v.sThumbLY=SHORT(y);return v;
}

static void checkCenter(){
    const Mark pin{11,12,13,14,8,1},preview{21,22,23,24,3,1},other{31,32,33,34,7,1};
    for(auto stale:{Mark{},Mark{99,12,13,14,8,1},Mark{11,99,13,14,8,1},
                  Mark{11,12,99,14,8,1},Mark{11,12,13,99,8,1},
                  Mark{11,12,13,14,99,1},Mark{11,12,13,14,8,2}}){
        Aim a;
        a.consider(stale,true,12,12,0,true,pin,preview);
        a.consider(other,true,0,4,0,true,pin,preview);
        a.consider(preview,false,0,3,0,true,pin,preview);
        CHECK(!a);
        a.consider(pin,false,-300,0,0,true,pin,preview);
        CHECK(a&&a.source==Source::Pin&&a.target==pin);
        CHECK(std::abs(a.yaw+1.5707963f)<.00001f);
    }
    Aim a;
    a.consider(other,true,NAN,0,0,false,{},{});
    a.consider(other,true,0,NAN,0,false,{},{});
    a.consider(other,true,3000,0,NAN,false,{},{});
    a.consider(other,true,0,0,0,false,{},{});
    a.consider(other,true,0,15001,0,false,{},{});
    CHECK(!a&&a.source==Source::Home);
    a.consider(pin,false,0,25,0,false,{},{});
    CHECK(a.source==Source::Small);
    a.consider(other,true,0,-550,0,false,{},{});
    CHECK(a.source==Source::Boss&&a.target==other);
    a.consider(pin,true,0,2200,0,false,{},{});
    CHECK(a.target==pin); // same rank, prefer the one already in the view
    a.consider(preview,false,0,-4000,0,false,{},preview);
    a.consider(other,true,0,500,0,false,{},preview);
    CHECK(a.source==Source::Preview&&a.target==preview);
    for(unsigned tick:{0u,0xfffffffcu,701u}){
        Recent seen;
        seen.observe(pin,tick);
        seen.observe({},tick+2);
        CHECK(seen.get(tick+4,4)==pin);CHECK(!seen.get(tick+5,4));
        seen.observe(other,tick+5);CHECK(seen.get(tick+6,4)==other);
        for(int side:{-1,1}){
            const float dir=float(side);
            const Aim start{pin,Source::Pin,dir*3.13f};
            const Aim wrapped{pin,Source::Pin,-dir*3.12f};
            Center c;
            c.begin(start,tick);
            for(unsigned j=0;j<Center::duration;j++){
                CHECK(c.check(tick+j,true,false));
                CHECK(c.adjust(wrapped,tick+j));
                CHECK(c.yaw==(j?wrapped.yaw:start.yaw)||
                    std::abs(std::remainder(c.yaw-wrapped.yaw,Center::tau))<.00001f);
                const float first=c.yaw;
                CHECK(c.adjust(start,tick+j));CHECK(c.yaw==first); // duplicate poll
            }
            CHECK(!c.check(tick+Center::duration,true,false));
            c.begin(start,tick);CHECK(!c.check(tick+2,true,false)); // missed tick
            c.begin(start,tick);CHECK(!c.check(tick+1,false,false)); // native end
            c.begin(start,tick);CHECK(!c.check(tick+1,true,true)); // stick or menu
            c.begin(start,tick);CHECK(!c.adjust(a,tick+1)); // identity changed
            c.begin(start,tick);CHECK(!c.adjust({},tick+1)); // death or lost unit
            c.begin(start,tick);
            CHECK(c.adjust({pin,Source::Pin,dir*2.53f},tick+1));
            CHECK(std::abs(c.yaw-dir*2.92f)<.0001f);
            CHECK(!c.adjust({pin,Source::Pin,0},tick+2)); // crossed the pivot
        }
        Pad p;
        for(unsigned keys:{0u,0x200u})for(bool focus:{true,false}){
            p.clear();
            auto raw=g(WORD(LB|keys),0,32000);
            raw.bLeftTrigger=focus?255:0;
            p.update(raw,tick,focus);CHECK(!p.skill&&!p.pendingCenter);
            raw.wButtons=WORD(keys);
            p.update(raw,tick+1,focus);CHECK(!p.skill&&p.pendingCenter);
            p.discard();p.update(raw,tick+1,focus);CHECK(!p.pendingCenter);
        }
        // A released LB can survive one delayed camera tick. A fresh R3,
        // menu or skill press cancels it before it acquires the new target.
        for(WORD edge:{R3,START,WORD(LB|XINPUT_GAMEPAD_Y),L3}){
            p.clear();
            p.update(g(LB),tick);p.update(g(0),tick+1);CHECK(p.pendingCenter);
            p.update(g(edge),tick+2);CHECK(!p.pendingCenter);
            CHECK(p.pendingLock==(edge==R3));
            CHECK(p.skill==(edge==(LB|XINPUT_GAMEPAD_Y)));
        }
        for(bool left:{true,false}){
            p.clear();
            auto raw=g(LB);
            if(left)raw.bLeftTrigger=255;
            else raw.bRightTrigger=255;
            p.update(raw,tick);p.update(g(0),tick+2);
            CHECK(!p.pendingCenter&&!p.skill); // standalone modifier
        }
    }
}
int main(){
    checkCenter();
    for(unsigned repeats:{1u,2u,5u,12u})for(unsigned base:{0u,0xfffffffcu,10135u}){
        Pad p;
        for(unsigned i=0;i<40;++i)for(unsigned k=0;k<repeats;++k){
            auto input=g(R3);
            p.update(input,base+i);
            CHECK(p.pendingLock==(!i&&!k));CHECK(!p.pendingCenter);
            p.discard();p.standalone(input,base+i);CHECK(!input.wButtons);
        }
        p.update(g(0),base+40);p.update(g(R3),base+41);
        CHECK(p.pendingLock);p.expire(base+42);CHECK(p.pendingLock);
        p.expire(base+43);CHECK(!p.pendingLock);
        for(unsigned n=1;n<=20;++n)for(int moving:{0,1}){
            p.clear();
            for(unsigned i=0;i<n;++i)for(unsigned k=0;k<repeats;++k){
                auto input=g(LB,0,30000*moving);
                p.update(input,base+i);
                CHECK(!p.pendingLock&&!p.pendingCenter);
                CHECK(p.skill==(!moving&&i>=Pad::hold));
                p.standalone(input,base+i);CHECK(input.wButtons==(p.skill?RB:0));
            }
            p.update(g(0),base+n);
            CHECK(p.pendingCenter==(n<=Pad::hold));CHECK(!p.skill&&!p.pendingLock);
        }
        for(unsigned i=1;i<16;++i){
            WORD buttons=WORD(i<<12);
            p.clear();
            p.update(g(LB),base);
            auto input=g(LB|buttons,32000);
            p.update(input,base+1);CHECK(p.skill);p.standalone(input,base+1);
            CHECK(input.wButtons==RB&&!input.sThumbLX);
            auto held=g(buttons);
            p.update(held,base+2);p.standalone(held,base+2);
            CHECK(held.wButtons==(RB|buttons)&&!p.pendingCenter);
            held=g(buttons);p.update(held,base+3);p.standalone(held,base+3);
            CHECK(!held.wButtons&&!p.pendingCenter);
            p.update(g(0),base+4);CHECK(!p.skill&&!p.faceSuppressed);
            for(unsigned k=0;k<repeats;++k){
                input=g(LB|buttons);p.update(input,base+5);p.standalone(input,base+5);
                CHECK(input.wButtons==RB);
            }
            for(unsigned k=0;k<repeats;++k){
                input=g(0);p.update(input,base+6);p.standalone(input,base+6);
                CHECK(input.wButtons==(RB|buttons)&&!p.pendingCenter);
            }
            input=g(0);p.update(input,base+7);p.standalone(input,base+7);CHECK(!input.wButtons);
        }
        for(WORD keys:{WORD(L3|R3),WORD(R3|START),WORD(LB|START),WORD(LB|L3)}){
            p.clear();p.update(g(keys),base);CHECK(!p.pendingLock);
            p.update(g(0),base+1);CHECK(!p.pendingCenter);
        }
        for(WORD keys:{R3,LB,WORD(LB|R3)}){
            p.clear(keys);
            p.update(g(keys),base);p.update(g(0),base+1);
            CHECK(!p.pendingLock&&!p.pendingCenter);
        }
        p.clear();
        for(unsigned i=0;i<12;i++)p.update(g(LB,0,31000),base+i);
        for(unsigned i=0;i<9;i++){
            p.update(g(LB),base+12+i);
            CHECK(p.skill==(i+1>=Pad::hold));
        }
        p.update(g(0),base+22);CHECK(!p.pendingCenter);
    }
    // Same world-space heading under arbitrary camera rotation or wrap.
    for(int t=0;t<64;++t)for(int a=-36;a<=36;++a){
        auto raw=g(0,int(31200*std::sin(t*.13)),int(31200*std::cos(t*.13)));
        Walk w;w.begin(raw,.73f);CHECK(w.active);
        auto out=raw;float cam=.1f*a;w.correct(out,cam);
        auto angle=[](const XINPUT_GAMEPAD& v,float yaw){return yaw-std::atan2(float(v.sThumbLX),float(v.sThumbLY));};
        CHECK(std::abs(std::remainder(angle(raw,.73f)-angle(out,cam),6.2831853f))<.00005f);
        // Focus already held, pressed mid-turn, then released. Keep walking
        // in exactly the old world direction through the entire camera ease.
        for(unsigned i=2;i<=12;i++){
            out=raw;out.bLeftTrigger=i%3==1?0:255;
            out.wButtons=i%2?RB:0;
            const float ease=.73f+(cam-.73f)*i/12.f;
            w.correct(out,ease,i);
            CHECK(w.active);
            CHECK(std::abs(std::remainder(angle(raw,.73f)-angle(out,ease),6.2831853f))<.00005f);
        }
        auto idle=g(0);w.correct(idle,cam);CHECK(!w.active);
        w.begin(raw,.2f);auto steer=g(0,raw.sThumbLY,-raw.sThumbLX);
        w.correct(steer,cam);CHECK(!w.active);
    }
    // Several continuous turns after an LB recenter, including crossing
    // +/-pi, repeated packets and a roll with the stick still held.
    for(int sign:{-1,1})for(int samples:{12,19,29,60,83})for(float r:{8400.f,15400.f,32766.f})
    for(int offset=-18;offset<=18;++offset){
        const float entry=2.9f;
        auto raw=g(0,0,int(r)); Walk w;w.begin(raw,entry,42);
        for(int j=0;j<=samples*3;j++){
            const float angle=sign*6.2831853f*j/samples;
            const float yaw=std::remainder(entry+.172f*offset*std::min(1.f,j/8.f),6.2831853f);
            raw=g(j%samples==7?XINPUT_GAMEPAD_A:0,int(r*sinf(angle)),int(r*cosf(angle)));
            if(j%17<5)raw.bLeftTrigger=255;
            auto out=raw;w.correct(out,yaw,j+42);
            CHECK(w.active);
            CHECK(fabsf(std::remainder(yaw-atan2f(float(out.sThumbLX),float(out.sThumbLY))-entry+angle,6.2831853f))<.00030f);
            auto repeat=raw;w.correct(repeat,yaw,j+42);
            CHECK(repeat.sThumbLX==out.sThumbLX&&repeat.sThumbLY==out.sThumbLY);
        }
        auto fresh=g(0,int(r),0);w.correct(fresh,entry,43+samples*3);
        CHECK(!w.active);
    }
    std::printf("lock toggle, packet repetition, tap, hold, menu, skills, walk, targets, one-shot %u checks passed\n",checks);
}
