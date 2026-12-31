#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace tkls::host {
struct Vec3 { float x=0,y=0,z=0; };
struct Sweep { Vec3 prevGrip,prevTip,grip,tip; float radius=0; };

namespace detail {
inline Vec3 add(Vec3 a,Vec3 b) noexcept {return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Vec3 sub(Vec3 a,Vec3 b) noexcept {return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Vec3 mul(Vec3 a,float t) noexcept {return {a.x*t,a.y*t,a.z*t};}
inline float dot(Vec3 a,Vec3 b) noexcept {return a.x*b.x+a.y*b.y+a.z*b.z;}
inline float length2(Vec3 a) noexcept {return dot(a,a);}
inline float length(Vec3 a) noexcept {return std::sqrt(length2(a));}
inline Vec3 lerp(Vec3 a,Vec3 b,float t) noexcept {return add(a,mul(sub(b,a),t));}
inline bool position(Vec3 a) noexcept {
    return std::fabs(a.x)<1e6f && std::fabs(a.y)<1e6f && std::fabs(a.z)<1e6f;
}
inline Vec3 unit(Vec3 a) noexcept {
    const float l=length(a);
    return l>=1e-5f ? mul(a,1.f/l) : Vec3{0,0,1};
}
inline float clamp01(float v) noexcept {return std::clamp(v,0.f,1.f);}
inline Vec3 project(Vec3 p,Vec3 a,Vec3 b) noexcept {
    Vec3 d=sub(b,a); const float d2=length2(d);
    if (d2<=1e-8f) return a;
    return add(a,mul(d,clamp01(dot(sub(p,a),d)/d2)));
}
struct Closest {
    Vec3 blade,enemy;
    float distance() const noexcept {return length(sub(blade,enemy));}
};
// Closest points on two finite segments. Either can degenerate to a point.
inline Closest segments(Vec3 p,Vec3 q,Vec3 a,Vec3 b) noexcept {
    const Vec3 d=sub(q,p),e=sub(b,a),v=sub(p,a);
    // Nearly parallel contact: rounding dot products to float before
    // forming the determinant can choose opposite endpoints when a
    // segment is reversed. Keep all five projections in double.
    auto precise=[](Vec3 u,Vec3 w) {
        return double(u.x)*w.x+double(u.y)*w.y+double(u.z)*w.z;
    };
    const double dd=precise(d,d),ee=precise(e,e);
    if(dd<=1e-8) return {p,project(p,a,b)};
    if(ee<=1e-8) return {project(a,p,q),a};
    const double de=precise(d,e),dv=precise(d,v),ev=precise(e,v);
    const double determinant=dd*ee-de*de;
    double s=determinant>dd*ee*1e-14 ?
        std::clamp((de*ev-dv*ee)/determinant,0.,1.) : 0.;
    double t=(de*s+ev)/ee;
    if(t<0.) { t=0.; s=std::clamp(-dv/dd,0.,1.); }
    else if(t>1.) { t=1.; s=std::clamp((de-dv)/dd,0.,1.); }
    return {add(p,mul(d,float(s))),add(a,mul(e,float(t)))};
}

enum class Form : unsigned char { Sphere, Capsule, Cylinder, Box, Triangle };
struct Hull {
    Form form=Form::Sphere;
    Vec3 center{},axis{},v{},w{},extent{};
    float radius=0,half=0;

    Vec3 projectTriangle(Vec3 p) const noexcept {
        const Vec3 a=center,b=axis,c=v,ab=sub(b,a),ac=sub(c,a),ap=sub(p,a);
        const float d1=dot(ab,ap),d2=dot(ac,ap);
        if(d1<=0 && d2<=0) return a;
        const Vec3 bp=sub(p,b);
        const float d3=dot(ab,bp),d4=dot(ac,bp);
        if(d3>=0 && d4<=d3) return b;
        const float vc=d1*d4-d3*d2;
        if(vc<=0 && d1>=0 && d3<=0) return project(p,a,b);
        const Vec3 cp=sub(p,c);
        const float d5=dot(ab,cp),d6=dot(ac,cp);
        if(d6>=0 && d5<=d6) return c;
        const float vb=d5*d2-d1*d6;
        if(vb<=0 && d2>=0 && d6<=0) return project(p,a,c);
        const float va=d3*d6-d5*d4;
        if(va<=0 && d4>=d3 && d5>=d6) return project(p,b,c);
        const float sum=va+vb+vc;
        return std::fabs(sum)<1e-7f ? project(p,a,c) :
            add(a,add(mul(ab,vb/sum),mul(ac,vc/sum)));
    }
    Vec3 closestPoint(Vec3 p) const noexcept {
        if(form==Form::Triangle) return projectTriangle(p);
        const Vec3 d=sub(p,center);
        if(form==Form::Box)
            return add(center,add(mul(axis,std::clamp(dot(d,axis),-extent.x,extent.x)),
                add(mul(v,std::clamp(dot(d,v),-extent.y,extent.y)),
                    mul(w,std::clamp(dot(d,w),-extent.z,extent.z)))));
        const float axial=dot(d,axis);
        Vec3 radial=sub(d,mul(axis,axial));
        const float l=length(radial);
        if(l>radius) radial=mul(radial,radius/l);
        return add(center,add(radial,mul(axis,std::clamp(axial,-half,half))));
    }
    Closest closest(Vec3 a,Vec3 b) const noexcept {
        if(form==Form::Sphere || form==Form::Capsule) {
            const auto h=mul(axis,half);
            Closest c=segments(a,b,sub(center,h),add(center,h));
            const float d=c.distance();
            c.enemy=d>radius ? lerp(c.enemy,c.blade,radius/d) : c.blade;
            return c;
        }
        // Squared distance to a closed convex solid is convex along the blade.
        const Vec3 dir=sub(b,a);
        Closest c{a,closestPoint(a)};
        if(dot(dir,sub(a,c.enemy))>=0) return c;
        c={b,closestPoint(b)};
        if(dot(dir,sub(b,c.enemy))<=0) return c;
        float lo=0,hi=1;
        for(int j=0;j<18;++j) {
            const float mid=(lo+hi)*.5f;
            const Vec3 p=lerp(a,b,mid);
            c={p,closestPoint(p)};
            if(dot(dir,sub(p,c.enemy))<0) lo=mid; else hi=mid;
        }
        return c;
    }
};
struct Impact { float time=2,distance=1e9f; Vec3 point{}; };
// Conservative advancement bounds the distance change by the faster endpoint.
// No time quantization from sampling only the two 30 Hz end poses.
inline bool swept(const Sweep& s,const Hull& body,Impact& out) noexcept {
    if(!(s.radius>=0 && s.radius<1e5f) || !position(s.prevGrip) || !position(s.prevTip) ||
       !position(s.grip) || !position(s.tip)) return false;
    const float speed=(std::max)(length(sub(s.grip,s.prevGrip)),length(sub(s.tip,s.prevTip)));
    float t=0;
    for(int i=0;i<768;++i) {
        const auto c=body.closest(lerp(s.prevGrip,s.grip,t),lerp(s.prevTip,s.tip,t));
        const float distance=c.distance(),gap=distance-s.radius;
        if(gap<=.01f) {
            out={t,distance,c.enemy};
            return position(c.enemy);
        }
        if(!(speed>1e-5f) || t>=1 || gap>(1-t)*speed+.01f) return false;
        // A tangential approach can make the speed norm bound arbitrarily
        // loose. Both endpoints must stay on the separating plane's outer
        // side until one of their linear projections reaches it.
        const Vec3 normal=mul(sub(c.blade,c.enemy),1.f/distance);
        auto approach=[&](Vec3 start,Vec3 finish){
            const float closing=dot(sub(start,finish),normal);
            const float offset=dot(sub(lerp(start,finish,t),c.enemy),normal)-s.radius;
            if(offset<=.005f) return 0.f;
            return closing>1e-6f ? (offset-.005f)/closing : 2.f;
        };
        const float dt=(std::min)(approach(s.prevGrip,s.grip),approach(s.prevTip,s.tip));
        t=(std::min)(1.f,t+(std::max)(gap/speed,dt));
    }
    return false;
}
} // detail
} // tkls::host
