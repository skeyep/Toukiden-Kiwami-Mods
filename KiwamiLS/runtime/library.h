#pragma once
#include "engine.h"
#include "gait_assets.h"
#include "hostcombat/battle.hpp"
#include "combat/combat.h"
#include <memory>
namespace engine {
struct Sample {
    Vec3 root{};
    float angle=0;
    Vec3 grip{},axis{};
};
static_assert(sizeof(Sample)==40);
struct Blade{Vec3 h={},t={};};
struct Clip {
    Motion motion;
    std::vector<Sample> frames;
    bool load(int id,bool facing=false,bool standard=false){
        if(!motion.load(id,true,facing,standard))return false;
        const auto path=dir+L"motion\\cache\\"+(standard?L"standard\\":L"")+(facing?L"facing\\":L"tracks\\")+std::to_wstring(id)+L".bin";
        FILE* f=nullptr;if(_wfopen_s(&f,path.c_str(),L"rb"))return false;
        fseek(f,0,SEEK_END);long bytes=ftell(f);rewind(f);
        if(bytes%40||bytes<40||bytes>800000){fclose(f);return false;}
        frames.resize(bytes/40);
        bool ok=fread(frames.data(),bytes,1,f)==1;fclose(f);
        if(!ok||frames.size()!=motion.obj.samples)return false;
        for(auto& a:frames)if(!detail::position(a.root)||!detail::position(a.grip)||
            !detail::position(a.axis)||fabs(a.angle)>100||!std::isfinite(a.angle)||
            detail::length2(a.axis)<.6f||detail::length2(a.axis)>1.5f)return false;
        return true;
    }
    const Sample& at(int f)const{return frames[std::clamp(f,0,int(frames.size())-1)];}
};
#include "motion/manifest.inc"
struct Library {
    GaitVisuals gait{};
    std::unique_ptr<Clip> clips[512],facing[2];
    Motion travel[2][4],seated[8],artReturn[2];
    Motion* seatedVisual(int clip,int frame,bool advanced) noexcept {
        if(clip<250||clip>253)return nullptr;
        auto& m=seated[clip-250+(advanced?4:0)];
        return unsigned(frame)<m.obj.samples?&m:nullptr;
    }
    Motion* visual(Clip* clip,int id,int stage){
        if(id>=275&&id<=278&&stage>=2&&stage<4)return &travel[stage-2][id-275];
        return &clip->motion;
    }
    unsigned count=0;
    bool init(bool standard=false){
        for(const auto& spec:required){
            const int id=spec[0];
            if(unsigned(id)>=512||clips[id])return false;
            auto c=std::make_unique<Clip>();
            if(!c->load(id,false,standard)||int(c->frames.size())!=spec[1]){
                api->log("invalid clip %d G2A F%u tracks %zu",id,c->motion.obj.samples,c->frames.size());
                return false;
            }
            clips[id]=std::move(c);++count;
        }
        for(int tier=0;tier<2;++tier)for(int j=0;j<4;++j){
            auto& m=travel[tier][j];
            if(!m.load(375+10*tier+j,true,false,standard)||m.obj.samples!=clips[275+j]->frames.size())return false;
        }
        constexpr unsigned lengths[]={143,11,17,49};
        for(int i=0;i<8;++i){
            if(!seated[i].load(394+i,true,false,standard)||seated[i].obj.samples!=lengths[i%4])return false;
        }
        for(int i=0;i<2;++i){
            auto& m=artReturn[i];
            if(!m.load(402+i,true,false,standard)||m.obj.samples!=39)return false;
        }
        if(!gait.init(clips,standard))return false;
        for(int id:{247,248}){
            if(!clips[id]||clips[id]->frames.size()!=361)return false;
            auto& c=facing[id-247];c=std::make_unique<Clip>();
            if(!c->load(id,true,standard)||c->frames.size()!=361)return false;
        }
        return true;
    }
    Clip* get(int id){return unsigned(id)<512?clips[id].get():nullptr;}
    Clip* present(int id){return id==247||id==248?facing[id-247].get():get(id);}
    Sample at(int id,int f){if(auto c=get(id))return c->at(f);return {};}
    void clear(){for(auto& c:facing)c.reset();for(auto& c:clips)c.reset();count=0;}
};
inline Vec3 rotate(Vec3 v,float angle){
    float c=cosf(angle),s=sinf(angle);return {c*v.x+s*v.z,v.y,-s*v.x+c*v.z};
}
inline float wrap(float v){return remainderf(v,6.28318530718f);}
inline Blade sampleBlade(Vec3 position,float yaw,const Sample& a,float length){
    auto h=detail::add(position,rotate(a.grip,yaw));
    return {h,detail::add(h,detail::mul(rotate(a.axis,yaw),length))};
}
inline Blade realBlade(Address p,float length){
    Matrix m=bone(p,21);
    Vec3 h{m.m[12],m.m[13],m.m[14]};
    return {h,detail::add(h,detail::mul({m.m[0],m.m[1],m.m[2]},length))};
}
} // namespace engine
