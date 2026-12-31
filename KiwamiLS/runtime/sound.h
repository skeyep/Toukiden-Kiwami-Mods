#pragma once
#include "output.h"
#include "combat/combat.h"
namespace ki_audio {
struct Cue {int clip,frame;Voice id;float volume;};
#include "audio/cues.inc"
inline Voice offset(Voice start,unsigned n){
    return static_cast<Voice>(static_cast<unsigned>(start)+n);
}
struct Score {
    Pool pool;
    kls::View last{};
    unsigned cut=0,contact=0,impactFrame=0,delayed=0,signalled=0;
    int echoClip=-1,echoPhase=-1;
    void begin(int percent){
        if(!percent)return;
        if(!pool.start(percent)){pool.close();api->log("SFX unavailable");return;}
        api->log("SFX XAudio2 ready clips%u level%d",clipCount,percent);
    }
    void reset(){last={};signalled=delayed=impactFrame=0;echoClip=echoPhase=-1;pool.gate(false);}
    void close(){
#ifdef KLS_QA
        api->log("SFX stop played%u dropped%u",pool.submitted,pool.missed);
#endif
        pool.close();
    }
    void emit(Voice id,float level,const kls::View& view,const char* why,float rate=1.f){
        if(!pool.ready)return;
        int slot=pool.play(id,level,rate);
#ifdef KLS_QA
        api->log("SND %s %d.%d e%d %s %.3f rate%.4f slot%d",why,view.clip,view.frame,
            view.epoch,labels[static_cast<unsigned>(id)],level,rate,slot);
#else
        (void)slot;(void)view;(void)why;
#endif
    }
    void parry(const kls::View& v){
        if(!v.countered||signalled==unsigned(v.epoch)||!(v.clip==226||v.clip==290||v.clip==252))return;
        signalled=v.epoch;
        emit(v.clip==252?Voice::iaiCounter:Voice::seeCounter,.48f,v,"counter");
        emit(Voice::ring,.60f,v,"chime");
    }
    void sample(const kls::View& v,float velocityCm){
        const bool fresh=last.epoch!=v.epoch||last.clip!=v.clip;
        const int lower=fresh?std::max(-1,v.frame-2):last.frame;
        if(v.clip&&v.frame>lower){
            for(const auto& e:track){
                if(e.clip>v.clip)break;
                if(e.clip!=v.clip||e.frame<=lower||e.frame>v.frame)continue;
                if(e.id==Voice::sheath_lock&&v.clip==249&&v.variant==kls::ReturnBlue)continue;
                if(e.id==Voice::wind00){
                    unsigned speed=velocityCm<38?0u:velocityCm<92?1u:2u;
                    emit(offset(e.id,speed*4+cut++%4),e.volume,v,"edge");
                    if(v.aura==3)emit(Voice::spirit_red_layer,.20f,v,"red");
                }else if(e.id==Voice::iai0)
                    emit(offset(e.id,std::clamp(v.aura,0,3)),e.volume,v,"draw");
                else emit(e.id,e.volume,v,"motion");
            }
        }
        if(v.charge>last.charge&&v.charge>=2&&v.charge<=4)
            emit(offset(Voice::charge1,v.charge-2),v.charge==4?.45f:.36f,v,"charge");
        if(v.blue&&!last.blue)emit(Voice::sheath_lock,.53f,v,"blue",1.085f);
        if(v.aura>last.aura){
            emit(Voice::level_up,.46f,v,"rank");
            if(v.clip==213||v.clip==292)emit(Voice::roundRank,.36f,v,"rank");
        }
        parry(v);
        last=v;
    }
    void strike(const kls::View& v,int mv,bool shell,bool broken){
        if(impactFrame==api->frame)return;
        impactFrame=api->frame;
        const unsigned sel=contact++%3;
        float gain=mv>=42?.44f:mv<16?.28f:.35f;
        emit(offset(shell?Voice::shell0:Voice::body0,sel*3),gain,v,shell?"shell":"body");
        emit(offset(Voice::blade0,sel),broken?.36f:.21f,v,"blade");
        if(broken)emit(Voice::ground_impact2,.34f,v,"break");
    }
    void echo(const kls::Damage& d){
        if(delayed==api->frame&&echoClip==d.clip&&echoPhase==d.phase)return;
        delayed=api->frame;echoClip=d.clip;echoPhase=d.phase;
        kls::View v{};v.clip=d.clip;v.frame=d.phase;
        if(d.clip==252){
            emit(Voice::hit_large,.44f,v,"iai");
            emit(Voice::iai_success,.32f,v,"iai");
        }else{
            bool slash=d.clip==237;
            bool end=slash?d.phase==7:d.phase==14;
            // Let the seven and twelve beats read as a single rolling cut.
            // Only the first and last hit carry the long impact tail.
            unsigned i=contact++%3;
            emit(offset(Voice::blade0,i),slash?.24f:.175f,v,"echo",.951f+.009f*d.phase);
            if(end||d.phase==(slash?1:3))
                emit(end?Voice::hit_large:offset(Voice::echo0,i*3),end?.39f:.275f,v,"finish");
            if(slash&&d.phase==1)emit(Voice::helmHit,.32f,v,"helm");
        }
    }
};
} // ki_audio
