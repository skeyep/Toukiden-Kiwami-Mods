// Offline only. This executable calls the pure vault and geometric functions
// against synthetic targets. No host object, game memory or process is opened.
#include "combat.h"
#pragma warning(push,0)
#include "../runtime/vault.h"
#pragma warning(pop)
#include <filesystem>
#include <fstream>
#include <iostream>

namespace kls {
struct TestAccess {
    static void thrust(Combat& c){
        c.options.virtualFlight=true;
        c.options.ascendance=false;
        c.setAura(3);c.enter(230);
    }
};
}
using namespace engine;
namespace fs=std::filesystem;
namespace {
struct Clips{
    std::vector<Sample> tracks[8];
    bool load(const fs::path& folder){
        for(int i:{230,232,233,234,235,236,237}){
            auto& x=tracks[i-230];
            x.resize(static_cast<size_t>(kls::last_frame(i))+1);
            std::ifstream in(folder/(std::to_wstring(i)+L".bin"),std::ios::binary);
            if(!in.read(reinterpret_cast<char*>(x.data()),sizeof(Sample)*x.size())||in.peek()!=EOF)return false;
            if(i>=233&&i<=236)for(const auto& t:x)if(detail::length2(t.root)>.0001f)return false;
        }
        return true;
    }
    const Sample& operator()(int clip,int frame) const {return tracks[clip-230].at(size_t(frame));}
};
bool touches(const kls::View& v,const Blade& a,const Blade& b,const detail::Hull& body,Vec3& point){
    const auto c=kls::collision(v);
    for(int k=0;k<c.count;++k){
        const auto cap=c.caps[k];
        auto pos=[](const Blade& x,float cm){return detail::lerp(x.h,x.t,cm/256.9f);};
        detail::Impact hit{};
        if(detail::swept({pos(a,cap.startCm),pos(a,cap.endCm),pos(b,cap.startCm),pos(b,cap.endCm),cap.radiusCm},body,hit)){point=hit.point;return true;}
    }
    return false;
}
struct Score {
    int thrust=-1,slice=-1,frame=-1,shots=0;
    float distance=0,angle=0,warp=0;
};
Score simulate(const Clips& a,detail::Hull body,int method,bool early,bool flee){
    kls::Combat c;
    kls::TestAccess::thrust(c);
    if(method==2)c.options.thrustExitMinFrame=0;
    if(method==3||method==4){c.options.thrustExitMinFrame=method==4?94:89;c.options.stopOnThrustHit=false;}
    Vault vault{};
    Vec3 p{};
    float yaw=0;
    const auto grip=a(230,0);
    auto blade=sampleBlade(p,yaw,grip,256.9f);
    Score out;
    for(int step=0;step<500;++step){
        const auto old=c.view();
        kls::Input in{};in.yaw=yaw;
        if(early&&old.clip==233&&old.frame==3)in.held=kls::Y;
        c.step(in);
        const auto v=c.view();
        if(!v.clip||(v.clip==237&&v.frame>=58))return out;
        if(v.clip<230||v.clip>237)std::abort();
        const bool entry=v.epoch!=old.epoch;
        if(v.clip==232&&entry&&flee)body.center.x+=2400;
        if(v.clip==232&&entry)vault.start(p);
        const auto& t=a(v.clip,v.frame);
        const auto& prev=a(v.clip,entry?v.frame:old.frame);
        auto d=detail::sub(t.root,prev.root);
        d.y=0;
        d.x=d.x*v.rootScale+v.lateralDeltaMeters*100.f;
        d.z=d.z*v.rootScale*v.rootForwardRate+v.forwardDeltaMeters*100.f;
        const bool drift=(v.clip>=233&&v.clip<=236);
        p=detail::add(p,drift?rotate(d,in.yaw):vault.adjust(v.clip,entry?v.frame:old.frame,v.frame,yaw,d));
        p.y=v.clip==232?t.root.y:v.verticalMeters*100.f;
        const auto current=sampleBlade(p,yaw,t,256.9f);
        Vec3 point{};
        if(v.phase>=0&&touches(v,blade,current,body,point)&&c.hit(1,7)>=0){
            if(v.clip==230){
                out.thrust=v.frame;
                if(method){
                    Contact h{};h.center=body.center;h.point=point;h.radius=body.radius;
                    vault.remember(h,v.epoch);
                    out.warp=vault.aim.z-p.z;
                }
            }else if(out.slice<0){out.slice=v.clip;out.frame=v.frame;}
        }
        blade=current;
        if(v.clip==237&&entry){
            out.distance=std::hypot(p.x-body.center.x,p.z-body.center.z);
            out.angle=yaw*57.2957795f;
        }
        kls::Damage packet{};
        while(c.pop(packet)){
            if(packet.target!=1||packet.joint!=7||packet.rawMv!=23)std::abort();
            ++out.shots;
        }
    }
    std::abort();
}
}
int wmain(int argc,wchar_t** argv){
    Clips tracks{};
    if((argc!=2&&argc!=3)||!tracks.load(argv[1]))return 2;
    std::puts("method,input,radius_cm,targets,thrust_hits,drop_hits,land_hits,seven_hits,flee_hits,avg_landing_gap_cm");
    int failures=0;
    for(int method=0;method<=(argc==3?4:1);++method)for(bool early:{true,false})for(float r:{35.f,60.f,100.f,160.f}){
        int n=0,hits=0,drop=0,land=0,seven=0,late=0;
        double distance=0;
        for(float x:{-120.f,0.f,120.f})for(float y:{60.f,140.f,250.f}){
            for(int z=250;z<=900;z+=25){
                detail::Hull sphere{};
                sphere.center={x,y,float(z)};sphere.radius=r;
                const auto a=simulate(tracks,sphere,method,early,false);
                ++n;
                if(a.thrust<0)continue;
                ++hits;
                distance+=a.distance;
                drop+=a.slice==235;
                land+=a.slice==237;
                seven+=a.shots==7;
                if(a.shots!=(a.slice<0?0:7))return 3;
                const auto b=simulate(tracks,sphere,method,early,true);
                late+=b.shots!=0;
            }
        }
        if(!hits||seven!=(drop+land)||late||(method==1&&seven*100<hits*95))++failures;
        std::printf("%d,%s,%.0f,%d,%d,%d,%d,%d,%d,%.1f\n",method,early?"Y":"none",r,n,hits,drop,land,seven,late,distance/hits);
    }
    return failures?4:0;
}
