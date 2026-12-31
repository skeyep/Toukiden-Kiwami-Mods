#pragma once
#include "ribbon.h"
namespace ink {
inline void feather(Draw& pen,Point p,Point v,float width,unsigned tint,int alpha){
    float len=sqrtf(v.x*v.x+v.y*v.y);
    if(len<.3f)return;
    Point n=Point{-v.y,v.x}*(width/len);
    auto clear=rgba(tint,0),edge=rgba(tint,alpha/3),hot=rgba(0xfffbed,alpha);
    pen.quad(p+n,p,p+v,p+v+n*.12f,clear,hot,edge,clear);
    pen.quad(p,p-n,p+v-n*.12f,p+v,hot,clear,clear,edge);
}
inline void glint(Draw& pen,Point p,float size,unsigned color,float power,float theta=-.27f){
    int alpha=int(220*power);
    pen.circle(p,size,rgba(color,alpha/2),rgba(color,0),28);
    pen.circle(p,size*.49f,rgba(color,alpha),rgba(color,0),20);
    pen.circle(p,size*.22f,rgba(0xffffff,alpha),rgba(color,0),12);
    auto ray=polar(theta,size*1.45f);
    auto up=Point{-ray.y,ray.x}*.37f;
    for(float sign:{-1.f,1.f}){
        feather(pen,p,ray*sign,size*.064f,color,alpha);
        feather(pen,p,up*sign,size*.037f,color,alpha*3/4);
    }
}
struct Splash {
    struct Burst {
        Vec3 origin{};
        unsigned start=0,tint=0;
        int motion=0,index=0;
        float size=0,angle=0;
        bool delayed=false,shell=false;
    };
    struct Mark {Vec3 pos{};unsigned joint=0;};
    std::array<Mark,16> marks{};
    unsigned marksFrame=0;
    int count=0;
    std::array<Burst,36> bursts{};
    unsigned clock=0,index=0;
    bool active=true;
    void clear(){bursts={};index=clock=0;count=0;marksFrame=0;}
    void begin(){
        if(clock==api->frame)return;
        clock=api->frame;count=0;
    }
    void mark(const Contact& c){
        if(!active||!c.weak||(!c.bodyOpening&&!c.severed)||count>=int(marks.size()))return;
        if(c.bodyOpening&&c.part!=0)return;
        marks[count++]={c.center,c.joint};marksFrame=api->frame;
    }
    void contact(const Contact& c,int clip,int part,int mv,unsigned color,bool delay,bool shell=false,float angle=0.f){
        if(!active||!c)return;
        Vec3 pos=delay?c.center:c.point;
        if(!detail::position(pos))return;
        // One independent ribbon for every actual shell, not another entire
        // flash if this frame also crossed three neighbouring enemies.
        unsigned concurrent=0;
        for(const auto& b:bursts)if(b.start==api->frame){
            if(++concurrent>3)return;
            if(b.motion==clip&&b.index==part&&detail::length2(detail::sub(pos,b.origin))<45*45)return;
        }
        int n=int(index++%bursts.size());
        float strength=delay?(clip==252?1.28f:clip==237?.85f:.7f):std::clamp(.55f+mv/120.f,.58f,1.35f);
        float phi=clip==237?1.22f+.15f*sinf(5.f*part):clip==252?-.37f:clip==295?(.7f+1.35f*(part%2)):
            (part%2?.64f:-.65f)+.25f*cosf(n*5.f);
        if(delay&&clip==295){
            if(angle)phi=-angle;
            if(part%4==2)strength=part==14?1.5f:1.1f;
        }
        bursts[n]={pos,api->frame,color,clip,part,strength,phi,delay,shell};
    }
    void render(Draw& pen,bool lt){
        if(!active)return;
        if(lt&&api->frame-marksFrame<2)for(int i=0;i<count;++i){
            Point p;
            if(!pen.project(marks[i].pos,p))continue;
            float pulse=.68f+.32f*cosf((api->frame%1024)*.26f);
            pen.circle(p,27.f+6.f*pulse,rgba(0xfc220e,int(165*pulse)),rgba(0xf82700,0),20);
            for(int k=-1;k<=1;++k){
                Point a=p+Point{float(k*4),float(k*3)};
                Point dir=polar(-.76f,(1-abs(k)*.41f)*(18.f+5.f*pulse));
                for(float sign:{-1.f,1.f})feather(pen,a,dir*sign,3.4f,0xff2816,int(130+100*pulse));
            }
        }
        for(size_t j=0;j<bursts.size();++j){
            auto& b=bursts[j];
            const unsigned age=api->frame-b.start-2;
            if(!b.start||age>10)continue;
            Point p,y;
            if(!pen.project(b.origin,p)||!pen.project(detail::add(b.origin,{0,50,0}),y))continue;
            float apparent=std::clamp(fabsf(p.y-y.y)*.035f,.36f,1.7f);
            float power=b.size*apparent;
            float seed=float(j)*17.118f+float(b.index)*3.2f;
            float t=(age+.25f)/11.f,a=(1.f-t)*(1.f-t);
            auto tint=b.delayed?b.tint:b.shell?0xffb244:0xf47a45;
            if(b.delayed){
                Point v=polar(b.angle,96.f*power);
                p=p+Point{power*20.f*cosf(seed),power*24.f*sinf(seed)};
                for(int k=0;k<2;++k){
                    auto u=v*(k==0?1.f:-1.f);
                    feather(pen,p,u*(1.f+t),power*9.f,tint,int(a*125));
                    feather(pen,p,u*(1.18f+t),power*2.4f,tint,int(a*240));
                }
            }
            if(age<6)glint(pen,p,power*(b.delayed?47.f:32.f)*(1.f+t),tint,a*(b.delayed?.94f:.6f),b.angle);
            int n=b.delayed?8:b.shell?11:6;
            for(int k=0;k<n;++k){
                float h=seed+float(k)*7.149f;
                float speed=42.f+48.f*(.5f+.5f*cosf(h*7));
                float w=1-t;
                Point v=polar(h,power*speed*(1.f-w*w*w));
                Point q=p+v+Point{0,power*39.f*t*t};
                float len=.24f*w;
                feather(pen,q,v*(-len),std::max(.5f,power*1.4f*w),tint,int(a*248));
                if(k%3==0)pen.circle(q,1.55f*power,rgba(0xfff4cf,int(224*a)),rgba(tint,0),7);
            }
        }
    }
};
} // ink
