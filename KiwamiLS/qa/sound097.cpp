// Offline playback into the real XAudio2 submix. Master is always muted.
#include "runtime/sound.h"
#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <cmath>
static void logVoice(const char* msg,...){
    va_list args;va_start(args,msg);vprintf(msg,args);va_end(args);puts("");
}
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL at line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
using namespace ki_audio;
int wmain(int argc,wchar_t** argv){
    CHECK(argc==2);
    KlsBridge apiState;engine::api=&apiState;apiState.qa=true;apiState.log=logVoice;
    engine::dir=argv[1];engine::dir+=L"\\";
    Score s{};s.begin(68);auto& p=s.pool;CHECK(p.ready&&p.meter);float master=1;
    p.master->GetVolume(&master);CHECK(!master);
    p.focus(true);CHECK(p.audible);
    int epoch=0;
    auto test=[&](int id,bool counter,int start,int level,bool mute=false){
        p.gate(!mute);
        for(auto* v:p.channel)if(v){v->Stop();v->FlushSourceBuffers();v->Start();}
        Sleep(35);
        kls::View v{};v.clip=id;v.epoch=++epoch;v.aura=level;v.frame=start;
        s.last.aura=level;
        unsigned before=p.submitted;
        if(counter){v.countered=true;s.parry(v);s.parry(v);}
        else{s.sample(v,0);s.sample(v,0);}
        unsigned expected=!counter&&id==252?2:1;
        CHECK(p.submitted==before+expected);
        float l=0,r=0;
        for(int n=0;n<82;++n){
            Sleep(5);float pair[2]{};XAUDIO2FX_VOLUMEMETER_LEVELS m{pair,nullptr,2};
            p.bus->GetEffectParameters(0,&m,sizeof m);
            l=std::max(l,pair[0]);r=std::max(r,pair[1]);p.monitor();
        }
        printf("signal %d.%d %s tier%d silent%d L%.4f R%.4f events%u\n",id,start,counter?"success":"motion",level,mute,l,r,expected);
        CHECK(mute?(l<.0001f&&r<.0001f):(l>.035f&&r>.035f&&std::abs(l-r)<.001f));
        p.master->GetVolume(&master);CHECK(!master);
    };
    test(226,false,0,0);test(226,true,2,0);test(290,false,3,3);test(290,true,6,3);
    test(251,false,0,0);for(int k=0;k<4;++k)test(252,false,k,k);
    test(252,true,0,0);test(252,true,2,2,true);
    p.gate(true);
    for(auto* v:p.channel)if(v){v->Stop();v->FlushSourceBuffers();v->Start();}
    Sleep(40);
    int count=0;while(p.play(Voice::body0,.001f)>=0&&count<37)++count;
    CHECK(count>=4&&count<=34);
    CHECK(p.play(Voice::seeCounter,.72f)==0);CHECK(p.play(Voice::iaiCounter,.86f)==1);
    p.status.OnCriticalError(XAUDIO2_E_DEVICE_INVALIDATED);p.focus(true);CHECK(p.ready&&p.audible&&!p.status.error);
    test(226,true,1,2);
    s.close();s.begin(0);CHECK(!p.ready);
    std::puts("PASS direct stereo peaks, zero-output gate, cue de-duplication, reserved slots, device recovery, volume=0");
}
