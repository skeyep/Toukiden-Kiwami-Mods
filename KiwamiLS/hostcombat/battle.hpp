#pragma once
#include "training.hpp"
#include "wounds.hpp"

namespace tkls::host {
namespace detail {
struct Target {
    Address actor=0,unit=0,status=0,model=0,data=0;
    U32 id=0,slot=0;
    std::uint64_t token=0;
    bool same(const Target& rhs) const noexcept {
        return actor==rhs.actor && unit==rhs.unit && status==rhs.status &&
            model==rhs.model && data==rhs.data && id==rhs.id && slot==rhs.slot;
    }
};
inline Address activeManager(Image m) noexcept {
    if(!m) return 0;
    const Address world=ref(m.at(0x798a30)),mgr=ref(world,0x70);
    if(!mgr || uintAt(world,0x68) || byteAt(mgr,0)) return 0;
    return m.matches(ref(mgr,0x480),m.type->CActUnitLinkList) ? mgr : 0;
}
inline Address localTachi(Image m,Address mgr,Address actor=0) noexcept {
    if(!m || !mgr) return 0;
    const Address allies=ref(m.at(0x798b18));
    if(!m.matches(ref(allies),m.type->CUnitAllyManager)) return 0;
    for(unsigned i=0;i<4;++i) {
        const Address u=allies+0x10+i*0x2a20;
        if(!m.matches(ref(u),m.type->CUnitAlly) || !(byteAt(u,0x54)&1) ||
            !(byteAt(u,0x28c8)&1)) continue;
        const Address p=ref(ref(u,0x90),0xe0);
        if(!p || (actor && actor!=p) || ref(p,0x168)!=u || !m.tachi(ref(p)) ||
           !m.matches(ref(p,0x1980),m.type->CActTachiAction) || ref(p,0x1988)!=p ||
           uintAt(p,0x160)>=58 || !(read<float>(u+0xbc)>0)) continue;
        for(unsigned j=0;j<4;++j) if(ref(mgr,0xe0+j*8)==p) return p;
    }
    return 0;
}
inline bool liveTarget(Image m,Address mgr,unsigned slot,Target& out) noexcept {
    if(!m || !mgr || slot>=23) return false;
    const Address p=ref(mgr,0x100+8*slot);
    if(!p || !m.oni(ref(p))) return false;
    const Address u=ref(p,0x168),s=ref(u,0x90),data=ref(u,0x68),model=ref(p,0xa0);
    if(!m.matches(ref(u),m.type->CUnitEnemy) || !(byteAt(u,0x54)&1) ||
       (byteAt(u,0x54)&8) || !s || ref(s,0xe0)!=p || !model || !ref(p,0x688) ||
       !byteAt(data,8) || !byteAt(data,0x18) || !ref(data,0x28) || !ref(data,0x30)) return false;
    const U32 hp=uintAt(s,0x228),maxHp=uintAt(s,0x224),id=uintAt(p,0x160);
    if(!hp || hp>maxHp || maxHp>0x7fffffffu || id>=58) return false;
    out={p,u,s,model,data,id,slot,0};
    return true;
}

template<class Engine>
class BasicBattle {
    // Keep the native scratch block 16-byte aligned independently of Image.
    Scratch scratch{};
    Image module{};
    Address manager=0,player=0,queue=0,attackRow=0;
    Target targets[23]{};
    WoundLedger wounds[23]{};
    std::uint64_t serial=0,sample=0;
    const Incoming* presenting=nullptr;
    const Contact* contactNow=nullptr;
    std::uint64_t practiceTarget=0;
    bool busy=false,filterDone=false,practiceReady=false;
    int practiceEpoch=0;
    unsigned count=0;
    U32 clashMask=0;

