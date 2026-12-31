#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
namespace kls {
// Preserve a short hardware tap that begins and ends between two game polls.
// The game receives the original ordered input records for all unmapped keys.
// Switching menus or tapping a simulated dodge can add a new key transition.
struct Keyboard {
    using Byte=unsigned char;
    Byte held[256]{},sent[256]{},rising[256]{},captured[256]{};
    unsigned tick=~0u,seq=0;
    void reset(Byte* sample){
        *this=Keyboard{};
        std::memset(sample,0,256);
    }
    template<class Event,class Map>
    unsigned update(unsigned frame,Byte* sample,Event* events,unsigned count,
                    unsigned cap,unsigned stamp,Map&& map){
        if(tick!=frame){
            tick=frame;
            std::memset(rising,0,256);
        }
        for(unsigned j=0;j<count;j++){
            auto& ev=events[j];
            seq=ev.dwSequence;
            if(ev.dwOfs>=256)continue;
            const auto key=ev.dwOfs;
            const auto val=Byte(ev.dwData&128);
            if(val&&!held[key])rising[key]=128;
            held[key]=val;
        }
        Byte target[256];
        for(int k=0;k<256;++k)sample[k]=target[k]=held[k]|rising[k];
        map(target);
        // A key present in the sampled input but absent after mapping is
        // captured. Consume both edges, even when its final state is up.
        unsigned used=0;
        for(unsigned j=0;j<count;++j){
            auto ev=events[j];
            if(ev.dwOfs<256){
                unsigned k=ev.dwOfs;
                if(sample[k]!=target[k])continue;
                if(captured[k]&&!sent[k]&&!(ev.dwData&128))continue;
                captured[k]=0;
                sent[k]=Byte(ev.dwData&128);
            }
            events[used++]=ev;
        }
        // Subject to the application's requested capacity. Outstanding
        // state changes are reconciled on the next poll, even with no input.
        for(unsigned k=0;k<256&&used<cap;k++){
            const auto desired=target[k]==sample[k]?held[k]:target[k];
            if(sent[k]==desired)continue;
            auto& ev=events[used++];ev={};
            ev.dwOfs=k;ev.dwData=desired;ev.dwTimeStamp=stamp;ev.dwSequence=++seq;
            sent[k]=desired;
        }
        for(unsigned k=0;k<256;++k)captured[k]=Byte(held[k]&&!target[k]);
        return used;
    }
};
} // namespace kls
