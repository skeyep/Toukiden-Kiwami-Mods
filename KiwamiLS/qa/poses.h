#pragma once
#ifdef KLS_QA
// Inert outside the isolated lab. Samples the final animated matrices on
// stationary training poses. It does not issue attacks or modify mission state.
#include "runtime/hunter.h"
#include "guide/lesson.hpp"
namespace lab {
using namespace engine;
struct Audit {
    struct Job{int clip,frame;};
    struct Probe{int id,frame,time,mask;Vec3 root;float yaw;Matrix bones[66];};
    static_assert(sizeof(Probe)==4256);
    FILE* file=nullptr;
    bool held=false,sample=false;
    size_t index=0;
    std::vector<Job> requested;
    bool active()const{return !!file;}
    void close(){
        if(file){fclose(file);api->log("POSE END %zu/%zu samples",index,requested.size());}
        file=nullptr;
        requested.clear();sample=false;
    }
    void start(Hunter& h){
        wchar_t tmp[MAX_PATH]={};
        if(!api->qa||!GetEnvironmentVariableW(L"KLS_ISOLATED_QA",tmp,MAX_PATH-32))return;
        auto base=std::wstring(tmp)+L"\\";
        FILE* cfg=nullptr;
        if(_wfopen_s(&cfg,(base+L"pose.pass").c_str(),L"rb"))return;
        requested.clear();
        int i,a,b,step;
        while(fscanf_s(cfg,"%d %d %d %d",&i,&a,&b,&step)==4){
            auto c=h.bank.get(i);
            if(!c||a<0||step<1)continue;
            b=b<0?int(c->frames.size())-1:std::min(b,int(c->frames.size())-1);
            for(int f=a;f<=b&&requested.size()<25000;f+=step)requested.push_back({i,f});
        }
        fclose(cfg);
        if(requested.empty())return;
        if(_wfopen_s(&file,(base+L"pose.bin").c_str(),L"wb"))return;
        index=0;
        api->log("POSE START %zu samples",requested.size());
    }
    void prepare(Hunter& h){
        bool now=h.controls.key(67);
        if(now&&!held){
            if(file)close();
            else if(h.enabled&&h.actor&&ki_guide::trainingStep(game)>=0)start(h);
        }
        held=now;
        if(!file)return;
        if(!h.enabled||!h.actor||h.paused||h.core.view().clip||index>=requested.size()){
            close();return;
        }
        const auto& j=requested[index];
        h.pose.clip=j.clip;h.pose.frame=j.frame;h.pose.epoch=h.core.view().epoch;
        sample=true;
    }
    void take(Hunter& h){
        if(!file||!sample||!h.bound||!h.actor)return;
        sample=false;
        Probe p{};p.id=h.pose.clip;p.frame=h.pose.frame;p.time=api->frame;
        for(int i=0;i<4;i++){
            auto o=ref(ref(h.actor,0x690+8*i),0xa0);
            if(o&&!(read<unsigned>(o+0x78)&4))p.mask|=1<<i;
        }
        p.root=read<Vec3>(h.actor+0x20);p.yaw=read<float>(h.actor+0x34);
        for(int i=0;i<66;++i)p.bones[i]=bone(h.actor,i);
        if(fwrite(&p,sizeof p,1,file)!=1){close();return;}
        if((++index%180)==0){fflush(file);api->log("POSE progress %zu %d.%d",index,p.id,p.frame);}
        if(index==requested.size())close();
    }
};
}
#endif
