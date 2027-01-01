#pragma once
#include "combat.h"

// Shared by the in-game panel and the executable input audit. A row represents
// an accepted press, not a destination guessed from the current animation.
namespace kls {
struct HintPlan {
    struct Command {
        const wchar_t *text=L"",*pad=L"",*key=L"";
        unsigned tint=0xffffff;
        bool early=false,retap=false;
        unsigned mask=0;
        int dest=0,variant=0,delay=0;
    };
    static constexpr unsigned holdBit=1u<<12;
    static constexpr unsigned white=0xfffef4,blue=0x9deaff,gold=0xffe56c;
    static constexpr int limit=14;
    Command list[limit]{};
    int n=0;
    bool overflow=false;
    void add(const wchar_t* text,const wchar_t* pad,const wchar_t* key,unsigned tint,unsigned mask,const Suggestion& a){
        if(!*text)return;
        if(n==limit){overflow=true;return;}
        list[n++]={text,pad,key,tint,a.pre,a.retap,mask,a.clip,a.variant,a.inFrames};
    }
    // Apply this host's button assignments after computing the weapon
    // branches. Keep the airborne cancel, never offer ground X as sheathe.
    // Gameplay supplies the same pre-input flags used by its input filter.
    void quickAttack(bool air,bool ready,bool buffer,bool chosen=false,const wchar_t* name=L"速攻击Ⅰ",int action=101,bool flip=false,bool flipQueued=false){
        if(air)return;
        int out=0;
        for(int i=0;i<n;++i)if(list[i].mask!=X&&list[i].mask!=(X|A))list[out++]=list[i];
        n=out;
        if(ready||buffer){
            Suggestion s{};
            s.clip=-action;s.pre=!ready;s.execute=ready;
            add(name,L"X",L"X",chosen?gold:white,X,s);
            if(flip){s.clip=-180;add(L"翻身斩",L"X+A",L"X+;",flipQueued?gold:white,X|A,s);}
        }
    }
    void plan(const Combat& live,const Input& input,bool drawn,bool interaction=false,bool freezeNext=false){
        n=0;overflow=false;
        // Host draw state can change on an animation boundary before the
        // next input sample. Let the projected tap see that same state.
        Combat core=live;
        const View v=core.view();
        if(!v.clip)core.stowed=!drawn;
        const auto project=[&](unsigned mask){return core.project(mask,input.x,input.z,freezeNext);};
        const auto show=[&](const Suggestion& a,unsigned mask,const wchar_t* pad,const wchar_t* key){
            if(!a.execute&&!a.pre)return;
            if(a.boost)return;
            auto label=a.nativeDodge?L"翻滚":moveName(a.clip,a.variant);
            const bool special=a.clip==213||a.clip==292||a.clip==295;
            auto row=a;
            const bool queued=mask&&core.queuedKeys()==mask;
            if(queued)row.retap=false;
            add(label,pad,key,queued?0xf7e4a6:a.variant==BlueIai?blue:special?gold:white,mask,row);
        };
        const auto key=[&](unsigned mask,const wchar_t* pad,const wchar_t* keyboard){
            show(project(mask),mask,pad,keyboard);
        };
        if(v.clip==233||v.clip==234){
            auto slice=project(Y),trigger=project(RT);
            auto same=[](Suggestion a,Suggestion b){
                return a.clip==b.clip&&a.variant==b.variant&&a.pre==b.pre&&a.retap==b.retap;
            };
            if(same(slice,trigger)&&slice.clip==235)show(slice,Y|RT,L"Y / RT",L"L / '");
            else if(slice.clip==235&&trigger.clip==235&&slice.pre==trigger.pre&&slice.retap!=trigger.retap){
                if(trigger.retap)show(slice,Y|RT,L"Y / 再按 RT",L"L / 再按 '");
                else show(trigger,Y|RT,L"RT / 再按 Y",L"' / 再按 L");
            }else{
                if(slice.clip==235)show(slice,Y,L"Y",L"L");
                if(trigger.clip==235)show(trigger,RT,L"RT",L"'");
            }
            auto x=project(X),rb=project(RB),a=project(A);
            if(same(x,rb)&&same(x,a)&&x.variant==AirSheathe)show(x,X|RB|A,L"X / RB / A",L"X / R / ;");
            else{
                if(x.variant==AirSheathe)show(x,X,L"X",L"X");
                if(rb.variant==AirSheathe)show(rb,RB,L"RB",L"R");
                if(a.variant==AirSheathe)show(a,A,L"A",L";");
            }
            return;
        }
        if((!v.clip&&!drawn)||((v.clip==2||v.clip==3||v.clip==295||v.clip==213||v.clip==292)&&v.frame>=weaponOffFrame(v.clip))){
            key(Y,L"Y",L"L");key(RT,L"RT",L"'");
            return;
        }
        if(v.focus)key(LT|RB,L"LT+RB",L"V+R");
        const bool charging=(v.clip>=275&&v.clip<=279)||v.clip==281||v.clip==283;
        if(charging){
            show(core.releaseCharge(input.x,input.z),0,L"松开 RT",L"松开 '");
        }else{
            key(Y,L"Y",L"L");key(B,L"B",L"P");key(RT,L"RT",L"'");
            show(core.holdCharge(input.x,input.z),holdBit|RT,L"按住 RT",L"按住 '");
        }
        key(RT|B,L"RT+B",L"'+P");
        key(RT|A,L"RT+A",L"'+;");
        key(RT|Y,L"RT+Y",L"'+L");
        if(!charging)key(Y|B,L"Y+B",L"L+P");
        if(!charging){
            // A is a native interaction, not a roll, next to a pickup or shrine.
            if(!interaction||input.x*input.x+input.z*input.z>.04f||v.focus)key(A,L"A",L";");
            key(X,L"X",L"X");
        }

    }
};
}
