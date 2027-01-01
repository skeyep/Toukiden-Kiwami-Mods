// Paired executions of the retail settings, the hinted commands and hit receipts.
#include "combat/hint_plan.h"
#include "runtime/breaks.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
namespace kls {
struct TestAccess {
    static Combat start(int clip,int rank,int damage=120){
        Combat c;
        c.options.ascendance=false;c.options.boostEnabled=false;c.options.blueOnIaiCounter=false;
        c.options.chordFrames=4;c.options.spiritLagFrames=6;c.options.wildDamagePercent=damage;
        c.options.jointPartShift=16;
        c.reset();c.setAura(rank);c.v.auraHoldFrames=0;c.v.gauge=100;c.lastPassiveGain=300;
        c.enter(clip);return c;
    }
    static int rate(const Combat& c,int i){return c.factor(i);}
};
}
using namespace kls;
static int checks=0;
#define EXPECT(X) do{++checks;if(!(X)){auto q=c.view();std::fprintf(stderr,"FAILED L%d: %s: clip=%d frame=%d rank=%d counter=%d confirmed=%d pending=%d charge=%d\n",__LINE__,#X,q.clip,q.frame,q.aura,q.countered,q.confirmed,q.pending,q.charge);std::exit(1);}}while(0)
static void go(Combat& c,int frame,unsigned held=0){
    int id=c.view().clip;
    for(int n=0;c.view().frame<frame;++n){EXPECT(n<=220);c.step({held});EXPECT(c.view().clip==id);}
    EXPECT(c.view().frame==frame);
}
static int hint(const Combat& c,unsigned mask){
    HintPlan p{};p.plan(c,{},true);
    for(int n=0;n<p.n;++n)if(p.list[n].mask==mask)return p.list[n].dest;
    return 0;
}
static void branches(){
    for(int id:{226,290})for(bool parried:{false,true})for(int hits=0;hits<(id==290?4:2);++hits){
        const bool red=id==290;
        int begin=red?50:70,exec=red?80:90;
        auto c=TestAccess::start(id,red?3:1);
        go(c,red?5:0);if(parried)EXPECT(c.incoming(500));
        if(red&&(hits&1)){go(c,15);EXPECT(c.hit(500)>0);}
        if(hits&(red?2:1)){go(c,red?40:70);EXPECT(c.hit(500)>0);}
        const bool confirmed=parried&&(hits&(red?2:1));
        EXPECT(c.view().confirmed==confirmed);
        if(c.view().frame<begin-1)go(c,begin-1);
        int start=c.view().frame;
        const int expected=confirmed?(red?292:213):red?214:0;
        const int rh=hint(c,RT),ch=hint(c,HintPlan::holdBit|RT);
        EXPECT(rh==expected);
        if(!confirmed)EXPECT(ch==279);
        auto row=c;
        for(int f=start;f<exec+16;f+=2){
            c=row;go(c,f); c.step({RT});
            for(int k=0;k<48&&c.view().clip==id;++k)c.step({});
            EXPECT(c.view().clip==(expected?expected:id));
        }
        c=row;
        if(!confirmed)for(int from:{0,1,10,20,32,40}){
            c=row;go(c,start+from);
            for(int j=0;j<100&&!c.view().charge;++j){
                c.step({RT});
                EXPECT(c.view().clip==id||c.view().clip==279);
            }
            EXPECT(c.view().clip==279&&c.view().charge>0&&c.view().charge<4);
            for(int j=0;j<300&&c.view().charge<4;++j)c.step({RT});
            EXPECT(c.view().charge==4);
            const int out=red?292:213;
            EXPECT(c.releaseCharge().clip==out);c.step({});
            for(int j=0;j<20&&c.view().clip!=out;++j)c.step({});
            EXPECT(c.view().clip==out);
        }
        std::printf("src=%d parry=%d cutMask=%d tap=%d hold=%d confirm=%d\n",id,parried,hits,rh,ch,confirmed);
    }
    for(int id:{226,290})for(bool frozen:{false,true}){
        auto c=TestAccess::start(id,id==290?3:0);
        c.sync(RT|B);
        if(frozen)for(int k=0;k<22;++k)c.freeze({RT});
        for(int i=1;i<=(id==290?80:90);++i){
            c.step({RT});if(i<(id==290?80:90))EXPECT(c.view().clip==id);
        }
        EXPECT(c.view().clip==279);
        c=TestAccess::start(id,id==290?3:0);
        go(c,40);for(int i=0;i<40;++i)c.freeze({RT});
        EXPECT(c.view().frame==40&&!c.view().charge);
        c.sync(RT);for(int i=0;i<90;++i){c.step({RT});EXPECT(!c.view().charge);}
    }
}
static void openings(){
    for(int start:{460,461,462})for(int n=1;n<=10;++n)for(int dir=0;dir<5;dir++){
        auto c=TestAccess::start(start,0);go(c,34);
        for(int j=0;j<n;++j){
            const unsigned joint=(j+1)*65536u+4;
            EXPECT(c.hit(10,joint,true)==(j==0?31:-1));c.rememberFocus(10,joint);
            EXPECT(c.hit(10,joint+1,true)<0);EXPECT(!c.canClaimOpening(10,joint+2));
        }
        EXPECT(c.openingCount()==n);EXPECT(c.pointValue(10,65540)==31);
        EXPECT(c.confirmPoint(10,65540)&&!c.confirmPoint(10,65540));
        Damage d{};
        for(int j=0;j<17;++j){c.step({});EXPECT(!c.pop(d));}
        EXPECT(c.view().clip==466&&c.view().frame==1);
        for(int j=0;j<12;++j){c.freeze({});EXPECT(!c.pop(d));}
        c.step({});
        for(int j=1;j<=n;++j){
            EXPECT(c.pop(d));EXPECT(d.wound()&&d.target==10&&d.joint==unsigned(j*65536+4)&&d.phase==j);
            EXPECT(d.mv==(j==1?30:j==2?50:80+(20*(j-3)+3)/7));
        }
        EXPECT(!c.pop(d));go(c,8);EXPECT(c.hit(10)==12);EXPECT(c.view().aura==std::min(n,3));
        go(c,83);c.step({0,float((dir==2)-(dir==1)),float((dir==3)-(dir==4))});
        const int dest[]={467,468,469,467,473};
        EXPECT(c.view().clip==dest[dir]);
        const int a[]={13,9,10,13,11},b[]={24,33,33,24,26};
        go(c,a[dir]);EXPECT(c.hit(10)>0);EXPECT(c.hit(10,0x1d0003,true)<0);
        c.rememberFocus(10,0x1d0003);EXPECT(c.pop(d)&&d.target==10&&d.phase==n+1);
        EXPECT(!c.pop(d));go(c,b[dir]);EXPECT(c.hit(10)>0);EXPECT(!c.canClaimOpening(10,0x1d000a));
    }
    auto c=TestAccess::start(460,0);go(c,34);EXPECT(c.hit(10,0x30001,false)>0);
    go(c,48);EXPECT(c.hit(10,0x30001,true)<0);c.rememberFocus(10,0x30001);
    EXPECT(c.hit(11,0x30001,true)>0);c.rememberFocus(11,0x30001);
    c.interrupt();Damage d{};for(int i=0;i<18;++i)c.hostStep(0,0,false);
    EXPECT(c.pop(d)&&d.phase==1&&d.target==10);EXPECT(c.pop(d)&&d.phase==1&&d.target==11);EXPECT(!c.pop(d));
    c.reset();for(int i=0;i<64;++i){c.step({});EXPECT(!c.pop(d));}
    c=TestAccess::start(460,0);go(c,34);EXPECT(c.hit(11,7)>0);
    go(c,60);EXPECT(!c.view().woundConfirmed&&!c.pop(d));
    std::puts("150 focus direction/part combinations, late wound, distinct tokens, hitstop and miss passed");
}
static void tuning(){
    for(int rank=0;rank<=3;++rank){
        auto c=TestAccess::start(200,rank);auto src=TestAccess::start(200,rank,100);
        for(int i:{1,101,195,196,200,201,202,208,211,212,213,214,226,230,232,235,236,237,251,252,285,288,290,292,295,460,466,467,469,473}){
            const auto scale=TestAccess::rate(c,i),baseline=TestAccess::rate(src,i);
            EXPECT(scale==((i<195||i==295||(i>=232&&i<=237))?baseline:(baseline*120+50)/100));
        }
        engine::WoundScale sw;sw.begin(1);sw.observe(5,26,266,226);
        EXPECT(sw.value(30,420,false)==30&&std::abs(sw.motion(5,30)-19.5f)<.01f);
        EXPECT(sw.motion(6,30)==30);sw.begin(2);EXPECT(sw.motion(5,30)==30);
        EXPECT(std::abs(sw.value(30,20000,true)-90)<.01f);
    }
}
int main(){
    branches();openings();tuning();
    std::printf("PASS %d checks\n",checks);
}
