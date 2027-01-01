#pragma once
#include "display.h"
#include "combat/hint_plan.h"
namespace ink {
struct Branches : kls::HintPlan {
    unsigned lastMotion=0;
    // Rendering order is deterministic. Every current command gets a row
    // in [0,n); a departed command never reserves a row for a future frame.
    int rowFor[limit]{};
    static const wchar_t* shortName(int id,const wchar_t* full){
        switch(id){
        case 205:case 206:case 207:return L"气刃斩Ⅱ";
        case 216:case 317:return L"气刃二连斩";
        case 220:case 221:return L"袈裟斩";
        case 222:case 223:case 224:case 225:return L"气刃斩Ⅰ";
        case 275:case 276:case 277:case 278:return L"气刃蓄力";
        case 286:case 287:return L"赤刃斩Ⅰ";
        case 292:return L"气刃大回旋斩";
        case 294:return L"赤刃旋转斩";
        case 460:return L"集中突刺";
        default:return full;
        }
    }
    void layout(const kls::View&,unsigned){
        for(int i=0;i<n;++i)rowFor[i]=i;
    }
    void concise(unsigned queued,bool focus,bool wound,unsigned held,bool fighting){
        int out=0;bool tapRT=false,fade=false;
        for(int i=0;i<n;++i){tapRT|=list[i].mask==kls::RT;fade|=list[i].mask==(kls::Y|kls::B);}
        for(int i=0;i<n;++i){
            auto a=list[i];
            if(!a.text||!*a.text||(!*a.pad&&!*a.key))continue;
            // Ground dodges remain usable, but never take a combo row.
            // Aerial cancellation and X+A are dedicated attacks/exits.
            const bool committed=queued&&queued==a.mask;
            if(a.variant!=kls::AirSheathe&&(a.mask==kls::A||(a.dest>=60&&a.dest<=65)))continue;
            if(!committed&&a.mask==(holdBit|kls::RT)&&!(held&kls::RT)&&tapRT)continue;
            if(!committed&&a.mask==(kls::X|kls::A)&&fighting&&fade&&!(held&kls::X))continue;
            if(a.variant==kls::Plain)a.text=shortName(a.dest,a.text);
            if(a.mask==(kls::LT|kls::RB)){
                if(!focus)continue;
                a.text=L"集中突刺";a.pad=L"RB";a.key=L"R";
                if(wound&&!a.early)a.tint=gold;
            }
            list[out++]=a;
        }
        n=out;
    }
    void assemble(Hunter& h,const kls::View& v,bool lesson){
        // A long hit reaction can outlive the idle timeout. Show the
        // draw/attack choices again when locomotion resumes.
        if(h.input.held||v.clip||lesson||v.focus||h.host.hitstun||h.host.down||h.host.rising||h.menu)
            lastMotion=api->frame;
        n=0;
        if(h.host.down||h.controls.utility||h.controls.wasUtility||!h.enabled||h.menu)return;
        if(!lesson&&api->frame-lastMotion>105&&!v.clip&&!v.focus)return;
        auto next=h.stop;
        plan(h.core,h.input,h.drawn,h.controls.canInteract,next.advance(h.host.hitstop>0)==0);
        const auto& c=h.controls;
        const bool canQuick=!c.focus&&!c.focusRB&&!c.allowRoll&&!c.menuFence&&!c.returnGuard&&
            !c.seat&&!c.throughRB(api->pad.Gamepad)&&!h.input.airborne&&!h.riseOwner;
        const auto light=c.link.dest.light;
        const int action=kls::stock::Continuation::action(light);
        quickAttack(c.airX,canQuick&&((c.canUse&&!c.lockMove)||(c.link.now&XINPUT_GAMEPAD_X)),
            canQuick&&(c.link.early&XINPUT_GAMEPAD_X),c.link.reserved==XINPUT_GAMEPAD_X,
            kls::stock::label(light),action?action:101,!h.host.exhausted,
            c.link.reserved==(XINPUT_GAMEPAD_X|XINPUT_GAMEPAD_A));
        // The last held-RT sample before charge can preview a full attack menu
        // for a single present. Keep legal actions and actual queued inputs.
        if(h.input.held==kls::RT){
            bool entering=false;
            for(int i=0;i<n;++i)if(list[i].mask==(holdBit|kls::RT)&&list[i].delay<=2)entering=true;
            if(entering){
                int out=0;
                for(int i=0;i<n;++i)if(!list[i].early||list[i].mask==(holdBit|kls::RT)||list[i].mask==h.core.queuedKeys())
                    list[out++]=list[i];
                n=out;
            }
        }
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
    static void cue(Draw& d,float r,float y,const wchar_t* name,const wchar_t* chord,bool pad,
                    unsigned color=white,float h=15.f){
        float left=icons(d,r,y,chord,pad,false)-9;
        float x=left-d.measure(name,h);
        streak(d,x-51,y,r-x+70,0x100d09,178);
        lettering(d,x,y-h*.54f,name,color,h);
        icons(d,r,y,chord,pad,true);
    }
    static void stock(Draw& d,Hunter& h,bool pad,float r){
        float y=50.f;
        auto row=[&](const wchar_t* name,const wchar_t* button,const wchar_t* key,unsigned color=white){
            cue(d,r,y,name,pad?button:key,pad,color);y+=24.f;
        };
        if(h.controls.cancel.face){
            const WORD f=h.controls.cancel.face;
            if(f==XINPUT_GAMEPAD_X)row(L"速攻击",L"X",L"L");
            else if(f==XINPUT_GAMEPAD_Y)row(L"强攻击",L"Y",L"P");
            else if(f==XINPUT_GAMEPAD_B)row(h.host.zanshin?L"残心解放":L"残心",L"B",L"'");
            else if(f==(XINPUT_GAMEPAD_X|XINPUT_GAMEPAD_A))row(L"翻身斩",L"X+A",L"L+;");
            else if(f==(XINPUT_GAMEPAD_Y|XINPUT_GAMEPAD_B)&&h.host.weaponFull)row(L"鬼千切",L"Y+B",L"P+'",gold);
            return;
        }
        using namespace kls::stock;
        // Present runs after the engine has advanced. The next press is
        // sampled at this displayed motion time (also during hitstop).
        // The pre-update snapshot can be one poll behind, or still belong
        // to the preceding action when a native chain changes animation.
        const bool presenting=h.original&&h.actor&&h.host.actor==h.actor;
        const int motion=presenting?motionId(h.actor):h.native;
        const auto current=route(h.host.action,motion);
        const float frame=presenting?motionTime(h.actor):h.host.frame;
#ifdef KLS_QA
        if(h.original&&h.actor&&current.known())
            api->log("STOCKHUD a%d m%d f%.1f sampled%.1f r%d combo%u",h.host.action,motion,
                frame,h.host.frame,
                int(h.controls.rawRB(api->pad.Gamepad)),h.join.keys);
#endif
        const bool holding=h.controls.rawRB(api->pad.Gamepad)&&!h.controls.focus;
        const bool stop=h.host.hitstop>0;
        auto branch=[&](const wchar_t* name,const wchar_t* keys,Gate gate,bool chosen=false){
            if(!*name||!*keys||gate==Gate::Hidden||gate==Gate::Waiting)return;
            const bool early=gate==Gate::Buffer;
            const unsigned tint=chosen?gold:(early?0xe0dac7:white);
            const float left=icons(d,r,y,keys,pad,false)-9.f-d.measure(name,15.f);
            const int alpha=early?203:255;
            streak(d,left-55.f,y,r-left+74.f,0x0b0f0c,171);
            if(early||chosen){
                d.circle({left-9,y},3.2f,rgba(chosen?gold:0xe6dfc9,235),rgba(chosen?gold:0xe6dfc9,178));
                if(!chosen)d.circle({left-9,y},1.9f,rgba(0x16160f,225),rgba(0x16160f,191));
            }
            lettering(d,left,y-8.f,name,tint,15.f,alpha);
            icons(d,r,y,keys,pad,true,alpha);y+=24.f;
        };
        if(!h.returning.aborted&&(h.returning.window||
           ZanshinReturn::returning(h.host.action,motion,frame))){
            branch(L"居合拔刀斩",pad?L"Y":L"L",Gate::Buffer,h.returning.request==kls::Y);
            branch(L"居合拔刀气刃斩",pad?L"RT":L"'",Gate::Buffer,h.returning.request==kls::RT);
            return;
        }
        // RT chords are shared by both layers. Show them even with the
        // original modifier down, and use the same query as the handoff.
        auto exits=[&](bool triggerOnly){
            if(h.controls.returnGuard||!current.hybrid())return;
            const auto v=h.core.view();
            constexpr unsigned displayOrder[]={kls::LT|kls::RB,kls::Y,kls::B,kls::RT,
                kls::RT|kls::B,kls::RT|kls::A,kls::RT|kls::Y,kls::Y|kls::B,kls::A};
            for(auto key:displayOrder){
                if(triggerOnly&&!triggerLink(key))continue;
                if(key==(kls::LT|kls::RB)&&!h.controls.focus)continue;
                const auto g=offer(current,frame,key,stop,h.host.exhausted);
                if(g==Gate::Hidden||g==Gate::Waiting)continue;
                const int id=preview(h.core,current,key,h.input);
                if(!id)continue;
                if(key==kls::A||id<0||(id>=60&&id<=65))continue;
                const auto text=id==226&&v.gauge<=0?L"见切  仅回避":shortName(id,kls::moveName(id));
                const auto keys=key==(kls::LT|kls::RB)?(pad?L"RB":L"R"):binding(key,pad);
                branch(text,keys,g,h.join.keys==key);
            }
        };
        auto common=[&](){
            kls::HintPlan plan;
            auto freeze=h.stop;
            plan.plan(h.core,h.input,h.drawn,h.controls.canInteract,freeze.advance(stop)==0);
            for(int i=0;i<plan.n;++i){
                const auto& a=plan.list[i];
                if(!triggerLink(a.mask))continue;
                branch(shortName(a.dest,a.text),pad?a.pad:a.key,a.early?Gate::Buffer:Gate::Live,h.core.queuedKeys()==a.mask);
            }
        };
        if(h.original&&current.known()){
            const auto kind=current.move;
            const bool seating=current.anchor();
            if(kind==Move::Charge){
                if(h.host.action==160||h.host.action==144||h.host.action==157||h.host.action==158){
                    row(L"强攻击Ⅰ  松开",L"Y",L"P");
                    row(L"真空斩  长按",L"Y",L"P",gold);
                }else row(L"真空斩  松开",L"Y",L"P",gold);
                return;
            }
            if(seating){
                if(h.host.action==205)row(L"长按  跨步劈斩解放",L"B",L"'",gold);
                return;
            }
            if(h.host.action==197||h.host.action==198){
                row(L"残心  松开",L"B",L"'",white);
                row(L"影残心  长按",L"B",L"'",gold);
                return;
            }
            if(!holding){
                exits(false);
                if(current.light!=Move::None)
                    branch(label(current.light),L"X",current.nativeGate(frame,false,stop,true));
                if(current.flip&&!h.host.exhausted&&
                   (y<50.f+8*24.f||(h.input.held&kls::X)||h.join.keys==(kls::X|kls::A)))
                    branch(L"翻身斩",pad?L"X+A":L"X+;",current.nativeGate(frame,false,stop));
                return;
            }
            const auto chain=current.chain<0?Gate::Waiting:current.nativeGate(frame,false,stop,true);
            const auto special=current.nativeGate(frame,false,stop);
            if(current.light!=Move::None)branch(label(current.light),pad?L"X":L"L",chain);
            if(current.heavy!=Move::None)
                branch(current.heavy==Move::Charge?L"强攻击Ⅰ  可蓄力":label(current.heavy),pad?L"Y":L"P",chain);
            if(current.flip&&!h.host.exhausted)branch(L"翻身斩",pad?L"X+A":L"L+;",special);
            if(current.art){
                branch(h.host.zanshin?L"残心解放":L"残心",pad?L"B":L"'",special);
                branch(h.host.zanshin?L"跨步劈斩解放  长按":L"影残心  长按",pad?L"B":L"'",special);
            }
            if(current.finisher&&h.host.weaponFull)branch(L"鬼千切",pad?L"Y+B":L"P+'",special);
            exits(true);
            return;
        }
        if(!h.original&&h.controls.lockMove){
            const auto& link=h.controls.link;
            const auto source=[&](WORD key){
                return (link.now&key)?Gate::Live:(link.early&key)?Gate::Buffer:Gate::Hidden;
            };
            branch(label(link.dest.light),pad?L"X":L"L",source(XINPUT_GAMEPAD_X),link.reserved==XINPUT_GAMEPAD_X);
            branch(link.dest.heavy==Move::Y1?L"强攻击Ⅰ  可蓄力":label(link.dest.heavy),
                pad?L"Y":L"P",source(XINPUT_GAMEPAD_Y),link.reserved==XINPUT_GAMEPAD_Y);
            if(!h.host.exhausted){
                branch(L"翻身斩",pad?L"X+A":L"L+;",source(XINPUT_GAMEPAD_X),link.reserved==(XINPUT_GAMEPAD_X|XINPUT_GAMEPAD_A));
            }
            branch(h.host.zanshin?L"残心解放":L"残心",pad?L"B":L"'",source(XINPUT_GAMEPAD_B));
            branch(h.host.zanshin?L"跨步劈斩解放  长按":L"影残心  长按",pad?L"B":L"'",source(XINPUT_GAMEPAD_B));
            if(h.host.weaponFull)branch(L"鬼千切",pad?L"Y+B":L"P+'",source(XINPUT_GAMEPAD_Y));
            common();
            return;
        }
        if(!h.controls.original)return;
        row(L"速攻击",L"X",L"L");
        row(L"强攻击",L"Y",L"P");
        row(L"真空斩  长按",L"Y",L"P");
        row(h.host.zanshin?L"残心解放":L"残心",L"B",L"'",h.host.zanshin?gold:white);
        row(h.host.zanshin?L"跨步劈斩解放  长按":L"影残心  长按",L"B",L"'",h.host.shadow?gold:white);
        if(!h.host.exhausted)row(L"翻身斩",L"X+A",L"L+;");
        if(h.host.weaponFull)row(L"鬼千切",L"Y+B",L"P+'",gold);
    }
    void draw(Draw& d,Hunter& h,const kls::View& v,bool lesson,int openings){
        const bool isPad=h.controls.usePad;
        const float margin=d.width-(lesson?41.f:273.f);
        const bool wantsStock=h.enabled&&!h.menu&&h.controls.lockMove&&!h.original&&v.clip&&
            !h.controls.returnGuard&&!h.controls.utility&&h.controls.originalIntent(api->pad.Gamepad)&&
            !h.host.down&&!kls::stock::blocked(v);
        const bool stockLink=h.enabled&&h.controls.lockMove&&(h.controls.link.now||h.controls.link.early)&&
            !h.controls.utility&&((!h.controls.returnGuard&&h.controls.originalIntent(api->pad.Gamepad))||
            h.controls.retained(api->pad.Gamepad));
        if((h.original||stockLink||wantsStock)&&!h.menu&&!h.host.down&&!h.controls.utility){
            stock(d,h,isPad,margin);lastMotion=api->frame;
            return;
        }
        assemble(h,v,lesson);
        const bool pad=h.controls.usePad;
        const bool aiming=v.focus&&h.controls.focus&&!h.menu;
        concise(h.core.queuedKeys(),aiming,openings>0,h.input.held,v.clip!=0);
        layout(v,api->frame);
        for(int i=0;i<n;++i){
            const float row=50.f+rowFor[i]*24.f;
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
        if(!aiming&&!h.menu&&h.enabled&&!h.controls.utility&&!v.clip&&n>0&&h.controls.canUse){
            float next=50.f+24.f*n;
            if(h.host.zanshin){
                cue(d,margin,next,L"残心解放",pad?L"RB+B":L"R+'",pad,gold);
                next+=24.f;
            }
            if(h.host.weaponFull)cue(d,margin,next,L"鬼千切",pad?L"RB+Y+B":L"R+P+'",pad,gold);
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
