#include "guide.h"
#include "hostcombat/roll.hpp"
#include "motion/weapon.hpp"
#include <intrin.h>
#include "guide/lesson.hpp"
#include "guide/pages.hpp"
#include "config.h"
#include "sound.h"
#include "grip.h"
#ifdef KLS_QA
#include "qa/poses.h"

static lab::Audit audit;
#endif
#include "vendor/minhook/include/MinHook.h"
using namespace engine;
static VSlot rollSlot,stepSlot,posSlot,weaponSlot,regenA,regenB;
static Hunter h;
static Library otherGrip;
static GripFit grip;
static bool usingLong=false;
static ki_audio::Score sound;
static ink::Display fx;
static Settings config;
static ink::Guide guide;
static Camera camera;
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
static void impact(Address ctx){
    const auto v=protection();
    auto r=h.battle.impact(nativeImpact,ctx,h.enabled&&!h.paused&&v.armor,v.damageTakenRate);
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
    if(view.clip==295&&view.frame>=80)wave.start(view.epoch,yaw);
    kls::Damage d{};
    bool changed=false;
    while(core.pop(d)){
        if(d.clip==295)wave.submit(d);
        else land(core,d,h.battle.locate(d.target,d.joint));
        changed=true;
    }
    if(!core.releaseEpoch()||!wave.ready||!wave.n)return changed;
    auto contact=h.battle.locate(wave.anchor,wave.marks[0].joint);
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
             (initial.clip>=467&&initial.clip<=469)||initial.clip==473;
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
            const bool practice=h.battle.trainingFocus(c,initial.clip,initial.epoch);
            int mv=core.hit(c.token,focusCut?c.focusJoint():c.joint,c.weak||practice);
            if(focusCut&&c.weak&&core.view().woundConfirmed){
                const bool spent=h.battle.consumeFocus(c,initial.clip);
#ifdef KLS_QA
                if(spent)api->log("WOUND %d.%d j%u body%d group%u limb%d",initial.clip,initial.frame,c.joint,c.bodyOpening,c.focusJoint()>>16,c.severed);
#else
                (void)spent;
#endif
            }
            if(mv<0){
                // Further wound contact on an already hit enemy can still
                // affect the next 60 Hz sample, even with LT released.
                if(focusCut&&c.weak)changed=true;
                return;
            }
#ifdef KLS_QA
            if(focusCut||practice)api->log("FOCUS %d.%d e%d weak%d practice%d hp%u j%u body%d limb%d",
                initial.clip,initial.frame,initial.epoch,c.weak,practice,c.hp,c.joint,c.bodyOpening,c.severed);
#endif
            if(initial.clip==230&&initial.aura>0){
                h.vault.remember(c,initial.epoch);
#ifdef KLS_QA
                api->log("STEP %.1f %.1f target %.1f %.1f",h.vault.aim.x,h.vault.aim.z,c.center.x,c.center.z);
#endif
            }
            changed=true;
            if(mv){
                const bool finisher=initial.clip==208||(initial.clip>=222&&initial.clip<=225);
                auto r=finisher?h.battle.trainingFinisher(c,mv,false,initial.partsBreakRate):h.battle.strike(c,mv,false,initial.partsBreakRate);
                if(r.sent){
                    h.stop.trigger(initial);
                    const bool armor=r.partBefore>0&&r.hpBefore==r.hpAfter;
                    sound.strike(initial,mv,armor,r.partBefore>0&&r.partAfter==0);
                    fx.splash.contact(c,initial.clip,initial.phase,mv,ink::cutHue(initial),false,armor);
                }
#ifdef KLS_QA
                if(r.partBefore>=0)api->log("DUR %d.%d j%u hp%d->%d part%d->%d",initial.clip,initial.frame,c.joint,r.hpBefore,r.hpAfter,r.partBefore,r.partAfter);
#endif
                if(r.partsApplied)api->log("PART %d.%d scale%.2f %d -> %d",initial.clip,initial.frame,
                    initial.partsBreakRate,r.partBefore,r.partAfter);
                if(r.finisher)api->log("FINISHER %d.%d spent%d %d -> %d",initial.clip,initial.frame,
                    r.chargeSpent,r.hpBefore,r.hpAfter);
                strikeLog(core.view(),r.finisher?250:mv,c.joint,r);
            }
            else api->log("touch %d.%d j%u token%llu",initial.clip,initial.frame,c.joint,c.token);
            },focusCut,initial.clip>=460&&initial.clip<=462);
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
    if(ran)h.commitStamina();
    if(h.controls.focus&&fx.splash.active)h.battle.eachPart([](const Contact& c){fx.splash.mark(c);});
    auto v=h.core.view();
    if(v.flashEvent!=lastFlash){lastFlash=v.flashEvent;if(lastFlash)camera.counter();}
    h.battle.end();
}
static void tick(KlsBridge* s){camera.restore();
    auto p=localPlayer();
    if(p)h.controls.poll();else h.controls.guide=0;
    if(!h.controls.disabled)pages.refreshTitles(game);
    else pages.restoreTitles(game);
    if(h.actor&&(p!=h.actor||h.controls.disabled)){
        h.reset(0);camera.clear();sound.reset();fx.clear();lastFlash=0;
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
    if(!p||p!=h.actor||h.controls.disabled)return;
    if(unsigned(s->frame-h.lastFrame)>1&&!menuUp())return;
#ifdef KLS_QA
    if(audit.active())return;

#endif
    if(fx.pen.start(s->chain,p)){
        auto v=h.core.view();
        if(!menuUp()){
            fx.bladeTrail(v);fx.character(h,v,camera);fx.gauge(h,v);
        }
        guide.draw(fx.pen,h,v,fx.hints);
        fx.pen.finish(s->chain);
    }
}
static void stop(){
#ifdef KLS_QA
    audit.close();
#endif
    rollSlot.stop();posSlot.stop();stepSlot.stop();weaponSlot.stop();regenA.stop();regenB.stop();
    if(nativeCamera){MH_DisableHook((void*)game.at(0x2cda00));nativeCamera=nullptr;}
    if(nativeLesson){MH_DisableHook((void*)game.at(ki_guide::drawRva));nativeLesson=nullptr;}
    if(nativeTexture){MH_DisableHook((void*)game.at(ki_guide::textureRva));nativeTexture=nullptr;}
    pages.restoreTitles(game);camera.clear();fx.pen.close();
    if(nativeParts){MH_DisableHook((void*)game.at(0xbe60));nativeParts=nullptr;}
    if(nativeImpact){MH_DisableHook((void*)game.at(0xb450));nativeImpact=nullptr;}
    if(nativeReaction){MH_DisableHook((void*)game.at(0x14020));nativeReaction=nullptr;}
    if(nativeBatch){MH_DisableHook((void*)game.at(0x18dd0));MH_Uninitialize();nativeBatch=nullptr;}
    if(h.actor)h.unbind(h.actor);
    grip.select(0);h.bank.clear();otherGrip.clear();sound.close();
}
extern "C" __declspec(dllexport) bool KlsAttach(KlsBridge* s){
    api=s;game=identify(s->base);initDir();
    if(!game||s->abi!=1)return false;
    config.load(h,camera,fx);
    if(!config.enabled){api->log("disabled by settings.ini");return true;}
    if(!h.bank.init(true)||(config.longGrip&&!otherGrip.init())){s->log("incomplete cache at %ls",dir.c_str());return false;}
    weaponSlot.addr=game.at(game.type->CActWeapon)+8*5;
    weaponSlot.was=game.at(0x3e880);weaponSlot.to=(Address)&weapon;
    if(!changeAddress(weaponSlot.addr,weaponSlot.was,weaponSlot.to))return false;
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
    sound.begin(config.sound);
    s->log("KiwamiLS start clips=%u lesson=%d camera=%d",h.bank.count,!!nativeLesson,!!nativeCamera);
    s->onPresent=tick;s->onStop=stop;
    s->onKey=[](KlsBridge* x,BYTE* b){if(x->frame-h.lastFrame<=1)h.controls.filter(b);};
    s->onStick=[](KlsBridge* x,XINPUT_STATE* g){if(x->frame-h.lastFrame<=1)h.controls.filter(g);};
    return true;
}
