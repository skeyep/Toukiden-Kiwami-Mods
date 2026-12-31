#pragma once
#include "camera.h"
#include "splash.h"
namespace ink {
using namespace engine;
struct Display {
    Draw pen;
    bool show=true,trail=true,hints=true;
    float offsetX=0,offsetY=0;
    int level=0;
    unsigned flash=0;
    Matrix previousVp{};
    unsigned lastVp=0;
    Ribbon ribbon;
    Splash splash;
    void clear(){lastVp=0;level=0;flash=0;ribbon={};splash.clear();}
    void stamp(Blade a,const kls::View& v){ribbon.stamp(a,v);}
    void bladeTrail(const kls::View& v){
        Matrix next=pen.vp;
        if(api->frame-lastVp==1)pen.vp=previousVp;
        previousVp=next;lastVp=api->frame;
        if(trail)ribbon.render(pen);
        splash.render(pen,v.focus);
    }
    void character(Hunter& h,const kls::View& v,Camera& camera){
        if(!h.actor||!h.enabled)return;
        Point p;auto root=read<Vec3>(h.actor+0x40);
        root.y+=110.f;
        if(!pen.project(root,p))return;
        if(v.blue||v.chargeReady){
            auto b=bone(h.actor,v.blue?22:21);
            Point spot;
            if(pen.project({b.m[12],b.m[13],b.m[14]},spot)){
                auto color=v.blue?0x14acff:0xff6129;
                float alpha=.72f+.23f*cosf(.3f*api->frame);
                glint(pen,spot,33.f+9*alpha,color,alpha);
                for(int j=0;j<9;++j){
                    float t=fmodf(api->frame*.035f+j*.273f,1.f);
                    Point pos=spot+Point{34.f*sinf(j*13.f+t*1.6f),14.f-68.f*t};
                    pen.circle(pos,2.5f,rgba(0xffffff,int(240*sinf(t*3.14159f))),rgba(color,0),9);
                }
            }
        }
        unsigned elapsed=api->frame-camera.turn;
        if(camera.turn&&elapsed<10){
            auto b=bone(h.actor,21);
            Point anchor=p;
            if(!pen.project({b.m[12],b.m[13],b.m[14]},anchor))anchor=p;
            const float t=elapsed*.1f,fade=(1.f-t)*(1.f-t);
            const unsigned color=v.clip==252?0x3cbfff:0xa2e6ff;
            glint(pen,anchor,78.f-20.f*t,color,fade,-.17f);
            for(int j=0;j<16;++j){
                float angle=6.71f*j+.36f;
                Point u=polar(angle,55+58*(.5f+.5f*cosf(angle*7)));
                Point a=anchor+u*(.09f+t*1.1f);
                feather(pen,a,u*(.43f*(1.f-t)),1.35f,color,int(239*fade));
            }
        }
    }
    void gauge(Hunter& h,const kls::View& v){
        if(!show)return;
        if(v.aura!=level){level=v.aura;flash=api->frame;}
        float pct=detail::clamp01(v.gauge/100.f);
        const float timer=(v.auraMaxFrames>0?detail::clamp01(float(v.auraFrames)/v.auraMaxFrames):0.f);
        SpiritParams args{float(v.aura),pct,timer,float(api->frame%24000)/30.f,
            v.blue?detail::clamp01(v.blueFrames/60.f):0.f,v.regenFrames>0?1.f:0.f,
            (flash&&api->frame-flash<14)?1.f-(api->frame-flash)/14.f:0.f,
            v.chargeReady?1.f:std::clamp(v.charge*.25f,0.f,1.f)};
        pen.spirit(291.f+offsetX,88.f+offsetY,args);
        (void)h;
    }
};
} // namespace ink
