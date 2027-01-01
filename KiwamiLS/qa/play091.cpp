// Controller-to-pose replay without the game, Steam, devices, or save data.
#include "runtime/guide.h"
#include <cstdlib>
#include <cstdio>
using namespace engine;
using namespace kls;
namespace kls {
struct TestAccess {
    static void spawn(Combat& c,int clip){
        c.reset();c.v.gauge=100;c.enter(clip,0,0);
    }
};
}
static Hunter h;
static KlsBridge stub{};
static ink::Branches hud;
static void silent(const char*,...){}
static FILE* out;
static const char* route;
static int tick;
static float dist;
#define REQUIRE(q) do{if(!(q)){fprintf(stderr,"line %d %s %s t%d clip %d f%d\n",__LINE__,#q,route,tick,h.core.view().clip,h.core.view().frame);exit(2);}}while(false)
void begin(const char* name,int clip=0,bool drawn=true){
    route=name;tick=0;dist=0;h.controls={};stub.route={};h.drawn=drawn;h.handoff=0;h.pose={};h.before={};
    h.controls.canRun=!drawn;h.core.options.ascendance=false;h.core.options.boostEnabled=false;
    TestAccess::spawn(h.core,clip);hud={};
}
XINPUT_GAMEPAD frame(WORD buttons=0,int z=0,int rt=0,int lt=0,bool ack=false,int x=0){
    ++stub.frame;stub.pad.Gamepad={buttons,BYTE(lt),BYTE(rt),short(x),short(z),0,0};
    XINPUT_STATE sent=stub.pad;auto& c=h.controls;
    stub.route.update(stub.pad.Gamepad,stub.frame,c.focus);
    c.filterActive(&sent);c.poll();h.input=c.sampleAt(0,h.pose.yaw);
    h.before=h.pose;h.pose.delta={};
    for(int i=0;i<2;i++){
        h.input.sheathed=!h.drawn;
        auto last=h.core.view();h.core.step(h.input);auto v=h.core.view();
        h.motionStep(last,v);++tick;
        if(i){
            c.canUse=!v.clip&&!(h.input.held&LT);c.canRun=!v.clip&&!h.drawn;
            c.lockMove=v.clip||v.pending;h.reconcile(v,ack);
        }
        hud.plan(h.core,h.input,h.drawn);
        const bool air=v.clip==233||v.clip==234||(v.clip>=90&&v.clip<=92);
        hud.quickAttack(air,!c.focus&&c.canUse&&!c.lockMove&&!c.utility,false);
        hud.concise(h.core.queuedKeys(),v.focus&&c.focus,false,h.input.held,v.clip!=0);
        hud.layout(v,stub.frame);
        unsigned keys=0,used=0;
        for(int j=0;j<hud.n;j++){
            auto key=hud.list[j].mask;keys|=key;
            REQUIRE(hud.rowFor[j]==j&&!(used&(1u<<hud.rowFor[j])));
            REQUIRE(key!=A||hud.list[j].variant==AirSheathe);
            REQUIRE(hud.list[j].dest<60||hud.list[j].dest>65);
            used|=1u<<hud.rowFor[j];
            if(!v.clip&&!h.drawn)REQUIRE(key==Y||key==RT||key==X||key==(X|A));
            if(key==X&&!air)REQUIRE(hud.list[j].dest==-101);
        }
        int p=h.pose.clip,f=h.pose.frame,id=p;
        if(p>=0){
            auto clip=h.bank.present(p);REQUIRE(clip);
            auto vis=h.bank.visual(clip,p,v.charge);
            REQUIRE(f>=0&&f<(int)vis->obj.samples);
            if(vis!=&clip->motion)id+=v.charge==2?100:110;
        }
        auto mask=p<0?(h.drawn?3:4):!h.drawn&&!v.clip?4:ki_motion::mask(p,f);
        fprintf(out,"%s,%d,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.4f,%.5f,%d,%d,%.5f,%u,%d,%d,%u,%d,%d\n",
            route,tick,h.input.held,v.clip,v.frame,v.variant,v.epoch,id,f,mask,h.drawn,h.handoff,
            dist+h.pose.delta.z,h.pose.yaw,v.charge,v.chargePose,v.chargeFill,keys,hud.n,ack,sent.Gamepad.wButtons,sent.Gamepad.sThumbLY,c.lockMove);
    }
    dist+=h.pose.delta.z;return sent.Gamepad;
}
int wmain(int argc,wchar_t** argv){
    if(argc!=3)return 1;
    dir=std::wstring(argv[1])+L"\\";
    api=&stub;stub.connected=true;stub.log=silent;
    route="assets";REQUIRE(h.bank.init(true));h.bank.clear();REQUIRE(h.bank.init());
    REQUIRE(!_wfopen_s(&out,argv[2],L"wb"));
    fputs("route,tick,held,clip,f,variant,epoch,pose,pf,mask,drawn,wait,cm,yaw,tier,chargePose,fill,hud,rows,ack,nativeButtons,nativeY,lock\n",out);
    for(int move:{0,30000}){
        begin(move?"step":"draw",0,false);frame(0,move,0,255);REQUIRE(!h.core.view().clip&&!h.drawn);
        frame(0,move);frame(0x8000,move);frame(0,move);frame(0,move);REQUIRE(h.core.view().clip==(move?200:1)&&h.drawn);
        for(int i=0;i<32;i++)frame();
        if(move){
            begin("runNative");
            for(int j=0;j<18;++j){
                const auto pass=frame(0x200,move);
                REQUIRE(pass.wButtons==0x200&&pass.sThumbLY&&!h.core.view().clip);
                REQUIRE(h.controls.original);
            }
            h.drawn=false;h.controls.canRun=true;
            const auto release=frame(0,move,0,0,true);
            REQUIRE(!release.wButtons&&release.sThumbLY&&!h.controls.original);
        }
        for(bool drawn:{false,true}){
            for(WORD buttons:{0x4000,0x4200}){
                begin(move?"runX":"standX",0,drawn);
                const auto pass=frame(buttons,move);
                REQUIRE(pass.wButtons==XINPUT_GAMEPAD_X&&h.controls.original);
                REQUIRE(!h.core.view().clip&&h.drawn==drawn);
                for(int i=0;i<4;++i)frame(0,move);
                REQUIRE(!h.core.view().clip&&!h.handoff);
            }
        }
        // A blocked press must not queue a sheathe. Exercise old recovery
        // assets by starting them explicitly, even though X no longer does.
        begin("blockedX");h.controls.canUse=false;
        REQUIRE(!frame(0x4000,move).wButtons);frame(0,move);frame(0,move);
        REQUIRE(!h.core.view().clip&&h.drawn);
        begin(move?"movingRecovery":"fixedRecovery",move?3:2);
        while(h.core.view().clip&&tick<150)frame(0,move);
        REQUIRE(!h.drawn&&!h.core.view().clip&&h.handoff>0);
        frame(0,30000);REQUIRE(h.pose.clip>=0&&h.controls.lockMove);
        frame(0,30000,0,0,true);REQUIRE(!h.handoff&&!h.controls.lockMove&&h.pose.clip<0);
        auto walk=frame(0,30000,0,0,true);REQUIRE(walk.sThumbLY);
        REQUIRE(frame(0x200,30000,0,0,true).wButtons&0x200);
        begin(move?"holdForward":"holdNeutral",250);
        frame(0x2000,move);
        for(int j=0;j<18;++j){
            frame(0,move);
            REQUIRE(h.core.view().clip==250&&!h.core.view().blue&&h.core.view().variant==Plain);
            for(int k=0;k<hud.n;k++)REQUIRE(hud.list[k].mask!=B);
        }
        REQUIRE(fabs(dist)<2);
    }
    for(int clip:{213,292}){
        begin(clip==213?"round":"red",clip);
        while(tick<148)frame(0,tick>116?30000:0);
        REQUIRE(h.drawn&&h.core.view().clip==clip);frame(0,30000);
        REQUIRE(!h.drawn&&!h.core.view().clip);frame(0,30000,0,0,true);
        REQUIRE(frame(0,30000,0,0,true).sThumbLY&&!h.drawn);
    }
    // Direction + B must neither move nor turn the drawn attack into
    // a hidden variant. The following RT still draws ordinary Iai.
    for(int dx:{-30000,0,30000}){
        begin(dx?"sideHold":"reverseHold",250);
        int dz=dx?0:-30000;
        frame(0x2000,dz,0,0,false,dx);
        for(int j=0;j<10;++j){
            frame(0,dz,0,0,false,dx);
            REQUIRE(h.core.view().clip==250&&!h.core.view().blue);
        }
        frame(0,0,255);frame();
        REQUIRE(h.core.view().clip==252&&h.core.view().variant==Plain);
    }
    begin("spirit",0,false);frame(0,0,255);frame();frame();REQUIRE(h.core.view().clip==208);
    begin("shoulderPrayer",0,false);
    for(unsigned i=0;i<ki_lock::Pad::hold;++i)REQUIRE(!frame(0x100).wButtons);
    for(int i=0;i<25;++i)REQUIRE(frame(0x100).wButtons==0x200);
    frame();REQUIRE(!stub.route.pendingCenter);
    begin("prayer",0,false);frame(0x40);frame(0x40);
    for(int i=0;i<35;i++)REQUIRE(frame(0x40).wButtons&0x200);
    frame();frame();REQUIRE(!(frame(0x100,30000,0,255).wButtons&0x200));
    for(int path:{0,1,2,3}){
        const char* cases[]={"padIai","padCounter","padBThenY","padBThenRT"};
        begin(cases[path]);frame(0x8000);
        while(tick<54)frame();
        REQUIRE(h.core.view().clip==200);
        frame(0x1000,0,255);
        while(tick<250&&h.core.view().clip!=250)frame();
        REQUIRE(h.core.view().clip==250);
        const int move=path==3?30000:0;
        if(path>=2){
            frame(0x2000,move);for(int i=0;i<9;++i)frame(0,move);
            REQUIRE(h.core.view().clip==250&&!h.core.view().pending);
        }
        frame(path%2?0:0x8000,move,path%2?255:0);
        frame(0,move);frame(0,move);
        REQUIRE(h.core.view().clip==(path%2?252:251)&&h.core.view().variant==Plain);
        for(int j=0;j<55;++j)frame(0,move);
    }
    for(int clip:{226,252})for(int scenario:{0,1,2}){
        const bool late=scenario==1,whiff=scenario==2;
        begin(clip==226?"foresight":"iai",clip);
        ki_guide::Practice drill{};
        const int incoming=late?(clip==226?24:18):10;
        int shown=0;
        for(int at=0;at<80;++at){
            if(at==incoming)h.core.incoming(81,true);
            if(!whiff&&at==(clip==226?70:18))REQUIRE(h.core.hit(81)>0);
            auto v=h.core.view();
            shown+=drill.observe(v.clip,v.epoch,v.countered,v.confirmed,at);
            h.core.step({});
        }
        REQUIRE(shown==(scenario==0)&&drill.iai==(clip==252&&!scenario)&&drill.foresight==(clip==226&&!scenario));
        printf("counter %d incoming %d whiff %d successes %d\n",clip,incoming,whiff,shown);
    }
    for(int held:{0x2000,0xa000}){
        begin("closed",0,false);
        for(int j=0;j<10;++j)frame(WORD(held));
        REQUIRE(!h.drawn&&!h.core.view().clip);
    }
    for(int pressed:{0,1}){
        begin("interrupt",213);
        while(tick<148)frame();
        h.core.interrupt();
        REQUIRE(!h.core.view().clip&&!h.core.view().forceSheathe);
        h.handoff=4;h.controls.allowRoll=pressed;h.controls.utility=!pressed;
        h.reconcile(h.core.view(),false);REQUIRE(!h.handoff);
    }
    begin("charge");int seen=0,poses=0,previous=0;
    for(int j=0;j<145;j++){
        int d=j%40/8;frame(0,d==1?30000:d==2?-30000:0,255,0,false,d==3?30000:d==4?-30000:0);
        auto v=h.core.view();if(!v.charge)continue;
        REQUIRE(v.chargePose>=previous);previous=v.chargePose;
        REQUIRE(v.chargeReady==(v.charge==4));seen|=1<<v.charge;
        if(v.clip>=275&&v.clip<=278)poses|=1<<(v.clip-275+4*(v.charge-2));
        if(v.clip==281&&!v.chargeReady)REQUIRE(h.pose.clip==279&&h.pose.frame==v.chargePose);
    }
    REQUIRE(seen==28&&poses==4095);
    for(int j=0;j<20;j++)frame();
    REQUIRE(!h.core.view().chargeReady);
    fclose(out);puts("PASS controller/pose: both sets, draw, X, first walk, sprint, round, red, B ignored in special sheath, Y and RT, charge 3x4, release, RB/LB");
}
