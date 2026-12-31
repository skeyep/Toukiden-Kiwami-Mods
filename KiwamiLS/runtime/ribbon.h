#pragma once
#include "draw.h"
namespace ink {
inline unsigned cutHue(const kls::View& v){
    if(v.blue||v.variant==kls::BlueIai)return 0x269cff;
    if(v.aura==3||v.clip==295)return 0xff1e30;
    if(v.aura==2)return 0xffca41;
    if(v.aura)return 0xe3edf7;
    return v.clip==252||v.clip==226?0x62cef9:0xf9dda3;
}
struct Ribbon {
    struct Sample {
        Blade blade{};
        float opacity=0;
        unsigned frame=0,tint=0;
        int epoch=0;
    };
    std::array<Sample,24> keys{};
    unsigned head=0;
    const Sample& at(unsigned n)const{return keys[(head+keys.size()-n)%keys.size()];}
    void stamp(Blade b,const kls::View& v){
        if(v.clip<195||!api->frame)return;
        bool bright=v.variant==kls::BlueIai||v.clip==252||v.clip==295||v.clip==235;
        float opacity=v.phase>=0?(bright?.89f:v.aura?.72f:.55f):0.f;
        if(!opacity&&v.countered&&v.invulnerable)opacity=.36f;
        if(!opacity&&v.clip==249&&v.frame<27)opacity=.12f;
        if(!opacity&&v.clip==213&&v.frame<51&&v.frame>14)opacity=.30f;
        keys[head++%keys.size()]={b,opacity,api->frame,cutHue(v),v.epoch};
        if(head>=240000)head=24;
    }
    static Vec3 spline(Vec3 a,Vec3 b,Vec3 c,Vec3 d,float t){
        using namespace tkls::host::detail;
        // Cubic Hermite with a clamped tangent avoids whipping across the
        // camera on a sharp grip reversal.
        const float l=length(sub(c,b))*.91f;
        auto limit=[&](Vec3 m){return mul(m,std::min(.5f,l/(length(m)+.001f)));};
        float u=1.f-t;
        auto r=lerp(b,c,t*t*(3.f-2.f*t));
        return add(r,mul(sub(mul(limit(sub(c,a)),u),mul(limit(sub(d,b)),t)),u*t));
    }
    static bool adjacent(const Sample& a,const Sample& b){
        if(a.epoch!=b.epoch||!a.frame||!b.frame||b.frame-a.frame>3)return false;
        return detail::length(detail::sub(a.blade.t,b.blade.t))<310.f&&
               detail::length(detail::sub(a.blade.h,b.blade.h))<168.f;
    }
    void render(Draw& pen){
        // Kiwami queues a complete skinned draw one present before it is
        // visible. Use the last sample of THAT draw, including during hitstop.
        // A hard-coded number of animation samples drifts at non-unit speeds.
        const unsigned clock=api->frame-1;
        unsigned first=1;
        while(first<=head&&first<keys.size()-3&&at(first).frame==clock)++first;
        if(first>head||first>=keys.size()-3||clock-at(first).frame>6)return;
#ifdef KLS_QA
        if(at(first).opacity>0.f||at(first+1).opacity>0.f||at(first+2).opacity>0.f){
            Point pts[4]{};
            for(int n=0;n<4;++n)pen.project(at(n+first).blade.t,pts[n]);
            api->log("TRAIL e%d t%.0f,%.0f p%.0f,%.0f q%.0f,%.0f r%.0f,%.0f lag%u",
                at(first).epoch,pts[0].x,pts[0].y,pts[1].x,pts[1].y,pts[2].x,pts[2].y,pts[3].x,pts[3].y,first-1);
        }
#endif
        struct Knot {Point root,tip;float age,amount;};
        // Parametrise in screen arc length as well as time. Close cameras can
        // otherwise drag two logical ticks over the whole width of the scene.
        Point cursor{};
        if(!pen.project(at(first).blade.t,cursor))return;
        float travel=0;
        const float limit=std::clamp(pen.width*.45f,410.f,585.f);
        for(unsigned i=first;i+2<keys.size()&&i<head;++i){
            const auto& b=at(i+1);const auto& c=at(i);
            if(clock-b.frame>7||!adjacent(b,c))break;
            const Sample& a=adjacent(at(i+2),b)?at(i+2):b;
            const Sample& d=i>first&&adjacent(c,at(i-1))?at(i-1):c;
            const float left=.25f*(a.opacity+b.opacity*2+c.opacity);
            const float right=.25f*(b.opacity+c.opacity*2+d.opacity);
            auto length=[](Point p){return sqrtf(p.x*p.x+p.y*p.y);};
            Point back{};
            if(!pen.project(b.blade.t,back))break;
            const float pixels=length(back-cursor);
            int steps=std::clamp(1+int(std::max(pixels/8.5f,
                detail::length(detail::sub(b.blade.t,c.blade.t))*.089f)),3,72);
            auto point=[&](float t,Knot& row){
                float age=(float(clock-b.frame)-1.f-t*(c.frame-b.frame)+.12f*(i-first+1-t))/6.4f;
                Vec3 h=spline(a.blade.h,b.blade.h,c.blade.h,d.blade.h,t);
                Vec3 tip=spline(a.blade.t,b.blade.t,c.blade.t,d.blade.t,t);
                Point edge{};
                if(!pen.project(tip,edge))return false;
                float step=length(edge-cursor);
                if(step>64.f)return false;
                travel+=step;cursor=edge;
                row.age=detail::clamp01(std::max(age,travel/limit));
                float base=.185f+row.age*.55f;
                // The shader's thin hot edge is at v=.85. Keep that sample
                // exactly on the visible, projected blade, even in perspective.
                if(!pen.project(detail::lerp(h,tip,base),row.root))return false;
                Point axis=edge-row.root;
                float scale=std::min(1.f,232.f/(length(axis)+.001f));
                row.root=edge-axis*scale;
                row.tip=edge+axis*(.173f*scale);
                row.amount=left+(right-left)*t;
                return true;
            };
            Knot p{};if(!point(1.f,p))break;
            if(p.age>=1.f)break;
            for(int k=steps-1;k>=0;--k){
                float t=float(k)/steps;
                Knot q{};if(!point(t,q))return;
                if(p.amount+q.amount>.003f){
                    // No single diagonal may stretch a highlight over a folded
                    // quad when the blade turns edge-on to the camera.
                    auto layer=[&](float f){
                        auto rgb=[&](int s){
                            int x=(b.tint>>s)&255,y=(c.tint>>s)&255;
                            return unsigned(x+(y-x)*f)<<s;
                        };
                        return rgb(16)|rgb(8)|rgb(0);
                    };
                    pen.ribbon(q.root,q.tip,p.tip,p.root,rgba(layer(t),int(255*q.amount)),
                        rgba(layer(float(k+1)/steps),int(255*p.amount)),q.age,p.age);
                }
                if(q.age>=1.f)return;
                p=q;
            }
        }
    }
};
} // ink
