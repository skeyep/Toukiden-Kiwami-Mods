#pragma once
#include "library.h"
#include "combat/stock.h"
namespace engine {
inline int menuPage(){
    auto scene=battleScene(),frame=ref(scene,0x30),win=ref(frame,0x28);
    if(!game.matches(ref(win),game.type->CBattlePauseWin))return -1;
    return read<int>(win+0x4b98,-1);
}
inline bool menuUp(){return menuPage()!=13;}
inline float cameraAngle(Address p){
    auto cam=ref(p,0x588);
    auto v=detail::sub(read<Vec3>(cam+0x20),read<Vec3>(cam+0x10));
    if(!detail::position(v)||v.x*v.x+v.z*v.z<1)return read<float>(p+0x34);
    return atan2f(v.x,v.z);
}
struct Controls {
    struct Binding {
        int y=38,b=25,rt=40,a=39,lt=47,rb=57,x=45,link=19;
        int up=17,down=31,left=30,right=32;
    } k;
    bool lockMove=false,allowRoll=false,disabled=false,drive=false;
    bool canInteract=false,interacting=false,aHeld=false;
    bool focusRB=false;
    bool focus=false,canRun=false,canUse=true,wasUtility=false,utility=false;
    bool lastToggle=false,showHints=true;
    bool arming=false,usePad=false,connected=false;
    WORD prevButtons=0;
    bool prevKeys=false,prevTrigger=false,prevStick=false,prevTab=false;
    void inputSource(){
        auto& g=api->pad.Gamepad;
        const bool trig=g.bLeftTrigger>30||g.bRightTrigger>30;
        const bool keys=key(k.y)||key(k.b)||key(k.rt)||key(k.a)||key(k.lt)||key(k.x)||
                 key(k.rb)||key(k.link)||key(59)||key(k.up)||key(k.down)||key(k.left)||key(k.right);
        const bool tab=key(15)||key(199);
        const bool stick=std::abs(int(g.sThumbLX))>14000||std::abs(int(g.sThumbLY))>14000;
        const bool keyboard=keys||tab||key(1)||key(14)||key(28)||key(200)||key(203)||key(205)||key(208);
        if(!api->connected)usePad=false;
        else if((tab&&!prevTab)||(keyboard&&!prevKeys))usePad=false;
        else if(!connected||(g.wButtons&~prevButtons)||(trig&&!prevTrigger)||(stick&&!prevStick))usePad=true;
        prevStick=stick;prevTab=tab;
        connected=api->connected;
        prevButtons=g.wButtons;prevKeys=keyboard;prevTrigger=trig;
    }
    bool attackStart()const{
        const auto& g=api->pad.Gamepad;
        return (!canRun&&(key(k.a)||key(201)||(g.wButtons&XINPUT_GAMEPAD_A)))||
          key(k.y)||key(k.b)||key(k.rt)||key(k.x)||key(211)||key(207)||key(28)||
          (g.wButtons&(XINPUT_GAMEPAD_Y|XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_X))||
          (!(g.wButtons&XINPUT_GAMEPAD_LEFT_SHOULDER)&&g.bRightTrigger>30)||
          ((key(k.lt)||g.bLeftTrigger>30)&&(key(k.rb)||key(k.link)||(g.wButtons&XINPUT_GAMEPAD_RIGHT_SHOULDER)));
    }
    bool grouped=false,lsHeld=false;
    unsigned lsStart=0;
    void trackSticks(WORD b){
        const bool ls=(b&XINPUT_GAMEPAD_LEFT_THUMB)!=0;
        if(ls&&!lsHeld)lsStart=api->frame;
        if((b&0xc0)==0xc0)grouped=true;
        if(!(b&0xc0))grouped=false;
        lsHeld=ls;
    }
    bool utilityStick(WORD b)const{
        // Give the thumb chord a grace of two engine polls. A face key
        // explicitly selects a Mitama skill and needs no such delay.
        return (b&0xc0)==XINPUT_GAMEPAD_LEFT_THUMB&&!grouped&&
            ((b&0xf000)||api->frame-lsStart>=2);
    }
    // A single physical RB cannot perform a focus strike, open Mitama and
    // draw the old blade. Only the selected layer gets the actual face keys.
    bool original=false,usedOriginal=false,originalHeld=false;
    bool returnGuard=false;
    WORD nativeFaces=0;
    bool menuFence=false;
    // Exclusive routing for neutral purification, return to iai and the
    // two-button sheath. Filter and sample must agree within the same poll.
    unsigned tail=0;
    WORD skillTail=0;
    bool prayer=false,busy=false,seat=false,airX=false,queuedRT=false;
    void clearRoute(){
        tail=skillTail=0;
        prayer=busy=seat=airX=queuedRT=false;
    }
    bool moving(const XINPUT_GAMEPAD& g)const{
        return float(g.sThumbLX)*g.sThumbLX+float(g.sThumbLY)*g.sThumbLY>1.35e8f||
                key(k.up)!=key(k.down)||key(k.left)!=key(k.right);
    }
    bool faceHeld(const XINPUT_GAMEPAD& g)const{
        return (g.wButtons&0xf000)||key(k.x)||key(k.y)||key(k.b)||key(k.rt)||key(k.a)||
               key(211)||key(207)||key(28)||key(201);
    }
    bool rawRB(const XINPUT_GAMEPAD& g)const{
        return (g.wButtons&XINPUT_GAMEPAD_RIGHT_SHOULDER)||key(k.link);
    }
    bool trigger(const XINPUT_GAMEPAD& g)const{
        return key(k.rt)||(g.bRightTrigger>30&&!(g.wButtons&XINPUT_GAMEPAD_LEFT_SHOULDER));
    }
    unsigned heldPair(const XINPUT_GAMEPAD& g)const{
        return (trigger(g)?unsigned(kls::RT):0u)|
            (((g.wButtons&XINPUT_GAMEPAD_Y)||key(k.y)||key(211))?unsigned(kls::Y):0u)|
            (((g.wButtons&XINPUT_GAMEPAD_B)||key(k.b)||key(207)||key(28))?unsigned(kls::B):0u)|
            (((g.wButtons&XINPUT_GAMEPAD_A)||key(k.a)||key(201))?unsigned(kls::A):0u);
    }
    bool chord(const XINPUT_GAMEPAD& g)const{
        return kls::stock::triggerLink(heldPair(g))&&!key(k.lt)&&g.bLeftTrigger<=30&&
            !key(k.rb)&&!key(209)&&!(g.wButtons&(0xc0|XINPUT_GAMEPAD_LEFT_SHOULDER));
    }
    bool throughRB(const XINPUT_GAMEPAD& g)const{
        // Do not let an RB still down on the next native poll erase a
        // buffered RT link. A new face command may replace the reservation.
        return seat||chord(g)||(tail&heldPair(g))||
            (queuedRT&&!faceHeld(g)&&!key(k.lt)&&g.bLeftTrigger<=30);
    }
    // A stationary LB hold passes the original prayer key through.
    // LB + face immediately opens the corresponding native Mitama skill.
    bool canPray(const XINPUT_GAMEPAD& g)const{
        return ((g.wButtons&XINPUT_GAMEPAD_LEFT_SHOULDER)||(api->route.deliverTap&&prayer))&&
            !rawRB(g)&&!key(k.lt)&&!key(k.rb)&&!key(209)&&!focusRB&&
            !key(k.rt)&&g.bRightTrigger<=30&&g.bLeftTrigger<=30&&!(g.wButtons&0xc0)&&
            !throughRB(g)&&!allowRoll&&!cancel.face&&!link.reserved&&
            (prayer||(canUse&&!busy&&!lockMove));
    }
    bool praying(const XINPUT_GAMEPAD& g)const{
        return canPray(g)&&api->route.skill;
    }
    bool quick(const XINPUT_GAMEPAD& g)const{
        // On the ground X and X+A are self-contained stock bindings.
        // Do not swallow an air cancel, RT chord or a keyboard Wilds Y.
        const WORD face=oldFace(g);
        return !airX&&((g.wButtons&XINPUT_GAMEPAD_X)||key(k.x))&&
            (face==XINPUT_GAMEPAD_X||face==(XINPUT_GAMEPAD_X|XINPUT_GAMEPAD_A))&&
            !trigger(g)&&!key(k.y)&&!key(211);
    }
    bool originalIntent(const XINPUT_GAMEPAD& g)const{
        return (rawRB(g)||quick(g))&&!throughRB(g)&&!praying(g)&&
            !(skillTail&oldFace(g))&&!focusRB&&!key(k.lt)&&g.bLeftTrigger<=30&&
            !(g.wButtons&(0xc0|XINPUT_GAMEPAD_LEFT_SHOULDER))&&!key(k.rb)&&!key(209);
    }
    // Queue a native face command only in an authored pre-input interval.
    // The filter runs before sampleAt, so both see the same previous tick.
    struct StockLink {
        SHORT stickX=0,stickY=0;
        BYTE walkKeys=0;
        WORD now=0,early=0,reserved=0;
        kls::stock::Continuation dest{};
        bool fromKey=false;
        int epoch=-1;
        void clearWindow(){dest={};now=early=reserved=0;epoch=-1;fromKey=false;}
        void window(const kls::Combat& core,bool enabled,bool frozen,bool exhausted=false){
            const auto v=core.view();
            now=early=0;
            if(!enabled||kls::stock::blocked(v)){
                clearWindow();return;
            }
            if(!v.clip){
                // An accepted reservation may straddle the natural endpoint.
                if(v.pending||frozen)reserved=0;
                epoch=-1;return;
            }
            if(epoch!=v.epoch)reserved=0;
            epoch=v.epoch;
            const auto e=kls::stock::entry(core,frozen,exhausted);
            now=WORD(e.now);early=WORD(e.early);
            if(reserved && !((now|early)&route(reserved)))reserved=0;
        }
        static WORD route(WORD f){
            switch(f){
                case XINPUT_GAMEPAD_X:case XINPUT_GAMEPAD_X|XINPUT_GAMEPAD_A:return XINPUT_GAMEPAD_X;
                case XINPUT_GAMEPAD_A:return XINPUT_GAMEPAD_A;
                case XINPUT_GAMEPAD_Y:case XINPUT_GAMEPAD_Y|XINPUT_GAMEPAD_B:return XINPUT_GAMEPAD_Y;
                case XINPUT_GAMEPAD_B:return XINPUT_GAMEPAD_B;
                default:return 0;
            }
        }
    } link;
    WORD oldFace(const XINPUT_GAMEPAD& g)const{
        WORD bits=g.wButtons&0xf000;
        if(key(k.x)||key(k.y)||key(211))bits|=XINPUT_GAMEPAD_X;
        if(key(k.b)||key(207))bits|=XINPUT_GAMEPAD_Y;
        if(key(k.rt)||key(28))bits|=XINPUT_GAMEPAD_B;
        if(key(k.a)||key(201))bits|=XINPUT_GAMEPAD_A;
        return bits;
    }
    WORD wanted(const XINPUT_GAMEPAD& g)const{
        const WORD f=oldFace(g);
        if(!link.reserved)return f;
        const WORD combined=f|link.reserved;
        return StockLink::route(combined)?combined:f;
    }
    int continuation(const XINPUT_GAMEPAD& g)const{
        if(!originalStyle(g)||!link.now||cancel.face||allowRoll||menuFence||airX)return 0;
        const WORD f=wanted(g);
        if(f==XINPUT_GAMEPAD_X&&(link.now&f))return link.dest.action(link.dest.light);
        if(f==XINPUT_GAMEPAD_Y&&(link.now&f))return link.dest.action(link.dest.heavy);
        return 0;
    }
    bool ready(const XINPUT_GAMEPAD& g)const{
        return (canUse&&!lockMove)||(link.now&StockLink::route(wanted(g)));
    }
    struct RunCancel {
        WORD face=0;
        bool fromKey=false,live=false;
        int ticks=0;
    } cancel;
    bool takingCancel(const XINPUT_GAMEPAD& g)const{
        if(!cancel.face||!canUse||allowRoll||lockMove||menuFence||focusRB||
            key(k.lt)||key(k.rb)||key(209)||throughRB(g)||g.bLeftTrigger>30||g.bRightTrigger>30||
            (g.wButtons&(0xc0|XINPUT_GAMEPAD_LEFT_SHOULDER)))return false;
        const WORD f=oldFace(g);
        return !f||((f&~cancel.face)==0)||
               (rawRB(g)&&((f|cancel.face)==(XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_Y)));
    }
    void observeRun(int a,int motion,bool interrupted){
        const auto& g=api->pad.Gamepad;
        if(interrupted||menuFence||utility||cancel.live||(cancel.face&&!takingCancel(g))){
            cancel={};return;
        }
        const bool winding=(a==6||a==9||a==219||motion==495||motion==7||motion==9);
        if(!cancel.face){
            if(!winding||!original||!originalHeld||!originalIntent(g)||!StockLink::route(oldFace(g)))return;
            cancel.face=oldFace(g);cancel.fromKey=!(g.wButtons&0xf000);
        }
        if(++cancel.ticks>18){cancel={};return;}
        if(rawRB(g)&&StockLink::route(cancel.face|oldFace(g)))cancel.face|=oldFace(g);
        // The original game already accepted a native action. Never replay it.
        if((a>=100&&a<219)||(a>=256&&a<=258)){cancel={};return;}
        if(winding)return;
        if((a>=0&&a<=5)||a==22||(a>=220&&a<=229))cancel.live=true;
        else cancel={};
    }
    // Both buttons of a pre-input may be tapped. Consume the ticket once
    // even if the shoulder is already up. A different chord after release,
    // focus, utility, menus and a new action all explicitly supersede it.
    bool retained(const XINPUT_GAMEPAD& g)const{
        if(!link.reserved||rawRB(g)||allowRoll||menuFence||guide||menuKey()||
           throughRB(g)||key(k.lt)||key(k.rb)||key(209)||g.bRightTrigger>30||
           g.bLeftTrigger>30||(g.wButtons&(0xc0|XINPUT_GAMEPAD_LEFT_SHOULDER)))return false;
        const auto faces=oldFace(g);
        return !(faces&~link.reserved)&&!(faces&~nativeFaces);
    }
    bool originalStyle(const XINPUT_GAMEPAD& g)const{
        if(throughRB(g)||praying(g)||(skillTail&oldFace(g)))return false;
        if(takingCancel(g))return true;
        if(!ready(g)||allowRoll)return false;
        if(retained(g))return true;
        if(returnGuard||!originalIntent(g))return false;
        // With a direction, the game's own 3 -> 7 -> 19 -> 487 path
        // combines the hand movement and locomotion in one continuous run.
        return true;
    }
    bool sprintPass(const XINPUT_GAMEPAD& g)const{
        // Do not delay the first movement poll. A later attack goes through
        // the native stop/retry path, without braking the first stride.
        return !cancel.face&&!usedOriginal&&!link.reserved&&!faceHeld(g)&&moving(g)&&
               g.bRightTrigger<=30&&originalStyle(g);
    }
    bool menuKey()const{
        return key(15)||key(199)||(api->pad.Gamepad.wButtons&XINPUT_GAMEPAD_START);
    }
    void suspend(){
        original=originalHeld=usedOriginal=focusRB=returnGuard=false;
        interacting=arming=utility=wasUtility=focus=false;
        clearRoute();link={};cancel={};nativeFaces=0;
        menuFence=true;
    }
    void resume(){
        if(!menuFence)return;
        auto& g=api->pad.Gamepad;
        const bool stick=float(g.sThumbLX)*g.sThumbLX+float(g.sThumbLY)*g.sThumbLY>4.294967e7f;
        if(!stick&&!moving(g)&&!faceHeld(g)&&!menuKey()&&!rawRB(g)&&!(g.wButtons&0x1c0)&&!key(k.x)&&
           !key(k.lt)&&!key(k.rb)&&!key(209)&&g.bLeftTrigger<=30&&g.bRightTrigger<=30)menuFence=false;
    }
    // The top battle menu is live, so don't feed the locomotion axis to the
    // host. Its D-pad and cursor inputs still operate the focused menu.
    void navigate(XINPUT_GAMEPAD& g,bool top=true){
        suspend();
        if(top&&(guide||menuConsumed||openBook())){
            g={};return;
        }
        int x=g.sThumbLX,y=g.sThumbLY;
        if(std::max(std::abs(x),std::abs(y))>=14000){
            if(std::abs(x)>std::abs(y))g.wButtons|=x<0?XINPUT_GAMEPAD_DPAD_LEFT:XINPUT_GAMEPAD_DPAD_RIGHT;
            else g.wButtons|=y<0?XINPUT_GAMEPAD_DPAD_DOWN:XINPUT_GAMEPAD_DPAD_UP;
        }
        g.sThumbLX=g.sThumbLY=0;
    }
    void navigate(BYTE* data,bool top=true){
        suspend();
        if(top&&(guide||menuConsumed||openBook())){
            for(int i:{1,14,15,28,57,59,k.y,k.b,k.rt,k.a,k.lt,k.link,k.x,k.up,k.down,k.left,k.right,199,200,201,203,205,207,208,209,211})data[i]=0;
            return;
        }
        auto moveKey=[&](int from,int to){data[to]|=data[from];data[from]=0;};
        moveKey(k.up,200);moveKey(k.down,208);moveKey(k.left,203);moveKey(k.right,205);
    }
    // Reserve an unmodified stationary A for the host interaction.
    void pressA(){
        const auto& g=api->pad.Gamepad;
        const bool a=key(k.a)||key(201)||(g.wButtons&XINPUT_GAMEPAD_A);
        if(!a)interacting=false;
        else if(!aHeld){
            const bool move=key(k.up)||key(k.down)||key(k.left)||key(k.right)||
                (float(g.sThumbLX)*g.sThumbLX+float(g.sThumbLY)*g.sThumbLY)>4.294967e7f;
            interacting=canInteract&&!move&&!key(k.y)&&!key(k.b)&&!key(k.x)&&!key(k.rt)&&
                !key(k.lt)&&!key(k.rb)&&!key(k.link)&&!key(209)&&!key(211)&&!key(207)&&!key(28)&&
                !(g.wButtons&~XINPUT_GAMEPAD_A)&&g.bLeftTrigger<=30&&g.bRightTrigger<=30;
        }
        aHeld=a;
    }
    int guide=0;
    unsigned menuHeld=0;
    bool topSeen=false,menuConsumed=false;
    bool openBook()const{return key(59)||api->pad.Gamepad.bRightTrigger>80;}
    void pollMenu(bool top){
        suspend();
        inputSource();
        const auto& g=api->pad.Gamepad;
        const WORD b=g.wButtons;
        // Only the mission menu owns the book. No signal, map, confirmation
        // or page command is delivered to the game while the book is open.
        unsigned held=(openBook()?1u:0u)|
            ((b&(XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_LEFT_SHOULDER))||
              key(203)||key(k.left)||g.sThumbLX<-16000?2u:0u)|
            ((b&(XINPUT_GAMEPAD_DPAD_RIGHT|XINPUT_GAMEPAD_RIGHT_SHOULDER))||
              key(205)||key(k.right)||g.sThumbLX>16000?4u:0u)|
            ((b&(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B))||key(1)||key(14)||key(k.a)||key(k.b)||menuKey()?8u:0u);
        if(!top||disabled){guide=0;topSeen=menuConsumed=false;menuHeld=0;return;}
        const unsigned press=topSeen?held&~menuHeld:0;
        topSeen=true;menuHeld=held;
        if(!held&&!faceHeld(g)&&!(b&0xff0f)&&!moving(g)&&g.bRightTrigger<=30)menuConsumed=false;
        if(!guide){
            if(!menuConsumed&&(press&1)&&!(held&8))guide=1;
        }else if(press&9){
            guide=0;menuConsumed=true;
        }else if((press&6)==2)guide=(guide+pages-2)%pages+1;
        else if((press&6)==4)guide=guide%pages+1;
    }
    static constexpr int pages=7;
    unsigned rollFrame=0;
    int lastEpoch=0;
    bool key(int sc)const{return sc>=1&&sc<256&&(api->keyboard[sc]&128)!=0;}
    void poll(){
        inputSource();
        bool toggle=key(game.renderR26?65:66);  // R26 uses F8. In its private profile use F7.
        if(toggle&&!lastToggle){disabled=!disabled;guide=0;api->log("sword mode %d",int(!disabled));}
        lastToggle=toggle;
        trackSticks(api->pad.Gamepad.wButtons);
        guide=0;topSeen=menuConsumed=false;menuHeld=0;
        resume();
    }
    kls::Input sample(Address p,float yaw) {return sampleAt(cameraAngle(p),yaw);}
    kls::Input sampleAt(float camera,float yaw) {
        kls::Input in;
        const auto& g=api->pad.Gamepad;
        if(guide||menuFence||menuKey()){suspend();return in;}
        pressA();arming=attackStart()&&!interacting;
        const WORD b=g.wButtons;
        const bool mod=bool(b&XINPUT_GAMEPAD_LEFT_SHOULDER);
        trackSticks(b);
        const bool leftStick=utilityStick(b);
        focus=key(k.lt)||(g.bLeftTrigger>30&&(!mod||focus));
        if(!rawRB(g))focusRB=usedOriginal=false;
        else if(focus)focusRB=true;
        const bool space=key(k.rb)||key(209);
        const bool skill=space&&!focus;
        const bool face=faceHeld(g);
        wasUtility=utility;
        prayer=praying(g);
        utility=interacting||prayer||(canUse&&(leftStick||skill));
        const auto pair=heldPair(g);
        if(!utility&&chord(g))tail=pair;else tail&=pair;
        skillTail&=oldFace(g);
        if(utility&&!interacting)skillTail=oldFace(g);
        const bool pass=throughRB(g)&&!utility&&!focus;
        if(pass){usedOriginal=rawRB(g);cancel={};link.reserved=0;}
        if(!utility&&skillTail&&!pass){original=originalHeld=false;return in;}
        const bool modifier=originalIntent(g)&&!utility;
        const bool kept=!utility&&retained(g);
        if((!modifier&&!kept)||allowRoll)link.reserved=0;
        const WORD downNow=oldFace(g);
        // Suppress the tail of the very button used by the original move.
        // A different button after releasing RB is a new command.
        if(!face||!(nativeFaces&downNow))returnGuard=false;
        if(originalHeld&&!originalIntent(g)&&(nativeFaces&downNow))returnGuard=true;
        if(modifier)nativeFaces=downNow;
        else nativeFaces&=downNow;
        if(pass){returnGuard=false;nativeFaces=0;}
        original=!utility&&originalStyle(g);
        originalHeld=original&&(face||link.reserved||cancel.face);
        if(originalHeld)usedOriginal=true;
        const bool retain=original&&!face&&!link.reserved&&moving(g);
        link.stickX=retain?g.sThumbLX:0;
        link.stickY=retain?g.sThumbLY:0;
        link.walkKeys=retain?BYTE(key(k.up)+2*key(k.down)+4*key(k.left)+8*key(k.right)):0;
        if(original||(returnGuard&&!kept)){link.reserved=0;return in;}
        if((modifier||kept)&&(face||link.reserved)){
            const WORD f=wanted(g);
            if((link.early&StockLink::route(f))&&!allowRoll){
                if(!link.reserved)link.fromKey=!(g.wButtons&0xf000);
                link.reserved=f;
            }else link.reserved=0;
            // Suppress the Wilds face and walk-away commands on this poll.
            // Keep a held modifier eligible on later, legal ticks.
            usedOriginal=true;originalHeld=face;return in;
        }
        if(!utility&&(!wasUtility||pass)&&!(mod&&!focus)){
            if(key(k.y)||key(211)||(b&XINPUT_GAMEPAD_Y))in.held|=kls::Y;
            if(key(k.b)||key(207)||key(28)||(b&XINPUT_GAMEPAD_B))in.held|=kls::B;
            if(key(k.a)||key(201)||(b&XINPUT_GAMEPAD_A))in.held|=kls::A;
            if(airX&&(key(k.x)||(b&XINPUT_GAMEPAD_X)))in.held|=kls::X;
            if(trigger(g))in.held|=kls::RT;
            // The remaining half of any chord is still held, not a fresh
            // stock command. Preserve exactly the ordinary two-key bits.
            if(seat)in.held&=~kls::B;
        }
        // A focus strike owns RB until release, even if LT comes up first.
        const bool padRB=(b&XINPUT_GAMEPAD_RIGHT_SHOULDER)&&
            (focus||(!focusRB&&!(b&XINPUT_GAMEPAD_LEFT_SHOULDER)));
        if(!utility&&!pass&&((key(k.link)&&(!focusRB||focus))||(space&&focus)||padRB))in.held|=kls::RB;
        if(focus)in.held|=kls::LT;
        if(b&XINPUT_GAMEPAD_LEFT_THUMB)in.held|=kls::LS;
        if(b&XINPUT_GAMEPAD_RIGHT_THUMB)in.held|=kls::RS;
        float x=float(key(k.right)-key(k.left)),z=float(key(k.up)-key(k.down));
        if(!x&&!z){
            x=g.sThumbLX/32768.f;z=g.sThumbLY/32768.f;
            if(x*x+z*z<.04f)x=z=0;
        }
        if(float m=sqrtf(x*x+z*z);m>1){x/=m;z/=m;}
        Vec3 v=rotate({-x,0,z},camera-yaw);
        in.x=-v.x;in.z=v.z;
        return in;
    }
    void filter(BYTE* data){
        if(disabled||!localPlayer())return;
        if(menuUp()||menuKey()){navigate(data,menuPage()==0);return;}
        filterActive(data);
    }
    void filterActive(BYTE* data){
        if(guide||menuFence){
            for(int i:{k.up,k.down,k.left,k.right,k.y,k.b,k.a,k.rt,k.lt,k.x,k.rb,k.link,209,211,207,201,28})data[i]=0;
            return;
        }
        pressA();
        auto& g=api->pad.Gamepad;
        if(originalStyle(g)){
            if(link.walkKeys&&wanted(g)&&!moving(g)){
                if(link.walkKeys&1)data[k.up]=128;
                if(link.walkKeys&2)data[k.down]=128;
                if(link.walkKeys&4)data[k.left]=128;
                if(link.walkKeys&8)data[k.right]=128;
            }
            data[k.link]=data[k.x]=data[k.lt]=0;
            if(key(k.x))data[k.y]=128;
            if(takingCancel(g))for(int sc:{k.y,k.b,k.rt,k.a,211,207,28,201})data[sc]=0;
            if((link.reserved&&link.fromKey)||(takingCancel(g)&&cancel.fromKey&&cancel.live)){
                const WORD mask=takingCancel(g)?cancel.face:wanted(g);
                if(mask&XINPUT_GAMEPAD_X)data[k.y]=128;
                if(mask&XINPUT_GAMEPAD_Y)data[k.b]=128;
                if(mask&XINPUT_GAMEPAD_B)data[k.rt]=128;
                if(mask&XINPUT_GAMEPAD_A)data[k.a]=128;
            }
            if(key(k.link)&&sprintPass(g))data[k.rb]=128;
            if(continuation(g))data[k.y]=data[k.b]=data[211]=data[207]=0;
            return;
        }
        bool skill=(key(k.rb)||key(209))&&!key(k.lt)&&canUse;
        if(!skill){
            for(int i:{k.y,k.b,k.rt,k.a,k.lt,k.x,k.link,211,207,201,28})
                if(!interacting||(i!=k.a&&i!=201))data[i]=0;
            if(key(k.lt)||lockMove)data[k.rb]=data[209]=0;
            // R is the keyboard equivalent of RB. Once the blade is stowed,
            // feed the stock run binding only during deliberate movement.
            // The generated key must never be read back as a purification.
            const bool moving=key(k.up)!=key(k.down)||key(k.left)!=key(k.right);
            if(canRun&&canUse&&moving&&!focusRB&&!throughRB(g)&&key(k.link)&&!key(k.lt)&&!key(k.x)&&
               !key(k.a)&&!key(201)&&!lockMove&&!allowRoll&&!interacting&&!attackStart())
                data[k.rb]=128;
        }
        if((lockMove||(!skill&&(drive||(!arming&&attackStart()))))&&!allowRoll)for(int i:{k.up,k.down,k.left,k.right})data[i]=0;
        if(allowRoll&&!api->connected)data[39]=128;
    }
    void filter(XINPUT_STATE* out){
        if(disabled||!localPlayer())return;
        api->swordPad=true;
        if(menuUp()||menuKey()){navigate(out->Gamepad,menuPage()==0);return;}
        filterActive(out);
    }
    void filterActive(XINPUT_STATE* out){
        if(guide||menuFence){
            auto& p=out->Gamepad;
            p.wButtons&=~(0xf000|0xc0|XINPUT_GAMEPAD_RIGHT_SHOULDER|XINPUT_GAMEPAD_LEFT_SHOULDER);
            p.bLeftTrigger=p.bRightTrigger=0;p.sThumbLX=p.sThumbLY=0;
            return;
        }
        pressA();
        auto& g=out->Gamepad;
        const WORD b=g.wButtons;
        const bool mod=(b&XINPUT_GAMEPAD_LEFT_SHOULDER)!=0;
        trackSticks(b);
        const bool useLB=praying(g);
        const bool skill=(utilityStick(b)&&canUse)||useLB;
        const bool stock=!skill&&originalStyle(g);
        const bool runStock=stock&&sprintPass(g);
        const bool stopAttack=stock&&wanted(g)&&!moving(g);
        const bool move=(float(g.sThumbLX)*g.sThumbLX+float(g.sThumbLY)*g.sThumbLY)>1.35e8f;
        const bool sprint=!throughRB(g)&&!skill&&!focusRB&&!mod&&!lockMove&&canRun&&canUse&&move&&g.bLeftTrigger<=30&&g.bRightTrigger<=30&&!(b&0xf000)&&(b&XINPUT_GAMEPAD_RIGHT_SHOULDER);
        g.wButtons&=~(0xc0|XINPUT_GAMEPAD_RIGHT_SHOULDER);
        if(mod&&!(focus&&g.bLeftTrigger>30)&&(g.bLeftTrigger>30||g.bRightTrigger>30)){
            g.wButtons&=~(XINPUT_GAMEPAD_LEFT_SHOULDER|0xf000);
            if(lockMove)g.sThumbLX=g.sThumbLY=0;
            return;
        }
        // The real LB can enter or cancel the host lock by itself. Keep
        // that path reserved for R3. LB+trigger commands returned above.
        g.wButtons&=~XINPUT_GAMEPAD_LEFT_SHOULDER;
        g.bRightTrigger=g.bLeftTrigger=0;
        if(stock){
            // The game's own RB+face chord selects a skill. Remove only
            // the modifier so the actual weapon inputs reach the stock game.
            // The native walk -> idle edge erases a simultaneous attack.
            // Carry only the previous direction into that one attack poll.
            if(stopAttack){g.sThumbLX=link.stickX;g.sThumbLY=link.stickY;}
            if(takingCancel(api->pad.Gamepad)){
                g.wButtons&=~WORD(0xf000);
                if(cancel.live&&!cancel.fromKey)g.wButtons|=cancel.face;
            }else if(link.reserved&&!link.fromKey)g.wButtons|=wanted(g);
            if(runStock)g.wButtons|=XINPUT_GAMEPAD_RIGHT_SHOULDER;
            if(continuation(api->pad.Gamepad))g.wButtons&=~WORD(0xf000);
            return;
        }
        if(skill){
            if(useLB)api->route.sendSkill(g,api->frame);
            else g.wButtons|=XINPUT_GAMEPAD_RIGHT_SHOULDER;
            return;
        }
        g.wButtons&=~(XINPUT_GAMEPAD_Y|XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_X);
        if(sprint&&!skillTail)g.wButtons|=XINPUT_GAMEPAD_RIGHT_SHOULDER;
        if((lockMove||drive||(!arming&&attackStart()))&&!allowRoll)g.sThumbLX=g.sThumbLY=0;
        if(allowRoll||(interacting&&(b&XINPUT_GAMEPAD_A)))g.wButtons|=XINPUT_GAMEPAD_A;
    }
};
} // namespace engine
