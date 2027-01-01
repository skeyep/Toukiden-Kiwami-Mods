#pragma once
#include <windows.h>
#include <xinput.h>
#include <algorithm>
#include <cmath>
namespace ki_lock {
// The same XInput packet can be read by several game subsystems. An edge
// belongs to one camera update only. The clock is Present, not read count.
struct Pad {
    static constexpr unsigned hold=6;
    bool r3=false,lb=false,spent=false,skill=false,blocked=false;
    bool grouped=false,faceSuppressed=false;
    WORD tail=0,leadFace=0;
    unsigned leadFrame=0;
    bool primed=false,deliverTap=false;
    unsigned still=0,since=0,when=0;
    bool pendingLock=false,pendingCenter=false;
    static bool moving(const XINPUT_GAMEPAD& g){
        return float(g.sThumbLX)*g.sThumbLX+float(g.sThumbLY)*g.sThumbLY>6.71e7f;
    }
    void clear(WORD b=0){
        *this={};r3=(b&0x80)!=0;grouped=(b&0xc0)==0xc0;
        blocked=(b&XINPUT_GAMEPAD_LEFT_SHOULDER)!=0;
    }
    void discard(){pendingLock=pendingCenter=false;}
    void expire(unsigned frame){if(frame-when>1)discard();}
    void update(const XINPUT_GAMEPAD& g,unsigned frame,bool focus=false){
        expire(frame);
        const auto b=g.wButtons;
        const bool right=(b&XINPUT_GAMEPAD_RIGHT_THUMB)!=0;
        const bool left=(b&XINPUT_GAMEPAD_LEFT_SHOULDER)!=0;
        const bool face=(b&0xf000)!=0;
        const bool modifier=g.bRightTrigger>30||(g.bLeftTrigger>30&&!focus);
        if(!(b&0xc0))grouped=false;
        if((b&0xc0)==0xc0)grouped=true;
        if(right&&!r3&&!grouped&&!(b&(XINPUT_GAMEPAD_LEFT_THUMB|XINPUT_GAMEPAD_START))){
            pendingLock=!pendingLock;when=frame;
        }
        r3=right;
        if(!left)blocked=false;
        if(left&&!lb)since=still=frame;
        const bool walking=moving(g);
        if(walking||!left||modifier||focus)still=frame;
        const bool invalid=blocked||modifier||(b&(XINPUT_GAMEPAD_START|0xc0));
        const bool allowed=!invalid&&!focus&&!(b&XINPUT_GAMEPAD_RIGHT_SHOULDER);
        deliverTap=allowed&&primed&&leadFace&&frame-leadFrame==1;
        skill=deliverTap||(left&&allowed&&(face||(!walking&&frame-still>=hold)));
        // The camera may consume a release one frame late. Do not turn to
        // a newly selected R3 target, or carry it across a skill or menu.
        if(invalid||skill)pendingCenter=false;
        if(!skill){primed=false;leadFace=0;}
        else if(primed&&frame-leadFrame>1)leadFace=0;
        if(left){
            spent|=invalid||skill||face||frame-since>=hold;
        }else if(lb){
            if(!spent&&!invalid&&!skill&&frame-since<=hold){
                pendingCenter=true;when=frame;
            }
            spent=false;
        }
        lb=left;
        tail&=b;
        if(skill)tail=b&0xf000;
        faceSuppressed=tail&&!skill;
    }
    // The host samples its skill modifier one tick before a face edge.
    // A simultaneous packet otherwise performs a normal attack. Prime
    // only after the active control layer actually accepted the prayer,
    // and retain even a one-poll tap for the following game tick.
    void sendSkill(XINPUT_GAMEPAD& g,unsigned frame){
        const WORD face=g.wButtons&0xf000;
        if(!primed){leadFrame=frame;primed=true;leadFace=0;}
        if(frame==leadFrame)leadFace|=face;
        const WORD buttons=frame==leadFrame?0:deliverTap?leadFace:face;
        g.wButtons=WORD((g.wButtons&~0xf000)|XINPUT_GAMEPAD_RIGHT_SHOULDER|buttons);
        g.sThumbLX=g.sThumbLY=0;
    }
    // Stock controls, used for every weapon with no active sword adapter.
    // Never synthesize an LB press or let an already consumed face re-fire.
    void standalone(XINPUT_GAMEPAD& g,unsigned frame){
        const bool combo=(g.wButtons&XINPUT_GAMEPAD_LEFT_SHOULDER)&&
                         (g.bLeftTrigger>30||g.bRightTrigger>30);
        g.wButtons&=~(XINPUT_GAMEPAD_RIGHT_THUMB|XINPUT_GAMEPAD_LEFT_SHOULDER);
        if(skill)sendSkill(g,frame);
        else if(faceSuppressed)g.wButtons&=~tail;
        if(combo)g.wButtons&=~WORD(0xf000);
    }
};
// LB recentring changes the camera basis, not the desired world tangent.
// Carry world-space steering across a camera tap. Compare consecutive raw
// vectors, never the cumulative angle since the tap. Otherwise a continuous
// circle snaps to the new camera basis part way around the first quadrant.
struct Walk {
    bool active=false;
    float basis=0,x=0,y=0,prior=0;
    unsigned recenter=0;
    bool follow=false;
    void begin(const XINPUT_GAMEPAD& g,float camera,unsigned frame=0){
        if(!Pad::moving(g)||!std::isfinite(camera))return;
        if(!active){active=true;basis=camera;x=g.sThumbLX;y=g.sThumbLY;}
        prior=camera;recenter=frame;follow=false;
    }
    void correct(XINPUT_GAMEPAD& g,float camera,unsigned frame=1){
        if(!active)return;
        const float u=g.sThumbLX,v=g.sThumbLY;
        const float dot=u*x+v*y,cross=u*y-v*x;
        if(!Pad::moving(g)||!std::isfinite(camera)||dot<=0||fabsf(cross)>dot*1.191754f||
           (g.wButtons&(XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_X|XINPUT_GAMEPAD_Y|XINPUT_GAMEPAD_START))||
           g.bRightTrigger>30){active=false;return;}
        // Retain the raw direction before converting g to the host basis.
        // An A roll inherits this same tangent. A quick new sector,
        // centring the stick or a fresh attack starts a new basis.
        x=u;y=v;
        // RB can be held for the temporary target throughout the turn.
        // LT changes facing and the gait set. The held left-stick vector
        // still belongs to the pre-tap world frame, even across LT edges.
        // Allow analog wobble during the turn, not a deliberate new sector.
        // Keep the heading through the camera's own turn, then allow
        // ordinary right-stick changes again while the stick stays down.
        if(frame-recenter>12||std::abs(int(g.sThumbRX))>9500)follow=true;
        if(follow)basis=std::remainder(basis+camera-prior,6.2831853f);
        prior=camera;
        const float c=cosf(basis-camera),s=sinf(basis-camera);
        const float a=c*u-s*v,b=s*u+c*v;
        const float scale=32767.f/std::max(32767.f,std::max(fabsf(a),fabsf(b)));
        g.sThumbLX=SHORT(std::lround(a*scale));g.sThumbLY=SHORT(std::lround(b*scale));
    }
};
} // namespace ki_lock
