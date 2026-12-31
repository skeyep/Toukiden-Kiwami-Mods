#pragma once
#include "library.h"
namespace engine {
inline bool menuUp(){
    auto scene=battleScene(),frame=ref(scene,0x30),win=ref(frame,0x28);
    if(!game.matches(ref(win),game.type->CBattlePauseWin))return true;
    return read<unsigned>(win+0x4b98)!=13;
}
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
    bool focus=false,canRun=false,canUse=true,wasUtility=false,utility=false;
    bool lastGuide=false,lastToggle=false,showHints=true;
    bool arming=false,usePad=false,connected=false;
    WORD prevButtons=0;
    bool prevKeys=false,prevTrigger=false;
    void inputSource(){
        auto& g=api->pad.Gamepad;
        const bool trig=g.bLeftTrigger>30||g.bRightTrigger>30;
        const bool keys=key(k.y)||key(k.b)||key(k.rt)||key(k.a)||key(k.lt)||key(k.x)||
                 key(k.rb)||key(k.link)||key(59)||key(k.up)||key(k.down)||key(k.left)||key(k.right);
        if(!api->connected)usePad=false;
        else if(keys&&!prevKeys)usePad=false;
        else if(!connected||(g.wButtons&~prevButtons)||(trig&&!prevTrigger))usePad=true;
        connected=api->connected;
        prevButtons=g.wButtons;prevKeys=keys;prevTrigger=trig;
    }
    bool attackStart()const{
        const auto& g=api->pad.Gamepad;
        return (!canRun&&(key(k.a)||key(201)||(g.wButtons&XINPUT_GAMEPAD_A)))||
          key(k.y)||key(k.b)||key(k.rt)||key(211)||key(207)||key(28)||
          (g.wButtons&(XINPUT_GAMEPAD_Y|XINPUT_GAMEPAD_B))||
          (!(g.wButtons&XINPUT_GAMEPAD_LEFT_SHOULDER)&&g.bRightTrigger>30)||
          ((key(k.lt)||g.bLeftTrigger>30)&&(key(k.rb)||key(k.link)||(g.wButtons&XINPUT_GAMEPAD_RIGHT_SHOULDER)));
    }
    bool stickReserved=false,stickHeld=false,grouped=false,lsHeld=false;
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
    // Reserve a motionless, unmodified A for the native item or shrine
    // selected by the host. A directional roll always remains a roll.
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
    static constexpr int pages=4;
    unsigned rollFrame=0;
    int lastEpoch=0;
    bool key(int sc)const{return sc>=1&&sc<256&&(api->keyboard[sc]&128)!=0;}
    void poll(){
        inputSource();
        bool toggle=key(66);  // F8. Local session only.
        if(toggle&&!lastToggle){disabled=!disabled;guide=0;api->log("sword mode %d",int(!disabled));}
        lastToggle=toggle;
        bool page=key(59);
        WORD b=api->pad.Gamepad.wButtons;
        trackSticks(b);
        bool r=bool(b&XINPUT_GAMEPAD_RIGHT_THUMB);
        if(r&&!stickHeld)stickReserved=(b&XINPUT_GAMEPAD_LEFT_THUMB)!=0;
        if(r&&(b&XINPUT_GAMEPAD_LEFT_THUMB))stickReserved=true;
        bool step=(stickHeld&&!r&&!stickReserved)||(page&&!lastGuide);
        if(lastGuide!=page)lastGuide=page;
        stickHeld=r;
        if(!disabled&&step)guide=(guide+1)%(pages+1);
    }
    kls::Input sample(Address p,float yaw) {return sampleAt(cameraAngle(p),yaw);}
    kls::Input sampleAt(float camera,float yaw) {
        kls::Input in;
        const auto& g=api->pad.Gamepad;
        pressA();arming=attackStart()&&!interacting;
        const WORD b=g.wButtons;
        const bool mod=bool(b&XINPUT_GAMEPAD_LEFT_SHOULDER);
        trackSticks(b);
        const bool leftStick=utilityStick(b);
        focus=key(k.lt)||(g.bLeftTrigger>30&&!mod);
        const bool space=key(k.rb)||key(209);
        const bool skill=space&&!focus;
        wasUtility=utility;
        utility=interacting||(canUse&&(leftStick||skill));
        if(!utility&&!wasUtility){
            if(key(k.y)||key(211)||(b&XINPUT_GAMEPAD_Y))in.held|=kls::Y;
            if(key(k.b)||key(207)||key(28)||(b&XINPUT_GAMEPAD_B))in.held|=kls::B;
            if(key(k.a)||key(201)||(b&XINPUT_GAMEPAD_A))in.held|=kls::A;
            if(key(k.x)||(b&XINPUT_GAMEPAD_X))in.held|=kls::X;
            if(key(k.rt)||(g.bRightTrigger>30&&!mod))in.held|=kls::RT;
        }
        if(!utility&&(key(k.link)||(space&&focus)||(b&XINPUT_GAMEPAD_RIGHT_SHOULDER)))in.held|=kls::RB;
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
    bool enabled(){
        if(disabled||!localPlayer()||menuUp()||key(15)||(api->pad.Gamepad.wButtons&XINPUT_GAMEPAD_START))return false;
        return true;
    }
    void filter(BYTE* data){if(enabled())filterActive(data);}
    void filterActive(BYTE* data){
        pressA();
        bool skill=(key(k.rb)||key(209))&&!key(k.lt)&&canUse;
        if(!skill){
            for(int i:{k.y,k.b,k.rt,k.a,k.lt,k.x,k.link,211,207,201,28})
                if(!interacting||(i!=k.a&&i!=201))data[i]=0;
            if(key(k.lt)||lockMove)data[k.rb]=data[209]=0;
            // R is the keyboard equivalent of RB. Once the blade is stowed,
            // feed the stock run binding only during deliberate movement.
            // The generated key must never be read back as a purification.
            const bool moving=key(k.up)!=key(k.down)||key(k.left)!=key(k.right);
            if(canRun&&canUse&&moving&&key(k.link)&&!key(k.lt)&&!key(k.x)&&
               !key(k.a)&&!key(201)&&!lockMove&&!allowRoll&&!interacting&&!attackStart())
                data[k.rb]=128;
        }
        if((lockMove||(!skill&&(drive||(!arming&&attackStart()))))&&!allowRoll)for(int i:{k.up,k.down,k.left,k.right})data[i]=0;
        if(allowRoll&&!api->connected)data[39]=128;
    }
    void filter(XINPUT_STATE* out){if(enabled())filterActive(out);}
    void filterActive(XINPUT_STATE* out){
        pressA();
        auto& g=out->Gamepad;
        const WORD b=g.wButtons;
        const bool mod=(b&XINPUT_GAMEPAD_LEFT_SHOULDER)!=0;
        trackSticks(b);
        const bool skill=utilityStick(b)&&canUse;
        const bool move=(float(g.sThumbLX)*g.sThumbLX+float(g.sThumbLY)*g.sThumbLY)>1.35e8f;
        const bool sprint=canRun&&move&&g.bLeftTrigger<=30&&g.bRightTrigger<=30&&!(b&0xf000)&&(b&XINPUT_GAMEPAD_RIGHT_SHOULDER);
        g.wButtons&=~(0xc0|XINPUT_GAMEPAD_RIGHT_SHOULDER);
        if(mod&&(g.bLeftTrigger>30||g.bRightTrigger>30)){
            g.wButtons&=~(XINPUT_GAMEPAD_LEFT_SHOULDER|0xf000);
            if(lockMove)g.sThumbLX=g.sThumbLY=0;
            return;
        }
        g.bRightTrigger=g.bLeftTrigger=0;
        if(skill){g.wButtons|=XINPUT_GAMEPAD_RIGHT_SHOULDER;return;}
        g.wButtons&=~(XINPUT_GAMEPAD_Y|XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_X);
        if(sprint)g.wButtons|=XINPUT_GAMEPAD_RIGHT_SHOULDER;
        if((lockMove||drive||(!arming&&attackStart()))&&!allowRoll)g.sThumbLX=g.sThumbLY=0;
        if(allowRoll||(interacting&&(b&XINPUT_GAMEPAD_A)))g.wButtons|=XINPUT_GAMEPAD_A;
    }
};
} // namespace engine
