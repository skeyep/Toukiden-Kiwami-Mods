#pragma once
#include "hostcombat/deflect.hpp"
namespace engine {
struct CounterPath {
    tkls::host::counter::Tracker live{};
    template<class F> void inspect(Hunter& hunter,Address q,bool ran,F success){
        namespace ct=tkls::host::counter;
        const auto player=hunter.actor;
        if(!player||!hunter.enabled||hunter.paused||hunter.original||hunter.controls.disabled||
           hunter.count>4){live.clear();return;}
        bool armed=false;
        if(ran)for(int i=0;i<hunter.count;++i){
            const auto s=hunter.at(i).view();
            armed|=s.counterWindow&&!s.countered;
        }
        live.capture(game,hunter.battle,q,player,hunter.batches,armed,
            [](Address foe,Address head,Address shape,unsigned receive,Address row,const detail::Hull& hull,bool can){
#ifdef KLS_QA
                api->log("VOLUME a%d rec%u mask%04x/%04x id%u onto%u mv%u row%08x r%.1f xyz %.1f %.1f %.1f can%d",
                    read<int>(foe+0x60c),detail::byteAt(head,0x3c),detail::wordAt(head,0x38),detail::wordAt(shape,0x14),
                    detail::uintAt(shape,0x10),receive,detail::wordAt(row,14),detail::uintAt(row,0),
                    hull.radius,hull.center.x,hull.center.y,hull.center.z,can);
#else
                (void)foe;(void)head;(void)shape;(void)receive;(void)row;(void)hull;(void)can;
#endif
            });
        if(!armed||!live.frames[live.side].count)return;
        const auto here=read<Vec3>(player+0x20);
        auto feet=hunter.origin;
        auto yaw=hunter.before.yaw;
        const auto adjust=detail::sub(detail::sub(here,feet),hunter.pose.delta);
        if(!detail::position(feet)||!detail::position(here)||detail::length2(adjust)>600.f*600.f)return;
        for(int i=0;i<hunter.count;++i){
            const auto& pose=hunter.samples[i];
            const auto state=hunter.at(i).view();
            const float t0=float(i)/hunter.count,t1=float(i+1)/hunter.count;
            const auto end=detail::add(detail::add(hunter.origin,pose.delta),detail::mul(adjust,t1));
            const bool same=i?pose.epoch==hunter.samples[i-1].epoch:pose.epoch==hunter.before.epoch;
            const auto b=ct::guard(end,pose.yaw),a=ct::guard(feet,same?yaw:pose.yaw);
            feet=end;yaw=pose.yaw;
            if(!state.counterWindow||state.countered||pose.epoch!=state.epoch)continue;
            detail::Impact hit{};
            const auto token=live.first(a,b,t0,t1,hit);
            if(!token)continue;
            if(success(i,token)){
                api->log("PATH %d.%d tick%d part%d/%d t%.4f key%llu xyz %.2f %.2f %.2f",
                    state.clip,state.frame,state.activeFrames,i+1,hunter.count,hit.time,token,hit.point.x,hit.point.y,hit.point.z);
                return;
            }
        }
    }
};
} // namespace engine
