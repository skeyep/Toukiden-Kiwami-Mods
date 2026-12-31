#pragma once
#include "controls.h"
#include "stride.h"
#include "vault.h"
#include "release.h"
#include "motion/visibility.hpp"
#include "motion/facing.hpp"
#include "hostcombat/player.hpp"
#include "hostcombat/blend.hpp"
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
    BlendClock blend{};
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
        blend.reset();mix={};bound=nullptr;actor=p;scene=battleScene();
        prevValid=drawn=paused=frozen=ran=enabled=false;
        host={};wake=wasDown=riseOwner=rollActive=menu=false;rollLimit=rollAge=-1;rollPending=0;native=-1;pose=before={};controls.drive=controls.lockMove=controls.allowRoll=false;stride.reset();
        controls.canInteract=controls.interacting=controls.aHeld=false;
        sheathTurn.reset();
        vault={};release.clear();core.reset();stop.reset();count=0;battle.reset();batches=0;
        if(p){
            pose.yaw=read<float>(p+0x34);
            drawn=!playerState(game.base,p).nativeSheathed;
            api->log("sword ready actor=%p m%d",p,motionId(p));
        }
    }
    static bool locomotion(int a){return a>=0&&(a<=5||(a>=480&&a<=489));}
    static bool directional(int i){return (i>=275&&i<=278)||(i>=430&&i<=433)||i==202||i==220||i==221||(i>=205&&i<=207)||i==287||i==294||(i>=461&&i<=462);}
    void motionStep(kls::View last,kls::View v){
        if(v.dodge)rollRequested(v.rollFrames);
        constexpr float rad=.017453292519943295f;
        const bool entry=v.epoch!=last.epoch||pose.epoch!=v.epoch;
        const float oldFacing=pose.yaw;
        if(entry){
            if(last.clip&&last.epoch!=v.epoch)pose.yaw=wrap(pose.yaw+bank.at(last.clip,last.frame).angle);
            if(last.clip==253||last.clip==295||v.forceSheathe)drawn=false;
            if(v.clip)drawn=true;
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
        if(entry&&v.clip==230)vault={};
        if(entry&&v.clip==232)vault.start(detail::add(origin,pose.delta));
        if(v.dashFacing)pose.yaw=v.dashYaw;
        const bool advanceDouble=v.variant==kls::DoubleForward;
        if(entry&&advanceDouble){
            heading=reference=pose.yaw=wrap(oldFacing+atan2f(-v.directionX,v.directionZ));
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
            if(v.clip==249&&!entry&&turnAge<30&&v.variant!=kls::ReturnBlue){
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
            auto dest=vault.adjust(v.clip,entry?v.frame:last.frame,v.frame,pose.yaw,d);
            const bool ballistic=v.dashFacing||(v.clip>=233&&v.clip<=236)||v.variant==kls::AirSheathe;
            auto extra=rotate({v.lateralDeltaMeters*100,0,v.forwardDeltaMeters*100},ballistic?oldFacing:pose.yaw);
            pose.delta=detail::add(pose.delta,detail::add(dest,extra));
            pose.clip=v.clip;pose.frame=v.frame;
            auto pick=sheathTurn.iai(bank,v.clip==250&&rotating,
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
        native=a;
        const bool wasMenu=menu;
        menu=menuUp();
        paused=menu&&!soloTick(game,p);
        before=pose;pose.delta={};origin=read<Vec3>(p+0x20);
        const PlayerState previousHost=host;
        host=playerState(game.base,p);
        observeRoll();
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
        input=controls.sample(p,pose.yaw);
        if(menu){input={};controls.interacting=controls.arming=false;}
        input.sheathed=!drawn;
        if(riseOwner&&wasDown)input.naturalRise=(a==70?165:161);
        input.airborne=host.airborne&&!host.hitstun;
        input.landed=host.landedFrom(previousHost);
        input.exhausted=host.exhausted;
        const bool same=previousHost.actor==host.actor&&previousHost.actor;
        const float drop=same?previousHost.floor-host.floor:0.f;
        // Only actual airborne states matter. Uneven terrain is not an
        // instruction to slide or jump. The thrust vault owns its own arc.
        input.groundDrop=std::isfinite(drop)&&std::abs(drop)<260.f?drop*.01f:0.f;
        if(wasMenu!=menu||paused||missedTick)core.sync(input.held);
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
            stop.reset();
            controls.canUse=!host.hitstun;
            if(!paused&&host.hitstop<=0){
                core.hostStep(input.held);core.hostStep(input.held);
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
                input.naturalRise=0;
                history[i]=core;
                // Subsequent samples see the same world vector in the new stance.
                auto local=rotate({-input.x,0,input.z},yawBefore-pose.yaw);
                input.x=-local.x;input.z=local.z;
                input.sheathed=!drawn;input.landed=false;
                input.stepDown=input.groundDrop=0.f;
            }
        }
        auto v=core.view();
        controls.lockMove=v.clip!=0||v.pending;
        controls.canRun=!v.clip&&!drawn;
        controls.canUse=!v.clip&&!(input.held&kls::LT);
        if(v.clip||v.pending||v.focus)controls.canInteract=false;
        // Stamina is committed only after the last hit-confirm replay.
        if(!v.clip&&!v.pending&&!controls.allowRoll&&!controls.utility&&!(input.held&~(kls::X|kls::RB|kls::LT))&&host.nativeSheathed==drawn){
            if(requestStance(game.base,p,drawn))api->log("stance m%d -> %s",a,drawn?"draw":"sheathe");
        }
        controls.drive=drawn&&weaponWalk&&!controls.allowRoll&&!controls.utility;
        if(!v.clip&&drawn&&!controls.allowRoll&&!controls.utility){
            const auto& key=commands[0];
            const float magnitude=weaponWalk?hypotf(key.x,key.z):0.f;
            const float wish=wrap(key.yaw+atan2f(-key.x,key.z));
            const int last=before.clip;
            if(v.pending&&last<0)stride.reset();
            if(!v.pending){
                stride.update(bank,last,pose.yaw,cameraAngle(actor),wish,magnitude,
                    weaponWalk&&v.focus,count,pose.delta);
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
        settleTurn();
        if(stride.active()||v.clip||detail::length2(pose.delta)>.001f||before.clip>=195||(before.clip>=60&&before.clip<=65)){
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
        if(!enabled||(!locomotion(motionId(p))&&!(riseOwner&&detail::continuesDrawnRise(read<int>(p+0x60c),motionId(p))))||pose.clip<0){unbind(p);return;}
        auto clip=raw?bank.get(pose.clip):bank.present(pose.clip);
        if(!clip){unbind(p);return;}
        const int prev=pose.clip==before.clip?before.frame:0;
        if(!clip->motion.bind(p,pose.frame,prev)){unbind(p);return;}
        if(raw)blend.reset();
        else if(!bound||pose.clip!=before.clip||pose.epoch!=before.epoch){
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
        bound=&clip->motion;bindModel=ref(p,0xa0);bindUnit=ref(p,0x168);
        visibleSword(p,ki_motion::mask(pose.clip,pose.frame));
    }
};
} // namespace engine
