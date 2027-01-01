#pragma once
#include "library.h"

namespace engine {
// Set 56 selects the enemy. The three sweeps may leave three separate
// contact points on that enemy. Keep the local offset on each host hull.
// Damage is authorized by the live target, generation and hurtbox again.
struct Release {
    static constexpr int count=12, life=6, retryLimit=30;
    static constexpr float radius=30.f;
    struct Mark {unsigned joint=0; Vec3 local{};};
    struct Shot {
        kls::Damage damage{};
        Vec3 center{};
        int first=-1, born=-1;
        bool due=false, done=false;
        float angle=0;
    };
    Mark marks[3]{};
    Shot slots[count]{};
    kls::Token anchor=0;
    int epoch=0, n=0, time=0, last=-1;
    float facing=0;
    bool ready=false;
    void clear() noexcept {*this=Release{};}
    void mark(const Contact& c,int serial,float yaw) noexcept {
        if(!c||!detail::position(c.point)||!detail::position(c.center))return;
        if(epoch!=serial){clear();epoch=serial;}
        if(anchor!=c.token){anchor=c.token;n=0;}
        if(n<3)marks[n++]={c.joint,rotate(detail::sub(c.point,c.center),-yaw)};
    }
    void start(int serial,float yaw) noexcept {
        if(epoch!=serial||ready)return;
        facing=yaw;ready=true;
    }
    template<class World> bool average(World& world,Vec3& aim,float yaw) const noexcept {
        Vec3 sum{};int live=0;
        for(int i=0;i<n;++i){
            auto part=world.attached(anchor,marks[i].joint);
            if(!part||!part.hp||!detail::position(part.center))continue;
            auto p=part.joint==marks[i].joint?
                detail::add(part.center,rotate(marks[i].local,yaw)):part.point;
            if(!detail::position(p))continue;
            sum=detail::add(sum,p);++live;
        }
        if(!live)return false;
        aim=detail::mul(sum,1.f/live);return true;
    }
    // Twelve authored offsets across the hunter's right axis. Variation
    // uses a local deterministic sequence so enabling the mod never draws
    // from Kiwami's gameplay random sequence.
    static unsigned randomSample(unsigned seed) noexcept {
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        return seed;
    }
    bool submit(const kls::Damage& d) noexcept {
        if(!anchor||d.target!=anchor||d.clip!=295||d.epoch!=epoch||d.phase<3||d.phase>14||!ready)return false;
        const int index=d.phase-3;
        auto& s=slots[index];
        if(s.first>=0||s.due||s.done)return false;
        s.damage=d;s.due=true;last=time;
        return true;
    }
    template<class World,class Land,class Trace>
    bool tick(World& world,int serial,float yaw,Land&& land,Trace&& trace) noexcept {
        if(!serial||serial!=epoch||!ready||last<0)return false;
        if(time-last>retryLimit){clear();return false;}
        bool changed=false;
        Vec3 aim{};
        const bool present=average(world,aim,yaw);
        for(int i=0;i<count;++i){
            auto& shot=slots[i];
            if(!shot.due||shot.done)continue;
            const auto& d=shot.damage;
            const bool retry=shot.first>=0;
            if(shot.born<0){
                if(!present)continue;
                // A missed shell is retried with its original set at the
                // next emission, or on the surviving joint after the wave.
                if(retry&&time!=last&&slots[count-1].first<0)continue;
                if(!retry){
                    const unsigned seed=randomSample((unsigned(epoch)+1u)*19031u+unsigned(i)*7907u);
                    const float y=20.f+(seed&65535)*(40.f/65535.f);
                    shot.angle=(280.f+(int(randomSample(seed)%3)-1)*15.f)*.01745329252f;
                    shot.center=detail::add(aim,rotate({(5.5f-i)*50.f,y,0},facing));
                    shot.first=time;
                }else{
                    shot.center=aim;
                    if(time!=last){
                        auto c=world.attached(anchor,marks[0].joint);
                        if(c)shot.center=c.point;
                    }
                }
                shot.born=time;
                trace(d,shot.center,shot.angle,retry);
            }
            Contact best{};
            world.nearby(shot.center,radius,[&](const Contact& c){
                if(!c||c.token!=anchor||!c.hp||!detail::position(c.point))return;
                if(!best||c.distance<best.distance)best=c;
            });
            // Keep the authored spread for contact selection, but a shell
            // that passes outside a moving victim still lands on its mark
            // on the very same tick. Never lend it to a bystander.
            if(!best)best=world.attached(anchor,marks[i%n].joint);
            if(!best.hp||best.token!=anchor)best={};
            if(best&&land(best,d,shot.angle)){
                shot.done=true;changed=true;
            }else if(time-shot.born+1>=life)shot.born=-1;
        }
        ++time;
        return changed;
    }
};
}