    bool active() const noexcept {
        return queue && manager && player && manager==activeManager(module) &&
            localTachi(module,manager,player)==player && soloTick(module,player);
    }
    bool current(const Target& t) const noexcept {
        Target now{};
        return t.token && liveTarget(module,manager,t.slot,now) && t.same(now);
    }
    bool retainedImpact(Address context) const noexcept {
        // A4BC links the normal 115D0 event to its +88h subobject. 119C0
        // also reaches B450, but is a separate event kind (1) and is excluded.
        const auto event=ref(context,0x70);
        if(!event || event+0x88!=context || read<U32>(event,~0u)!=0 ||
           ref(event,0x10)!=player || ref(context,8)!=ref(player,0x168) ||
           byteAt(event,0x10e) || byteAt(event,0x111) || byteAt(event,0x12e)) return false;
        const Address source=ref(event,8),row=ref(event,0x28),volume=ref(event,0x58);
        const U32 shape=uintAt(event,0x60),n=uintAt(queue,countOff);
        if(!enemySource(module,source,row,volume) ||
           ref(context)!=ref(source,0x168) || ref(context,0x10)!=row ||
           uintAt(context,0x18)!=shape || byteAt(row,0x12)==4 || !wordAt(row,0xe) ||
           !n || n>capacity) return false;
        bool alive=false;
        for(const auto& t:targets) if(t.actor==source && current(t)) {
            if(uintAt(t.unit,0x54)&0x1000u) return false;
            alive=true; break;
        }
        if(!alive) return false;
        // Restrict to an unconsumed physical hit in the current batch. The
        // same monster's other rows and other volumes cannot borrow it.
        for(unsigned i=0;i<n;++i) {
            const auto h=read<HitEntry>(queue+entriesOff+i*sizeof(HitEntry));
            if((h.kind==0 || h.kind==3) && h.target==player && h.joint==shape &&
               ref(h.attack)==source && ref(h.attack,8)==volume && ref(h.attack,0x18)==row)
                return true;
        }
        return false;
    }
    static void scaledImpact(ImpactResolver resolve,Address ctx,float initial,float reduced) {
        auto* channel=reinterpret_cast<volatile float*>(ctx+0x30);
        __try {
            *channel=reduced;
            resolve(ctx);
        } __finally {
            *channel=initial;
        }
    }
    const Target* find(std::uint64_t token) const noexcept {
        if(token) for(const auto& t:targets) if(t.token==token && current(t)) return &t;
        return nullptr;
    }
    template<class F> void shapes(const Target& target,F&& visit) noexcept {
        if(!current(target)) return;
        Pool pool{};
        pool.start=reinterpret_cast<Address>(scratch.data);
        pool.capacity=sizeof(scratch.data);
        if(!Engine::shapes(module,target.actor,pool) || pool.used<0x40 ||
           pool.used>pool.capacity || pool.head!=pool.start ||
           ref(pool.head,0x28)!=target.actor) return;
        Address shape=ref(pool.head,0x20);
        for(unsigned n=0;shape && n<256;++n) {
            if(shape<pool.start+0x40 || shape+0x80>pool.start+pool.used || shape%16) break;
            const U32 joint=uintAt(shape,0x10);
            const Address next=ref(shape,8);
            const Address part=partDescriptor(target.data,joint);
            Hull hull{};
            if(part && (byteAt(shape,0x50)&1) && decode(module,shape,hull) &&
               (!checkNative || Engine::eligible(module,queue,player,attackRow,target.actor,joint))) {
                Contact c{};
                c.actor=target.actor; c.token=target.token; c.shape=joint; c.part=byteAt(part,7);
                c.joint=(c.part<<16)|joint;
                c.sample=sample;
                c.hp=uintAt(target.status,0x228); c.maxHp=uintAt(target.status,0x224);
                c.radius=hull.radius; c.half=hull.half; c.center=hull.center;
                c.point=hull.form==Form::Triangle ?
                    mul(add(hull.center,add(hull.axis,hull.v)),1.f/3) : hull.center;
                // The game's exposed-part check (0x13d50) uses this flag and
                // the depleted per-part pool. Missing tables never count.
                if(c.part<uintAt(target.status,0x22c)) {
                    const Address maxPart=ref(target.status,0x230),nowPart=ref(target.status,0x238);
                    c.maxPartHp=wordAt(maxPart,c.part*2);
                    const unsigned hp=nowPart ? read<U16>(nowPart+c.part*2,0xffffu) : 0xffffu;
                    c.partHp=hp<=c.maxPartHp ? hp : 0u;
                    // The native break event checks a positive previous pool
                    // at 13D60. Zero-capacity placeholders cannot be wounds.
                    c.weak=c.maxPartHp>0 && hp==0 && (byteAt(part,0)&0x40)!=0;
                }
                if(checkNative) wounds[target.slot].inspect(module,target,player,part,c);
                if(!visit(c,hull)) break;
            }
            if(next==shape) break;
            shape=next;
        }
    }
    Contact byJoint(const Target& target,U32 joint,bool followPart=false) noexcept {
        const unsigned shape=joint&0xffffu,part=joint>>16;
        if(part>255 || shape>=byteAt(target.data,0x18)) return {};
        Contact result{};
        shapes(target,[&](const Contact& c,const Hull&){
            if(c.joint==joint) {result=c;return false;}
            if(followPart && !result && c.part==part && part<255) result=c;
            return true;
        });
        return result;
    }
    StrikeResult apply(const Target& t,const Contact& c,int mv,bool tryTraining,bool nativeAttackerStop,float partsBreakRate,float woundMv=0.f) noexcept {
        StrikeResult result{};
        if(busy || !active() || !current(t) || mv<1 || mv>65535 || !position(c.point) ||
            !attackRow || stockStrike(player)!=attackRow ||
            !partDescriptor(t.data,c.shape)) return result;
        auto d=sub(read<Vec3>(t.actor+0x40),read<Vec3>(player+0x40));
        d.y=0;
        if(!position(d)) return result;
        EventInput init{};
        init.attacker=player; init.defender=t.actor; init.joint=c.shape;
        init.row=attackRow; init.point={c.point,1}; init.direction={unit(d),0};
        Address owner=0;
        if(tryTraining && count==1 && t.slot==0) {
            const auto row=trainingAttack(module,player,t.actor);
            if(row && Engine::eligible(module,queue,player,row,t.actor,c.shape)) {
                owner=ref(player,0x168);
                init.row=row;
            }
        }
        // The pinned plain row lacks the native Zanshin flag (bit 5).
        // Never duplicate a marked stock attack or the tutorial finisher.
        const auto art=byteAt(player,0x630);
        const bool canMark=!owner && !woundMv && storesCut(art) && !(uintAt(init.row,0)&0x20) &&
            c.part<uintAt(t.status,0x22c) && byteAt(partDescriptor(t.data,c.shape),7)==c.part;
        result.hpBefore=int(uintAt(t.status,0x228));
        result.scale=owner ? 1.f : (woundMv>0.f?woundMv:float(mv))/float(wordAt(attackRow,0xe));
        const auto attackerUnit=ref(player,0x168);
        PartRequest part{};
        if(c.part<uintAt(t.status,0x22c)) {
            const auto table=ref(t.status,0x238);
            const unsigned maximum=wordAt(ref(t.status,0x230),c.part*2);
            const unsigned now=wordAt(table,c.part*2);
            if(maximum && table && now<=maximum) {
                result.partBefore=int(now);
                const auto index=byteAt(shapeDescriptor(t.data,c.shape),1);
                const float rate=!owner && now && scalesDurability(partsBreakRate)
                    ? partsBreakRate : 1.f;
                part={attackerUnit,t.unit,t.actor,init.row,t.status,table,0,c.shape,index,c.part,rate};
            }
        }
        result.stopBefore=read<float>(player+0x6d8,-1.f);
        busy=true;
        Event paid{};
        result.sent=Engine::submit(module,init,result.scale,part,paid);
        result.partsApplied=part.applied;
        result.stopAfter=read<float>(player+0x6d8,-1.f);
        if(result.sent && !nativeAttackerStop)
            result.stopRestored=restoreAttackerStop(module,player,attackerUnit,init.row,
                result.stopBefore,result.stopAfter);
        if(owner && result.sent) {
            result.finisher=true;
            result.chargeSpent=finishTrainingCharge(module,player,owner);
        }
        busy=false;
        if(ref(t.unit,0x90)==t.status && ref(t.status,0xe0)==t.actor) {
            result.hpAfter=read<int>(t.status+0x228,-1);
            if(part.table && part.table==ref(t.status,0x238) && c.part<uintAt(t.status,0x22c))
                result.partAfter=int(wordAt(part.table,c.part*2));
            // Before the first break, the boss may spend only part durability.
            // One accepted hit can lower both pools. Run the cut selector once.
            const bool cutPart=result.partAfter>=0 && result.partAfter<result.partBefore;
            if(canMark && result.sent && (result.damaged()||cutPart) && result.hpAfter>0 &&
               active() && current(t) && byteAt(player,0x630)==art && c.part<uintAt(t.status,0x22c))
                result.inscribed=Engine::inscribe(module,player,t.actor,c.part,paid);
        }
        return result;
    }
public:
    bool checkNative=true;  // The game's per-joint targetability test.
    // Object lifetime spans multiple batches. The queue pointer belongs to one
    // synchronous batch, and is discarded by end(). reset() invalidates tokens.
    void end() noexcept {queue=0;filterDone=false;presenting=nullptr;contactNow=nullptr;clashMask=0;}
    void reset() noexcept {
        end();module={};manager=player=attackRow=0;count=0;
        practiceTarget=0;practiceEpoch=0;practiceReady=false;
        for(auto& t:targets) t={};
        for(auto& w:wounds) w={};
    }
    bool begin(Address base,Address q,Address local=0) noexcept {
        if(!q || busy || queue) return false;
        const Image m=identify(base);
        if(!Engine::supports(m)) {reset();return false;}
        const Address mgr=activeManager(m),p=localTachi(m,mgr,local);
        const Address row=stockStrike(p);
        if(!p || !row || read<U32>(q+countOff,~U32(0))>capacity) {reset();return false;}
        const auto gate=playGate(m,p,false,true);
        if(gate==PlayGate::Menu) return false;
        if(gate!=PlayGate::Ready) {reset();return false;}
        if(m.base!=module.base || manager!=mgr || p!=player || row!=attackRow) reset();
        module=m; queue=q; player=p; manager=mgr; attackRow=row; count=0;
        if(!++sample) ++sample;
        for(unsigned i=0;i<23;++i) {
            Target t{};
            if(liveTarget(m,mgr,i,t)) {
                if(t.same(targets[i])) t.token=targets[i].token;
                if(!t.token) {if(!++serial) ++serial;t.token=serial;}
                ++count;
            }
            if(t.token) wounds[i].refresh(m,t,p,t.token==targets[i].token);
            else wounds[i]={};
            targets[i]=t;
        }
        return true;
    }
    Address localActor() const noexcept {return queue ? player : 0;}
    float localHp() const noexcept {
        const auto u=ref(localActor(),0x168);
        return u ? read<float>(u+0xbc) : 0;
    }
    unsigned enemyCount() const noexcept {return queue ? count : 0;}
    std::uint64_t liveToken(Address actor) const noexcept {
        for(const auto& t:targets) if(t.actor==actor && current(t))return t.token;
        return 0;
    }
    int hp(std::uint64_t token) const noexcept {
        if(queue) if(auto t=find(token)) return read<int>(t->status+0x228,-1);
        return -1;
    }
    TargetState targetState(std::uint64_t token) noexcept {
        if(busy || !active()) return {};
        const Target* t=find(token);
        if(!t) return {};
        TargetState out{};
        out.hp=uintAt(t->status,0x228);out.maxHp=uintAt(t->status,0x224);
        out.unitFlags=uintAt(t->unit,0x54);
        // BA23..BA64 tests these bits after ordinary damage calculation.
        out.preventsKill=(out.unitFlags&0x00200000u)!=0;
        out.needsOniStrike=(out.unitFlags&0x00400000u)!=0;
        out.needsUnitedStrike=(out.unitFlags&0x01000000u)!=0;
        const Address finisher=out.needsOniStrike && count==1 && t->slot==0 ?
            trainingAttack(module,player,t->actor) : 0;
        shapes(*t,[&](const Contact& c,const Hull&){
            if(!checkNative && !Engine::eligible(module,queue,player,attackRow,t->actor,c.shape)) return true;
            out.canHit=true;
            out.trainingReady=finisher && Engine::eligible(module,queue,player,finisher,t->actor,c.shape);
            return finisher && !out.trainingReady;
        });
        return out;
    }
    template<class F> FilterResult filter(F&& onIncoming,bool suppressNative=true) noexcept {
        FilterResult result{};
        if(filterDone || busy || !active()) return result;
        filterDone=true;
        const U32 n=uintAt(queue,countOff);
        if(n>capacity) return result;
        result.total=int(n);
        unsigned write=0;
        for(unsigned i=0;i<n;++i) {
            const Address src=queue+entriesOff+i*sizeof(HitEntry);
            const HitEntry h=read<HitEntry>(src);
            bool remove=false;
            if((h.kind==0 || h.kind==3) && h.attack && h.target) {
                const Address a=ref(h.attack),row=ref(h.attack,0x18);
                if(suppressNative && a==player && module.oni(ref(h.target))) {
                    remove=true;
                } else if(h.target==player && enemySource(module,a,row,ref(h.attack,8))) {
                    Incoming incoming{a,h.target,row,ref(h.attack,0x10),ref(h.attack,8),h.kind,h.joint,
                        h.point.w==1 && h.metric>=0 ? h.point.v : read<Vec3>(player+0x40)};
                    for(const auto& t:targets) if(t.actor==a && current(t)) {
                        incoming.token=t.token;
                        // Native minor oni melee rows 100/112/122/131/141
                        // all carry bit 1, including direct claw attacks.
                        incoming.eligible=directIncoming(incoming);
                        break;
                    }
                    ++result.incoming;
                    presenting=&incoming;
                    const bool consumed=onIncoming(static_cast<const Incoming&>(incoming));
                    presenting=nullptr;
                    if(consumed) {
                        remove=true; ++result.dodged;
                        const Address data=ref(ref(player,0x168),0x68);
                        const Address part=partDescriptor(data,h.joint);
                        if(Engine::mark(module,incoming.history,uintAt(player,0x160),
                            part ? byteAt(part,7) : 0xffu)) ++result.marked;
                    }
                }
            }
            if(remove) {++result.removed;continue;}
            if(write!=i && !moveEntry(queue+entriesOff+write*sizeof(HitEntry),src)) break;
            ++write;
        }
        if(write!=n) setCount(queue,write);
        return result;
    }
    // Wrap B450 only. Use the identical active combat view as guardReaction.
    // The charge-release state machine owns the red-tier 30-tick window.
    // No scaling is applied for ordinary armor, offset armor or a stale view.
    ArmorResult impact(ImpactResolver resolve,Address ctx,bool armor,float damageTakenRate) {
        ArmorResult result{};
        if(!resolve) return result;
        if(!armor || damageTakenRate!=.3f || !ctx || busy || presenting || !filterDone ||
           !active() || !retainedImpact(ctx)) {
            resolve(ctx);return result;
        }
        // B72C..B74E truncates the product to an integer. Preserve a minimum
        // input of one for a damaging hit; the game's own immunities and
        // mitigation still apply. Leave abnormal-status channels untouched.
        const float base=read<float>(ctx+0x30),factor=read<float>(ctx+0x34);
        result.raw=base*factor;
        if(!(base>0 && factor>0 && result.raw>=1.f && result.raw<2147483648.f)) {
            resolve(ctx);return result;
        }
        float next=base*damageTakenRate;
        if(next*factor<1.f) {
            next=1.f/factor;
            if(next*factor<1.f) next=std::nextafter(next,base);
        }
        result.scaled=next*factor;
        if(!(next>0 && next<base && result.scaled>=1.f && result.scaled<=result.raw)) {
            resolve(ctx);return result;
        }
        result.hpBefore=localHp();
        scaledImpact(resolve,ctx,base,next);
        result.hpAfter=localHp();
        result.applied=true;
        return result;
    }
    // Call synchronously from filter() only after the core accepts this
    // incoming contact as a clash. It cannot be replayed later or retargeted.
    // This uses only the native movement/reaction path. A subsequent blade
    // hit, if any, still uses its ordinary MV and the normal damage path.
    ClashResult clash(const Incoming& i) noexcept {
        ClashResult result{};
        const auto* hit=presenting;
        if(busy || !hit || !hit->eligible || !i.token || i.token!=hit->token ||
           i.source!=hit->source || hit->target!=player || !directIncoming(*hit) ||
           !active()) return result;
        const Target* t=find(hit->token);
        if(!t || t->actor!=hit->source || !module.matches(ref(t->actor),module.type->CActUnitZako) ||
           uintAt(t->actor,0x178)!=0x18 || (uintAt(t->unit,0x54)&0x01601008u) ||
           byteAt(t->actor,0xe9d) || !ref(t->actor,0x680) ||
           (clashMask&(1u<<t->slot))) return result;
        const Address target=t->actor,row=stockStrike(player,true);
        const U32 pending=uintAt(target,0x610);
        if(!row || pending<=499 || !position(hit->point)) return result;
        Contact closest{};
        shapes(*t,[&](Contact c,const Hull& hull){
            const auto pair=hull.closest(hit->point,hit->point);
            c.distance=pair.distance();
            if((!closest || c.distance<closest.distance) && position(pair.enemy) &&
                Engine::eligible(module,queue,player,row,target,c.shape)) {
                c.point=pair.enemy;closest=c;
            }
            return true;
        });
        if(!closest || !current(*t)) return result;
        auto d=sub(read<Vec3>(target+0x40),read<Vec3>(player+0x40));
        d.y=0;
        if(!position(d) || length2(d)<1.e-5f) return result;
        EventInput init{};
        init.attacker=player;init.defender=target;init.row=row;init.joint=closest.shape;
        init.point={closest.point,1};init.direction={unit(d),0};
        result.hpBefore=int(uintAt(t->status,0x228));
        result.speedBefore=read<float>(target+0x84);
        const float oldAngle=read<float>(target+0x88);
        clashMask|=1u<<t->slot;
        busy=true;
        result.sent=Engine::react(module,init);
        busy=false;
        if(!current(*t)) return result;
        result.hpAfter=int(uintAt(t->status,0x228));
        result.nextAction=read<int>(target+0x610,-1);
        result.speedAfter=read<float>(target+0x84);
        if(!result.sent || result.hpBefore!=result.hpAfter) return result;
        result.interrupted=result.nextAction>=0 && result.nextAction<=499;
        result.pushed=result.speedAfter>0 && (std::fabs(result.speedAfter-result.speedBefore)>.001f ||
            std::fabs(read<float>(target+0x88)-oldAngle)>.001f);
        result.staggered=result.interrupted || result.pushed;
        return result;
    }
#ifdef KLS_QA
    // Read-only independent check for QA. Convex distance at sampled
    // substeps provides an upper bound. The production sweep stays untouched.
    float closestSample(const Sweep& s,std::uint64_t token=0,U32 joint=0) noexcept {
        float gap=1e6f;
        for(const auto& t:targets)if(t.token&&(!token||t.token==token))shapes(t,[&](Contact part,const Hull& hull){
            if(token&&part.joint!=joint)return true;
            for(int j=0;j<=16;++j){
                const float f=j/16.f;
                auto c=hull.closest(lerp(s.prevGrip,s.grip,f),lerp(s.prevTip,s.tip,f));
                gap=(std::min)(gap,c.distance()-s.radius);
            }
            return true;
        });
        return gap;
    }
#endif
    template<class F> void eachPart(F&& visit) noexcept {
        if(busy || !active()) return;
        for(const auto& t:targets) if(t.token) {
            Contact parts[256];
            unsigned n=0;
            shapes(t,[&](const Contact& c,const Hull&){parts[n++]=c;return n<256;});
            for(unsigned i=0;i<n && current(t);++i) visit(static_cast<const Contact&>(parts[i]));
        }
    }
    template<class F> void sweep(const Sweep& sweepArg,F&& visit,bool includeExposedParts=false,
                                 bool preferWeak=false) noexcept {
        if(busy || !active()) return;
        for(const auto& t:targets) if(t.token) {
            Contact best{};
            // A focus slash may touch more than one wound. Report the first
            // physical hit, then only distinct additional exposed body parts.
            Contact exposed[32];
            unsigned n=0;
            auto earlier=[](const Contact& a,const Contact& b) {
                return !b || a.time<b.time || (a.time==b.time && a.distance<b.distance);
            };
            shapes(t,[&](Contact c,const Hull& hull){
                Impact impact{};
                if(!swept(sweepArg,hull,impact)) return true;
                c.point=impact.point; c.time=impact.time; c.distance=impact.distance;
                if(earlier(c,best)) best=c;
                if(includeExposedParts && c.weak) {
                    unsigned i=0;
                    while(i<n && (exposed[i].focusJoint()>>16)!=(c.focusJoint()>>16)) ++i;
                    if(i<n) {if(earlier(c,exposed[i])) exposed[i]=c;}
                    else if(n<32) exposed[n++]=c;
                }
                return true;
            });
            if(best) {
                const auto deliver=[&](const Contact& c){
                    const auto prior=contactNow;
                    contactNow=&c;
                    visit(c);
                    contactNow=prior;
                };
                // The thrust may brush armor just before crossing a wound
                // in this same capsule. Prefer only an actual swept contact,
                // never a nearby part, another target or a later capsule.
                const Contact* first=&best;
                if(includeExposedParts && preferWeak && n) {
                    first=&exposed[0];
                    for(unsigned i=1;i<n;++i)
                        if(earlier(exposed[i],*first)) first=&exposed[i];
                }
                deliver(*first);
                for(unsigned i=0;i<n && current(t);++i) {
                    if((exposed[i].focusJoint()>>16)!=(first->focusJoint()>>16)) deliver(exposed[i]);
                }
            }
        }
    }
    // Request 100 uses a smaller volume than the normal thrust. A nearby
    // plate, alternate pool or new occupant of a recycled slot cannot pay it.
    Contact sweptJoint(std::uint64_t token,U32 joint,const Sweep& volume) noexcept {
        if(!token || busy || !queue || !active()) return {};
        const auto t=find(token);
        if(!t || !current(*t))return {};
        Contact result{};
        shapes(*t,[&](Contact c,const Hull& hull){
            if(c.joint!=joint)return true;
            Impact impact{};
            if(swept(volume,hull,impact)){
                c.point=impact.point;c.time=impact.time;c.distance=impact.distance;
                result=c;
            }
            return false;
        });
        return result;
    }
    // Only after the combat core accepts this wound in the current sweep.
    // Never replace c.joint in native strikes. This consumes a local mark
    // for a single boss opening without modifying any game state.
    bool consumeFocus(const Contact& c,int clip) noexcept {
        if(!((clip>=460 && clip<=462) || (clip>=465 && clip<=469) || clip==473) ||
           !c || !c.weak || contactNow!=&c || c.sample!=sample ||
           busy || !checkNative || !active()) return false;
        const auto t=find(c.token);
        return t && t->actor==c.actor && wounds[t->slot].spend(module,*t,player,c);
    }
    // Evaluate before Combat::hit, only within this synchronous blade sweep.
    // A repeated sample of the same thrust cannot promote damage dealt by
    // that very thrust into a wound. The underlying Contact stays unchanged.
    bool practiceOpening(const Contact& c) const noexcept {
        return !busy&&checkNative&&count==1&&c.token==targets[0].token&&
            c.actor==targets[0].actor&&c.sample==sample&&damagedPracticeTarget(module,player,c);
    }
    bool trainingFocus(const Contact& c,int clip,int epoch) noexcept {
        if(clip<460 || clip>462 || epoch<=0 || contactNow!=&c || c.sample!=sample ||
           busy || !checkNative || count!=1 || !c || c.weak || !active()) return false;
        const auto& t=targets[0];
        if(t.actor!=c.actor || t.token!=c.token || !current(t)) return false;
        const bool ready=damagedPracticeTarget(module,player,c);
        if(practiceTarget!=c.token || practiceEpoch!=epoch) {
            practiceTarget=c.token;practiceEpoch=epoch;practiceReady=ready;
        }
        return ready && practiceReady;
    }
    template<class F> void nearby(Vec3 center,float radius,F&& visit) noexcept {
        sweep({center,center,center,center,radius},visit);
    }
    Contact nearest(Vec3 center,float radius) noexcept {
        Contact best{};
        nearby(center,radius,[&](const Contact& c){if(!best || c.distance<best.distance) best=c;});
        return best;
    }
    // Use false for source-curve hitstop. Delayed hits default to false.
    StrikeResult strike(const Contact& c,int mv,bool nativeAttackerStop=true,float partsBreakRate=1.f) noexcept {
        return direct(c,mv,false,nativeAttackerStop,partsBreakRate);
    }
    // For a real, positive-MV RT-series direct contact only. All other
    // missions/lessons, unmet conditions and empty gauges use normal MV.
    StrikeResult trainingFinisher(const Contact& c,int mv,bool nativeAttackerStop=true,float partsBreakRate=1.f) noexcept {
        return direct(c,mv,true,nativeAttackerStop,partsBreakRate);
    }
private:
    StrikeResult direct(const Contact& c,int mv,bool training,bool nativeAttackerStop,float partsBreakRate) noexcept {
        if(busy || !queue) return {};
        const Target* t=find(c.token);
        if(!t || t->actor!=c.actor || c.sample!=sample) return {};
        const Contact currentPart=byJoint(*t,c.joint);
        if(!currentPart || currentPart.part!=c.part || currentPart.shape!=c.shape) return {};
        return apply(*t,c,mv,training,nativeAttackerStop,partsBreakRate);
    }
public:
    // Read-only lookup in the current queue. The original shape is preferred,
    // with a fallback to a still-live shape of the same durability pool.
    Contact locate(std::uint64_t token,U32 joint) noexcept {
        if(busy || !queue) return {};
        const Target* t=find(token);
        return t ? byJoint(*t,joint,true) : Contact{};
    }
    // A severed shape may disappear between a wound and its finisher.
    // Prefer the original pool. Only a live hull on the identical actor
    // generation can replace it, never a nearby actor or a recycled slot.
    Contact attached(std::uint64_t token,U32 joint) noexcept {
        if(busy || !queue || !active()) return {};
        const Target* t=find(token);
        if(!t) return {};
        auto c=byJoint(*t,joint,true);
        if(c) return c;
        const auto root=read<Vec3>(t->actor+0x40);
        float best=0.f;
        shapes(*t,[&](const Contact& candidate,const Hull&){
            const float distance=length2(sub(candidate.center,root));
            if(candidate.hp&&position(candidate.center)&&(!c||distance<best)){
                c=candidate;best=distance;
            }
            return true;
        });
        return c;
    }
    // A wound is a separate damage event, with no second Zanshin inscription,
    // attacker stop or charge. Re-resolve the joint in this physics batch.
    StrikeResult breakWound(const Contact& contact,float motion) noexcept {
        if(busy||!queue||!(motion>=1.f&&motion<=65535.f)||contact.sample!=sample)return {};
        const Target* t=find(contact.token);
        if(!t||t->actor!=contact.actor)return {};
        const auto c=byJoint(*t,contact.joint,true);
        if(!c||!c.hp||c.part!=contact.part)return {};
        return apply(*t,c,1,false,false,1.f,motion);
    }
    StrikeResult strike(std::uint64_t token,U32 joint,int mv,bool nativeAttackerStop=false,float partsBreakRate=1.f) noexcept {
        if(busy || !queue) return {};
        const Target* t=find(token);
        if(!t) return {};
        const Contact c=byJoint(*t,joint,true);
        return c ? apply(*t,c,mv,false,nativeAttackerStop,partsBreakRate) : StrikeResult{};
    }
};
} // detail

using Battle=detail::BasicBattle<detail::Native>;
inline Address activeLocalTachi(Address base) noexcept {
    const auto m=identify(base);
    return detail::Native::supports(m) ? detail::localTachi(m,detail::activeManager(m)) : 0;
}
} // tkls::host
