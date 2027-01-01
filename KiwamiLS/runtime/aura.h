#pragma once
#include "draw.h"
#include "hunter.h"
#include "motion/aura.hpp"
namespace ink {

inline unsigned rankHue(int level){
    switch(level){
    case 1:return 0xd6ebff; // pearl
    case 2:return 0xffb52f; // amber
    case 3:return 0xff162b; // crimson
    default:return 0;
    }
}

struct BladeAura {
    // Save one pose per Present. The game has already submitted the picture
    // being shown. Pair the previous sample with the previous camera even
    // while the simulation is frozen, advancing twice or playing a native idle.
    struct PoseLight {
        Address actor=0;
        unsigned frame=0,hue=0;
        ki_motion::Weapon model{};
        Matrix world{};
        Vec3 body[3]{};
        float brightness=0;
        int rank=0,clip=0,poseFrame=0;
    } last;
    static constexpr unsigned count=ki_motion::AuraProfile::intervals;
    struct Station {
        Point centre,axis,perp,dy,dz;
        float scale=0,alpha=0,metal=0,radius=0,w=0;
        Point boundary(int side)const{
            const float r=side==0?-radius:side==1?-metal:side==2?metal:radius;
            return centre+perp*r;
        }
    };
    unsigned promoted=0;
    int previousRank=0;
    static float dot2(Point a,Point b){return a.x*b.x+a.y*b.y;}
    static float sizeOf(Point p){return std::sqrt(dot2(p,p));}
    static float soft(float a,float b,float value){
        float x=std::clamp((value-a)/(b-a),0.f,1.f);return x*x*(3.f-2.f*x);
    }
    static Vec3 origin(const Matrix& b){return {b.m[12],b.m[13],b.m[14]};}
    static bool valid(const Matrix& m){
        if(!detail::position(origin(m)))return false;
        for(int i:{0,4,8}){
            Vec3 a{m.m[i],m.m[i+1],m.m[i+2]};
            if(!(std::abs(detail::length2(a)-1.f)<.09f))return false;
        }
        return true;
    }
    // The colour follows the live rank. The short blue draw is a separate cue.
    static unsigned colour(const kls::View& v){
        return v.clip==252&&v.variant==kls::BlueIai?0x299fff:rankHue(v.aura);
    }
    PoseLight capture(const Hunter& h,const kls::View& v,float strength){
        PoseLight b{};
        b.frame=api->frame;b.actor=h.actor;b.rank=v.aura;b.clip=h.pose.clip;b.poseFrame=h.pose.frame;
        b.hue=colour(v);
        if(b.rank>previousRank)promoted=b.frame;
        previousRank=b.rank;
        if(!b.hue||strength<=0||!b.actor)return b;
        auto equip=ref(b.actor,0x690),obj=ref(equip,0xa0),base=ref(b.actor,0xa0);
        if(!obj||!base)return b;
        const bool visible=!((read<unsigned>(obj+0x78)|read<unsigned>(base+0x78))&4u);
        float k=ki_motion::exposure(b.clip,b.poseFrame,h.drawn,h.bound||!h.host.nativeSheathed,visible);
        if(!(k>0))return b;
        b.model=ki_motion::weapon(game,b.actor);
        if(!b.model.slot)return b;
        b.world=bone(b.actor,21);
        if(!valid(b.world))return b;
        b.body[0]=origin(bone(b.actor,2));
        b.body[1]=origin(bone(b.actor,10));
        b.body[2]=origin(bone(b.actor,12));
        const float rise=promoted&&b.frame-promoted<16?1.f-(b.frame-promoted)/16.f:0.f;
        const float lift=(v.phase>=0?.11f:0.f)+v.chargeFill*.12f+rise*.34f;
        b.brightness=std::clamp(strength*k*(.75f+lift),0.f,1.f);
        return b;
    }
    // Softly occlude light behind the hunter's torso, including in side view.
    // The front edge stays visible when it crosses the camera-facing armour.
    struct Cover {Point point;float w=0,r=0;};
    static float occlusion(const Station& s,const Cover* cover){
        float k=1.f;
        for(int j=0;j<3;++j){
            auto& q=cover[j];
            if(q.w<=45.f)continue;
            float overlap=1.f-soft(.55f,1.12f,sizeOf(s.centre-q.point)/q.r);
            k*=1.f-overlap*soft(-8.f,6.f,s.w-q.w);
        }
        return k;
    }
    static bool render(Draw& pen,const PoseLight& b){
        using namespace tkls::host::detail;
        if(!(b.brightness>0.f)||!b.hue)return false;
        auto profile=ki_motion::lightProfile(b.model.slot);
        if(!profile)return false;
        const auto& m=b.world.m;
        const Vec3 x{m[0],m[1],m[2]},y{m[4],m[5],m[6]},z{m[8],m[9],m[10]},p=origin(b.world);
        auto depth=[&](Vec3 pos){
            auto a=pen.vp.m;
            return pos.x*a[3]+pos.y*a[7]+pos.z*a[11]+a[15];
        };
        const auto cam=pen.vp.m;
        const float lens=360.f*std::sqrt(cam[1]*cam[1]+cam[5]*cam[5]+cam[9]*cam[9]);
        if(!(lens>1.f&&lens<16000.f))return false;
        Cover cover[3]{};
        for(int j=0;j<3;++j){
            if(!pen.project(b.body[j],cover[j].point))continue;
            cover[j].w=depth(b.body[j]);
            cover[j].r=(j==2?14.f:23.f)*lens/cover[j].w;
        }
        std::array<Station,count+1> line{};
        const float lengthCm=b.model.tip.x-b.model.guard.x;
        for(unsigned i=0;i<=count;++i){
            const auto& v=profile->ring[i];auto& s=line[i];
            Vec3 pos=add(p,add(mul(x,b.model.guard.x+lengthCm*i/count),add(mul(y,v.y/32.f),mul(z,v.z/32.f))));
            if(!pen.project(pos,s.centre))return false;
            s.w=depth(pos);
            s.scale=std::min(2.25f,lens/s.w);
            Point a{},d{};
            if(!pen.project(add(pos,mul(y,v.ry/32.f)),a)||!pen.project(add(pos,mul(z,v.rz/32.f)),d))return false;
            s.dy=a-s.centre;s.dz=d-s.centre;
        }
        float screenLength=sizeOf(line[count].centre-line[0].centre);
        const float opacity=b.brightness*soft(12.f,54.f,screenLength);
        if(!(opacity>.001f))return false;
        for(unsigned i=0;i<=count;++i){
            auto& s=line[i];
            auto left=i?i-1:i,right=i<count?i+1:i;
            auto axis=line[right].centre-line[left].centre;
            float n=sizeOf(axis);
            if(!(n>.005f))return false;
            s.axis=axis*(1.f/n);
            s.perp={-s.axis.y,s.axis.x};
            const float sy=dot2(s.dy,s.perp),sz=dot2(s.dz,s.perp);
            const float extent=std::sqrt(sy*sy+sz*sz);
            s.metal=std::clamp(extent,.56f,std::min(25.f,1.f+s.scale*19.f));
            const float speed=n/(std::max(.001f,lengthCm*(right-left)/count*s.scale));
            s.alpha=opacity*occlusion(s,cover)*soft(.045f,.31f,speed);
            s.radius=s.metal+std::clamp(17.f*s.scale,5.0f,28.f);
        }
        // Prevent perspective folds on hooked tips and nearly end-on blades.
        for(unsigned i=1;i<=count;++i){
            auto& a=line[i-1];auto& d=line[i];
            float arc=sizeOf(d.centre-a.centre);
            float diff=sizeOf(a.perp-d.perp);
            if(diff>.001f){
                float safe=std::max(.35f,.84f*arc/diff);
                for(auto* s:{&a,&d}){
                    s->radius=std::min(s->radius,safe);
                    s->metal=std::min(s->metal,s->radius*.67f);
                    s->alpha=std::min(s->alpha,opacity*soft(.65f,3.5f,safe));
                }
            }
        }
        pen.beginLight();
        constexpr float v[4]={-1.f,-.22f,.22f,1.f};
        for(unsigned i=1;i<=count;++i){
            auto& a=line[i-1];auto& d=line[i];
            if(a.alpha+d.alpha<.001f||dot2(a.axis,d.axis)<.15f)continue;
            const Color c0=rgba(b.hue,int(255.f*a.alpha)),c1=rgba(b.hue,int(255.f*d.alpha));
            for(int k=0;k<3;++k){
                pen.lightPatch(a.boundary(k),a.boundary(k+1),d.boundary(k+1),d.boundary(k),c0,c1,
                    8.f+float(i-1)/count,8.f+float(i)/count,v[k],v[k+1]);
            }
        }
        // A few pinpricks travel with the temper line and lift away from it.
        // Deterministic phase: no accumulating particle list or trails on pause.
        for(int j=0;j<7;++j){
            float life=float((b.frame+unsigned(j)*37u)%(27+j*2))/(27+j*2);
            float fraction=.11f+std::fmod(.183f+j*.417f,.69f)+.16f*life;
            float u=fraction*count;unsigned i=unsigned(u);float f=u-i;
            auto& a=line[i];auto& d=line[i+1];
            float pulse=std::sin(3.14159265f*life);
            float light=(a.alpha+(d.alpha-a.alpha)*f)*pulse*pulse;
            if(light<.014f)continue;
            float k=std::clamp(a.scale,.54f,1.65f);
            Point centre=interp(a.centre,d.centre,f)+a.perp*((j&1?1.f:-1.f)*(a.metal+(.6f+4.f*life)*k));
            centre=centre+Point{(j%3-1)*4.5f*life,-(7.f+2.5f*(j%4))*life*life}*k;
            Point w=a.axis*((4.7f+1.3f*(j%3))*k),h=a.perp*(3.2f*k);
            Color color=rgba(b.hue,int(232.f*light));
            pen.lightPatch(centre-w-h,centre-w+h,centre+w+h,centre+w-h,color,color,10.f,12.f,-1.f,1.f);
        }
        pen.endLight();
#ifdef KLS_QA
        api->log("AURA f%u a%d c%d.%d s%u hue%06x k%.3f pos%.2f,%.2f mid%.2f,%.2f end%.2f,%.2f rad%.2f m%.2f",
                 b.frame,b.rank,b.clip,b.poseFrame,b.model.slot,b.hue,b.brightness,
                 line[0].centre.x,line[0].centre.y,line[count/2].centre.x,line[count/2].centre.y,
                 line[count].centre.x,line[count].centre.y,line[count/2].radius,line[count/2].metal);
#endif
        return true;
    }
    void draw(Draw& pen,const Hunter& h,const kls::View& v,float strength,bool paired){
        auto now=capture(h,v,strength);
        bool adjacent=paired&&last.actor==now.actor&&last.frame+1==now.frame;
#ifdef KLS_QA
        // Only the comparison capture can suppress the light; no rank writes.
        if(h.controls.key(102))adjacent=false;
#endif
        if(adjacent)render(pen,last);
        last=now;
    }
};
} // ink
