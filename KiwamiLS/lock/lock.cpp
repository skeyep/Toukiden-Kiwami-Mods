#include "api.h"
#include "tw60.h"
#include "center.h"
#include "hostcombat/gates.hpp"
#include "vendor/minhook/include/MinHook.h"
#include <intrin.h>
#include <cmath>
namespace ki_lock {
using namespace tkls::host;
namespace {
KlsBridge* api=nullptr;
Image image{};
Recent pinSeen{},previewSeen{};
Center center{};
Address actor=0;
bool owns=false;
unsigned menuPoll=~3u,shiftPoll=~3u;
constexpr unsigned viewTick=0x2ce8e0,command=0x2cfac0,commandSite=0x2cf3d4,toggle=0x2d13d0;
using CameraTick=Address(__fastcall*)(Address);
using CameraCommand=Address(__fastcall*)(Address,Address,Address,Address);
CameraTick tick=nullptr;
CameraCommand heading=nullptr;
using Toggle=void(__fastcall*)(Address);

inline Address local(bool withMenu){
    if(!image||!image.matches(ref(ref(image.at(0x8473d8))),image.type->CBattleMain))return 0;
    const Address allies=ref(image.at(0x798b18));
    if(!image.matches(ref(allies),image.type->CUnitAllyManager))return 0;
    for(unsigned i=0;i<4;++i){
        const auto unit=allies+0x10+i*0x2a20;
        if((read<unsigned>(unit+0x28c8)&0x1f)!=3)continue;
        const auto p=ref(ref(unit,0x90),0xe0);
        const auto vt=ref(p);
        // The nine weapon vtables of the retail TW client. No village,
        // cutscene, ally, spectator or multiplayer actor can own the view.
        constexpr unsigned weapons[]={0x68adf8,0x68b9d8,0x68c5a8,0x68d178,
            0x68e328,0x68ef08,0x68fad8,0x6900c8,0x690c88};
        for(unsigned v:weapons)if(image.matches(vt,v))
            return checkedGate(image,p,withMenu,false,vt)==PlayGate::Ready?p:0;
    }
    return 0;
}
bool valid(Address m,Address p){
    const Address view=ref(image.at(0x799ab0));
    return p&&image.matches(ref(view),0x69d4f0)&&m==view+0x10&&
        image.matches(ref(m,0x290),0x69d3f8)&&ref(m,0x298)==m&&
        ref(m,0x50)==ref(p,0x588)&&ref(m,0x60)==ref(p,0x168)&&
        image.matches(ref(ref(m,0x50)),0x69d4b8);
}
float yaw(Address p){
    const auto c=ref(p,0x588);
    return atan2f(read<float>(c+0x20)-read<float>(c+0x10),
                  read<float>(c+0x28)-read<float>(c+0x18));
}
Mark enemy(Address unit,Address player){
    if(!image.matches(ref(unit),image.type->CUnitEnemy))return {};
    const auto status=ref(unit,0x90),p=ref(status,0xe0),model=ref(p,0xa0);
    const auto area=read<BYTE>(unit+0x16,0xff);
    const auto id=read<unsigned>(p+0x160,~0u);
    if(!image.oni(ref(p))||ref(p,0x168)!=unit||(read<unsigned>(unit+0x54)&0x1009u)!=1||
       !model||id>=58||read<int>(status+0x228)<=0||area==0xff||
       area!=read<BYTE>(ref(player,0x168)+0x16,0xff))return {};
    return {p,unit,status,model,id,area};
}
bool locked(Address m){return (read<unsigned>(m+0xe8)&2)!=0;}
void observePin(Address m){
    const auto pin=enemy(ref(m,0x2b0),actor);
    pinSeen.observe(pin,api->frame);
    api->selected=pin.actor;
}
void closeSelection(){
    owns=false;api->selected=0;
    pinSeen={};previewSeen={};center.stop();
}
// Resolve a saved identity against this frame's battle roster. The native
// one-shot revolves around m+70 (2d0de1); the native target point comes
// from the selected unit (2d159e). Never aim from the hunter's facing.
Aim resolve(Address m,float camera,bool pinned,const Mark& pin,const Mark& preview){
    Aim result{};
    const auto world=ref(image.at(0x798a30)),mgr=ref(world,0x70);
    if(!image.matches(ref(mgr,0x480),image.type->CActUnitLinkList))return {};
    const float x=read<float>(m+0x70,NAN),z=read<float>(m+0x78,NAN);
    for(unsigned slot=0;slot<23;++slot){
        const auto p=ref(mgr,0x100+8*slot);
        if(!p||(pinned&&p!=pin.actor)||!image.oni(ref(p)))continue;
        const auto who=enemy(ref(p,0x168),actor);
        if(who.actor!=p)continue;
        result.consider(who,image.matches(ref(p),image.type->CActUnitBoss),
            read<float>(who.unit+0x20,NAN)-x,read<float>(who.unit+0x28,NAN)-z,
            camera,pinned,pin,preview);
        if(result.source>=Source::Preview)break;
    }
    return result;
}
// 0x10 starts the engine's recenter. A live lock bit instead cancels that
// recenter (2d0daa), and can also consume a stick turn as a target change.
// Keep freeView active and replace only the requested angle while the native
// one-shot is running. Pitch, distance, obstacles and movement stay native.
Address __fastcall aim(Address m,Address eye,Address look,Address flags){
    const Address origin=(Address)_ReturnAddress();
    auto& pad=api->route;
    if(origin!=image.at(commandSite)||!flags||!valid(m,actor))return heading(m,eye,look,flags);
    WORD request=read<WORD>(flags);
    pad.expire(api->frame);
    const bool resume=api->frame-menuPoll<=2;
    if(api->keyboard[42]&128)shiftPoll=api->frame;
    if(owns)request&=~WORD(0x1020);
    if(resume||pad.blocked||(api->connected&&api->frame-shiftPoll>2))
        request&=~WORD(0x1030);
    const bool blocked=resume||pad.blocked||pad.skill||locked(m)||
        read<BYTE>(m+0x364)||read<BYTE>(m+0x365);
    const bool manual=pad.pendingCenter&&!blocked&&actor==local(false);
    const bool tap=manual||((request&0x10)&&!blocked);
    const float prior=tap||center.mark?yaw(actor):0.f;
    const auto pinned=pinSeen.get(api->frame,4);
    Aim goal{};
    if(tap){
        // Resolve before issuing the reset; heading() always seeds its goal
        // with the player's forward vector, even if the pin disappeared.
        const auto temp=previewSeen.get(api->frame,Pad::hold+1);
        if(manual||owns||temp)goal=resolve(m,prior,owns,pinned,temp);
        if(manual)request=WORD((request&~0x103f)|0x10);
        // Never turn to the player's front during a transient pin loss.
        // The original tap may still be consumed next frame if the pin returns.
        if(owns&&!goal)request&=~WORD(0x10);
    }
    const auto result=heading(m,eye,look,(Address)&request);
    const bool native=read<BYTE>(m+0x261)!=0;
    if(tap&&(request&0x10)&&native){
        if(manual)pad.pendingCenter=false;
        if(goal)*reinterpret_cast<float*>(m+0xc4)=goal.yaw;
        center.begin(goal,api->frame);
#ifdef KLS_QA
        api->log("CAM center target%u pin%d yaw%.4f goal%.4f stick%d source%u",
            goal.target.id,owns,prior,read<float>(m+0xc4),Pad::moving(api->pad.Gamepad),unsigned(goal.source));
        const auto unit=goal.target.unit;
        api->log("CAM geometry target%u source%u u20 %.4f %.4f %.4f m70 %.4f %.4f %.4f",
            goal.target.id,unsigned(goal.source),
            read<float>(unit+0x20,NAN),read<float>(unit+0x24,NAN),read<float>(unit+0x28,NAN),
            read<float>(m+0x70,NAN),read<float>(m+0x74,NAN),read<float>(m+0x78,NAN));
#endif
    }else if(center.mark&&center.check(api->frame,native,blocked||(request&0xf)||
                    (owns&&!(pinned==center.mark))||actor!=local(false))){
        const auto live=resolve(m,prior,true,center.mark,{});
        if(center.adjust(live,api->frame)){
            *reinterpret_cast<float*>(m+0xc4)=center.yaw;
#ifdef KLS_QA
            api->log("CAM ease target%u dt%u yaw%.4f goal%.4f live%.4f",
                center.mark.id,api->frame-center.start,prior,center.yaw,live.yaw);
#endif
        }
    }
    return result;
}
// The host owns lock acquisition, feedback, marker placement, status
// updates, death and cancellation. The following bit is hidden only while
// this camera's view is integrated. It is restored before HUD/actor updates.
Address freeView(Address m){
    volatile unsigned* mode=reinterpret_cast<volatile unsigned*>(m+0xe8);
    const auto original=*mode;
    Address result=0;
    __try {
        *mode=original&~2u;
        result=tick(m);
    } __finally {
        *mode=*mode|(original&2u);
    }
    return result;
}
Address __fastcall updateView(Address m){
    auto& pad=api->route;
    if(!actor||!valid(m,actor)||local(true)!=actor)return tick(m);
    pad.expire(api->frame);
    if(owns&&!locked(m))closeSelection();
    const bool toggleNow=pad.pendingLock;
    if(toggleNow){
        pad.pendingLock=false;
        if(actor==local(false)&&!(read<unsigned>(m+0xe8)&0x1f8)&&
           !read<BYTE>(m+0x364)&&!read<BYTE>(m+0x365)){
            reinterpret_cast<Toggle>(image.at(toggle))(m);
            closeSelection();
            owns=locked(m);
            if(owns)observePin(m);
#ifdef KLS_QA
            api->log("CAM apply id%u on%d wait%u yaw%.4f",api->selected?read<unsigned>(api->selected+0x160):0,
                owns,api->frame-pad.when,yaw(actor));
#endif
        }
    }
    if(!owns||!locked(m))return tick(m);
    observePin(m);
    return freeView(m);
}
} // namespace
// R26 brackets only its extra presentation with this byte. Both fields
// belong to the exact, previously verified module, never to the game.
// No parity assumption: R26 may skip an extra draw or drop back to stock.
bool intermediate(IDXGISwapChain* chain){
    const auto mod=image.renderR26;
    return mod&&chain&&read<unsigned char>(mod+0x333fe8)==1&&
           ref(mod,0x89d7e8)==reinterpret_cast<Address>(chain);
}
bool start(KlsBridge& link){
    verifiedPresentationModule=verifiedR26();
    image=identify(link.base);api=&link;
    if(image.renderR26)link.log("KiwamiLock TW60 R26 frame adapter ready");
    if(!image||image.type->timestamp!=0x5608987e||image.type->image_size!=0x922000||
       read<std::uint64_t>(image.at(viewTick))!=0x83485708245c8948ull||
       read<unsigned>(image.at(toggle))!=0x58ec8348u||
       read<unsigned>(image.at(command))!=0x53c48b48u||
       read<unsigned>(image.at(commandSite-4))!=unsigned(command-commandSite)||
       read<unsigned>(image.at(0x2cfdc4))!=0x482007f6u){
        link.log("KiwamiLock unsupported view layout");return false;
    }
    if(MH_Initialize()!=MH_OK)return false;
    if(MH_CreateHook((void*)image.at(viewTick),(void*)updateView,(void**)&tick)!=MH_OK||
       MH_CreateHook((void*)image.at(command),(void*)aim,(void**)&heading)!=MH_OK||
       MH_EnableHook(MH_ALL_HOOKS)!=MH_OK){
        MH_Uninitialize();link.log("KiwamiLock camera not ready");return false;
    }
    link.log("KiwamiLock 1.0.3 ready");return true;
}
void input(KlsBridge& link,XINPUT_STATE* out){
    auto& route=link.route;
    const auto& g=link.pad.Gamepad;
    const auto p=local(false);
    bool enabled=p&&link.connected&&!(g.wButtons&XINPUT_GAMEPAD_START)&&!(link.keyboard[15]&128);
    if((!p&&actor)||(g.wButtons&XINPUT_GAMEPAD_START)||(link.keyboard[15]&128))menuPoll=link.frame;
    if(!enabled||p!=actor){
        route.clear(g.wButtons);center.stop();previewSeen={};
        if(p&&p!=actor){actor=p;closeSelection();}
    }
    if(enabled){
        // LT already down allows an LB tap in focus. LB+LT together still
        // belongs to the game's order menu, exactly as in Controls::filter.
        route.update(g,link.frame,link.swordFocus);
        if(!owns&&link.temporary){
            const auto preview=enemy(ref(link.temporary,0x168),actor);
            if(preview.actor==link.temporary)previewSeen.observe(preview,link.frame);
        }
        // Both Kiwami and the sword derive travel from the live camera.
        // Recentring must never rotate the stick back into an older basis.
        out->Gamepad=g;
#ifdef KLS_QA
        static unsigned lastRequest=~0u;
        if((route.pendingLock||route.pendingCenter)&&lastRequest!=link.frame){
            lastRequest=link.frame;
            link.log("CAM request toggle%d tap%d raw%04x",route.pendingLock,route.pendingCenter,g.wButtons);
        }
#endif
    }
    link.swordPad=false;
    if(link.connected&&link.onStick)link.onStick(&link,out);
    if(enabled&&!link.swordPad)route.standalone(out->Gamepad,link.frame);
}
void present(KlsBridge& link){
    if(!link.lockReady)return;
    const auto p=local(true);
    if(p!=actor){
        actor=p;closeSelection();
        link.route.clear(link.pad.Gamepad.wButtons);
    }
    if(!p)return;
    const auto m=ref(image.at(0x799ab0))+0x10;
    if(!valid(m,p))closeSelection();
    else if(owns&&!locked(m))closeSelection();
    else if(owns)observePin(m);
#ifdef KLS_QA
    if(owns||link.route.lb||link.route.r3||link.route.skill||link.route.pendingLock||
       (center.start&&link.frame-center.start<=12)||
       (link.pad.Gamepad.wButtons&XINPUT_GAMEPAD_RIGHT_SHOULDER)){
        link.log("LOCK pin%d id%u skill%d walk%d yaw%.4f body%.4f mode%x active%d",
            owns,link.selected?read<unsigned>(link.selected+0x160):0,link.route.skill,
            Pad::moving(link.pad.Gamepad),yaw(p),read<float>(p+0x34),read<unsigned>(m+0xe8),read<BYTE>(m+0x2a0));
    }
#endif
}
} // namespace ki_lock
