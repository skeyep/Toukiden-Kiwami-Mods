#pragma once
#include "camera.h"
#include "splash.h"
#include "aura.h"
namespace ink {
using namespace engine;
struct Display {
    Draw pen;
    bool show=true,trail=true,hints=true;
    float offsetX=0,offsetY=0;
    int level=0;
    unsigned flash=0,scarFlash=0;
    int lastScars=0;
    Matrix previousVp{};
    unsigned lastVp=0;
    Ribbon ribbon;
    BladeAura aura;
    float auraPower=1.f;
    Splash splash;
    unsigned confirmedAt=0;
    int confirmedMove=0;
    void confirm(int clip){confirmedMove=clip;confirmedAt=api->frame;}
    void clear(){confirmedMove=0;confirmedAt=0;lastVp=0;level=0;flash=0;ribbon={};aura={};splash.clear();}
    void stamp(Blade a,const kls::View& v){ribbon.stamp(a,v);}
    void bladeTrail(const Hunter& h,const kls::View& v){
        Matrix next=pen.vp;
        const bool paired=lastVp!=0&&api->frame-lastVp==1;
        if(paired)pen.vp=previousVp;
        previousVp=next;lastVp=api->frame;
        if(trail)ribbon.render(pen);
        if(auraPower>0.f)aura.draw(pen,h,v,auraPower,paired);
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
                auto color=v.blue?0x14acff:(v.aura&&auraPower>0?rankHue(v.aura):0xff6129);
                float alpha=.72f+.23f*cosf(.3f*api->frame);
                glint(pen,spot,33.f+9*alpha,color,alpha);
                for(int j=0;j<9;++j){
                    float t=fmodf(api->frame*.035f+j*.273f,1.f);
                    Point pos=spot+Point{34.f*sinf(j*13.f+t*1.6f),14.f-68.f*t};
                    pen.circle(pos,2.5f,rgba(0xffffff,int(240*sinf(t*3.14159f))),rgba(color,0),9);
                }
            }
        }
        // Distinct follow-through, anchored to the actual hands. Never triggered
        // by the invulnerable window, the initial slash, or an empty dodge.
        const unsigned age=api->frame-confirmedAt;
        if(splash.active&&confirmedMove&&age<15){
            const bool iai=confirmedMove==252;
            const unsigned hue=iai?0x5cceff:0xffd585;
            const float t=age/15.f,fade=1.f-t*t;
            for(int joint:{21,22}){
                auto b=bone(h.actor,joint);
                Point at;
                if(!pen.project({b.m[12],b.m[13],b.m[14]},at))continue;
                const float k=joint==21?1.f:.58f;
                glint(pen,at,(49.f+28.f*t)*k,hue,fade*k,iai?-.65f:.24f);
                for(int j=0;j<8;++j){
                    const auto ray=polar(.785398f*j+(iai?-.65f:.24f),k*(j%2?62.f:115.f));
                    feather(pen,at+ray*(.05f+t*.84f),ray*(.46f*fade),1.9f*k,
                            j%2?hue:0xfff8e0,int(247*fade*k));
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
            v.chargeFill};
        const bool art=h.host.zanshin&&h.host&&h.host.actor==h.actor;
        const int scars=art?h.scarCount():0;
        args.art=art?(h.host.shadow?2.f:1.f):0.f;
        args.scars=float(scars);
        if(art&&scars>lastScars)scarFlash=api->frame;
        if(!art)scarFlash=0;
        lastScars=scars;
        args.spark=scarFlash&&api->frame-scarFlash<10?1.f-float(api->frame-scarFlash)/10.f:0.f;
        pen.spirit(291.f+offsetX,88.f+offsetY,args);
        if(scars>0){
            // The hilt stays intact. A short ink stroke carries the native
            // scar total beyond the point, separate from the focus target.
            wchar_t mark[8];swprintf_s(mark,L"%d",scars);
            const float x=474.f+offsetX,y=88.f+offsetY;
            const float labelSize=13.f,figure=16.f;
            const unsigned dye=h.host.shadow?0xd6b4ff:0xffce72;
            const float digits=x+pen.textWidth(L"刀伤",labelSize)+3.f;
            const float end=digits+pen.textWidth(mark,figure)+4.f;
            const auto ink=rgba(0x0a0708,206),clearInk=rgba(0x0a0708,0);
            pen.quad({x-13,y-8},{x+2,y-9},{x-2,y+9},{x-14,y+8},clearInk,ink,ink,clearInk);
            pen.quad({x+2,y-9},{end,y-9},{end-4,y+9},{x-2,y+9},ink,ink,ink,ink);
            pen.quad({end,y-9},{end+13,y-8},{end+6,y+8},{end-4,y+9},ink,clearInk,clearInk,ink);
            const auto fine=rgba(dye,0),edge=rgba(dye,181);
            pen.quad({x-7,y+7.7f},{end+8,y+8.0f},{end+8,y+8.5f},{x-7,y+8.5f},edge,fine,fine,edge);
            pen.tri({x-6.7f,y+10.f},{x-5.3f,y-2.f},{x+.6f,y-10.f},rgba(dye,85),rgba(dye),rgba(dye,148));
            pen.tri({x-9.7f,y+6.0f},{x-8.6f,y-.9f},{x-5.3f,y-6.5f},rgba(dye,33),rgba(dye,202),rgba(dye,53));
            pen.brush(x,y-labelSize*.56f,L"刀伤",rgba(0xfff2dc),labelSize);
            pen.brush(digits,y-figure*.54f,mark,rgba(dye),figure);
        }
        if(v.charge){
            const auto label=v.chargeReady?L"蓄满  大回旋":v.charge==3?L"蓄力  气刃斩Ⅲ":L"蓄力  气刃斩Ⅱ";
            pen.brush(291.f+offsetX,106.f+offsetY,label,rgba(v.chargeReady?0xffcf66:0xfff4db),16);
        }
    }
};
} // namespace ink
