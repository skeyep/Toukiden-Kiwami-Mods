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
} // namespace ki_lock
