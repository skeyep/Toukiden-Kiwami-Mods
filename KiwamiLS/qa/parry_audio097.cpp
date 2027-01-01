// Exercise actual combat state -> audio dispatch in the installed sound bank.
// Use a muted private mastering voice. Measure the submix before that mute.
#include "runtime/sound.h"
#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <cmath>
static void report(const char* msg,...){
    va_list args;va_start(args,msg);vprintf(msg,args);va_end(args);puts("");
}
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
namespace kls {
struct TestAccess {
    static Combat before(int clip,int rank,int at,int gauge){
        Combat c;
        c.options.ascendance=false;c.options.boostEnabled=false;c.options.blueOnIaiCounter=false;
        c.options.chordFrames=4;c.options.spiritLagFrames=6;c.options.wildDamagePercent=120;
        c.reset();c.setAura(rank);c.v.auraHoldFrames=0;c.v.gauge=float(gauge);c.lastPassiveGain=300;
        c.enter(clip);
        while(c.view().clip==clip&&c.view().frame<at)c.step({});
        CHECK(c.view().clip==clip&&c.view().frame==at);
        return c;
    }
};
}
int wmain(int argc,wchar_t** argv){
    CHECK(argc==2);
    KlsBridge state;engine::api=&state;state.qa=true;state.log=report;
    engine::dir=argv[1];engine::dir+=L"\\";
    ki_audio::Score s{};s.begin(68);auto& p=s.pool;CHECK(p.ready&&p.meter);
    float master=1;p.master->GetVolume(&master);CHECK(master==0.f);
    unsigned expectedTotal=0;
    for(int id:{226,252,290}){
        const int open=id==290?5:0;
        const int end=open+(id==252?18:24);
        for(int at:{open?open-1:end+4,open,end-1,end}){
            for(auto* v:p.channel)if(v){v->Stop();v->FlushSourceBuffers();v->Start();}
            s.reset();p.focus(true);CHECK(p.audible);Sleep(30);
            auto c=kls::TestAccess::before(id,id==290?3:0,at,100);
            const bool ok=at>=open&&at<end;
            const unsigned count=p.submitted;
            s.last=c.view();
            // The contact hook and the following update can both observe the
            // same counter. Only the first observation may start the cue.
            if(c.incoming(8,true))s.parry(c.view());
            CHECK(c.view().countered==ok);
            s.sample(c.view(),0.f);s.sample(c.view(),0.f);
            if(c.incoming(9,true))s.parry(c.view());
            CHECK(p.submitted-count==unsigned(ok));
            float l=0,r=0;
            for(int t=0;t<60;++t){
                Sleep(5);float peak[2]{};XAUDIO2FX_VOLUMEMETER_LEVELS levels{peak,nullptr,2};
                p.bus->GetEffectParameters(0,&levels,sizeof levels);
                l=std::max(l,peak[0]);r=std::max(r,peak[1]);
            }
            printf("contact clip=%d F%d success=%d submissions=%u signal=%.4f/%.4f\n",id,at,int(ok),p.submitted-count,l,r);
            CHECK(ok?(l>.012f&&r>.012f&&l<1&&r<1):(l<.001f&&r<.001f));
            expectedTotal+=unsigned(ok);
        }
    }
    s.reset();p.focus(true);
    auto dry=kls::TestAccess::before(226,0,2,0);
    if(dry.incoming(9,true))s.parry(dry.view());
    CHECK(!dry.view().countered&&p.submitted==expectedTotal&&expectedTotal==6&&p.missed==0);
    p.master->GetVolume(&master);CHECK(master==0.f);
    s.close();
    puts("PASS 13 contact cases, 6 confirmed signals, no off-window, empty-gauge or duplicate counter cues");
}
