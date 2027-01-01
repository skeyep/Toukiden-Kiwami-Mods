#pragma once
#include "engine.h"

namespace engine {
// Use the last *presented* roll pose. A 30 Hz poll may also contain one
// unseen roll substep before entering the first run frame.
struct RollPlant {
    static constexpr int first=37,last=55,duration=10;
    static constexpr int offsets[]={0,0,2,5,10,16,23,32,42,54,67};
    static constexpr int count=(last-first+1)*offsets[duration];
    int source=-1,elapsed=0;
    void advance(int from,int at,int to,int steps)noexcept{
        if(steps<=0)return;
        if(to!=31||(from!=31&&from!=61)){*this={};return;}
        if(from==61){source=at;elapsed=0;}
        if(source<first||source>last||(elapsed+=steps)>=duration)*this={};
    }
    int sample(int clip,int frame)const noexcept{
        if(clip!=31||source<first||source>last||elapsed<=0||elapsed>=duration||
           frame<0||frame>=offsets[elapsed+1]-offsets[elapsed])return -1;
        return (source-first)*offsets[duration]+offsets[elapsed]+frame;
    }
};

// Playback-only variants built by motion/gait096.py. These keep turn yaw in
// the actor basis shared by the camera, control input, attacks and dodges.
struct GaitVisuals {
    static constexpr int first=404;
    static constexpr int ids[]={32,33,36,37,449,451,65};
    Motion clips[std::size(ids)],rollRise;
    template<class Clips>
    bool init(const Clips& bank,bool standard){
        for(int i=0;i<int(std::size(ids));++i){
            const auto& ref=bank[ids[i]];
            if(!ref||!clips[i].load(first+i,true,false,standard)||
               clips[i].obj.samples!=ref->motion.obj.samples)return false;
        }
        return rollRise.load(411,true,false,standard)&&rollRise.obj.samples==RollPlant::count;
    }
    Motion* visual(int clip)noexcept{
        for(int i=0;i<int(std::size(ids));++i)if(ids[i]==clip)return &clips[i];
        return nullptr;
    }
};
} // namespace engine
