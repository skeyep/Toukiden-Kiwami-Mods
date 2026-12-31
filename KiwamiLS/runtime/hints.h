#pragma once
#include "display.h"
#include "combat/hint_plan.h"
namespace ink {
struct Branches : kls::HintPlan {
    unsigned lastMotion=0;
    void assemble(Hunter& h,const kls::View& v,bool lesson){
        if(h.input.held||v.clip||lesson||v.focus)lastMotion=api->frame;
        n=0;
        if(h.host.down||h.controls.utility||h.controls.wasUtility||!h.enabled||h.menu)return;
        if(!lesson&&api->frame-lastMotion>105&&!v.clip&&!v.focus)return;
        auto next=h.stop;
        plan(h.core,h.input,h.drawn,h.controls.canInteract,next.advance(h.host.hitstop>0)==0);
    }
    static void lettering(Draw& d,float x,float y,const wchar_t* label,unsigned tint,float size,int alpha=255){
        const auto shadow=rgba(0x080b0c,alpha*8/10);
        for(auto i:{-1,1}){
            d.label(x+i,y+.5f,label,shadow,size,false);
            d.label(x,y+i+.5f,label,shadow,size,false);
        }
        d.label(x,y,label,rgba(tint,alpha),size,false);
    }
    // Draw right to left so short key changes never move the right margin.
    static float icons(Draw& d,float edge,float y,const wchar_t* chord,bool pad,bool draw,int alpha=255,bool book=false){
        const wchar_t* end=chord+wcslen(chord);
        while(end!=chord){
            const wchar_t* start=end-1;
            if(*start==L' '){edge-=3;--end;continue;}
            const bool join=(*start==L'+'||*start==L'/');
            if(!join)while(start>chord&&start[-1]!=L' '&&start[-1]!=L'+'&&start[-1]!=L'/')--start;
            wchar_t token[24]{};
            wcsncpy_s(token,start,std::min<size_t>(end-start,23));
            const auto id=pad?ki_guide::Atlas::button(token):Sprite::None;
            if(id!=Sprite::None){
                const float height=(id==Sprite::RB||id==Sprite::RT||id==Sprite::LT||id==Sprite::LB)?18.f:22.f;
                const float width=height*ki_guide::Atlas::aspect(id);
                edge-=width;
                if(draw){
                    if(!d.sprite(id,edge,y-height*.5f,width,height,rgba(0xffffff,alpha)))
                        lettering(d,edge,y-7,token,white,14,alpha);
                }
            }else if(!join&&!pad&&(*token<128||!wcscmp(token,L"空格"))){
                float w=std::max(19.f,d.measure(token,13)+8.f);edge-=w;
                if(draw){
                    d.rect(edge-1,y-10,edge+w+1,y+11,rgba(0x0b1014,alpha*8/10),.3f);
                    d.rect(edge,y-9,edge+w,y+9,rgba(0xb2aea5,alpha));
                    d.rect(edge+.7f,y-8.5f,edge+w-.7f,y+7,rgba(0xfcf8e8,alpha));
                    d.label(edge+(w-d.measure(token,13))*.5f,y-7.6f,token,rgba(0x0c1215,alpha),13,false);
                }
            }else{
                float w=d.measure(token,14);edge-=w+(join?2.f:0.f);
                if(draw){
                    if(book)d.brush(edge,y-7,token,rgba(0xebdbac,alpha),14);
                    else lettering(d,edge,y-7.6f,token,white,14,alpha);
                }
                if(join)edge-=2.f;
            }
            end=start;
        }
        return edge;
    }
    static void streak(Draw& d,float x,float y,float w,unsigned color,int alpha){
        const auto solid=rgba(color,alpha),empty=rgba(color,0);
        Point l{x,y},m{x+.64f*w,y},r{x+w,y},h{0,10.8f};
        d.quad(l-h,m-h,m+h,l+h,empty,solid,solid,empty);
        d.quad(m-h,r-h,r+h,m+h,solid,empty,empty,solid);
    }
    void draw(Draw& d,Hunter& h,const kls::View& v,bool lesson){
        assemble(h,v,lesson);
        float row=50;
        const bool pad=h.controls.usePad;
        for(int i=0;i<n;++i,row+=24.f){
            const auto& cmd=list[i];
            const auto keys=pad?cmd.pad:cmd.key;
            // The native area map occupies the upper-right square in field quests.
            float r=d.width-(lesson?41.f:273.f);
            float left=icons(d,r,row,keys,pad,false)-9;
            if(cmd.retap)left-=32;
            float x=left-d.measure(cmd.text,15.f);
            const bool hot=cmd.tint==gold;
            streak(d,x-64,row,r-x+83,0x040909,hot?187:140);
            if(hot){
                streak(d,x-24,row,r-x+37,0xb29222,47);
                d.circle({r-15,row},17,rgba(0xffda43,120),rgba(0xffcd33,0));
            }
            const int alpha=cmd.early?180:255;
            if(cmd.early){
                d.circle({x-9,row},3.0f,rgba(0xdad3b2,201),rgba(0xdad3b2,172));
                d.circle({x-9,row},1.8f,rgba(0x121814,225),rgba(0x121814,191));
            }
            if(cmd.retap)lettering(d,left+5,row-6.6f,L"再按",0xe6daba,13.f,alpha);
            lettering(d,x,row-8.1f,cmd.text,cmd.tint,15.f,alpha);
            icons(d,r,row,keys,pad,true,alpha);
        }
#ifdef KLS_QA
        unsigned signature=0;
        for(int i=0;i<n;++i){
            const auto& a=list[i];
            signature=signature*16777619u+(a.mask<<18)+(unsigned(a.dest)<<8)+(unsigned(a.variant)<<2)+a.early+2*a.retap;
        }
        if(lastId!=v.clip||lastVariant!=v.variant||lastPad!=pad||lastN!=n||lastBlue!=v.blue||lastRoute!=signature){
            char data[360]{};
            size_t pos=0;
            for(int i=0;i<n&&pos+24<sizeof(data);++i){
                const auto& a=list[i];
                int k=sprintf_s(data+pos,sizeof(data)-pos," %x=%d.%d%c%c%d",a.mask,a.dest,a.variant,a.early?'P':'E',a.retap?'R':'+',a.delay);
                if(k>0)pos+=k;
            }
            api->log("HINT %d.%d n%d variant%d blue%d pad%d e%d keys%03x%s",v.clip,v.frame,n,
                v.variant,v.blue,pad,v.epoch,h.input.held,data);
            lastRoute=signature;
            lastId=v.clip;lastVariant=v.variant;lastPad=pad;lastN=n;lastBlue=v.blue;
        }
#endif
    }
#ifdef KLS_QA
    unsigned lastRoute=0;
    int lastId=-1,lastVariant=-1,lastN=-1;
    bool lastPad=false,lastBlue=false;
#endif
};
} // namespace ink
