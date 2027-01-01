#pragma once
#include "controls.h"
#include "stride.h"
#include "vault.h"
#include "release.h"
#include "breaks.h"
#include "zanshin.h"
#include "combat/stock.h"
#include "motion/visibility.hpp"
#include "motion/facing.hpp"
#include "hostcombat/player.hpp"
#include "hostcombat/blend.hpp"
#include "hostcombat/boss_recoil.hpp"
namespace engine {
inline constexpr float bladeLength=256.9f;
inline constexpr float bladeRadius=20.f;
struct Pose {
    int clip=-1,frame=0,epoch=0;
    float yaw=0,height=0;
    Vec3 delta{};
};
struct Hunter {
    Library bank{};
    Controls controls{};
    kls::Combat core{},history[3]{};
    kls::HitStop stop{};
    Pose samples[4]{};
    kls::Input commands[4]{};
    int count=0;
    kls::Combat& at(int i){return i==count-1?core:history[i];}
    Battle battle{};
    Release release{};
    WoundScale wounds{};
    Address actor=0,scene=0,bindModel=0,bindUnit=0;
    float reference=0,heading=0;
    int turnAge=0;
    bool primary=false,rotating=false;
    int native=-1;
    bool drawn=false,enabled=false,paused=false,ran=false,frozen=false;
    Pose pose{},before{};
    Vault vault{};
#ifdef KLS_QA
    unsigned lastTicket=0;
#endif
    Motion* bound=nullptr;
    kls::Input input{};
    PlayerState host{};
    int scarCount() const {
        // One live flag per native three-byte record. A lost part can erase
        // several records without a discharge, so never infer this from hits.
        if(!actor || host.actor!=actor)return 0;
        int n=0;
        for(int j=0;j<100;++j)n+=read<unsigned char>(actor+0x1990+3*j)!=0;
        return n;
    }
    BlendClock blend{},nativeBlend{};
    BlendStep mix{};
    bool wake=false,wasDown=false,riseOwner=false,menu=false;
    bool rollActive=false;
    int rollLimit=-1,rollAge=-1,rollPending=0;
    void rollRequested(int frames){
        controls.allowRoll=true;
        rollLimit=frames;rollPending=4;
    }
    void observeRoll(){
        if(host.nativeRoll&&(rollPending||rollActive)){
            const bool first=!rollActive;
            if(first)rollAge=0;
            else if(host.hitstop<=0&&!paused)rollAge+=2;
            rollActive=true;rollPending=0;
#ifdef KLS_QA
            if(first)api->log("ROLL start m%d limit%d F%.1f",host.motion,rollLimit,host.frame);
#endif
        }else if(!paused){
            if(rollActive||host.hitstun||(rollPending&&!--rollPending)){
                rollPending=0;rollAge=rollLimit=-1;
            }
            rollActive=false;
        }
    }
    static void advance(kls::Combat& c,kls::Input cmd){
        c.step(cmd);
        // Dodge invulnerability belongs to the actual native roll, never a
        // pending input which could be interrupted or refused for stamina.
        if(c.view().dodge)c.rejectDodge();
    }
    Stride stride{};
    RollHeading rollHeading{};
    ki_motion::TurnSelector sheathTurn{};
    ki_motion::TurnExit turnExit{};
    static bool turning(int id){return id==247||id==248;}
    int poseTicks()const{
        int dt=(frozen||paused||!ran)?0:count;
        while(dt>0&&(samples[count-dt].epoch!=pose.epoch||
              (pose.clip==250&&turning(samples[count-dt].clip))))--dt;
        return dt;
    }
    void settleTurn(){
        if(pose.clip!=250||!bound){turnExit.reset();return;}
        const int dt=poseTicks();
        const bool entering=turning(before.clip);
        if(entering)turnExit.start(before.clip,before.frame,pose.frame-std::max(0,dt-1));
        if(!turnExit.active())return;
        const int elapsed=(entering?0:blend.elapsed())+dt;
        pose.height+=turnExit.height(elapsed);
        if(elapsed>=ki_motion::TurnExit::duration)turnExit.reset();
    }
    bool weaponWalk=true;
    bool original=false,pinActive=false,restoreDraw=false;
    bool seatPose=false,advancedSeat=false;
    // Visual-only replacement for the first 38 ticks of drawn idle.
    // Moving or attacking always cancels it on the same tick.
    int artRecovery=-1;
    kls::stock::Meter meter{};
    ZanshinReturn returning{};
    bool waitingArt=false;
    kls::stock::Join join{};
    kls::stock::Relay relay{};
    int promised=0,until=0;
    tkls::host::recoil::Once woundReact;
    // Weapon OFF is F40, the first movement end key is F60. Keep the action
    // clock (including WpOn 20/50, Dodge 20/50, Move 90) independent from
    // movement ownership. Never add two displacements in the same tick.
    static constexpr int walkHandoff=60;
    float sheathePower=0;
    static bool offWalk(int clip,int frame,bool stowed){
        return clip==3&&frame>=walkHandoff&&stowed;
    }
    void steerSheathe(bool entry){
        float m=std::min(1.f,hypotf(input.x,input.z));
        if(m<.245f)m=0;
        if(entry)sheathePower=m;
        if(m>0){
            float target=wrap(pose.yaw+atan2f(-input.x,input.z));
            pose.yaw=Stride::turnToward(pose.yaw,target,Stride::rad*11.f);
            const float d=std::abs(wrap(target-pose.yaw));
            // Brake through an about-face, so pushing back cannot carry
            // the actor along the old heading for another full step.
            m*=std::clamp(1.f-d*.60f,.05f,1.f);
        }
        sheathePower+=std::clamp(m-sheathePower,-.22f,.15f);
    }
    int handoff=0;
    unsigned lastFrame=0,batches=0;
    Vec3 origin{};
    Blade previous{};
    bool prevValid=false;
    void unbind(Address p){
        blend.reset();mix={};turnExit.reset();
        if(bound&&p&&p==actor&&ownsBoundModel(game,p,bindModel,bindUnit,(Address)&bound->obj)){
            const bool ours=ownsBoundMotion(game,p,(Address)&bound->obj,bindModel,bindUnit);
            if(ours)bound->unbind(p);
            const auto row=detail::motionRow(p,motionId(p));
            const bool stowed=row?(detail::uintAt(row,4)&0x20000000u)!=0:motionId(p)>=480;
            if(ours||hasSwordAttachment(p))visibleSword(p,stowed?4:3,false);
        }
        bound=nullptr;bindModel=bindUnit=0;
    }
    void reset(Address p){
        if(actor)unbind(actor);
        handoff=0;nativeBlend.reset();blend.reset();mix={};bound=nullptr;actor=p;scene=battleScene();
        prevValid=drawn=paused=frozen=ran=enabled=false;
        host={};wake=wasDown=riseOwner=rollActive=menu=false;rollLimit=rollAge=-1;rollPending=0;native=-1;pose=before={};controls.drive=controls.lockMove=controls.allowRoll=false;stride.reset();
        controls.canInteract=controls.interacting=controls.aHeld=false;
        restoreDraw=pinActive=original=controls.original=controls.usedOriginal=controls.originalHeld=false;
        controls.guide=0;controls.menuHeld=0;controls.menuConsumed=controls.topSeen=false;
        controls.returnGuard=controls.focusRB=controls.menuFence=false;controls.clearRoute();controls.nativeFaces=0;controls.link={};controls.cancel={};
        controls.utility=controls.wasUtility=false;sheathePower=0;
        sheathTurn.reset();
        waitingArt=false;artRecovery=-1;seatPose=advancedSeat=false;meter={};returning={};join={};relay={};promised=until=0;vault={};woundReact.reset();wounds={};release.clear();core.reset();stop.reset();count=0;battle.reset();batches=0;
        if(p){
            pose.yaw=read<float>(p+0x34);
            drawn=!playerState(game.base,p).nativeSheathed;
            controls.canRun=!drawn;controls.canUse=true;
            api->log("sword ready actor=%p m%d",p,motionId(p));
        }
    }
    static bool locomotion(int a){return a>=0&&(a<=5||(a>=480&&a<=489));}
    static bool directional(int i){return (i>=275&&i<=278)||(i>=430&&i<=433)||i==202||i==220||i==221||(i>=205&&i<=207)||i==287||i==294||(i>=461&&i<=462)||i==466||(i>=467&&i<=469)||i==473;}
    void reconcile(const kls::View& v,bool nativeSheathed){
        // Keep the seated attachment until the native action acknowledges.
        if(nativeSheathed||v.clip||drawn||controls.utility||controls.allowRoll)handoff=0;
        if(handoff>0&&before.clip>=0){
            --handoff;
            pose.clip=before.clip;pose.frame=before.frame;
            if((pose.clip==213||pose.clip==292)&&bank.get(pose.clip))
                pose.frame=std::min(before.frame+count,int(bank.get(pose.clip)->frames.size())-1);
            controls.lockMove=true;controls.canRun=controls.canUse=false;
        }
    }
    void motionStep(kls::View last,kls::View v){
        if(v.dodge)rollRequested(v.rollFrames);
        if(v.clip<250||v.clip>253||(last.epoch!=v.epoch&&last.clip!=250))seatPose=false;
        constexpr float rad=.017453292519943295f;
        const bool entry=v.epoch!=last.epoch||pose.epoch!=v.epoch;
        const float oldFacing=pose.yaw;
        if(entry){
            if(last.clip&&last.clip!=65&&last.epoch!=v.epoch)pose.yaw=wrap(pose.yaw+bank.at(last.clip,last.frame).angle);
            if(last.clip==253||last.clip==295||v.forceSheathe)drawn=false;
            if(v.clip)drawn=true;
            handoff=(!v.clip&&!drawn&&last.clip&&!v.dodge)?8:0;
            reference=heading=pose.yaw;turnAge=0;primary=!last.clip;rotating=false;
            pose.frame=0;pose.epoch=v.epoch;
#ifdef KLS_QA
            const auto link=core.link();
            if(link.serial&&link.serial!=lastTicket){
                lastTicket=link.serial;
                api->log("LINK %u %d.%d at%d -> %d v%d m%x pre%d frozen%d",link.serial,link.source,link.press,link.dispatch,link.dest,link.variant,link.buttons,link.pre,link.frozen);
            }
#endif
            api->log("action %d.%d -> %d v%d e%d keys=%03x angle=%.2f",last.clip,last.frame,v.clip,v.variant,v.epoch,input.held,pose.yaw);
        }
        if((v.clip==213||v.clip==292||v.clip==2||v.clip==3||v.clip==295)&&
           v.frame>=kls::weaponOffFrame(v.clip))drawn=false;
        const bool rolling=RollHeading::dodge(v.clip)||RollHeading::link(v.clip);
        if(rolling){
            if(entry)rollHeading.begin(bank,v.clip,pose.yaw,v.rollOrigin,v.directionX,v.directionZ);
            pose.yaw=rollHeading.facing(bank,v.clip,v.frame);
        }
        if(entry&&v.clip==230)vault={};
        if(entry&&v.clip==232)vault.start(detail::add(origin,pose.delta));
        if(v.dashFacing)pose.yaw=v.dashYaw;
        if(offWalk(v.clip,v.frame,host.nativeSheathed)){
            pose.clip=-1;pose.frame=0;pose.height=0;return;
        }
        if(v.clip==3)steerSheathe(entry);
        const bool advanceDouble=v.variant==kls::DoubleForward;
        if(entry&&advanceDouble){
            reference=oldFacing;
            heading=wrap(oldFacing+atan2f(-v.directionX,v.directionZ));
        }
        // Commit the requested path at once but pivot into it over the approach.
        // Finish well before the first cut, including an about-face.
        if(advanceDouble){
            const float t=std::clamp((v.activeFrames+1)/10.f,0.f,1.f);
            pose.yaw=wrap(reference+wrap(heading-reference)*t*t*(3.f-2.f*t));
        }
        if(!advanceDouble&&!v.dashFacing&&v.clip>=195&&v.clip!=232&&v.clip!=236&&v.clip!=237&&v.clip!=253&&v.clip!=295){
            const auto t=kls::turn(v.clip,v.frame);
            const bool steer=(v.clip==233||v.clip==234);
            const bool stance=(v.clip==249||v.clip==250||v.clip==279||v.clip==281||v.clip==283);
            const bool focus=v.focus&&v.aimTurn&&v.aimRate>.001f;
            const int limit=primary?t.primaryFrames:t.comboFrames;
            bool first=entry&&!steer&&(v.clip!=235);
            float x=first?v.directionX:input.x,z=first?v.directionZ:input.z;
            if(focus){
                heading=cameraAngle(actor);
            }else if(!directional(v.clip)&&(turnAge<limit||stance||steer||(v.clip==235&&v.frame<=30))){
                if(x*x+z*z>.1225f){
                    float wish=wrap(oldFacing+atan2f(-x,z));
                    const float arc=(stance||primary||v.clip==235)?3.14159265f:t.maxDeg*rad;
                    float delta=wrap(wish-reference);
                    if(!stance||fabs(wrap(wish-pose.yaw))>=(rotating?t.endDeg:t.startDeg)*rad){
                        heading=wrap(reference+std::clamp(delta,-arc,arc));rotating=true;
                    }else{heading=pose.yaw;rotating=false;}
                }else if(stance){rotating=false;heading=pose.yaw;}
            }
            float maxStep=t.speedDeg*(focus?v.aimRate:1.f)*(rad/60.f);
            if((steer&&turnAge>=limit&&!focus)||(v.clip==235&&v.frame>30))heading=pose.yaw;
            // Direction at sheath entry is latched separately from free
            // turning. The windup acquires a new heading at 0.5 seconds.
            if(v.clip==249&&((!entry&&turnAge<30)||v.variant==kls::ReturnBlue)){
                heading=reference;rotating=false;
            }
            pose.yaw=wrap(pose.yaw+std::clamp(wrap(heading-pose.yaw),-maxStep,maxStep));
            ++turnAge;
        }
        if(v.clip){
            const auto a=bank.at(v.clip,v.frame),b=bank.at(v.clip,last.epoch==v.epoch?last.frame:v.frame);
            auto d=detail::sub(a.root,b.root);
            if(v.frame<last.frame&&last.epoch==v.epoch)d={};
            d.y=0;
            pose.height=v.clip==232?a.root.y:v.verticalMeters*100.f;
            d.x*=v.rootScale;d.z*=v.rootScale*v.rootForwardRate;
            if(v.clip==3)d=detail::mul(d,sheathePower);
            const float pathYaw=rolling?rollHeading.basis:pose.yaw;
            auto dest=vault.adjust(v.clip,entry?v.frame:last.frame,v.frame,pathYaw,d);
            const bool ballistic=v.dashFacing||(v.clip>=233&&v.clip<=236)||v.variant==kls::AirSheathe;
            auto extra=rotate({v.lateralDeltaMeters*100,0,v.forwardDeltaMeters*100},advanceDouble?heading:ballistic?oldFacing:pose.yaw);
            pose.delta=detail::add(pose.delta,detail::add(dest,extra));
            pose.clip=v.clip;pose.frame=v.frame;
            // The controller clock survives a walk / stop cycle; the idle
            // clip's own frame zero is already a fully raised weapon.
            if((v.clip==279||v.clip==281)&&v.chargePose<228){
                pose.clip=279;pose.frame=v.chargePose;
            }
            auto pick=sheathTurn.iai(bank,v.clip==250&&rotating&&!seatPose,
                                      wrap(heading-oldFacing),wrap(pose.yaw-oldFacing));
            if(pick.clip){
                pose.clip=pick.clip;pose.frame=pick.frame;
#ifdef KLS_QA
                api->log("IAITURN %d.%d face%.3f root%.3f delta%.3f",pose.clip,pose.frame,
                    pose.yaw,pose.yaw,pick.angle);
#endif
            }
        }else{
            pose.height=0;pose.clip=-1;sheathTurn.reset();
        }
    }
    void begin(Address p){
        if(actor!=p||scene!=battleScene())reset(p);
        bool missedTick=unsigned(api->frame-lastFrame)>1;
        lastFrame=api->frame;
        int a=motionId(p);
#ifdef KLS_QA
        if(a!=native)api->log("native %d -> %d F%.1f",native,a,motionTime(p));
        if(!locomotion(a))api->log("STATE m%d a%d f%.1f sta%.1f",a,read<int>(p+0x60c),motionTime(p),read<float>(ref(p,0x168)+0xc4));
#endif
        const int leaving=native;
        native=a;
        const bool wasMenu=menu;
        const bool officialMenu=menuUp();
        menu=officialMenu||controls.menuKey()||controls.guide;
        paused=officialMenu&&!soloTick(game,p);
        if(menu)controls.suspend();
        before=pose;pose.delta={};origin=read<Vec3>(p+0x20);
        const PlayerState previousHost=host;
        host=playerState(game.base,p);
        observeRoll();
        const bool reacting=host.hitstun||host.down||host.rising;
        if(menu||reacting||host.airborne||missedTick||!host)controls.link={};
        if(reacting){
            // The game's get-up can end in 220/480 even with a drawn sword.
            // A held RB is not a fresh request to stow it after the hit.
            restoreDraw=drawn;
            controls.canUse=false;
            if(controls.rawRB(api->pad.Gamepad))controls.usedOriginal=true;
        }
        // Let the original game finish its prone loop and start getting up.
        // Never advance the wake-up or override a different reaction.
        const bool previousRise=riseOwner&&previousHost.actor==host.actor&&previousHost.motion==host.motion;
        riseOwner=(previousRise&&detail::continuesDrawnRise(host.action,a))||
                  (wasDown&&drawn&&!wake&&detail::startsDrawnRise(previousHost,host));
        enabled=bool(host)&&(locomotion(a)||riseOwner);
        ran=false;count=0;controls.allowRoll=false;
        if(!core.view().clip&&!core.view().pending)
            pose.yaw=stride.active()?stride.facing(bank):read<float>(p+0x34);
        controls.drive=false;
        const bool available=enabled&&!menu&&!core.view().clip&&!core.view().pending&&nativeInteraction(game,p);
#ifdef KLS_QA
        if(available!=controls.canInteract)api->log("INTERACTION ready%d action%d m%d",available,interactionAction(game,p),a);
#endif
        controls.canInteract=available;
        const bool owned=original;
        if(!enabled||reacting||host.nativeSheathed||host.airborne||!drawn||missedTick)
            artRecovery=-1;
        else if(owned&&!menu&&(leaving==200||leaving==221)&&locomotion(a))
            artRecovery=leaving==221?1:0;
        const bool discharge=bool(host)&&!reacting&&!riseOwner&&ZanshinReturn::discharge(host.action,a);
        if(!host.zanshin||reacting||discharge||!host||host.hp<=0)waitingArt=false;
        const bool nativeReturn=(owned||discharge)&&(ZanshinReturn::returning(host.action,a,host.frame)||returning.bridges(host.action,a));
        const auto prior=core.view();
        controls.seat=!reacting&&(nativeReturn||returning.window||prior.clip==249||prior.clip==250);
        controls.queuedRT=kls::stock::triggerLink(join.keys);
        controls.busy=!locomotion(a)&&!controls.prayer;
        controls.airX=prior.clip==233||prior.clip==234||(prior.clip>=90&&prior.clip<=92);
        const int continuation=controls.continuation(api->pad.Gamepad);
        input=controls.sample(p,pose.yaw);
        input.yaw=pose.yaw; // Also available when hitstop records a dodge.
        const auto observed=kls::stock::route(host.action,a);
        const bool broken=menu||paused||missedTick||!host||reacting||host.airborne||
            controls.menuFence||controls.utility||controls.allowRoll;
        if(broken){
            relay={};promised=until=0;
        }else{
            if(promised&&((host.action==promised&&!locomotion(a))||--until<=0||
               (host.nextAction!=0xffff&&host.nextAction!=promised)))promised=0;
            if(!owned&&!prior.clip&&!prior.pending&&!continuation)relay={};
        }
        input.art=!broken&&host.hp>0&&host.action!=205&&host.action!=203&&host.action!=204&&
            host.action!=206&&host.action!=207?(host.shadow?2:host.zanshin?1:0):0;
        controls.observeRun(host.action,a,menu||missedTick||!host||reacting||host.airborne);
        if(!reacting&&(!host||!drawn||(locomotion(a)&&!host.nativeSheathed)||
                controls.originalHeld||controls.sprintPass(api->pad.Gamepad)))
            restoreDraw=false;
        if(reacting||(restoreDraw&&!controls.focus))input.held&=~kls::RB;
        if(menu){input={};controls.interacting=controls.arming=false;}
        input.sheathed=!drawn;
        if(riseOwner&&wasDown)input.naturalRise=(a==70?165:161);
        input.airborne=host.airborne&&!host.hitstun;
        input.landed=host.landedFrom(previousHost);
        input.exhausted=host.exhausted;
        input.stamina=std::max(0.f,host.stamina)*.125f;
        const bool same=previousHost.actor==host.actor&&previousHost.actor;
        const float drop=same?previousHost.floor-host.floor:0.f;
        // Only actual airborne states matter. Uneven terrain is not an
        // instruction to slide or jump. The thrust vault owns its own arc.
        input.groundDrop=std::isfinite(drop)&&std::abs(drop)<260.f?drop*.01f:0.f;
        if(wasMenu!=menu||paused||missedTick)core.sync(input.held);
        // Keep a stock attack (including its recovery) native even after
        // the player releases RB. No replacement motion or second damage.
        original=discharge||(bool(host)&&!reacting&&!riseOwner&&!restoreDraw&&
                 ((!menu&&controls.original)||(owned&&!locomotion(a))));
        if(!broken&&!owned&&original&&!discharge&&continuation&&prior.clip){
            const bool ok=requestContinuation(game.base,host,continuation,
                kls::stock::Continuation::motion(continuation));
            if(ok){promised=continuation;until=4;}
            else original=false;
#ifdef KLS_QA
            api->log("MIXED clip%d.%d a%d m%d f%.1f next%d -> %d accepted%d",prior.clip,prior.frame,
                     host.action,a,host.frame,host.nextAction,continuation,ok);
#endif
        }
        if(promised)original=true;
        if(!broken&&original&&!owned)relay.wild=kls::stock::Relay::cursor(prior.clip);
        if(!broken&&original&&observed.known()&&(observed.move>kls::stock::Move::Y3&&
           observed.move!=kls::stock::Move::Charge))relay.wild=0;
        if(!menu&&!paused)meter.observe(original?observed.move:kls::stock::Move::None,host.frame);
        input.stockPrevious=relay.previous(observed);
        if(owned!=original){
            api->log("BLADE %s m%d a%d",original?"stock":"custom",a,host.action);
            if(!original&&host.actor&&!reacting&&!restoreDraw&&locomotion(a))drawn=!host.nativeSheathed;
        }
        const bool ready=owned&&!original&&enabled&&locomotion(a)&&!host.nativeSheathed&&drawn;
        const bool stopJoin=menu||paused||missedTick||!host||reacting||host.airborne||
            controls.menuFence||controls.utility||controls.returnGuard||controls.original||
            (controls.rawRB(api->pad.Gamepad)&&!controls.focus&&!controls.throughRB(api->pad.Gamepad));
        if(!owned||stopJoin)join.clear(input.held);
        else if(join.committed){
            join.complete(input.held);
            if(ready&&host.hitstop<=0){
                if((join.keys!=kls::A||!host.exhausted)&&!core.view().clip){
                    input.x=join.x;input.z=join.z;input.sheathed=false;
                    input.held=join.keys|(join.aimed?unsigned(kls::LT):0u);
                    input.followStock=join.keys;input.afterHeavy=join.heavy;
                    input.stockPrevious=join.previous;relay.store(join.source);
                    api->log("HANDOFF go %x native%d",join.keys,a);
                }
                join.clear(input.held);
            }else if(++join.polls>4||(!ready&&!original))join.clear(input.held);
        }else{
            const auto r=kls::stock::route(host.action,a);
            join.sample(r,host.frame,input,host.hitstop>0,false);
            if(join.ready(r,host.frame,host.hitstop>0,host.exhausted)){
                join.committed=tkls::host::requestFollow(game.base,host);
                if(join.committed){join.source=r;join.previous=relay.previous(r);}
#ifdef KLS_QA
                api->log("HANDOFF a%d m%d f%.1f button%x accepted%d next%d",host.action,a,host.frame,
                         join.keys,join.committed,host.nextAction);
#endif
            }
        }
        controls.queuedRT=kls::stock::triggerLink(join.keys);
        // Record pre-existing physical Y/RT (even under RB). Holding the
        // release button itself is not a new command for the seated sword.
        auto seatKeys=controls.heldPair(api->pad.Gamepad)&~kls::B;
        if(controls.key(controls.k.x)||(api->pad.Gamepad.wButtons&XINPUT_GAMEPAD_X))seatKeys|=kls::X;
        const unsigned branch=returning.sample(seatKeys,nativeReturn,ready,
            menu||paused||missedTick||!host||host.hitstun||host.down||host.rising||host.airborne||
            controls.utility||controls.menuFence);
        if(returning.window&&(a==203||a==204||a==209||a==210))advancedSeat=a>=209;
        if(returning.window&&!returning.accepted&&ZanshinReturn::seated(host.action,a,host.frame)){
            returning.accepted=tkls::host::requestFollow(game.base,host);
#ifdef KLS_QA
            api->log("SEAT commit a%d m%d f%.1f ok%d",host.action,a,host.frame,returning.accepted);
#endif
        }
#ifdef KLS_QA
        if(returning.window||branch)api->log("SEAT a%d m%d f%.1f input%x queue%x out%x ready%d",host.action,a,host.frame,input.held,returning.request,branch,ready);
#endif
        if(branch&&ready&&core.afterZanshin(branch)){
            seatPose=true;
            input.held=branch;input.sheathed=false;
            // A held trigger from before the return is not a new iai edge.
            if(branch==ZanshinReturn::hold){input.held=seatKeys;core.sync(input.held);}
            controls.seat=true;controls.usedOriginal=controls.rawRB(api->pad.Gamepad);
            api->log("ZANSHIN return %x",branch);
        }
        if(original){
            seatPose=false;
            enabled=false;ran=false;count=0;prevValid=false;
            handoff=0;stop.reset();nativeBlend.reset();stride.reset();sheathTurn.reset();
            if(a!=9&&!host.rising)drawn=!host.nativeSheathed;
            controls.canUse=true;controls.canRun=!drawn;controls.link.clearWindow();
            controls.seat=returning.window;controls.airX=false;
            controls.drive=false;
            controls.lockMove=returning.window&&!menu;
            pose.clip=-1;pose.height=0;pose.yaw=read<float>(p+0x34);
            if(!paused&&host.hitstop<=0){core.hostStep(0,input.art,discharge);core.hostStep(0,input.art,discharge);}
            else core.sync(0);
            unbind(p);return;
        }
#ifdef KLS_QA
        if(same&&enabled&&drawn&&!host.hitstun&&!core.view().clip&&!menu&&!paused&&(controls.key(60)||controls.key(61))){
            auto down=input;down.down=true;
            core.step(down);wasDown=true;
            input.naturalRise=controls.key(60)?161:165;
            api->log("SIMULATED rise %d",input.naturalRise);
        }
        if(input.naturalRise)api->log("RISE id%d native%d action%d owner%d",input.naturalRise,a,host.action,riseOwner);
#endif
        const bool proneTransition=wasDown&&detail::keepsProne(previousHost,host);
        if((host.down||proneTransition)&&!paused){
            stop.reset();
            input.down=true;
            core.step(input);core.step(input);
            ran=true;wasDown=true;
            if(host.down&&!wake&&core.wakeRequested()&&requestWake(game.base,p)){
                wake=true;api->log("wake requested m%d",a);
            }
            controls.lockMove=false;pose.clip=-1;prevValid=false;stride.reset();unbind(p);return;
        }
        if(host.rising&&wasDown&&!riseOwner&&!paused&&wake){
            // Only a requested legacy wake-up can carry the special chord.
            controls.lockMove=false;pose.clip=-1;prevValid=false;stride.reset();unbind(p);return;
        }
        if(!enabled){
            seatPose=false;
            nativeBlend.reset();
            handoff=0;
            // A reaction's sheath flag describes the hit pose, not a
            // decision to put the sword away. Keep the committed attachment
            // through flinch, launch, prone and natural recovery.
            stop.reset();
            controls.canUse=!reacting;
            if(!paused&&host.hitstop<=0){
                core.hostStep(input.held,input.art);core.hostStep(input.held,input.art);
                ran=true;
            }else core.sync(input.held);
            if(!paused)wake=wasDown=false;
            controls.lockMove=false;pose.clip=-1;prevValid=false;stride.reset();unbind(p);return;
        }
        frozen=host.hitstop>0;
        if(paused)return;
        int first=stop.advance(frozen),second=stop.advance(frozen);
        count=first+second;
        if(!first)core.freeze(input);
        if(!count){frozen=true;return;}
        ran=true;
        wake=wasDown=false;
        for(int i=0;i<count;++i){
            const auto last=core.view();
            const float yawBefore=pose.yaw;
            input.positionKnown=true;
            input.positionX=(origin.x+pose.delta.x)*.01f;
            input.positionZ=(origin.z+pose.delta.z)*.01f;
            input.yaw=yawBefore;commands[i]=input;
            core.step(input);
            motionStep(last,core.view());
            if(core.view().dodge)core.rejectDodge();
            samples[i]=pose;
            if(i+1<count){
                input.naturalRise=0;input.followStock=0;
                history[i]=core;
                // Subsequent samples see the same world vector in the new stance.
                auto local=rotate({-input.x,0,input.z},yawBefore-pose.yaw);
                input.x=-local.x;input.z=local.z;
                input.sheathed=!drawn;input.landed=false;
                input.stamina=std::max(0.f,input.stamina-core.view().staminaCost);
                input.exhausted=!(input.stamina>0.f);
                input.stepDown=input.groundDrop=0.f;
            }
        }
        auto v=core.view();
        controls.seat=v.clip==249||v.clip==250;
        controls.airX=v.clip==233||v.clip==234||(v.clip>=90&&v.clip<=92);
        const bool walkingOut=offWalk(v.clip,v.frame,host.nativeSheathed);
        controls.lockMove=(v.clip!=0&&!walkingOut)||v.pending;
        controls.canRun=!v.clip&&!drawn;
        controls.canUse=!v.clip&&!(input.held&kls::LT);
        controls.link.window(core,!menu&&!input.airborne&&!riseOwner&&!controls.utility&&!controls.allowRoll&&!v.focus,
                             host.hitstop>0,host.exhausted);
        controls.link.dest=relay.plan(v.clip);
        if(v.clip||v.pending||v.focus)controls.canInteract=false;
        // Stamina is committed only after the last hit-confirm replay.
        const bool seated=!drawn&&(v.clip==2||v.clip==3||v.clip==295)&&v.frame>=kls::weaponOffFrame(v.clip);
        if((!v.clip||seated)&&!v.pending&&!controls.allowRoll&&!controls.utility&&!(input.held&~(kls::X|kls::RB|kls::LT))&&host.nativeSheathed==drawn){
            if(requestStance(game.base,p,drawn))api->log("stance m%d -> %s",a,drawn?"draw":"sheathe");
        }
        reconcile(v,host.nativeSheathed);
        // Use one displacement owner per poll. In a drawn gait the rig
        // heading can differ by 90 degrees from the world travel tangent.
        // The next RB run, interaction, hit or stock action yields to the host.
        const bool grounded=!menu&&!v.pending&&drawn&&weaponWalk&&!host.airborne&&host.hp>0;
        controls.drive=grounded&&!v.clip&&!controls.allowRoll&&!controls.utility;
        if(!v.clip&&drawn&&!controls.allowRoll&&!controls.utility){
            // If the first substep is still rolling, retain that displacement.
            // Run only the remaining substeps, using their world-space input.
            int firstWalk=count-1;
            while(firstWalk>0&&samples[firstWalk-1].clip<0)--firstWalk;
            const auto& key=commands[firstWalk];
            const float magnitude=weaponWalk?hypotf(key.x,key.z):0.f;
            const float wish=wrap(key.yaw+atan2f(-key.x,key.z));
            const int last=firstWalk?samples[firstWalk-1].clip:before.clip;
            if(v.pending&&last<0)stride.reset();
            if(!v.pending){
                Vec3 gaitStep{};
                stride.update(bank,last,pose.yaw,cameraAngle(actor),wish,magnitude,
                    weaponWalk&&v.focus,count-firstWalk,gaitStep);
                stride.plant.advance(before.clip,before.frame,stride.id,count-firstWalk);
                if(controls.drive)pose.delta=detail::add(pose.delta,gaitStep);
            }else if(!stride.active()){
                stride.heading=pose.yaw;stride.start(0);
            }
            pose.clip=stride.id;pose.frame=stride.frame;pose.yaw=stride.heading;
#ifdef KLS_QA
            if(pose.clip!=last||stride.moving()||pose.clip==34||pose.clip==35)
                api->log("GAIT %d.%d x%.1f z%.1f yaw%.3f face%.3f stick%.2f wish%.2f",
                    pose.clip,pose.frame,origin.x,origin.z,pose.yaw,stride.facing(bank),magnitude,wish);
#endif
        }else stride.reset();
        if(pose.clip!=0||pose.frame>=39||!drawn)artRecovery=-1;
        settleTurn();
        // Top-level mission menu is live in the host. Never let even a
        // buffered step or the tail of an attack translate the player there.
        if(menu)pose.delta={};
        if(stride.active()||(v.clip&&!walkingOut)||detail::length2(pose.delta)>.001f||before.clip>=195||(before.clip>=60&&before.clip<=65)){
            field<Vec3>(p,0x20)=detail::add(origin,pose.delta);
            field<float>(p,0x34)=pose.yaw;
            // The host owns ground contact and wall correction.
        }
    }
    void commitStamina(){
        if(!actor||!enabled||paused||count==0)return;
        float cost=0;
        for(int i=0;i<count;++i){
            auto v=at(i).view();
            cost+=v.staminaCost*8.f+(v.staminaDrain?1.5f:0.f);
        }
        if(cost>0){
            float left=spendStamina(game.base,actor,cost);
#ifdef KLS_QA
            api->log("ENERGY %d.%d cost%.4f left%.2f",pose.clip,pose.frame,cost,left);
#else
            (void)left;
#endif
        }
    }
    void afterPos(Address p){
        if(p!=actor||!enabled)return;
        if(stride.active()||kls::recovery(pose.clip)||pose.clip>=195||(pose.clip>=60&&pose.clip<=65))field<float>(p,0x34)=pose.yaw;
        if(pose.height>0||before.height>0)field<float>(p,0x24)=read<float>(p+0x60)+pose.height;
    }
    void bind(Address p,bool raw=false){
        if(p!=actor)return;
        const int id=motionId(p);
        // The engine acknowledges a requested branch in two steps. On its
        // second step m0 is already bound but the battle clock still belongs
        // to Zanshin. Cover that single presentation tick without consuming
        // an input, advancing a counter or paying the strike again.
        if(!raw&&original&&!paused&&!host.hitstun&&returning.bridges(host.action,native)&&locomotion(id)){
            if(auto* ready=bank.seatedVisual(250,0,advancedSeat);ready&&ready->bind(p,0,0)){
                bound=ready;bindModel=ref(p,0xa0);bindUnit=ref(p,0x168);
                pose.clip=250;pose.frame=0;
                visibleSword(p,4u);
#ifdef KLS_QA
                api->log("SEAT bridge a%d m%d -> %d",host.action,native,id);
#endif
                return;
            }
        }
        if(!raw&&enabled&&pose.clip<0&&!drawn&&id>=480&&id<=489&&!controls.utility&&!controls.allowRoll&&!host.hitstun){
            const auto model=ref(p,0xa0);
            const bool seated=before.clip==2||before.clip==3||before.clip==213||before.clip==292||before.clip==295||before.clip==253;
            const bool exiting=bound&&seated&&model==bindModel&&ref(p,0x168)==bindUnit;
            unbind(p);
            // Keep native locomotion and root motion in charge. Fade only
            // the outgoing local pose into the live host's motion object.
            if(exiting)nativeBlend.start(10);
            if(nativeBlend.active()&&model&&ref(model,0x98)==ref(p,0xd8)&&game.matches(ref(model,0x90),game.type->CMotionBlender)){
                auto b=nativeBlend.next(api->frame,paused?0:count);
                if(b.active()){
                    field<float>(model,0xa8)=b.remaining;
                    field<float>(model,0xac)=b.duration;
                    field<float>(model,0xb0)=b.delta;
                }
            }else nativeBlend.reset();
            return;
        }
        nativeBlend.reset();
        if(!enabled||(!locomotion(id)&&!(riseOwner&&detail::continuesDrawnRise(read<int>(p+0x60c),id)))||pose.clip<0){unbind(p);return;}
        auto clip=raw?bank.get(pose.clip):bank.present(pose.clip);
        if(!clip){unbind(p);return;}
        const auto state=core.view();
        auto* special=!raw&&seatPose?bank.seatedVisual(pose.clip,pose.frame,advancedSeat):nullptr;
        if(!raw&&!special)special=bank.gait.visual(pose.clip);
        const bool settling=!raw&&artRecovery>=0&&pose.clip==0&&pose.frame<39;
        const bool wasSettling=bound==&bank.artReturn[0]||bound==&bank.artReturn[1];
        auto* motion=settling?&bank.artReturn[artRecovery]:special?special:bank.visual(clip,pose.clip,state.charge);
        const int plant=raw?-1:stride.plant.sample(pose.clip,pose.frame);
        const bool landed=bound==&bank.gait.rollRise&&pose.clip==31;
        if(plant>=0)motion=&bank.gait.rollRise;
        const int frame=plant>=0?plant:pose.frame;
        const int prev=plant>=0?frame:pose.clip==before.clip?before.frame:0;
        if(!motion->bind(p,frame,prev)){unbind(p);return;}
        if(raw)blend.reset();
        else if(bound!=motion||pose.clip!=before.clip||pose.epoch!=before.epoch){
            int frames=Stride::transition(before.clip,pose.clip);
            if(pose.clip>=195||kls::recovery(pose.clip)||(pose.clip>=60&&pose.clip<=65)||pose.clip==1||pose.clip==2||pose.clip==3){
                auto plan=kls::transition(std::max(0,before.clip),pose.clip,core.view().variant,before.frame);
                frames=plan.safeFrames;
            }
            if((pose.clip>=430&&pose.clip<=451)||(before.clip>=430&&before.clip<=451&&pose.clip<60))
                frames=Stride::transition(before.clip,pose.clip);
            // The yaw-neutral variant carries the actual actor orientation.
            // An interrupted turn always starts its exit from a known pose.
            if(turning(pose.clip))frames=0;
            if(turning(before.clip)&&pose.clip==250)frames=ki_motion::TurnExit::duration;
            if(pose.clip>=275&&pose.clip<=278&&bound!=motion)frames=8;
            // The short rig-space bridges end on the original sample *before*
            // the first active frame. Never blend them again in wrist space.
            if(seatPose&&pose.clip>=250&&pose.clip<=253)frames=0;
            if(settling||(wasSettling&&pose.clip==0&&before.frame>=36))frames=0;
            if(plant>=0||landed)frames=0;
            // Directional B uses one continuous motion through both slashes.
            blend.start(frames);
        }
        const int dt=raw?0:poseTicks();
        mix=blend.next(api->frame,dt);
        if(mix.active()){
            auto o=ref(p,0xa0);
            field<float>(o,0xa8)=mix.remaining;
            field<float>(o,0xac)=mix.duration;
            field<float>(o,0xb0)=mix.delta;
        }
        bound=motion;bindModel=ref(p,0xa0);bindUnit=ref(p,0x168);
        visibleSword(p,!drawn&&!core.view().clip?4u:ki_motion::mask(pose.clip,pose.frame));
    }
};
} // namespace engine
