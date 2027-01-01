#include "guide.h"
#include "hostcombat/roll.hpp"
#include "motion/weapon.hpp"
#include <intrin.h>
#include "guide/lesson.hpp"
#include "guide/pages.hpp"
#include "config.h"
#include "counter.h"
#include "targeting.h"
#include "hostcombat/aggro.hpp"
#include "hostcombat/eye_rim.hpp"
#include "sound.h"
#include "grip.h"
#ifdef KLS_QA
#include "qa/poses.h"
#include "qa/recorder.hpp"

static lab::Audit audit;
#endif
#include "vendor/minhook/include/MinHook.h"
#include "lock/tw60.h"
using namespace engine;
static VSlot rollSlot,stepSlot,posSlot,weaponSlot,regenA,regenB,emptyArt;
static Hunter h;
#ifdef KLS_QA
// Read the game's own part callback. Marks are three-byte
// (enabled, monster id, part pool) records, not a parallel damage counter.
static VSlot scarTrace;
static int partScars(Address p,unsigned target,unsigned pool){
    int n=0;
    for(int k=0;k<100;++k){
        const auto q=p+0x1990+3*k;
        n+=detail::byteAt(q,0)!=0&&detail::byteAt(q,1)==target&&detail::byteAt(q,2)==pool;
    }
    return n;
}
static void partChange(Address p,Address enemy,unsigned descriptor){
    const auto native=scarTrace.orig<void(*)(Address,Address,unsigned)>();
    if(!p||!enemy||p!=h.actor||!h.host.zanshin){native(p,enemy,descriptor);return;}
    const auto data=ref(ref(enemy,0x168),0x68),parts=ref(data,0x30);
    if(!parts||!detail::byteAt(data,8)){native(p,enemy,descriptor);return;}
    const auto pool=detail::byteAt(parts,42*(descriptor&255)+7);
    const auto id=detail::byteAt(enemy,0x160);
    const int before=partScars(p,id,pool);
    native(p,enemy,descriptor);
    api->log("PARTSCAR art%d m%d c%d.%d foe%u pool%u marks%d>%d",
        detail::byteAt(p,0x630),h.native,h.core.view().clip,h.core.view().frame,id,pool,before,partScars(p,id,pool));
}
#endif
static CounterPath counterTrace;
static Library otherGrip;
static GripFit grip;
static bool usingLong=false;
static ki_audio::Score sound;
static ink::Display fx;
static Settings config;
static ink::Guide guide;
static Camera camera;
static Sight sight;
static ki_guide::Pages pages;
static Address (*nativeTexture)(Address,unsigned,Address,unsigned);
static Address texture(Address data,unsigned size,Address extra,unsigned mode){
    if(!h.controls.disabled){
        auto use=pages.select(game,data,size);
        if(use!=data)api->log("LESSON page %d",read<int>(game.at(0x746ff0)));
        data=use;
    }
    return nativeTexture(data,size,extra,mode);
}
namespace gaze=tkls::eye;
namespace threat=tkls::host::aggro;
static gaze::RimTick nativeRim;
static threat::Score nativeScore;
static bool showParts(){
    return h.actor&&!h.menu&&!h.paused&&h.controls.focus&&!h.controls.disabled&&h.actor==localPlayer();
}
static void partRim(Address rim,float dt,bool manual){
    const bool show=gaze::eyeForRim(game,h.actor,rim,manual,showParts());
    nativeRim(rim,dt,show);
#ifdef KLS_QA
    if(show){
        const auto post=ref(game.at(0x799b80));
        api->log("EYE rim manual%d held%d post%u/%.2f slot%u mask%08x sta%.1f",manual,
           h.controls.focus,read<unsigned>(post+0x188),read<float>(post+0x180),read<unsigned>(post+0x1ac),
           read<unsigned>(ref(game.at(0x798ad8))),h.host.stamina);
    }
#endif
}
static int threatScore(Address foe,int slot,unsigned char raw){
    const auto caller=(Address)_ReturnAddress();
    const int base=nativeScore(foe,slot,raw);
    if(!h.actor||h.controls.disabled||h.paused||config.aggro<=1.f)return base;
    const auto score=threat::adjust(game,caller,h.actor,foe,slot,raw,base,config.aggro);
#ifdef KLS_QA
    if((caller==game.at(threat::scoreCompare)||caller==game.at(threat::scoreRemember))&&read<unsigned>(foe+8)>=98u&&base>=0)
        api->log("AGGRO foe%u slot%d %d->%d best%d",read<unsigned>(foe+8),slot,base,score,caller==game.at(threat::scoreRemember));
#endif
    return score;
}
static Address (*nativeCamera)(Address);
static void (*nativeLesson)(Address);
static Address refreshCamera(Address cam){
#ifdef KLS_QA
    if(h.actor&&h.controls.key(64))api->log("lens %p active=%p type=%p",cam,ref(h.actor,0x588),ref(cam)-game.base);
#endif
    camera.update(cam,h);
    return nativeCamera(cam);
}
static void lesson(Address s){
    if(!h.controls.disabled&&ki_guide::suppress(game,s,localPlayer()!=0)){
        guide.lesson=ki_guide::currentRow(game,s);guide.seen=api->frame;return;
    }
    nativeLesson(s);
}
// The native drain at 8a970 sets status+38 bit 5 at zero stamina.
// The same bit starts the burst AND clears the scars if the burst is
// vetoed. Hold this one request at its source until the legal link.
// Never skip the drain, cancel an ordinary RB+B, or change other actors.
static void updateArt(Address p){
    emptyArt.orig<void(*)(Address)>()(p);
    if(!p||h.actor!=p||h.controls.disabled||h.original||!h.enabled||!h.host||
       !h.host.zanshin||h.host.hp<=0||h.host.hitstun||h.host.down||h.host.rising||
       !(read<unsigned char>(p+0x608)&0x20)||p!=localPlayer())return;
    const auto unit=ref(p,0x168);
    if(!unit||!(read<float>(unit+0xc4,1.f)<=0.f))return;
    const bool defer=!h.core.dischargeReady()||h.paused||h.host.hitstop>0;
#ifdef KLS_QA
    if(!h.waitingArt||!defer)api->log("EMPTYART wait%d clip%d.%d a%d m%d",defer,
        h.core.view().clip,h.core.view().frame,h.host.action,h.native);
#endif
    h.waitingArt=defer;
    if(defer)field<unsigned char>(p,0x608)&=0xdf;
}
static bool draining(Address p){
    return p==h.actor&&!h.paused&&h.core.view().staminaLocked&&localPlayer()==p;
}
static float regen1(Address p){return draining(p)?0.f:regenA.orig<float(*)(Address)>()(p);}
static float regen2(Address p){return draining(p)?0.f:regenB.orig<float(*)(Address)>()(p);}
static int lastFlash=0;
static void (*nativeBatch)(Address);
static void (*nativeReaction)(Address);
static void (*nativeImpact)(Address);
// A battle query is made once per native frame. In the same way as the
// counter path, cover a boundary that lands on the first of two logic samples.
static bool resolving=false;
static kls::View protection(){
    auto v=h.core.view();
    if(resolving)for(int i=0;i+1<h.count;++i){
        auto q=h.at(i).view();
        v.superArmor|=q.superArmor;
        v.fullArmor|=q.fullArmor;
        v.armor|=q.armor;
        v.damageTakenRate=std::min(v.damageTakenRate,q.damageTakenRate);
    }
    return v;
}
// Valid only across the game's native attack dispatch. Delayed KLS
// damage and attacks from allies cannot feed the native sword's meter.
static bool stockDispatch=false;
struct NativeDamage {
    Address status=0,table=0,enemy=0,unit=0;
    unsigned pools=0;
    int hp=-1;
    unsigned short before[24];
    bool begin(Address ctx){
        if(!stockDispatch||!h.actor||ref(ctx)!=ref(h.actor,0x168))return false;
        const auto ev=ref(ctx,0x70);
        if(!ev||ev+0x88!=ctx||read<unsigned>(ev,~0u)||ref(ev,8)!=h.actor||
           !ref(ev,0x28)||ref(ev,0x28)!=ref(ctx,0x10))return false;
        unit=ref(ctx,8);
        if(!game.matches(ref(unit),game.type->CUnitEnemy))return false;
        status=ref(unit,0x90);enemy=ref(status,0xe0);
        if(!status||!game.oni(ref(enemy))||ref(enemy,0x168)!=unit||ref(ev,0x10)!=enemy)return false;
        hp=read<int>(status+0x228,-1);
        if(hp<=0)return false;
        table=ref(status,0x238);
        pools=table?std::min(24u,detail::uintAt(status,0x22c)):0;
        for(unsigned i=0;i<pools;++i)before[i]=detail::wordAt(table,2*i);
        return true;
    }
    bool reduced() const{
        if(ref(unit,0x90)!=status||ref(status,0xe0)!=enemy)return false;
        const int after=read<int>(status+0x228,-1);
        if(after>=0&&after<hp)return true;
        if(!pools||ref(status,0x238)!=table||detail::uintAt(status,0x22c)<pools)return false;
        for(unsigned i=0;i<pools;++i)if(detail::wordAt(table,2*i)<before[i])return true;
        return false;
    }
};
static void impact(Address ctx){
    NativeDamage sample;
    const bool valid=sample.begin(ctx);
    const auto v=protection();
    auto r=h.battle.impact(nativeImpact,ctx,h.enabled&&!h.paused&&v.armor,v.damageTakenRate);
    const int gain=valid?h.meter.credit(h.native,sample.reduced()):0;
    if(gain)h.core.hostGain(gain);
#ifdef KLS_QA
    if(stockDispatch&&h.actor&&ref(ctx)==ref(h.actor,0x168)){
        const auto ev=ref(ctx,0x70),row=ref(ctx,0x10);
        api->log("NATIVE-HIT a%d m%d f%.1f check%d event%d row%d part%u base%u damage%.1f hp%d>%d gain%d gauge%.1f",
            h.host.action,h.native,h.host.frame,valid,ev+0x88==ctx,ref(ev,0x28)==row,
            read<unsigned>(ctx+0x18),detail::wordAt(row,0xe),read<float>(ctx+0x30)*read<float>(ctx+0x34),
            sample.hp,read<int>(sample.status+0x228,-1),gain,h.core.view().gauge);
    }
#endif
    if(r.applied)api->log("ARMOR %d.%d raw%.3f scaled%.3f HP%.1f->%.1f",v.clip,v.frame,
        r.raw,r.scaled,r.hpBefore,r.hpAfter);
}
__declspec(noinline) static Address rollLookup(Address p,int id){
    const Address caller=(Address)_ReturnAddress();
    const auto src=rollSlot.orig<RollLookup>()(p,id);
    if(p!=h.actor||!h.rollActive||caller!=game.at(rollLookupReturn))return src;
    auto row=rollRow(game,caller,p,id,src,h.rollAge,h.rollLimit,!h.paused&&!h.controls.disabled);
#ifdef KLS_QA
    api->log("ROLL read m%d F%.1f age%d limit%d replaced%d",id,motionTime(p),h.rollAge,h.rollLimit,row!=src);
#endif
    return row;
}
static void reaction(Address ev){
    auto v=protection();
    if(h.enabled&&!h.paused&&guardReaction(game.base,h.actor,ev,v.superArmor,v.fullArmor)){
        api->log("GUARD %d.%d sa%d ha%d grade%d",h.pose.clip,h.pose.frame,
            v.superArmor,v.fullArmor,int(reactionGrade(ref(ev,0x28))));return;
    }
    nativeReaction(ev);
}
static void weapon(Address w){
    weaponSlot.orig<void(*)(Address)>()(w);
    if(!h.bound||!h.actor||ref(w,0x168)!=h.actor)return;
    auto p=h.actor,o=ref(w,0xa0);
    if(!o||read<unsigned>(ref(p,0xa0)+0x78)&4u)return;
    auto visible=ki_motion::mask(h.pose.clip,h.pose.frame);
    for(int i=0;i<4;++i)if(ref(p,0x690+i*8)==w){
        auto& flags=field<unsigned>(o,0x78);
        flags=(flags&~4u)|((visible&(1u<<i))?0u:4u);
        return;
    }
}
static void pos(Address p){
    bool local=!h.controls.disabled&&localPlayer()==p;
    if(local)h.begin(p);
    posSlot.orig<void(*)(Address)>()(p);
    if(local)h.afterPos(p);
#ifdef KLS_QA
    if(local&&h.rollActive&&!h.paused){
        auto predicate=(bool(*)(Address))ref(ref(p),50*8);
        if(Address(predicate)==game.at(0x51330)){
            const bool now=predicate(p);
            api->log("ROLL query age%d active%d expected%d",h.rollAge,now,rollProtected(h.rollAge,h.rollLimit));
        }
    }
#endif
}
static void action(Address p){
    stepSlot.orig<void(*)(Address)>()(p);
    if(h.actor==p&&p==localPlayer()){
#ifdef KLS_QA
        audit.prepare(h);h.bind(p,audit.active());
#else
        h.bind(p);
#endif
    }
}
static void strikeLog(const kls::View& v,int mv,unsigned joint,const StrikeResult& r){
    if(r.sent){
        int event=ki_guide::lessonHit(game,h.actor,v.clip);
        if(event)api->log("LESSON %d hit %d",guide.lesson,event);
    }
    api->log("STRIKE %d.%d set%d j%u mv%d sent%d %d -> %d scaled %.3f gauge %.1f lv%d",
             v.clip,v.frame,v.phase,joint,mv,r.sent,r.hpBefore,r.hpAfter,r.scale,v.gauge,v.aura);
}
static bool land(kls::Combat& core,const kls::Damage& d,const Contact& where,float angle=0.f){
    auto r=h.battle.strike(where.token,where.joint,d.mv,false,d.partsBreakRate);
    if(r.sent){
        core.confirmDamage(d);
        sound.echo(d);
        auto mark=where;
        if(d.clip==295)mark.center=where.point;
        fx.splash.contact(mark,d.clip,d.phase,d.mv,d.clip==252?0x28bfff:d.clip==295?0xff233a:0xffb950,true,false,angle);
    }
    if(r.partsApplied)api->log("SHELLPART %d.%d scale%.2f %d -> %d",d.clip,d.phase,d.partsBreakRate,r.partBefore,r.partAfter);
    api->log("DELAY %d set%d j%u mv%d sent%d %d -> %d raw%d req%d phase%d rank%d t%llu",
        d.clip,d.phase,where.joint,d.mv,r.sent,r.hpBefore,r.hpAfter,d.rawMv,d.shellSet,core.view().frame,core.view().aura,where.token);
    return r.sent;
}
static float enemyYaw(const Contact& c){
    const float angle=c?read<float>(c.actor+0x34):0.f;
    return std::isfinite(angle)?angle:0.f;
}
static bool delayed(kls::Combat& core,float yaw){
    auto& wave=h.release;
    const auto view=core.view();
    // Arm once with Combat::armRelease. The retry queue owns every later
    // sample, including the tail after the animation has been cancelled.
    if(view.clip==295&&view.frame==80&&core.releaseEpoch()==view.epoch){
        if(core.releaseAnchor()&&(wave.epoch!=view.epoch||wave.anchor!=core.releaseAnchor())){
            auto saved=h.battle.attached(core.releaseAnchor(),core.releaseJoint());
            if(saved&&saved.hp){
                wave.mark(saved,view.epoch,enemyYaw(saved));
#ifdef KLS_QA
                api->log("ANCHORED 295.%d j%u t%llu",view.frame,saved.joint,saved.token);
#endif
            }
        }
        wave.start(view.epoch,yaw);
    }
    kls::Damage d{};
    bool changed=false;
    while(core.pop(d)){
        if(d.wound()){
            const auto c=h.battle.attached(d.target,d.joint);
            if(c&&c.hp&&c.token==d.target){
                const bool boss=game.matches(ref(c.actor),game.type->CActUnitBoss);
                const float value=WoundScale::value(d.mv,c.maxHp,boss);
                const auto mv=h.wounds.motion(c.token,value);
                const auto r=h.battle.breakWound(c,mv);
                if(r.sent){
                    fx.splash.contact(c,d.clip,8+d.phase,d.mv,0xff9943,true,false);
                    sound.fracture(d);
                }
#ifdef KLS_QA
                api->log("BREAK %d.%d target%llu part%u n%d base%d value%.1f mv%.2f sent%d hp%d->%d durability%d->%d mark%d",
                    view.clip,view.frame,d.target,c.joint,d.phase,d.mv,value,mv,r.sent,r.hpBefore,r.hpAfter,
                    r.partBefore,r.partAfter,r.inscribed);
#endif
            }
        }else if(d.clip==295)wave.submit(d);
        else land(core,d,h.battle.locate(d.target,d.joint));
        changed=true;
    }
    if(!core.releaseEpoch()||!wave.ready||!wave.n)return changed;
    auto contact=h.battle.attached(wave.anchor,wave.marks[0].joint);
    return wave.tick(h.battle,core.releaseEpoch(),enemyYaw(contact),
        [&](const Contact& c,const kls::Damage& shot,float angle){return land(core,shot,c,angle);},
        [](const kls::Damage& shot,Vec3 pos,float angle,bool retry){
#ifdef KLS_QA
            api->log("WAVE %d req%d %.1f %.1f %.1f angle%.2f again%d",
                shot.phase,shot.shellSet,pos.x,pos.y,pos.z,angle,retry);
#else
            (void)shot;(void)pos;(void)angle;(void)retry;
#endif
        })||changed;
}
static bool contact(kls::Combat& core,Blade a,Blade b,float yaw){
    bool changed=false;
    const auto initial=core.view();
    if(initial.phase>=0){
        const bool focusCut=(initial.clip>=460&&initial.clip<=462)||
             (initial.clip>=466&&initial.clip<=469)||initial.clip==473;
        if(initial.clip>=460&&initial.clip<=462)h.wounds.begin(initial.epoch);
        auto volume=kls::collision(initial);
        auto point=[](const Blade& blade,float length){
            return detail::lerp(blade.h,blade.t,length/bladeLength);
        };
        for(int i=0;i<volume.count;++i){
            const auto& cap=volume.caps[i];
#ifdef KLS_QA
            if(initial.clip==251){
                const float gap=h.battle.closestSample({point(a,cap.startCm),point(a,cap.endCm),
                    point(b,cap.startCm),point(b,cap.endCm),cap.radiusCm});
                api->log("EDGE 251.%d e%d age%d v%d phase%d set%d gap%.3f",initial.frame,initial.epoch,
                    initial.activeFrames,initial.variant,initial.phase,initial.requestSet,gap);
            }
#endif
            h.battle.sweep({point(a,cap.startCm),point(a,cap.endCm),
                            point(b,cap.startCm),point(b,cap.endCm),cap.radiusCm},[&](const Contact& c){
            // Each actual swept part needs its own live host receipt. Keep
            // the first anchor for attached damage, separately from wounds.
            const bool canOpen=focusCut&&core.canClaimOpening(c.token,c.focusJoint());
            const bool practice=canOpen&&!c.weak&&h.battle.trainingFocus(c,initial.clip,initial.epoch);
            const bool opening=practice||(canOpen&&c.weak&&(c.severed||c.bodyOpening)&&
                h.battle.consumeFocus(c,initial.clip));
            // Follow-through impacts belong to the established opening. A
            // foreground plate on this oni must not displace the marked part.
            // Other wounds in the sweep still count independently.
            auto paidPart=c;
            if(!opening&&focusCut&&c.token==core.followTarget()&&c.joint!=core.followJoint()){
                const auto attached=h.battle.attached(c.token,core.followJoint());
                if(attached&&attached.hp)paidPart=attached;
            }
            int mv=core.hit(c.token,focusCut?c.focusJoint():c.joint,opening);
            if(opening&&core.view().woundConfirmed){
                core.rememberFocus(c.token,c.joint);
                if(!practice)h.woundReact.mark(c,initial.clip,initial.epoch,true);
#ifdef KLS_QA
                if(practice)api->log("PRACTICE opening %d.%d hp%u",initial.clip,initial.frame,c.hp);
                else api->log("WOUND %d.%d j%u body%d group%u limb%d",initial.clip,initial.frame,c.joint,c.bodyOpening,c.focusJoint()>>16,c.severed);
#endif
            }
            if(mv<0){
                // Further wound contact on an already hit enemy can still
                // affect the next 60 Hz sample, even with LT released.
                if(opening)changed=true;
                return;
            }
#ifdef KLS_QA
            if(focusCut)api->log("FOCUS %d.%d e%d weak%d accepted%d hp%u j%u body%d limb%d",
                initial.clip,initial.frame,initial.epoch,c.weak,opening,c.hp,c.joint,c.bodyOpening,c.severed);
#endif
            if(initial.clip==230&&initial.aura>0){
                h.vault.remember(c,initial.epoch);
#ifdef KLS_QA
                api->log("STEP %.1f %.1f target %.1f %.1f",h.vault.aim.x,h.vault.aim.z,c.center.x,c.center.z);
#endif
            }
            changed=true;
            if(mv){
                const bool finisher=initial.clip==230;
                auto r=finisher?h.battle.trainingFinisher(c,mv,false,initial.partsBreakRate):h.battle.strike(paidPart,mv,false,initial.partsBreakRate);
                if(!r.sent&&focusCut)core.retryFocus(c.token);
                if(r.sent){
                    if(focusCut)h.wounds.observe(c.token,mv,r.hpBefore,r.hpAfter);
                    if(initial.clip==295)core.rememberReleaseCut(c.token,c.joint);
                    h.stop.trigger(initial);
                    const bool armor=r.partBefore>0&&r.hpBefore==r.hpAfter;
                    sound.strike(initial,mv,armor,r.partBefore>0&&r.partAfter==0);
                    fx.splash.contact(paidPart,initial.clip,initial.phase,mv,ink::cutHue(initial),false,armor);
                }
#ifdef KLS_QA
                if(r.partBefore>=0)api->log("DUR %d.%d j%u hp%d->%d part%d->%d",initial.clip,initial.frame,paidPart.joint,r.hpBefore,r.hpAfter,r.partBefore,r.partAfter);
#endif
                if(r.partsApplied)api->log("PART %d.%d scale%.2f %d -> %d",initial.clip,initial.frame,
                    initial.partsBreakRate,r.partBefore,r.partAfter);
                if(r.finisher)api->log("FINISHER %d.%d spent%d %d -> %d",initial.clip,initial.frame,
                    r.chargeSpent,r.hpBefore,r.hpAfter);
                strikeLog(core.view(),r.finisher?250:mv,paidPart.joint,r);
            }
            else api->log("touch %d.%d j%u token%llu",initial.clip,initial.frame,c.joint,c.token);
            },focusCut,focusCut);
        }
        // The point has its own 70 cm tip radius, without a second
        // hitstop, spirit award, sound burst or stagger request.
        if(const auto token=core.thrustPoint()){
            const auto pointVolume=kls::collision_set(100);
            for(int i=0;i<pointVolume.count&&core.thrustPoint();++i){
                const auto& cap=pointVolume.caps[i];
                const Sweep probe{point(a,cap.startCm),point(a,cap.endCm),
                                  point(b,cap.startCm),point(b,cap.endCm),cap.radiusCm};
                Contact c{};
                for(int k=0;k<core.pointCandidates();++k){
                    const auto joint=core.pointJoint(k);
                    const auto hit=h.battle.sweptJoint(token,joint,probe);
#ifdef KLS_QA
                    api->log("POINTCHECK %d.%d e%d cap%d idx%d j%u hit%d gap%.3f",
                        initial.clip,initial.frame,initial.epoch,i,k,joint,!!hit,
                        h.battle.closestSample(probe,token,joint));
#endif
                    if(hit&&hit.hp&&(!c||hit.time<c.time))c=hit;
                }
                if(!c||!c.hp)continue;
                const int value=core.pointValue(c.token,c.joint);
                if(value<=0)break;
                const auto result=h.battle.strike(c,value,false,pointVolume.partsBreakRate);
#ifdef KLS_QA
                api->log("FOCUSPOINT %d.%d e%d t%llu j%u mv%d sent%d hp%d->%d part%d->%d",
                    initial.clip,initial.frame,initial.epoch,c.token,c.joint,value,result.sent,
                    result.hpBefore,result.hpAfter,result.partBefore,result.partAfter);
#endif
                if(result.sent&&core.confirmPoint(c.token,c.joint)){
                    h.wounds.observe(c.token,value,result.hpBefore,result.hpAfter);
                    changed=true;
                }
                break;
            }
        }
    }
    if(h.woundReact.pending){
#ifdef KLS_QA
        {
            const auto ticket=h.woundReact.pending;
            const auto hit=h.battle.locate(ticket.token,ticket.joint);
            const auto guarded=tkls::host::recoil::inspect(game,h.battle,ticket);
            const auto choice=tkls::host::recoil::simpleKey(guarded,20);
            if(hit&&hit.actor){
                const auto foe=hit.actor;
                const int id=motionId(foe);
                const auto movement=id>=0&&id<500?tkls::host::detail::motionRow(foe,id):0;
                api->log("WOUNDSTATE actor%d motion%d time%.1f flags%08x reaction%u pending%d kind%d unit%08x guarded%d rule%d fresh%d weak%d hp%d expected%d",
                    read<int>(foe+0x60c),id,motionTime(foe),movement?read<unsigned>(movement):0u,
                    movement?unsigned(read<unsigned char>(movement+0x6f)):0u,read<int>(foe+0x610),read<int>(foe+0x614),
                    read<unsigned>(ref(foe,0x168)+0x54),int(bool(guarded)),int(bool(choice)),
                    int(hit.sample==ticket.sample),int(hit.weak),int(hit.hp),h.battle.hp(ticket.token));
            }else api->log("WOUNDSTATE no valid target");
        }
#endif
        const auto r=tkls::host::recoil::trySimpleKey(game,h.battle,h.woundReact);
        api->log("WOUND reaction try%d queued%d hpSame%d action%u motion%u kind%u priority%u",
            r.attempted,r.queued,r.unchanged,r.action,r.motion,r.kind,r.priority);
    }
    // A confirmed wound pays for each authored follow-up once. The
    // physical sweep runs first so an actual blade hit always wins and
    // can still discover additional wounds. Combat::hit shares its
    // per-phase hit set between that sweep and this attached follow-up.
    if(const auto token=core.followTarget()){
        const auto c=h.battle.attached(token,core.followJoint());
        if(c&&c.hp&&c.token==token){
            const int mv=core.hit(token,c.joint,false);
            if(mv>0){
                auto r=h.battle.strike(token,c.joint,mv,false,initial.partsBreakRate);
                if(!r.sent)core.retryFocus(token);
                if(r.sent){
                    sound.strike(initial,mv,r.partBefore>0&&r.hpBefore==r.hpAfter,r.partBefore>0&&r.partAfter==0);
                    fx.splash.contact(c,initial.clip,initial.phase,mv,ink::cutHue(initial),true,false);
                }
#ifdef KLS_QA
                api->log("ANCHORED %d.%d phase%d j%u t%llu sent%d hp%d->%d",initial.clip,initial.frame,initial.phase,c.joint,c.token,r.sent,r.hpBefore,r.hpAfter);
#endif
                strikeLog(core.view(),mv,c.joint,r);
                changed=true;
            }
        }
    }
    if(initial.releaseQuery){
        const auto volume=kls::collision_set(56);
        for(int i=0;i<volume.count;++i){
            auto cap=volume.caps[i];
            auto point=[](const Blade& b,float cm){return detail::lerp(b.h,b.t,cm/bladeLength);};
            h.battle.sweep({point(a,cap.startCm),point(a,cap.endCm),point(b,cap.startCm),
                point(b,cap.endCm),cap.radiusCm},[&](const Contact& c){
                const auto old=core.releaseAnchor();
                const bool boss=game.matches(ref(c.actor),game.type->CActUnitBoss);
                const bool gone=old&&old!=c.token&&!h.battle.targetState(old);
                if(core.collect(c.token,c.joint,boss,gone)){
                    h.release.mark(c,initial.epoch,enemyYaw(c));
                    changed=true;
                    api->log("MARK 56 f%d t%llu j%u",initial.frame,c.token,c.joint);
                }
            });
        }
    }
    return delayed(core,yaw)||changed;
}
static void queue(Address q){
    const auto p=localPlayer();
    if(!p||p!=h.actor||h.controls.disabled||!h.battle.begin(game.base,q,p)){nativeBatch(q);return;}
#ifdef KLS_QA
    if(audit.active()){nativeBatch(q);audit.take(h);h.battle.end();return;}
#endif
    if(h.original){
        // All damage, sharp hit effects, weapon meter, stamina, native
        // iframes and status buildup now belong to the game's own attack.
        h.prevValid=false;h.ran=false;
#ifdef KLS_QA
        const auto n=std::min(detail::capacity,detail::uintAt(q,detail::countOff));
        const auto boss=ref(ref(ref(game.base+0x798a30),0x70),0x1a0);
        const auto hp=ref(ref(boss,0x168),0x90);
        const int initial=hp?read<int>(hp+0x228,-1):-1;
        int own=0,other=0,parts=-1;
        const auto table=ref(hp,0x238);
        const unsigned pools=std::min(24u,detail::uintAt(hp,0x22c));
        unsigned beforePools[24]{};
        if(table)for(unsigned i=0;i<pools;++i)beforePools[i]=detail::wordAt(table,2*i);
        if(hp)for(unsigned i=0;i<n;++i){
            const auto e=read<detail::HitEntry>(q+detail::entriesOff+i*sizeof(detail::HitEntry));
            if(e.target!=boss||!e.attack)continue;
            const auto actor=ref(e.attack);
            if(actor==p){++own;parts=int(e.joint);}
            else ++other;
        }
#endif
        stockDispatch=!h.paused;
        nativeBatch(q);
        stockDispatch=false;
#ifdef KLS_QA
        if(hp&&(own||other||read<int>(hp+0x228,-1)!=initial))
            api->log("STOCKBOSS a%d m%d f%.1f own%d other%d joint%d HP %d -> %d",h.host.action,h.native,h.host.frame,
                own,other,parts,initial,read<int>(hp+0x228,-1));
        if(table&&own&&ref(hp,0x238)==table)for(unsigned i=0;i<pools;++i){
            unsigned current=detail::wordAt(table,2*i);
            if(current!=beforePools[i])api->log("STOCKPART %u %u -> %u",i,beforePools[i],current);
        }
#endif
        // hostStep cancels pending swings. Previously landed Iai cuts still
        // mature on the native clock, without a second stock hit check.
        if(!h.paused&&h.host.hitstop<=0)delayed(h.core,h.pose.yaw);
        h.battle.end();return;
    }
    ++h.batches;
    fx.splash.begin();
    if(h.bound&&h.mix.active()){
        auto o=ref(p,0xa0);
        if(ref(o,0x98)==(Address)&h.bound->obj)field<float>(o,0xb0)=0;
    }
    struct Follow{ kls::Token token;bool eligible;int index; } follow[64]{};
    int follows=0;
    const bool ran=h.ran;
    h.ran=false;
#ifdef KLS_QA
    if(h.controls.key(63))h.battle.eachPart([](const Contact& c){
        api->log("BODY token%llu j%u pos %.1f %.1f %.1f r%.1f hp%u weak%d body%d limb%d",c.token,c.joint,c.center.x,c.center.y,c.center.z,c.radius,c.hp,c.weak,c.bodyOpening,c.severed);
    });
#endif
    auto replay=[&](int after){
        for(int i=after+1;i<h.count;++i){
            auto& c=h.at(i);
            c=h.at(i-1);Hunter::advance(c,h.commands[i]);
            for(int n=0;n<follows;++n){
                auto& e=follow[n];
                if(e.index==i)c.incoming(e.token,e.eligible);
            }
        }
    };
    if(ran&&h.enabled&&!h.paused&&!sound.pool.audible)sound.pool.focus(true);
    counterTrace.inspect(h,q,ran,[&](int index,kls::Token token){
        auto& c=h.at(index);
        if(!c.incoming(token,false)||!c.view().countered)return false;
        if(sound.signalled!=unsigned(c.view().epoch))camera.counter();
        sound.parry(c.view());
        follow[follows++]={token,false,index};
        replay(index);
        return true;
    });
    auto hit=h.battle.filter([&](const Incoming& i){
#ifdef KLS_QA
        auto v=h.core.view();
        api->log("RAW eligible%d desc%08x owned%d row%08x/%08x mv%u t%d key%u",i.eligible,read<unsigned>(ref(i.bullet,0x88)),(ref(i.bullet,0xb0)==i.source&&ref(i.bullet,0x90)==i.row),read<unsigned>(i.row),read<unsigned>(i.row+4),read<unsigned short>(i.row+14),read<unsigned char>(i.row+18),read<unsigned char>(i.row+0x18));
        api->log("FOE %llu elig%d a%d m%d f%.1f self%d.%d ok%d stock%d boost%d clash%d inv%d armor%d",i.token,
            i.eligible,read<int>(i.source+0x60c),motionId(i.source),motionTime(i.source),v.clip,v.frame,
            h.enabled,v.boostMeter,v.boostFrames,v.clashFrames,v.invulnerable,v.armor);
#endif
        if(!h.enabled||h.paused)return false;
        auto intercept=[&](kls::Combat& c){
            if(!c.incoming(i.token,i.eligible))return false;
            if(c.view().countered&&sound.signalled!=unsigned(c.view().epoch))camera.counter();
            sound.parry(c.view());
            api->log("PARRY %d.%d counter%d confirmed%d",c.view().clip,c.view().frame,c.view().countered,c.view().confirmed);
            return true;
        };
        if(!ran)return intercept(h.core);
        for(int n=0;n<h.count;++n){
            if(intercept(h.at(n))){
                if(follows<64)follow[follows++]={i.token,i.eligible,n};
                replay(n);
                return true;
            }
        }
        return false;
    },true);
    resolving=ran;
    nativeBatch(q);
    resolving=false;
    if(hit.incoming||hit.removed)
        api->log("incoming %d removed=%d dodge=%d mark=%d HP=%.1f",hit.incoming,hit.removed,hit.dodged,hit.marked,h.battle.localHp());
    if(ran&&h.bound){
        auto& v=h.pose;
        const auto ground=read<Vec3>(p+0x20);
        const auto root=bone(p,0);
        Vec3 current{root.m[12],root.m[13],root.m[14]};
        if(!detail::position(current)||detail::length2(detail::sub(current,ground))>40000)current=ground;
        const auto actual=realBlade(p,bladeLength);
        const auto shape=ki_motion::weapon(game,p);
        const auto rendered=bone(p,21);
#ifdef KLS_QA
        static int prevSlot=-1;
        if(prevSlot!=int(shape.slot)){
            prevSlot=int(shape.slot);
            api->log("SHAPE group%u tip%.3f guard%.3f",shape.slot,shape.tip.x,shape.guard.x);
        }
#endif
        auto correction=detail::sub(detail::sub(current,h.origin),v.delta);
        auto from=h.previous;
        int previousEpoch=h.before.epoch;
        bool valid=h.prevValid;
        for(int n=0;n<h.count;++n){
            auto& c=h.at(n);
            auto& m=h.samples[n];
            auto sample=c.view();
            float fraction=float(n+1)/h.count;
            auto center=detail::add(detail::add(h.origin,m.delta),detail::mul(correction,fraction));
            center.y=(current.y-v.height)*fraction+(h.origin.y-h.before.height)*(1.f-fraction)+m.height;
            bool synced=sample.epoch==m.epoch&&sample.clip==m.clip;
            Blade to=((n+1==h.count&&synced)||!sample.clip)?actual:
                sampleBlade(center,m.yaw,h.bank.at(sample.clip,sample.frame),bladeLength);
            if(contact(c,valid&&previousEpoch==sample.epoch?from:to,to,m.yaw))replay(n);
#ifdef KLS_QA
            if(sample.clip>=230&&sample.clip<=237||sample.clip==295||sample.clip==208||sample.clip==211||
               (sample.clip>=275&&sample.clip<=283)||sample.clip==210||sample.clip==212||sample.clip==213)
                api->log("BEAT %d.%d e%d at%d rate%.2f lv%d hold%d clock%d gauge%.1f p%d keys%03x",
                    sample.clip,sample.frame,sample.epoch,sample.activeFrames,sample.speed,c.view().aura,
                    sample.auraHoldFrames,sample.auraFrames,c.view().gauge,sample.phase,h.input.held);
#endif
            sound.sample(c.view(),valid&&previousEpoch==sample.epoch?detail::length(detail::sub(to.t,from.t)):0.f);
            if(fx.trail&&(ki_motion::mask(sample.clip,sample.frame)&1u))
                fx.stamp(ki_motion::visual(to,shape,n+1==h.count&&synced?rendered.m:nullptr),sample);
            from=to;valid=true;previousEpoch=sample.epoch;
        }
        h.previous=actual;h.prevValid=true;
#ifdef KLS_QA
        auto view=h.core.view();
        if(view.clip){
            Vec3 anchor=current;
            auto expected=sampleBlade(anchor,v.yaw,h.bank.present(v.clip)->at(v.frame),bladeLength);
            api->log("LS %d.%d src%d.%d pos %.1f %.1f %.1f yaw%.2f err %.3f tip %.3f ph%d inv%d key%03x st%.1f d%.1f mix%.2f height%.1f where%.1f nudge%.2f ticks%d stop%.2f",
                view.clip,view.frame,v.clip,v.frame,current.x,current.y,current.z,v.yaw,
                detail::length(detail::sub(expected.h,actual.h)),detail::length(detail::sub(expected.t,actual.t)),
                view.phase,view.invulnerable,h.input.held,read<float>(p+0x6d8),motionTime(p),h.mix.weight,v.height,current.y-read<float>(p+0x60),detail::length(detail::sub(current,ground)),h.count,h.stop.rate());
        }
#endif
    }else if(ran){
        h.prevValid=false;
        for(int i=0;i<h.count;++i)sound.sample(h.at(i).view(),0.f);
        if(h.count)delayed(h.core,h.pose.yaw);
    }
    if(ran){
        h.commitStamina();
        for(int k=0;k<h.count;++k){
            const auto check=h.at(k).view();
            if(guide.practice.observe(check.clip,check.epoch,check.countered,check.confirmed,api->frame)){
                fx.confirm(check.clip);
                // The parry has already played once at actual interception.
                // Return contact is visual feedback plus the normal hit.
                api->log("PRACTICE confirmed %d e%d",check.clip,check.epoch);
            }
        }
    }
    if(h.controls.focus&&!h.menu)h.battle.eachPart([](const Contact& c){
        if(!h.core.acceptsOpening(c.token))return;
        const bool practice=!h.core.view().woundConfirmed&&h.battle.practiceOpening(c);
        fx.splash.mark(c,practice);
    });
    auto v=h.core.view();
    if(v.flashEvent!=lastFlash){lastFlash=v.flashEvent;if(lastFlash)camera.counter();}
    h.battle.end();
}
// Optional export for a lock adapter that understands R26. An older
// adapter still calls the ABI 2 tick. Never run simulation to fill a frame.
extern "C" __declspec(dllexport) unsigned KlsRedraw(KlsBridge* s){
    return s&&s==api&&s->onPresent?fx.pen.replay(s->chain,s->frame):0;
}
static void tick(KlsBridge* s){
    fx.pen.invalidate();
#ifdef KLS_QA
    lab::AfterFrame capture{s};
#endif
    camera.restore();
    auto p=localPlayer();
    if(p){
        if(menuUp())h.controls.pollMenu(menuPage()==0);
        else h.controls.poll();
    }else h.controls.guide=0;
    if(!h.controls.disabled)pages.refreshTitles(game);
    else pages.restoreTitles(game);
    if(h.actor&&(p!=h.actor||h.controls.disabled)){
        h.reset(0);camera.clear();sight.reset();counterTrace.live.clear();sound.reset();fx.clear();lastFlash=0;guide.practice={};
    }
    bool fitted=grip.select(p&&p==h.actor&&config.longGrip&&!h.controls.disabled?p:0);
    if(fitted!=usingLong){
        usingLong=fitted;
        std::swap(h.bank,otherGrip);
        h.prevValid=false;
        h.blend.reset();h.turnExit.reset();
        api->log("HILT animation %s",fitted?"long":"standard");
    }
    sound.pool.focus(p&&p==h.actor&&!h.controls.disabled&&!h.paused);
#ifdef KLS_QA
    if(p&&(h.controls.disabled||menuUp())){
        const auto pt=read<Vec3>(p+0x20);
        const auto worldPos=read<Vec3>(p+0x40);
        api->log("TRACK %d %d %.2f %.2f %.2f",motionId(p),read<int>(p+0x60c),worldPos.x,worldPos.y,worldPos.z);
        const auto right=bone(p,7),left=bone(p,8);
        api->log("CONTROL disabled%d menu%d motion%d act%d pos %.2f %.2f %.2f yaw%.4f feet %.1f %.1f %.1f %.1f %.1f %.1f",
            h.controls.disabled,menuPage(),motionId(p),read<int>(p+0x60c),pt.x,pt.y,pt.z,read<float>(p+0x34),
            right.m[12],right.m[13],right.m[14],left.m[12],left.m[13],left.m[14]);
    }
#endif
    s->temporary=0;s->swordFocus=false;
    if(!p||p!=h.actor||h.controls.disabled)return;
    sight.poll(h);
    h.pinActive=s->selected!=0||sight.any();
    s->temporary=sight.any()?sight.goal.actor:0;
    s->swordFocus=h.controls.focus;
#ifdef KLS_QA
    if(s->selected||sight.temporary||h.controls.focus){
        const auto eye=ref(game.at(0x799b80));
        api->log("SIGHT p%d temp%d hard0 down%d goal%u free%d LT%d post%u/%.2f mask%08x yaw%.4f",
           !!s->selected,sight.temporary,!!(s->pad.Gamepad.wButtons&XINPUT_GAMEPAD_RIGHT_THUMB),
           sight.goal.slot,h.pinActive,h.controls.focus,read<unsigned>(eye+0x188),read<float>(eye+0x180),
           read<unsigned>(ref(game.at(0x798ad8))),cameraAngle(p));
    }
#endif
    if(unsigned(s->frame-h.lastFrame)>1&&!menuUp())return;
#ifdef KLS_QA
    if(audit.active())return;
    const auto state=h.core.view();
    if(!menuUp()&&(h.enabled||h.host.actor)){
        const auto pt=read<Vec3>(p+0x20);
        const auto pos=read<Vec3>(p+0x40);
        const auto units=ref(ref(game.base+0x798a30),0x70);
        const auto enemy=ref(units,0x1a0)?ref(units,0x1a0):ref(units,0x100);
        const auto status=ref(ref(enemy,0x168),0x90);
        const int scars=p==h.actor?h.scarCount():0;
        api->log("TACHI %d %d %.1f %d %d %d %d %d %d %d %d %.1f %.1f %d %.1f %.1f %.1f %u %u %d",
            h.host.action,motionId(p),motionTime(p),int(h.original),int(h.drawn),int(h.host.nativeSheathed),
            int(h.host.hitstun),int(h.host.down),int(h.host.rising),read<int>(p+0x630),read<int>(p+0xeac),
            h.host.weaponGauge,h.host.stamina,status?read<int>(status+0x228,-1):-1,
            pos.x,pos.y,pos.z,unsigned(api->pad.Gamepad.wButtons),unsigned(read<int>(p+0x5a4)),scars);
        if(h.artRecovery>=0||h.native==200||h.native==221||h.native==201||h.native==220){
            const auto parts=ref(ref(ref(p,0x698),0xa0),0x30);
            const int joint=parts?read<int>(parts+0x6c,-1):-1;
            const auto seat=bone(p,joint==22?22:2);
            api->log("MOUNT native%d art%d id%d p %.3f %.3f %.3f",h.native,h.artRecovery,joint,
                      seat.m[12],seat.m[13],seat.m[14]);
        }
        if(h.stride.active()&&h.stride.moving()){
            const auto foe=ref(enemy,0x168);
            const auto loc=foe?read<Vec3>(foe+0x20):Vec3{};
            api->log("TRAVEL goal %.3f %.3f actual %.3f %.3f enemy %.3f %.3f",
                h.origin.x+h.pose.delta.x,h.origin.z+h.pose.delta.z,pt.x,pt.z,loc.x,loc.z);
        }
        char coords[480]={};int len=0;
        for(int j:{7,8,19,20,21,22}){
            auto b=bone(p,j);
            len+=sprintf_s(coords+len,sizeof(coords)-len," %.1f %.1f %.1f",b.m[12],b.m[13],b.m[14]);
        }
        api->log("METER %d %.2f %d %d %d %.2f",state.aura,state.gauge,state.auraFrames,state.auraHoldFrames,
            h.host.hitstun,read<float>(ref(p,0x168)+0xc4));
        if(h.original||state.clip==249||state.clip==250||state.clip==251||state.clip==252||state.clip==3||state.focus)
            api->log("MEASURE classic%d action%d pose%d f%d age%d tier%d stam%.2f hold%d cost%.2f gauge%.1f atk%d draw%d",
                h.original,h.host.action,h.pose.clip,h.pose.frame,state.activeFrames,state.aura,
                read<float>(ref(p,0x168)+0xc4),state.staminaLocked,state.staminaCost,
                read<float>(ref(p,0x168)+0xcc),int(h.controls.originalHeld),int(h.drawn));
        api->log("CONT %d %d %d %d %d %d %d %d %d %d %d %d %.3f %u %.1f %.1f %.1f %.3f%s",
            state.clip,state.frame,state.variant,h.pose.clip,h.pose.frame,h.native,int(h.drawn),int(h.host.nativeSheathed),
            h.handoff,int(h.controls.lockMove),state.charge,state.chargePose,state.chargeFill,h.input.held,
            pt.x,pt.y,pt.z,read<float>(p+0x34),coords);
    }
#endif
    if(fx.pen.start(s->chain,p)){
        auto v=h.core.view();
        if(!menuUp()){
            if(!h.original){
                fx.bladeTrail(h,v);fx.character(h,v,camera);
            }else if(fx.lastVp){fx.lastVp=0;fx.aura={};fx.ribbon={};fx.splash.clear();}
            fx.gauge(h,v);
            sight.paint(fx.pen,h);
        }
        guide.draw(fx.pen,h,v,fx.hints,fx.splash.visible);
        fx.pen.finish(s->chain,s->frame);
    }
}
static void stop(){
#ifdef KLS_QA
    scarTrace.stop();
    audit.close();
#endif
    emptyArt.stop();rollSlot.stop();posSlot.stop();stepSlot.stop();weaponSlot.stop();regenA.stop();regenB.stop();
    if(nativeScore){MH_DisableHook((void*)game.at(threat::getterRva));nativeScore=nullptr;}
    if(nativeRim){MH_DisableHook((void*)game.at(gaze::rimTick));nativeRim=nullptr;}
    if(nativeCamera){MH_DisableHook((void*)game.at(0x2cda00));nativeCamera=nullptr;}
    if(nativeLesson){MH_DisableHook((void*)game.at(ki_guide::drawRva));nativeLesson=nullptr;}
    if(nativeTexture){MH_DisableHook((void*)game.at(ki_guide::textureRva));nativeTexture=nullptr;}
#ifdef KLS_QA
    lab::film.close();
#endif
    pages.restoreTitles(game);camera.clear();fx.pen.close();
    if(nativeParts){MH_DisableHook((void*)game.at(0xbe60));nativeParts=nullptr;}
    if(nativeImpact){MH_DisableHook((void*)game.at(0xb450));nativeImpact=nullptr;}
    if(nativeReaction){MH_DisableHook((void*)game.at(0x14020));nativeReaction=nullptr;}
    if(nativeBatch){MH_DisableHook((void*)game.at(0x18dd0));MH_Uninitialize();nativeBatch=nullptr;}
    if(h.actor)h.unbind(h.actor);
    grip.select(0);h.bank.clear();otherGrip.clear();sound.close();
}
extern "C" __declspec(dllexport) bool KlsAttach(KlsBridge* s){
    tkls::host::verifiedPresentationModule=ki_lock::verifiedR26();
    api=s;game=identify(s->base);initDir();
    if(game.renderR26)s->log("KiwamiLS TW60 R26 frame adapter ready");
    if(!game||s->abi!=2||!s->lockReady)return false;
    config.load(h,camera,fx);
    if(!config.enabled){api->log("disabled by settings.ini");return true;}
    if(!h.bank.init(true)||(config.longGrip&&!otherGrip.init())){s->log("incomplete cache at %ls",dir.c_str());return false;}
    weaponSlot.addr=game.at(game.type->CActWeapon)+8*5;
    weaponSlot.was=game.at(0x3e880);weaponSlot.to=(Address)&weapon;
    if(!changeAddress(weaponSlot.addr,weaponSlot.was,weaponSlot.to))return false;
#ifdef KLS_QA
    if(!scarTrace.hook(81,(Address)&partChange,0x51dd0)){stop();return false;}
#endif
    if(!emptyArt.hook(63,(Address)&updateArt,0x4e6d0)){stop();return false;}
    const auto react=(void*)game.at(0x14020);
    auto target=(void*)game.at(0x18dd0);
    if(!rollSlot.hook(rollLookupSlot,(Address)&rollLookup,rollLookupRva)||!regenA.hook(181,(Address)&regen1,0x58130)||!regenB.hook(182,(Address)&regen2,0x58170)||!stepSlot.hook(4,(Address)&action,0x46710)||!posSlot.hook(38,(Address)&pos,0x46a40)||
        MH_Initialize()!=MH_OK||MH_CreateHook(target,(void*)queue,(void**)&nativeBatch)!=MH_OK||MH_EnableHook(target)!=MH_OK||
        MH_CreateHook(react,(void*)reaction,(void**)&nativeReaction)!=MH_OK||MH_EnableHook(react)!=MH_OK){
        stop();return false;
    }
    auto injury=(void*)game.at(0xb450);
    if(MH_CreateHook(injury,(void*)impact,(void**)&nativeImpact)==MH_OK)MH_EnableHook(injury);
    auto D=(void*)game.at(0xbe60);
    if(MH_CreateHook(D,(void*)partDamage,(void**)&nativeParts)==MH_OK)MH_EnableHook(D);
    if(ki_guide::supportsPages(game)){
        auto ptr=(void*)game.at(ki_guide::textureRva);
        bool loaded=pages.load(dir,simplified);
        if(MH_CreateHook(ptr,(void*)texture,(void**)&nativeTexture)==MH_OK)MH_EnableHook(ptr);
        api->log("training pages=%d texture=%d zh=%d",loaded,!!nativeTexture,simplified);
    }
    if(ki_guide::isSupported(game)&&MH_CreateHook((void*)game.at(ki_guide::drawRva),(void*)lesson,(void**)&nativeLesson)==MH_OK)
        MH_EnableHook((void*)game.at(ki_guide::drawRva));
    if(MH_CreateHook((void*)game.at(0x2cda00),(void*)refreshCamera,(void**)&nativeCamera)==MH_OK)
        MH_EnableHook((void*)game.at(0x2cda00));
    auto optional=[&](unsigned rva,void* fn,void** original){
        auto site=(void*)game.at(rva);
        if(MH_CreateHook(site,fn,original)==MH_OK&&MH_EnableHook(site)!=MH_OK){
            MH_RemoveHook(site);*original=nullptr;
        }
    };
    if(gaze::supportsRim(game))optional(gaze::rimTick,(void*)partRim,(void**)&nativeRim);
    if(config.aggro>1.f&&gaze::knownBuild(game)&&
       read<std::uint64_t>(game.at(threat::getterRva))==0x56415618245c8948ull&&
       read<unsigned>(game.at(threat::scoreCompare-4))==unsigned(threat::getterRva-threat::scoreCompare)&&
       read<unsigned>(game.at(threat::scoreRemember-4))==unsigned(threat::getterRva-threat::scoreRemember))
        optional(threat::getterRva,(void*)threatScore,(void**)&nativeScore);
    s->log("Parts rim%d threat%d scale%.2f",!!nativeRim,!!nativeScore,config.aggro);
    sound.begin(config.sound);
    s->log("KiwamiLS start clips=%u lesson=%d camera=%d",h.bank.count,!!nativeLesson,!!nativeCamera);
    s->onPresent=tick;s->onStop=stop;
    s->onKey=[](KlsBridge* x,BYTE* b){if(x->frame-h.lastFrame<=1||(h.actor&&menuUp()))h.controls.filter(b);};
    s->onStick=[](KlsBridge* x,XINPUT_STATE* g){if(x->frame-h.lastFrame<=1||(h.actor&&menuUp()))h.controls.filter(g);};
    return true;
}
