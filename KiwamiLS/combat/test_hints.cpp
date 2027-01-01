// Independent input playback for the shipping panel. No access to the game process.
#include "hint_plan.h"
#include "stock.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <string>
#include <vector>
#include <map>
#include <tuple>
#include <array>
namespace kls{
struct TestAccess {
    static void spawn(Combat& c,int id,int rank,int variant,float gauge,bool success,int stage){
        c.reset();c.options.ascendance=false;c.options.blueOnIaiCounter=false;c.options.virtualFlight=true;c.options.replaceDodge=true;c.options.jointPartShift=16;
        c.setAura(rank);c.v.auraHoldFrames=0;c.v.gauge=rank==3?100:gauge;c.lastPassiveGain=300;
        if(id>=232&&id<=237)c.helmAura=rank;
        if(id>=275&&id<=278){
            c.stage=stage;
            c.startCharge(float((id==277)-(id==276)),float((id==275)-(id==278)));
            c.previous=RT;return;
        }
        if(id==279||id==281||id==283){c.stage=id==283?3:stage;c.startCharge(0,0,id==281);c.previous=RT;return;}
        if(id==237&&stage==6)c.enter(235,0,0,Plain);
        c.enter(id,0,0,variant);
        if(id==90)c.v.verticalMeters=1.5f;
        if(id==209||id==211)c.stage=stage;
        if(id==237&&success)c.helm.add({1,2},c.v.overflows);
        if(id==249&&variant==ReturnBlue)c.doubleReturn=c.readyBlue=true;
        if(id==249&&variant==BlueSheath)c.readyBlue=true;
    }
    static unsigned previous(const Combat& c){return c.previous;}
    static unsigned ticket(const Combat& c){return c.accepted;}
};
}
using namespace kls;
using TA=kls::TestAccess;
namespace {
int issues=0,states=0,vectors=0,branches=0,pre=0,held=0,release=0,highest=0;
struct Case {
    int id=0,rank=0,variant=0,gauge=100,confirm=0,stage=0,focus=0,dir=0;
    bool freeze=false;
    unsigned prior=0;
    int context=0; // 1 = airborne, 2 = sliding
};
// Optional documentation output. Never included in the plugin. Use the
// real panel for labels, combining keys and all delays, at each logic step.
FILE* trace=nullptr;
bool reporting=false,extendedChart=false;
using Label=std::tuple<int,int,int,std::wstring,std::wstring,std::wstring>;
std::map<Label,int> commands;
int registerLabel(unsigned mask,int dest,int variant,const wchar_t* text,const wchar_t* pad=L"",const wchar_t* key=L""){
    return commands.emplace(Label{int(mask),dest,variant,text,pad,key},int(commands.size())).first->second;
}
void startTrace(const Case& s){
    reporting=trace&&!s.freeze&&!s.prior&&!s.context&&
        (s.id==0||s.id==1||s.id==2||s.id==3||(s.id>=60&&s.id<=65)||(s.id>=161&&s.id<=168)||
         (s.id>=195&&s.id<=295)||s.id==317||s.id>=460);
    if(!reporting)return;
    std::fprintf(trace,"M %d %d %d %d %d %d %d %d %d\n",s.id,s.rank,s.gauge,s.confirm,s.stage,s.variant,s.focus,s.dir,
        registerLabel(0,s.id,s.variant,moveName(s.id,s.variant)));
}
void snapshot(const View& v,const HintPlan& plan){
    const int flags=int(v.invulnerable)+2*int(v.counterWindow)+4*int(v.armor)+8*int(v.blue)+16*int(v.phase>=0)+32*int(v.confirmed);
    std::fprintf(trace,"S %d %d %d %d %d %d %d",v.clip,v.frame,int(v.speed*100+.5f),v.aura,flags,v.charge,v.phase);
    for(int i=0;i<plan.n;++i){
        const auto& a=plan.list[i];
        std::fprintf(trace," %d %d %d",registerLabel(a.mask,a.dest,a.variant,a.text,a.pad,a.key),int(a.early)+2*int(a.retap),a.delay);
    }
    std::fputc('\n',trace);
}
// Dump the very same native routes and hybrid previews used by Branches.
// A "T" line describes a native clip. "Q" lists the actual combat step
// destinations for a light/heavy exit in a particular controller context.
void nativeTrace(){
    using namespace stock;
    auto name=[](Move id){return registerLabel(0,0,0,label(id));};
    for(int a=100;a<=258;++a){
        const auto r=route(a,214);
        if(!r.known())continue;
        std::fprintf(trace,"T %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n",
            a,int(r.move),int(r.light),int(r.heavy),r.pre,r.chain,r.end,r.evade,r.finish,
            int(r.flip),int(r.art),int(r.finisher),int(r.heavyPath()),int(r.anchor()),
            name(r.move),name(r.light),name(r.heavy),Meter::value(r.move));
    }
    // Cursors and native destinations come directly from the player's
    // stock routing code. Resolve follow-ups using the same Combat::step.
    for(int i=0;i<500;++i){
        const auto w=Continuation::fromWilds(i);
        if(w.light==Move::X1&&!Relay::cursor(i))continue;
        std::fprintf(trace,"W %d %d %d %d\n",i,w.action(w.light),w.action(w.heavy),Relay::cursor(i));
    }
    for(int heavy:{0,1,202,195,200,201,209,211,285,286,287,288,289})for(int rank:{0,1,2,3})for(int gauge:{0,100})for(int dir:{0,1,2,3,4}){
        if(rank==3&&!gauge)continue;
        const auto r=route(heavy==1?121:heavy==202?180:101,0);
        Combat c;TA::spawn(c,0,rank,Plain,float(gauge),false,0);
        Input in{};
        in.stockPrevious=heavy>1?heavy:0;
        if(dir==1)in.z=1;
        if(dir==2)in.x=1;
        if(dir==3)in.z=-1;
        if(dir==4)in.x=-1;
        std::fprintf(trace,"Q %d %d %d %d",heavy,rank,gauge,dir);
        for(auto key:buttons){
            const int id=preview(c,r,key,in);
            if(!id)continue;
            const auto text=id<0?L"翻滚":id==226&&!gauge?L"见切  仅回避":moveName(id);
            std::fprintf(trace," %d",registerLabel(key,id,0,text,binding(key,true),binding(key,false)));
        }
        std::fputc('\n',trace);
    }
}
void completeTrace(){
    if(!trace)return;
    nativeTrace();
    for(const auto& [k,index]:commands){
        const auto& [mask,dest,variant,name,pad,key]=k;
        std::fprintf(trace,"L %d %d %d %d",index,mask,dest,variant);
        for(auto* s:{&name,&pad,&key}){
            std::fputc('\t',trace);
            for(auto ch:*s)std::fprintf(trace,"%04x",unsigned(ch));
        }
        std::fputc('\n',trace);
    }
    std::fclose(trace);
}
using Key=std::array<int,18>;
struct Span {
    int lo,hi,best,worst,earlyAt,lateAt;
};
std::map<Key,std::vector<Span>> windows;
void fail(const Case& s,const View& v,unsigned key,const char* msg,int dest=0,int got=0){
    if(++issues<=22)std::fprintf(stderr,"%s at %d.%d var%d r%d g%d stage%d hit%d foc%d dir%d freeze%d mask%u dest=%d got=%d\n",msg,v.clip,v.frame,s.variant,s.rank,s.gauge,s.stage,s.confirm,s.focus,s.dir,s.freeze,key,dest,got);
}
bool charge(int id){return (id>=275&&id<=279)||id==281||id==283;}
const HintPlan::Command* find(const HintPlan& h,unsigned key,bool air){
    for(int i=0;i<h.n;++i){
        const auto& r=h.list[i];
        if(r.mask==key||(air&&(r.mask&key)&&r.dest==235&&(key==Y||key==RT))||
           (air&&(r.mask&key)&&r.variant==AirSheathe&&(key==X||key==RB||key==A)))return &r;
    }
    return nullptr;
}
void verify(const Combat& c,Input in,const Case& s){
    ++states;
    auto v=c.view();
    const bool air=v.clip==233||v.clip==234;
    const auto old=TA::previous(c);
    const auto copy=c;
    HintPlan panel;
    panel.plan(c,in,!in.sheathed,false,s.freeze);
    if(std::memcmp(&copy,&c,sizeof(c))!=0)fail(s,v,0,"panel mutated simulation");
    if(reporting){
        snapshot(v,panel);
        const auto m=stock::entry(c,false,in.exhausted);
        std::fprintf(trace,"N %u %u %d\n",m.now>>12,m.early>>12,v.spiritStep);
    }
    if(panel.overflow)fail(s,v,0,"lost row");
    highest=std::max(highest,panel.n);
    for(int i=0;i<panel.n;++i){
        auto& a=panel.list[i];
        if(!*a.key||!*a.pad||!*a.text)fail(s,v,a.mask,"missing label");
        if(a.mask!=0&&a.mask!=(HintPlan::holdBit|RT))continue;
        bool hold=a.mask!=0;
        Combat sim=c;
        Input p=in;
        p.held=(old&LT)|(hold?unsigned(RT):0);
        for(int f=0;f<a.delay;++f){
            sim.step(p);
            if(charge(sim.view().clip)==hold)fail(s,v,a.mask,"early charge");
            if(hold&&sim.view().epoch!=v.epoch&&!sim.view().clip&&!a.early)
                fail(s,v,a.mask,"recovery must show an early hold",a.dest,0);
            if(hold&&sim.view().epoch!=v.epoch&&sim.view().clip&&(v.clip||sim.view().clip!=208))
                fail(s,v,a.mask,"predicted hold through unrelated move",a.dest,sim.view().clip);
        }
        sim.step(p);
        if(a.dest!=sim.view().clip||charge(sim.view().clip)!=hold)fail(s,v,a.mask,"wrong charge",a.dest,sim.view().clip);
        if(reporting){
            const auto out=sim.view();
            std::fprintf(trace,"P %d -1 -1 -1 %d %d\n",
                registerLabel(a.mask,a.dest,a.variant,a.text,a.pad,a.key),out.aura,out.spiritStep);
        }
        if(hold)++held;else ++release;
        if(!s.freeze&&!s.focus&&!s.dir&&!s.prior){
            auto& slots=windows[{s.id,s.rank,s.gauge,s.confirm,s.stage,s.variant,v.clip,int(a.mask),a.dest,a.variant,0,v.spiritStep,0,0,0,v.charge,s.context,v.confirmed}];
            int stamp=v.frame;
            if(slots.empty()||stamp>slots.back().hi+1||stamp<slots.back().lo)slots.push_back({stamp,stamp,a.delay,a.delay,0,0});
            else{auto& r=slots.back();r.hi=stamp;r.best=std::min(r.best,a.delay);r.worst=std::max(r.worst,a.delay);}
        }
    }
    const unsigned core[]={Y,B,RT,RT|B,RT|A,RT|Y,Y|B,A,X,LT|RB,RB,LT};
    for(unsigned mask:core){
        if(air&&mask!=Y&&mask!=RT&&mask!=X&&mask!=RB&&mask!=A)continue;
        if(!air&&mask==RB)continue;
        if(mask==LT&&!in.sheathed)continue;
        if(((!v.clip&&in.sheathed)||((v.clip==2||v.clip==3||v.clip==295||v.clip==213||v.clip==292)&&v.frame>=weaponOffFrame(v.clip)))&&mask==A)
            continue; // Native roll is deliberately absent from the attack list.
        if(mask==(LT|RB)&&!v.focus)continue;
        if(charge(v.clip)&&!(mask&RT)&&mask!=(LT|RB))continue;
        if(charge(v.clip)&&mask==RT)continue;
        ++vectors;
        auto* a=find(panel,mask,air);
        Combat sim=c;
        Input p=in;
        p.held=old&LT;
        const bool repeat=(mask&~old)==0;
        if(repeat){
            if(s.freeze)sim.freeze(p);
            else {sim.step(p);sim.step(p);}
            if(sim.view().epoch!=v.epoch){
                if(a)fail(s,v,mask,"repeat lost source");
                continue;
            }
        }
        p.held|=mask;
        const unsigned before=TA::ticket(sim);
        const bool frozen=s.freeze&&!repeat;
        if(frozen)sim.freeze(p);else sim.step(p);
        const unsigned id=TA::ticket(sim);
        int age=0;
        if(id!=before){
            while(sim.link().serial!=id&&sim.view().pending&&age<245){
                if(age||frozen)p.held=old&LT;
                sim.step(p);++age;
            }
        }
        const bool dispatched=id!=before&&sim.link().serial==id;
        const auto link=sim.link();
        const auto actual=sim.view();
        if(air&&link.source!=v.clip&&!a)continue; // Next control group starts at touchdown.
        if(!a&&!dispatched)continue;
        if(!a){fail(s,v,mask,"unlisted",0,actual.clip);continue;}
        if(!dispatched){fail(s,v,mask,"false hint",a->dest);continue;}
        if(a->dest!=actual.clip||a->variant!=actual.variant||a->early!=link.pre)
            fail(s,v,mask,"prediction",a->dest,actual.clip);
        if(a->delay!=age+int(repeat)*2&&!(air&&repeat))fail(s,v,mask,"wait",a->delay,age);
        if(reporting){
            const int index=registerLabel(a->mask,a->dest,a->variant,a->text,a->pad,a->key);
            std::fprintf(trace,"P %d %d %d %d %d %d\n",index,link.source,link.press,link.dispatch,actual.aura,actual.spiritStep);
        }
        ++branches;pre+=link.pre;
        if((s.freeze&&v.frame!=0)||s.prior||link.source!=v.clip||repeat)continue;
        auto& spans=windows[{s.id,s.rank,s.gauge,s.confirm,s.stage,s.variant,v.clip,int(mask),actual.clip,actual.variant,link.pre,v.spiritStep,actual.dodge,s.focus,s.dir,v.charge,s.context,v.confirmed}];
        if(spans.empty()||link.press>spans.back().hi+1||link.press<spans.back().lo){
            spans.push_back({link.press,link.press,age,age,link.dispatch,link.dispatch});
        }else{
            auto& r=spans.back();
            r.hi=std::max(r.hi,link.press);r.best=std::min(r.best,age);r.worst=std::max(r.worst,age);
            r.earlyAt=std::min(r.earlyAt,link.dispatch);r.lateAt=std::max(r.lateAt,link.dispatch);
        }
    }
}
void run(Case s){
    startTrace(s);
    Combat c;
    TA::spawn(c,s.id,s.rank,s.variant,float(s.gauge),s.confirm!=0,s.stage);
    Input in{};
    if(s.focus)in.held|=LT;
    if(charge(s.id))in.held|=RT;
    if(s.dir==1)in.z=1;
    if(s.dir==2)in.x=1;
    if(s.dir==3)in.z=-1;
    if(s.dir==4)in.x=-1;
    const int serial=c.view().epoch;
    if(s.confirm&&(s.id==226||s.id==252))c.incoming(1,true);
    // The reference page follows a separate, single target for the issued
    // shells. Keep the command checker, including its meter values, untouched.
    const bool traceDamage=reporting&&s.confirm&&(s.id==252||s.id==237||s.id==295);
    Combat marks;
    if(traceDamage)marks=c;
    if(s.id==0){
        in.sheathed=s.stage==1;in.airborne=s.context==1;in.sliding=s.context==2;
        if(s.focus||s.context)c.step(in);
    }

    for(int f=0;f<=460;++f){
        auto v=c.view();
        if((v.epoch!=serial&&!charge(s.id))||(!charge(v.clip)&&charge(s.id)))break;
        if(s.confirm&&s.id==290&&v.frame==6)c.incoming(1,true);
        if(s.confirm&&v.phase>=0)c.hit(1,2,s.id>=460&&s.id<=462);
        if(s.prior)c.sync(s.prior);
        verify(c,in,s);
        if(reporting){
            auto state=c.view();
            std::fprintf(trace,"E %d %d\n",state.rawMv,state.requestSet);
        }
        if(traceDamage){
            if(marks.view().clip!=v.clip||marks.view().frame!=v.frame)fail(s,v,0,"shell timeline drift");
            if(v.phase>=0)marks.hit(1,2);
            if(v.releaseQuery)marks.collect(1,2);
            Damage d{};
            while(marks.pop(d))
                std::fprintf(trace,"D %d %d %d %d %d\n",d.clip,d.phase,d.rawMv,d.mv,d.shellSet);
            marks.step(in);
        }
        // The locomotion cycle repeats before the spirit charge is full.
        // Include the charge changes and at least a short full-charge wait.
        if(extendedChart&&charge(s.id)&&s.id!=281&&s.id!=283){
            if(f>=222||(v.charge==4&&f>=176))break;
        }else if(!s.id||(v.clip==250&&f>=269)||v.frame==v.lastFrame||(v.clip==281&&f>=45))break;
        c.step(in);
    }
}
}
int main(int argc,char** argv){
    if(argc>2&&fopen_s(&trace,argv[2],"wb"))return 3;
    for(int id=0;id<480;++id){
        if(id&&last_frame(id)<=0)continue;
        if(id==196||(id>=275&&id<=278))continue;
        for(int rank:{0,1,2,3}){
            for(int mode=0;mode<4;mode++){
                Case a{id,rank};
                a.confirm=mode==1||mode==3;a.gauge=mode==2?0:100;
                if(mode==2&&rank==3)continue;
                if(mode==3)a.focus=1;
                run(a);
            }
        }
        if(id==0){
            for(int r=0;r<=3;++r)run({0,r,0,100,0,1});
            for(int context:{1,2})for(int rank=0;rank<=3;++rank)
                run({0,rank,0,100,0,0,0,0,false,0,context});
        }
        for(int dir:{2,4})for(int r:{0,1,2,3}){
            if(id==0)run({0,r,0,100,0,0,1,dir});
            if(recovery(id))run({id,r,0,100,0,0,0,dir});
            if(id==226||id==290)run({id,r,0,100,r?0:1,0,0,dir});
            if(id==209||id==211)for(int j:{1,2,3})run({id,r,0,100,0,j,0,dir});
        }
        if(id==209||id==211)for(int stage:{1,2,3})for(int r:{0,1,2,3})run({id,r,0,100,0,stage});
        for(int rank=0;rank<=3;++rank){
            if(id==237&&rank>0){
                for(int hit:{0,1})run({id,rank,0,100,hit,6});
            }
            if(id==279)for(int step:{1,2})run({id,rank,0,100,0,step});
            if(rank==1||rank==2)for(int dir=1;dir<=4;++dir){
                run({id,rank,0,100,0,0,0,dir});
                run({id,rank,0,100,1,0,0,dir});
            }
        }
        if(!id||id==390||id==233||id==237||id==249||id==250||id==279||id==281||id==283)run({id,0,0,100,1,0,0,0,true});
        for(int dir=1;dir<=4;++dir)run({id,0,0,100,0,0,0,dir});
        for(int dir=1;dir<=4;++dir)run({id,3,0,100,1,0,0,dir});
        run({id,3,0,100,1,0,0,0,true});
        if(!charge(id)){
            for(unsigned key:{unsigned(RT),unsigned(Y),unsigned(B),RT|A})run({id,3,0,100,1,0,0,0,false,key});
        }
    }
    std::fprintf(stderr,"states %d inputs %d offered %d early %d hold %d release %d maxRows %d faults %d\n",states,vectors,branches,pre,held,release,highest,issues);
    if(argc>1){
        FILE* f=nullptr;if(fopen_s(&f,argv[1],"wb"))return 2;
        std::fputs("start,rank,gauge,contact,after,variant,clip,mask,destination,type,early,level,native,focus,dir,charge,context,confirmed,first,last,min_wait,max_wait,first_dispatch,last_dispatch\n",f);
        for(const auto& [k,spans]:windows){
            for(auto& t:spans){
                for(int x:k)std::fprintf(f,"%d,",x);
                std::fprintf(f,"%d,%d,%d,%d,%d,%d\n",t.lo,t.hi,t.best,t.worst,t.earlyAt,t.lateAt);
            }
        }
        std::fclose(f);
    }
    if(trace){
        // Fill the direction / focus / contact matrix for the book without
        // changing the historical regression CSV or the shipping algorithm.
        const int seen=states;
        extendedChart=true;
        for(int id=0;id<=473;++id){
            if((id&&last_frame(id)<=0)||id==196||
               (id>3&&id<60)||(id>65&&id<161)||(id>168&&id<195)||
               (id>295&&id!=317&&id<460)||id==234||id==236)continue;
            const bool flurry=id==209||id==211||(id>=275&&id<=278);
            for(int phase=0;phase<=(flurry?3:id==279?2:(id==0||id==237)?1:0);++phase){
                const auto stage=id==237&&phase?6:phase;
                for(int r=0;r<=3;++r){
                    if(((id>=285&&id<=294)&&r!=3)||((id==195||id==201||id==226)&&r==3)||
                        (id>=232&&id<=237&&!r)||(id==295&&r!=2))continue;
                    for(int g:{0,100})for(int h:{0,1})for(int lt:{0,1})for(int d=0;d<=4;++d){
                        if(!g&&(r==3||id<195||(id>=232&&id<=237)||id==295||
                            (id>=249&&id<=253)||(id>=460&&id<=462)))continue;
                        if(h&&(id<195||id==232||id==233||id==235||id==249||id==250||
                           id==253||charge(id)))continue;
                        run({id,r,0,g,h,stage,lt,d});
                    }
                }
            }
        }
        std::fprintf(stderr,"Reference: %d additional states, %d total inputs, %d faults\n",states-seen,vectors,issues);
    }
    completeTrace();
    return issues?1:0;
}
