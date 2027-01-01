#include "combat.h"
#include <cmath>

namespace kls {
namespace {
struct Span {Track track; int pre, start, end;};
struct Strike {int start, end, set, raw, powered, gain;};
struct Entry {int key,last,turn,begin,count,first,phases,sa,ha;};
struct Arc {float vertical,forward,gravity,rate;};
#include "tables.inc"
struct StopPoint {int time,rate;};
struct StopRule {int id, duration, count;StopPoint points[10];};
struct ContactRule {int request; Collision volume;};
struct BlendRule {int from,to,start,length,curve,mode,expiry;};
struct RateKey {int frame;float rate;};
struct RateRule {int clip,count;bool forward;RateKey keys[4];};
struct TurnKey {int frame;float rate;int control;};
struct TurnRule {int clip;Turn settings;int count;TurnKey keys[4];};
#include "host_data.inc"
#include "speed.inc"
const TurnRule* turnRule(int id) noexcept {
    int a=0,b=int(sizeof(turnRules)/sizeof(TurnRule));
    while(a<b){
        const int i=(a+b)/2;
        if(turnRules[i].clip==id)return &turnRules[i];
        if(turnRules[i].clip<id)a=i+1;
        else b=i;
    }
    return nullptr;
}
float movementRate(int id,int f,bool forward,float fallback) noexcept {
    if(f<0)return fallback;
    for(const auto& r:rateRules){
        if(r.clip>id)break;
        if(r.clip!=id||r.forward!=forward)continue;
        if(f<r.keys[0].frame)return 0.f;
        for(int k=1;k<r.count;++k){
            const auto &a=r.keys[k-1],&b=r.keys[k];
            if(f>=b.frame)continue;
            const float t=float(f-a.frame)/float(b.frame-a.frame);
            return a.rate+(b.rate-a.rate)*t;
        }
        return r.keys[r.count-1].rate;
    }
    return fallback;
}
float aimRate(int id,int f) noexcept {
    const TurnRule* rule=turnRule(id);
    if(!rule||!rule->count||f<rule->keys[0].frame)return 0;
    for(int k=1;k<rule->count;++k){
        const auto &a=rule->keys[k-1],&b=rule->keys[k];
        if(f>=b.frame)continue;
        const float w=float(f-a.frame)/float(b.frame-a.frame);
        return a.rate+(b.rate-a.rate)*w;
    }
    return float(rule->keys[rule->count-1].rate);
}
float smooth(float t) noexcept {return t*t*(3.f-2.f*t);}
float resheatheProgress(int tick) noexcept {
    // GU hand-off eases from 7/9 speed to 7/5. Invert the elapsed area
    // between return frames 8 and 16. The complete action is still 24 ticks.
    if(tick<=0)return 0.f;
    if(tick>=24)return 1.f;
    const float scaled=7.f*tick;
    if(scaled<=72.f)return scaled/216.f;
    if(scaled>=128.f)return (scaled-48.f)/120.f;
    float a=0.f,b=1.f;
    for(int n=0;n<18;++n){
        const float x=(a+b)*.5f;
        const float target=72.f+x*(72.f+x*x*(16.f*x-32.f));
        if(target<scaled)a=x;
        else b=x;
    }
    return (1.f+(a+b)*.5f)/3.f;
}
float boundedPositive(float v,float limit) noexcept {
    return v>0.f?(v<limit?v:limit):0.f;
}

const Entry* entry(int clip, bool overrides=true) noexcept {
    const int key=!overrides && (clip==286||clip==287) ? clip+1000 : clip;
    int a=0,b=int(sizeof(entries)/sizeof(Entry));
    while(a<b){
        const int i=(a+b)/2;
        if(entries[i].key==key)return &entries[i];
        if(entries[i].key<key)a=i+1;
        else b=i;
    }
    return nullptr;
}
int clamp(int n,int low,int high) noexcept {return n<low?low:n>high?high:n;}
float axis(float x) noexcept {return x!=x?0.f:x < -1.f?-1.f:x>1.f?1.f:x;}
float mag2(float x,float z) noexcept {return x*x+z*z;}
bool moved(float x,float z,float dead) noexcept {return mag2(x,z)>dead*dead;}
enum Dir {NoneDir, Forward, Back, Left, Right};
Dir direction(float x,float z,float dead) noexcept {
    if(!moved(x,z,dead))return NoneDir;
    if(z*z>x*x)return z>0?Forward:Back;
    return x>0?Right:Left;
}
int riseDirection(int base,float x,float z) noexcept {
    // The right hand turn winds through -pi in local Kiwami axes.
    return base+(z>=0.f?1:x>=0.f?2:3);
}
bool roll(int i) noexcept {return i>=60&&i<=63;}
bool rollLink(int i) noexcept {return i==64||i==65;}
bool one(int i) noexcept {return i==208||(i>=222&&i<=225);}
bool two(int i) noexcept {return i==210||i==216||i==317||(i>=205&&i<=207);}
bool fade(int i) noexcept {return i==202||i==220||i==221;}
bool sheath(int i) noexcept {return i==249||i==250;}
bool holdSpirit(int i,int f,bool overrides) noexcept {
    const int id=!overrides&&(i==286||i==287)?i+1000:i;
    for(const auto& row:spiritStore){
        if(row[0]==id)return f>=row[1]&&f<row[2];
        if(row[0]>id)break;
    }
    return false;
}
bool charge(int i) noexcept {return (i>=275&&i<=279)||i==281||i==283;}
bool roundStored(int i,int frame) noexcept {return (i==213||i==292)&&frame>=weaponOffFrame(i);}
bool focusStart(int i) noexcept {return i>=460&&i<=462;}
bool focusEnd(int i) noexcept {return (i>=467&&i<=469)||i==473;}
bool freeFall(int i) noexcept {return i>=90&&i<=92;}
bool aerial(int i) noexcept {return freeFall(i)||i==340||i==341||i==342||i==343||i==345||i==346||i==348||i==349||i==390||i==391||i==392;}
bool helmAir(int i) noexcept {return i>=232&&i<=236;}
bool isDouble(int variant) noexcept {return variant==Double||variant==DoubleForward;}
int dmg(int mv,int scale) noexcept {return (mv*scale+500)/1000;}
int auraRate(int rank) noexcept {
    constexpr int bonus[]={1000,1050,1075,1100};
    return bonus[clamp(rank,0,3)];
}
int raisedRate(int i) noexcept {
    if(i==288||i==289)return 12;
    if(i==213||i==292||i==293||i==294)return 11;
    return 10;
}
int nextEpoch(int n) noexcept {return n>=0x7ffffffe?1:n+1;}
int phaseKey(int i,int phase) noexcept {
    // Consecutive clips can cover the same physical strike. The phase identity
    // is local to each action except for these explicit continuations.
    if(i==346||i==347)return 1;
    if(i==349||i==351)return 2;
    return phase;
}
} // namespace

Collision collision_set(int set) noexcept {
    int a=0,b=int(sizeof(contactRules)/sizeof(ContactRule));
    while(a<b){
        const int i=(a+b)/2;
        if(contactRules[i].request==set)return contactRules[i].volume;
        if(contactRules[i].request<set)a=i+1;
        else b=i;
    }
    return {};
}
Collision collision(const View& state) noexcept {
    if(state.phase<0)return {};
    // Keep the base RCOL lookup exact. Only the old, opt-in test variant
    // uses an equivalent volume outside the base weapon's request set.
    if(state.clip==252&&state.variant==BlueIai&&state.requestSet>=960&&state.requestSet<=963)
        return collision_set(29+state.requestSet-960);
    return collision_set(state.requestSet);
}
Turn turn(int clip,int frame) noexcept {
    const TurnRule* rule=turnRule(clip);
    Turn out=rule?rule->settings:Turn{};
    out.speedDeg=boundedPositive(movementRate(clip,frame,false,out.speedDeg),720.f);
    return out;
}
Blend transition(int from,int to,int variant,int fromFrame) noexcept {
    Blend b{};
    for(const BlendRule& r:blendRules){
        if(r.to>to)break;
        if(r.to!=to||(r.from!=-1&&r.from!=from))continue;
        if(r.expiry!=-1&&(fromFrame<0||fromFrame>=r.expiry))continue;
        b={r.start,r.length,r.length,r.curve,r.mode,true};
        if(r.from!=-1)break;
    }
    if(!b.matched)return b;
    // Keep contact clocks. Allow at least three displayed frames for entry.
    if(to==251&&isDouble(variant))b.safeFrames=6;
    if(from==251&&to==249&&variant==ReturnBlue)b.safeFrames=0; // 389 includes the outgoing pose.
    // Keep the authored length for diagnostics, trim only host rendering.
    // Counter shells are visible from their first active tick.
    if(variant==RadianceHold||to==226||to==252||to==290)b.safeFrames=0;
    if(roll(to)||(from==61&&rollLink(to)))b.safeFrames=0;
    if(from==230&&to==232&&fromFrame>=94)b.safeFrames=clamp(b.safeFrames,0,2);
    if(from==232&&to==233)b.safeFrames=0;
    if(variant==Flurry&&from==288&&to==288)b.startFrame=20;
    if(const Entry* e=entry(to)){
        for(int i=0;i<e->phases;++i){
            const Strike& s=strikes[e->first+i];
            if(s.end<=b.startFrame)continue;
            const int until=clamp(s.start-b.startFrame,0,b.sourceFrames);
            if(until<b.safeFrames)b.safeFrames=until;
            break;
        }
    }
    return b;
}
int hitstopRateQ16(int id,int tick,int scale,int strength) noexcept {
    constexpr int unit=65536;
    if(tick<0||tick>=90||strength<1||scale<1)return unit;
    const StopRule* profile=nullptr;
    for(const auto& p:stopRules)if(p.id==id){profile=&p;break;}
    if(!profile)return unit;
    scale=clamp(scale,1,2000);
    strength=clamp(strength,1,1000);
    const auto& p=*profile;
    if(tick>=(p.duration*scale+999)/1000)return unit;
    const int left=int(65536000LL*tick/scale);
    if(left>=p.duration*unit)return unit;
    const int right=int(65536000LL*(tick+1)/scale);
    // Signed 64-bit trapezoid integral. Units are Q16 time * Q16 speed.
    // Uncovered time (a final partial wall tick) runs at normal speed.
    std::int64_t twiceArea=2LL*unit*(right-left);
    for(int n=1;n<p.count;++n){
        const StopPoint &a=p.points[n-1],&b=p.points[n];
        const int lo=left>a.time?left:a.time,hi=right<b.time?right:b.time;
        if(hi<=lo)continue;
        const std::int64_t dy=b.rate-a.rate;
        const std::int64_t width=b.time-a.time;
        const auto y=[&](int t){return a.rate+dy*(t-a.time)/width;};
        twiceArea+=(hi-lo)*(y(lo)+y(hi)-2LL*unit);
    }
    const int average=int((twiceArea+(right-left))/(2LL*(right-left)));
    return clamp(unit+(average-unit)*strength/1000,0,unit*2);
}
void HitStop::reset() noexcept {
    profile=age=duration=nativeCredit=openSteps=0;
    nativeSeen=false;
    epoch=phase=-1;lastRate=65536;carry=32768;
}
bool HitStop::trigger(const View& state) noexcept {
    if(!state.clip||state.phase<0||state.mv<=0)return false;
    const int serial=state.strikeEpoch?state.strikeEpoch:state.epoch;
    const int section=phaseKey(state.clip,state.phase);
    if(serial==epoch&&section==phase)return false;
    const auto c=collision(state);
    if(!c.resolved||!c.hitStopFrames||durationPermille<=0||strengthPermille<=0)return false;
    scale=clamp(durationPermille,1,2000);
    strength=clamp(strengthPermille,1,1000);
    profile=c.hitStopId;age=nativeCredit=openSteps=0;nativeSeen=false;
    duration=(c.hitStopFrames*scale+999)/1000;
    epoch=serial;phase=section;
    return true;
}
int HitStop::advance(bool nativeFrozen,int maxSteps) noexcept {
    constexpr int unit=65536;
    const bool live=active();
    int q=live?hitstopRateQ16(profile,age++,scale,strength):unit;
    if(nativeFrozen){
        // A native freeze has already delayed this actor. Credit the movement
        // suppressed by the host against subsequent slowdown of the same hit.
        if(live){nativeCredit+=q;nativeSeen=true;}
        lastRate=0;
        return 0;
    }
    if(live&&nativeCredit>0&&q>unit){
        // Native pauses are never repaid as a speed burst when the source
        // curve has a recovery overshoot.
        nativeCredit+=q-unit;
        q=unit;
    }
    if(live&&nativeCredit>0&&q<unit){
        const int consume=clamp(unit-q,0,nativeCredit);
        nativeCredit-=consume;
        q+=consume;
    }
    lastRate=q;
    carry+=q;
    int steps=clamp(carry/unit,0,clamp(maxSteps,1,2));
    if(live){
        ++openSteps;
        if(nativeSeen&&steps>openSteps)steps=clamp(openSteps,0,2);
        openSteps-=steps;
    }
    carry-=steps*unit;
    // Hosts that cannot execute a second sample can absorb excess recovery
    // during a later slow interval, but never replay it after this profile.
    if(!active()&&carry>=unit)carry%=unit;
    if(carry>90*unit)carry=90*unit;
    return steps;
}
const wchar_t* moveName(int clip,int variant) noexcept {
    switch(variant){
    case BlueSheath:return L"特殊纳刀";
    case Double:return L"二连斩击";
    case DoubleForward:return L"二连斩击";
    case ReturnBlue:return L"回纳";
    case BlueIai:return L"居合拔刀气刃斩【刹那】";
    case RadianceHold:return L"增幅纳刀·光芒";
    case RadianceFlash:return L"相杀斩·一闪";
    case Pursuit:return L"追击逆袈裟斩";
    case Flurry:return L"无双连斩";
    case DashOut:return L"无双居合·突进";
    case DashBack:return L"无双居合·折返";
    case Dividing:return L"气刃分断斩";
    case AirSheathe:return L"空中收刀";
    default:break;
    }
    switch(clip){
    case 0:return L"待机";
    case 1:return L"拔刀";
    case 2:return L"收刀";
    case 3:return L"移动收刀";
    case 90:case 92:return L"下落";
    case 91:return L"跳跃";
    case 60:return L"后滚";
    case 61:return L"前滚";
    case 62:return L"左滚";
    case 63:return L"右滚";
    case 64:return L"前滚接跑";
    case 65:return L"前滚回身";
    case 161:case 165:return L"起身";
    case 162:case 166:return L"起身前进";
    case 163:case 164:case 167:case 168:return L"转身起身";
    case 195:return L"逆袈裟斩";
    case 196:return L"气刃分断斩";
    case 200:return L"踏步斩";
    case 201:return L"直斩";
    case 202:return L"袈裟斩";
    case 205:return L"左移气刃斩Ⅱ";
    case 206:return L"右移气刃斩Ⅱ";
    case 207:return L"后退气刃斩Ⅱ";
    case 208:return L"气刃斩Ⅰ";
    case 209:return L"突刺";
    case 210:return L"气刃斩Ⅱ";
    case 211:return L"上挑斩";
    case 212:return L"气刃斩Ⅲ";
    case 213:return L"气刃大回旋斩";
    case 214:return L"气刃踏步斩";
    case 216:case 317:return L"前进气刃二连斩";
    case 220:return L"右移斩";
    case 221:return L"左移斩";
    case 222:return L"前进气刃斩Ⅰ";
    case 223:return L"左移气刃斩Ⅰ";
    case 224:return L"右移气刃斩Ⅰ";
    case 225:return L"后退气刃斩Ⅰ";
    case 226:return L"见切斩";
    case 230:return L"气刃突刺";
    case 232:return L"登龙起跳";
    case 233:case 234:return L"登龙腾空";
    case 235:case 236:return L"气刃兜割";
    case 237:return L"气刃兜割·落地";
    case 249:case 250:return L"特殊纳刀";
    case 251:return L"居合拔刀斩";
    case 252:return L"居合拔刀气刃斩";
    case 253:return L"纳刀结束";
    case 275:return L"前进气刃蓄力";
    case 276:return L"左移气刃蓄力";
    case 277:return L"右移气刃蓄力";
    case 278:return L"后退气刃蓄力";
    case 279:return L"气刃蓄力";
    case 281:return L"气刃满蓄";
    case 283:return L"气刃斩Ⅲ后蓄力";
    case 285:return L"赤刃斩Ⅰ";
    case 286:return L"前进赤刃斩Ⅰ";
    case 287:return L"后退赤刃斩Ⅰ";
    case 288:return L"赤刃斩Ⅱ";
    case 289:return L"赤刃斩Ⅲ";
    case 290:return L"见切斩·旋";
    case 292:return L"红刃大回旋斩";
    case 293:return L"赤刃旋转斩";
    case 294:return L"后退赤刃旋转斩";
    case 295:return L"练气解放无双斩";
    case 340:case 341:case 350:return L"跳跃斩";
    case 342:case 343:case 344:return L"跳跃气刃斩";
    case 345:case 346:case 347:return L"跳跃气刃二连斩";
    case 348:case 349:case 351:return L"跳跃气刃三连斩";
    case 390:return L"滑行上挑斩";
    case 391:case 392:case 393:return L"滑行气刃斩";
    case 460:return L"集中突刺·无尽";
    case 461:return L"左移集中突刺";
    case 462:return L"右移集中突刺";
    case 465:return L"集中追击";
    case 466:return L"集中突刺·无尽";
    case 467:return L"集中追击·前";
    case 468:return L"集中追击·左";
    case 469:return L"集中追击·右";
    case 473:return L"集中追击·后";
    default:return L"";
    }
}
int weaponOffFrame(int clip) noexcept {
    for(const auto& row:weaponOffKey)if(row[0]==clip)return row[1];
    return -1;
}
int last_frame(int clip) noexcept {const auto* e=entry(clip);return e?e->last:0;}
Window window(int clip,int frame,Track target,bool useOverrides) noexcept {
    Window w{};
    const auto* e=entry(clip,useOverrides);
    if(!e||frame<0||frame>e->last||target>=Track::Count)return w;
    for(int i=e->begin;i<e->begin+e->count;++i){
        const Span s=spans[i];
        if(frame<s.start||frame>=s.end)continue;
        if(s.track==Track::All&&!s.pre)w.generic=true;
        if(s.track!=target)continue;
        if(s.pre)w.pre=true;
        else w.execute=true;
    }
    return w;
}
bool Combat::Set::add(Contact c,unsigned& overflow) noexcept {
    if(!c.target)return false;
    for(int i=0;i<count;++i)if(entries[i].target==c.target)return false;
    if(count==Capacity){++overflow;return false;}
    entries[count++]=c;
    return true;
}
View Combat::view() const noexcept {
    View out=v;
    if(!boostMode()){
        out.boostFrames=out.boostMeter=out.boostEvent=out.flashEvent=out.clashEvent=0;
        out.speed=charge(v.clip)?chargeRate()/100.f:playbackTenths()/10.f;
        out.clashTarget=0;out.clashStagger=false;out.clashStock=out.clashLimit=0;
    }else if(clashArmor>out.armorFrames)out.armorFrames=clashArmor;
    out.clashFrames=offsetRemaining();
    out.clashWindow=out.clashFrames>0;
    out.counterWindow=incomingEnabled();
    out.noHitFrames=noHitRemaining();
    out.invulnerable=out.noHitFrames>0||out.clashWindow;
    // B and directional B share a single cost on entry. The return releases
    // the recovery lock as soon as the blade seats. No per-hit deductions.
    out.staminaLocked=staminaHold>0||v.variant==RadianceHold||
        (v.clip==251&&isDouble(v.variant))||(doubleReturn&&v.clip==249&&v.frame<20);
    out.pending=single.active()||buffered.active()||frozen.active()||wakeQueued||frozenBoost!=0;
    if(const Entry* e=entry(v.clip,options.useOverrides)){
        out.superArmor=v.frame<e->sa;
        out.hyperArmor=v.frame<e->ha;
    }
    const bool hard=out.hyperArmor&&(v.variant==Plain||v.variant==BlueIai);
    out.fullArmor=out.armorFrames>0||out.clashWindow||hard||
        (v.woundConfirmed&&!focusEnd(v.clip))||(v.variant==RadianceFlash&&activeAge<clamp(options.flashEnd,0,53))
        ||v.variant==DashOut||v.variant==DashBack;
    out.armor=out.fullArmor||((v.clip==230||helmAir(v.clip)||v.clip==237)&&out.superArmor);
    out.auraMaxFrames=duration(v.aura);
    out.auraMaxHoldFrames=v.aura==3?prolong(clamp(options.redHoldFrames,0,36000)):0;
    out.boosted=out.boostFrames>0;
    out.seatingDouble=doubleReturn&&v.clip==249;
    out.chargeReady=charge(v.clip)&&v.charge==4;
    if(charge(v.clip)){
        out.chargePose=clamp(chargeAt/100,0,228);
        out.chargeFill=out.chargeReady?1.f:chargeAt/17400.f;
    }
    if(redChargeFrames>0&&out.armor)out.damageTakenRate=redChargeDamageTaken;
    out.rootScale=(doubleReturn||isDouble(v.variant)||(v.clip==230&&jumpReady&&options.stopOnThrustHit))?0.f:1.f;
    const int distanceLevel=clamp(options.evadeExtender,0,3);
    if((v.clip==226||v.clip==290)&&v.frame<=clamp(options.evadeExtenderEnd,0,v.lastFrame))
        out.rootScale*=(v.clip==290?redMikiriDistance:mikiriDistance)[distanceLevel]/100.f;
    out.rollDistanceRate=rollDistance[distanceLevel]/100.f;
    if(roll(v.clip))out.rootScale*=out.rollDistanceRate;
    out.staminaDrain=v.variant==RadianceHold;
    if(out.staminaDrain&&(v.clip==250||v.frame>=30))out.rootScale=0;
    if(v.variant==DashOut||v.variant==DashBack||dashReturning)out.rootScale=0;
    out.spiritStep=stage;
    out.activeFrames=activeAge;
    out.powered=paid;
    out.attackRate=factor(v.clip)/1000.f;
    out.mv=scaled(out.rawMv,out.clip);
    if(out.clip==252&&out.countered&&(v.variant==Plain||v.variant==BlueIai))out.counterPartsBonus=iaiBreakBonus;
    return out;
}
void Combat::sync(unsigned held) noexcept {
    previous=held;
    single=buffered=frozen={};
    rtTime=0;
    rtArmed=false;
    wakeQueued=frozenLanding=false;
    frozenBoost=0;
}
void Combat::reset() noexcept {
    const int generation=nextEpoch(v.epoch);
    const Options settings=options;
    *this=Combat{};
    options=settings;
    v.epoch=generation;
}
void Combat::interrupt() noexcept {
    // A real interruption ends active collisions and pending helmbreaks.
    // Confirmed Iai slashes already embedded in targets keep their own timer.
    if(v.clip>=235&&v.clip<=237&&!helmPaid&&helmAura>0){
        setAura(v.aura-1);
        helmPaid=true;
    }
    enter(0);
    v.airWorldX=v.airWorldZ=v.lateralDeltaMeters=v.forwardDeltaMeters=0;
    v.armorFrames=redChargeFrames=v.rollFrames=staminaHold=0;
    v.staminaCost=0;
    helmQ.age=releaseQ.age=-1;
    releaseQ.epoch=0;
    for(auto& d:issued)d={};
    helm.count=release.count=flurryTargets.count=0;
    boostHits=0;startup=clashArmor=0;
    standalone=entryClash=clashUsed=false;clashOwner=0;
    sync(previous);
}
int Combat::prolong(int ticks) const noexcept {
    const int rate=prolongRate[clamp(options.powerProlonger,0,3)];
    return int((std::int64_t(ticks)*rate+5)/10);
}
int Combat::chargeRate() const noexcept {
    // The 279 HunterBasic multiplier only affects the wind-up. At 1.3x
    // the product is 1.43, so keep hundredths rather than rounding to 1.4.
    return chargeVelocity*((v.clip==279&&v.frame>=30&&v.frame<228)?11:10);
}
int Combat::playbackTenths() const noexcept {
    if(v.clip==2||v.clip==3||(v.clip==249&&v.variant!=RadianceHold&&v.variant!=ReturnBlue&&!doubleReturn))
        return quickSheatheRate[clamp(options.quickSheathe,0,3)];
    return boostMode()&&v.boostFrames>0?raisedRate(v.clip):sourceTenths(v.clip,v.frame);
}
int Combat::duration(int rank) const noexcept {
    const int d=rank==3?options.redFrames:rank==2?options.yellowFrames:rank==1?options.whiteFrames:0;
    return rank>0?prolong(clamp(d,1,0x3fffffff)):0;
}
void Combat::setAura(int rank) noexcept {
    if(v.aura==3&&rank<3)v.gauge=0;
    v.aura=clamp(rank,0,3);
    v.auraFrames=duration(v.aura);
    v.auraHoldFrames=v.aura==3?prolong(clamp(options.redHoldFrames,0,36000)):0;
    if(v.aura==3)v.gauge=100;
    redUses=redIaiUses=0;
}
void Combat::raise() noexcept {
    if(v.aura<3){setAura(v.aura+1);return;}
    constexpr int seconds[]={10,5,3,0};
    const bool iai=v.clip==252&&v.variant!=RadianceFlash;
    const int sec=iai?(redIaiUses==0?10:0):seconds[clamp(redUses,0,3)];
    if(iai)redIaiUses=1;
    else{
        if(!redUses)v.auraHoldFrames=prolong(clamp(options.redHoldFrames,0,36000));
        redUses=clamp(redUses+1,0,3);
    }
    v.auraFrames=clamp(v.auraFrames+60*sec,0,duration(3));
}
void Combat::gain(int value) noexcept {
    if(value<=0)return;
    v.gauge+=float(value);
    if(v.gauge>100)v.gauge=100;
    lastPassiveGain=300;
}
bool Combat::incomingEnabled() const noexcept {
    if(v.variant==RadianceFlash)return false;
    if(v.variant==DashOut||v.variant==DashBack)return false;
    if(!counterLive)return false;
    const int start=v.clip==290?clamp(options.redCounterStart,0,60):0;
    return activeAge>=start&&activeAge<start+(v.clip==252?iaiLife:foresightLife);
}
int Combat::noHitRemaining() const noexcept {
    if(recovery(v.clip))return clamp(riseProtection[v.clip-161]-v.frame,0,riseProtection[v.clip-161]);
    // beginDodgeNoHit runs on entry. Only the success shell waits for
    // _ActionTrg1. A foresight with no spirit uses DODGE_TYPE.NORMAL.
    const int level=clamp(options.evadeWindow,0,5);
    if(!counterLive){
        if(v.clip==226&&v.variant==Plain)
            return clamp(normalNoHit[level]-activeAge,0,normalNoHit[level]);
        return v.rollFrames;
    }
    if(v.clip==252)return clamp(iaiLife-activeAge,0,iaiLife);
    const int base=v.clip==290?redMikiriNoHit[level]:mikiriNoHit[level];
    const int frames=clamp(options.foresightNoHitFrames<0?base:options.foresightNoHitFrames,foresightLife,180);
    return clamp(frames-activeAge,0,frames);
}
int Combat::offsetRemaining() const noexcept {
    if(!boostMode())return 0;
    if(v.variant==RadianceFlash){
        const int end=clamp(options.flashEnd,0,53);
        return activeAge>=clamp(options.flashStart,0,end)&&activeAge<end?end-activeAge:0;
    }
    return startup;
}
bool Combat::offset(Token attacker) noexcept {
    // A multi-hit from the locked attacker remains protected. It grants one
    // clash, one rank and one resistance increment, irrespective of hit count.
    if(clashUsed)return attacker==clashOwner;
    clashUsed=true;clashOwner=attacker;
    v.clashTarget=attacker;v.clashEvent=nextEpoch(v.clashEvent);
    v.clashStock=v.clashLimit=0;v.clashStagger=false;
    const int armor=clamp(options.clashArmorFrames,0,240);
    if(clashArmor<armor)clashArmor=armor;
    if(v.variant==RadianceHold)entryClash=true;
    else if(v.variant==RadianceFlash){
        v.confirmed=v.countered=true;
        if(!entryClash)raise();
    }
    if(!attacker)return true;
    Resistance* target=nullptr;
    for(auto& row:resistance){
        if(row.target==attacker){target=&row;break;}
        if(!row.target&&!target)target=&row;
    }
    if(!target){
        target=&resistance[replaceResistance];
        replaceResistance=(replaceResistance+1)%Capacity;
    }
    if(target->target!=attacker)*target={attacker,0,1};
    target->stock=options.staggerAlways?target->limit:clamp(target->stock+90,0,target->limit);
    v.clashStock=target->stock;v.clashLimit=target->limit;
    v.clashStagger=target->stock==target->limit;
    return true;
}
bool Combat::confirmStagger(Token attacker,int event) noexcept {
    if(!boostMode()||!attacker||attacker!=v.clashTarget||!v.clashStagger||event!=v.clashEvent)return false;
    for(auto& row:resistance)if(row.target==attacker){
        row.stock=0;
        row.limit=clamp(row.limit+150,1,601);
        v.clashStagger=false;
        v.clashStock=0;v.clashLimit=row.limit;
        return true;
    }
    return false;
}
bool Combat::incoming(Token attacker,bool eligible) noexcept {
    const bool shell=incomingEnabled();
    if((!shell||v.countered)&&eligible&&offsetRemaining()>0&&offset(attacker))return true;
    if(!shell)return noHitRemaining()>0;
    if(!v.countered){
        v.countered=true;
        if(boostMode()&&(v.clip==226||v.clip==290))
            boostLink=clamp(options.boostLinkFrames,0,180);
        const int armor=v.clip==252?iaiGuard:foresightGuard;
        if(v.armorFrames<armor)v.armorFrames=armor;
        confirmed();
    }
    return true;
}
void Combat::confirmed() noexcept {
    if(!v.countered||!hitOnce||v.confirmed)return;
    if(v.clip==226){
        gain(100);
    }else if(v.clip==290){
        // Only the returning second slash opens the successful follow-up.
        if(!(gainMask&2))return;
        if(v.aura==3)v.auraFrames=clamp(v.auraFrames+redCounterRefund,0,duration(3));
    }else if(v.clip==252&&v.variant!=RadianceFlash){
        // Fill only after both the incoming counter and our return hit.
        raise();
        gain(100);
        iaiQ.targets=drawn;
        iaiQ.next=0; iaiQ.age=0; iaiQ.epoch=v.epoch; iaiQ.aura=v.aura;
        iaiQ.scale=factor(252,iaiQ.aura);
        iaiQ.instant=v.variant==BlueIai;
    }else return;
    v.confirmed=true;
}
int Combat::factor(int clip,int rank) const noexcept {
    int k=options.auraDamage?auraRate(rank<0?entryAura:rank):1000;
    if(dryCharge&&clip==v.clip)k=(k*dryChargePercent+50)/100;
    if((clip==226||clip==290)&&v.countered)k=(k*13+5)/10;
    // Apply once before final MV rounding. Native actions bypass this
    // function. Helm Breaker and Spirit Release retain their own scaling.
    if(clip>=195&&clip!=295&&!(clip>=232&&clip<=237))
        k=(k*clamp(options.wildDamagePercent,50,200)+50)/100;
    if(!options.ascendance)return k;
    const bool boostOn=boostMode()&&v.boostFrames>0;
    if(boostMode()&&(clip==295||(clip>=232&&clip<=237))){
        k=(k*(clip==295?releaseScale:helmScale)+500)/1000;
    }else if(boostOn){
        const int pct=(clip==288||clip==289||clip==213||clip==292||clip==293||clip==294)?125:105;
        k=(k*pct+50)/100;
    }
    return k;
}
int Combat::scaled(int raw,int clip) const noexcept {return dmg(raw,factor(clip));}
void Combat::emit(Pending& p,int clip,int phase,int mv) noexcept {
    // An Iai mark belongs to every valid victim. Kabutowari has exactly
    // seven slots, filled in contact order and padded with the final entry.
    // Release creates one spatial shell per tick, not one for each victim.
    if(!p.targets.count)return;
    const int anchor=clip==237?clamp(phase-1,0,p.targets.count-1):0;
    const int limit=clip==237||clip==295?anchor+1:p.targets.count;
    for(int i=anchor;i<limit;++i){
        if(size==Queue){++v.overflows;return;}
        const Contact& c=p.targets.entries[i];
        auto& damage=queue[(head+size)%Queue];
        damage={c.target,c.joint,dmg(mv,p.scale),clip,phase,p.aura,p.epoch,mv};
        // setupKabutowariShell uses 1/3/5 and replaces just index count-1
        // with the matching 2/4/6. The final part-break ratio differs.
        if(clip==237)damage.shellSet=2*clamp(p.aura,1,3)-int(phase<helmCount);
        if(clip==252&&phase==1){
            damage.shellSet=(p.instant?121:6)+clamp(p.aura,1,3);
            damage.counterPartsBonus=iaiBreakBonus;
        }
        if(clip==295)damage.shellSet=12+((phase-3)&3);
        if(damage.shellSet>=122&&damage.shellSet<=124)damage.partsBreakRate=1.5f;
        else if(damage.shellSet>=0&&damage.shellSet<=16)damage.partsBreakRate=shellParts[damage.shellSet];
        ++size;
    }
}
bool Combat::pop(Damage& out) noexcept {
    if(size<=0){lastPopped={};return false;}
    lastPopped=out=queue[head];
    if(out.clip==295&&out.phase>=3&&out.phase<=14)issued[out.phase-3]=out;
    head=(head+1)%Queue;
    --size;
    return true;
}
bool Combat::confirmDamage(const Damage& d) noexcept {
    // A stale monster generation must never restore spirit. Hosts that have
    // rejected a strike simply drop it and pop the next pending contact.
    auto& prior=d.clip==295&&d.phase>=3&&d.phase<=14?issued[d.phase-3]:lastPopped;
    if(!d.target||prior.target!=d.target||prior.joint!=d.joint||prior.epoch!=d.epoch||
       prior.clip!=d.clip||prior.phase!=d.phase||prior.shellSet!=d.shellSet||prior.mv!=d.mv)return false;
    prior={};
    lastPassiveGain=300;
    if(d.clip!=237&&d.clip!=295)return false;
    Pending& p=d.clip==237?helmQ:releaseQ;
    if(p.epoch!=d.epoch||d.phase<0||d.phase>14||d.shellSet<1||d.shellSet>15)return false;
    const unsigned bit=1u<<d.phase;
    if((p.rewarded&bit)!=0)return false;
    p.rewarded|=bit;
    gain(shellGain[d.shellSet]);
    return true;
}
void Combat::armWound(Token id,std::uint32_t joint) noexcept {
    if(breakCount>=Capacity){++v.overflows;return;}
    int ordinal=1;
    for(int i=0;i<weakParts.count-1;++i)if(weakParts.entries[i].target==id)++ordinal;
    breaks[breakCount++]={id,joint,ordinal,v.clip,v.epoch};
    if(breakDelay<0)breakDelay=18; // wp03 _WeakPointBreakFirstDelayTime = 0.3 s
    if(!breakDelay)deliverWounds(); // _WeaskPointBreakContinueDelayTime = 0
}
void Combat::deliverWounds() noexcept {
    for(int i=0;i<breakCount;++i){
        const auto& b=breaks[i];
        // wp03weakpointbreakrate, normalized to the common RawScarVital
        // of 100. The 3..10 keys interpolate 0.8 -> 1.0. The host maps
        // this independent break damage onto a native enemy receipt.
        const int n=clamp(b.ordinal,1,10);
        const int points=n==1?30:n==2?50:80+(20*(n-3)+3)/7;
        if(size==Queue){++v.overflows;break;}
        queue[(head+size++)%Queue]={b.token,b.joint,points,b.clip,b.ordinal,0,b.epoch,points};
    }
    breakCount=0;
}
void Combat::delays() noexcept {
    if(breakDelay>0&&!--breakDelay)deliverWounds();
    if(iaiQ.age>=0&&++iaiQ.age>=iaiDelay){
        // WP03_Shell rows 122..124 are independent of the base 7..9.
        constexpr int instantPulse[]={0,58,75,89};
        emit(iaiQ,252,1,(iaiQ.instant?instantPulse:iaiPulse)[iaiQ.aura]);
        iaiQ.age=-1;
    }
    if(helmQ.age>=0&&++helmQ.age>=helmDelay+helmInterval*helmQ.next){
        emit(helmQ,237,1+helmQ.next,helmPulse[helmQ.aura]);
        if(++helmQ.next==helmCount)helmQ.age=-1;
    }
    if(releaseQ.age>=0){
        // Only the first unexpired timer loses time on an update. Its
        // overshoot is discarded. Each following 35 ms timer needs 3 ticks
        // at 60 Hz. The four authored shell types repeat in source order.
        const int threshold=releaseQ.next?releaseHundredths:6;
        if(++releaseQ.age*100>=threshold){
            releaseQ.scale=factor(295,v.aura);
            emit(releaseQ,295,3+releaseQ.next,releasePulse[releaseQ.next&3]);
            releaseQ.age=++releaseQ.next>=releaseCount?-1:0;
        }
    }
}
void Combat::clearBoost() noexcept {
    // Revoke pending activation and prior stock as well as fresh input.
    // A B double's return is a Blue Iai state, independent of the meter.
    if(v.boostEvent||v.clashEvent||v.flashEvent||v.boostFrames||startup){
        if((v.variant>=RadianceHold&&v.variant<=Dividing)||dashReturning)enter(0);
        v.boostEvent=v.flashEvent=v.clashEvent=v.clashStock=v.clashLimit=0;
        v.clashTarget=clashOwner=0;v.clashStagger=clashUsed=entryClash=standalone=false;
        fireQueued=holdUsingRB=false;
        helmScale=releaseScale=1000;
        flurryTargets.count=boostHits=0;
        for(auto& r:resistance)r={};
        replaceResistance=0;
    }
    startup=clashArmor=boostAge=boostLink=frozenBoost=passive=0;
    v.boostMeter=v.boostFrames=0;
    if(buffered.kind==Track::Sheath&&(buffered.buttons&(RB|Boost)))buffered={};
    if(frozen.kind==Track::Sheath&&(frozen.buttons&(RB|Boost)))frozen={};
}
void Combat::clocks(unsigned held,int art) noexcept {
    if(v.armorFrames>0)--v.armorFrames;
    if(v.rollFrames>0)--v.rollFrames;
    if(staminaHold>0)--staminaHold;
    if(redChargeFrames>0)--redChargeFrames;
    if(startup>0)--startup;
    if(clashArmor>0)--clashArmor;
    if(boostLink>0&&frozenBoost!=1)--boostLink;
    if(boostAge<36000)++boostAge;
    if(v.aura>0&&v.auraFrames>0){
        // Source action flag 0x34 suppresses expiry, not the clock.
        // Aerial and landing updates renew the flag, the thrust does not.
        const bool locked=helmAir(v.clip)||v.clip==237;
        if(v.auraHoldFrames>0)--v.auraHoldFrames;
        else if(v.auraFrames==1){if(!locked)setAura(v.aura-1);}
        else --v.auraFrames;
    }
    if(releaseDebt>0&&--releaseDebt==0)setAura(v.aura-1);
    if(v.regenFrames>0||art){
        // Small iai retains its own lifetime. Only the stronger rate
        // applies, with no tail added by an art that was just released.
        if(v.regenFrames>0)--v.regenFrames;
        v.gauge+=(art==2?200.f:100.f)/900.f;
        if(v.gauge>99.999f)v.gauge=100.f;
        lastPassiveGain=300;
    }else if(charge(v.clip)){
        lastPassiveGain=300;
    }else if(--lastPassiveGain<=0){
        // _RenkiReduce: a discrete .05 after each 5 s without a hit.
        lastPassiveGain=300;
        if(v.aura<3)v.gauge=v.gauge>5.f?v.gauge-5.f:0.f;
    }
    if(v.aura==3)v.gauge=100;
    if(!options.ascendance){v.blueFrames=0;v.blue=readyBlue=false;}
    if(!boostMode())clearBoost();
    else if(v.boostFrames>0){
        const bool paused=options.pauseBoostOnCharge&&charge(v.clip)&&(held&RT)&&!exhaustedNow;
        if(v.variant!=RadianceHold&&!paused)--v.boostFrames;
        passive=0;
    }else if(v.boostMeter<300&&++passive>=60){
        passive=0;
        ++v.boostMeter;
    }
    if(wakeTime>0)--wakeTime;
    delays();
}
void Combat::armRelease() noexcept {
    // Lock once at the authored trigger. A successful cut is a stronger
    // contact than the inherited red helm. No mark survives a new action.
    if(!release.count){
        const auto marked=releaseCut.target?releaseCut:helmMark;
        if(marked.target)release.entries[release.count++]=marked;
    }
    releaseQ.targets=release;releaseQ.rewarded=0;
    releaseQ.next=0; releaseQ.age=release.count?0:-1; releaseQ.aura=entryAura; releaseQ.epoch=v.epoch;
    releaseQ.scale=factor(295);
}
bool Combat::collect(Token target,std::uint32_t joint,bool boss,bool oldGone) noexcept {
    if(!target||v.clip!=295||!v.releaseQuery||v.phase<0||v.phase>=3)return false;
    if(release.count&&releaseAnchor()!=target){
        if(releaseQ.epoch==v.epoch)return false;
        if(!oldGone&&(!boss||releaseBoss))return false;
        release.count=0;releaseMarks=0;
    }
    const unsigned bit=1u<<v.phase;
    if(releaseMarks&bit)return false;
    releaseBoss=boss;
    releaseMarks|=bit;
    release.entries[release.count++]={target,joint};
    if(releaseQ.age>=0&&releaseQ.epoch==v.epoch)releaseQ.targets=release;
    return true;
}
Token Combat::thrustPoint() const noexcept {
    return focusStart(v.clip)&&v.phase==0&&v.requestSet==37&&v.woundConfirmed&&
           focusHit&&!pointPaid?focusMark.target:0;
}
int Combat::pointValue(Token target,std::uint32_t joint) const noexcept {
    if(!target||target!=thrustPoint())return 0;
    int k=0;
    while(k<pointCount&&pointJoints[k]!=joint)++k;
    if(k==pointCount)return 0;
    // wp03_00 460..462: sets 37 and 100 are both 26. Set 100 has no
    // independent meter, hitstop or wound count.
    return scaled(v.rawMv,v.clip);
}
bool Combat::confirmPoint(Token target,std::uint32_t joint) noexcept {
    if(!pointValue(target,joint))return false;
    pointPaid=true;return true;
}
void Combat::retryFocus(Token target) noexcept {
    // A missing native shape does not spend this phase. A submitted
    // strike, even if it paid only part durability, must never replay.
    if(!target||v.phase<0||(!focusStart(v.clip)&&v.clip!=466&&!focusEnd(v.clip)))return;
    for(int n=0;n<seen.count;++n)if(seen.entries[n].target==target){
        seen.entries[n]=seen.entries[--seen.count];break;
    }
}
bool Combat::canClaimOpening(Token target,std::uint32_t joint) const noexcept {
    if(!acceptsOpening(target)||v.phase<0)return false;
    if(!focusStart(v.clip)&&!((v.clip==466||focusEnd(v.clip))&&focusHit&&v.woundConfirmed))return false;
    const int shift=clamp(options.jointPartShift,0,31);
    for(int k=0;k<weakParts.count;++k){
        const auto& h=weakParts.entries[k];
        if(h.target==target&&(h.joint>>shift)==(joint>>shift))return false;
    }
    return true;
}
int Combat::hit(Token target,std::uint32_t joint,bool weak) noexcept {
    if(!target||v.phase<0)return -1;
    const int i=v.clip;
    const Contact contact{target,joint};
    if(weak&&canClaimOpening(target,joint)){
        weakParts.entries[weakParts.count++]=contact;
        ++weakCount;
        focusHit=v.woundConfirmed=true;
        // Initial wounds pay at the 466 strike. Later physical contacts
        // grant one level each even if their enemy already took this cut.
        if((focusEnd(i)||i==466)&&v.aura<3)raise();
    }
    if(!seen.add(contact,v.overflows))return -1;
    lastPassiveGain=300; // Also refreshes for attacks that give no spirit.
    const int amount=scaled(v.rawMv,i);
    const int bit=1<<phaseKey(i,v.phase);
    const bool fresh=(gainMask&bit)==0;
    gainMask|=bit;
    const bool first=!hitOnce;
    hitOnce=true;
    if(i==235||i==237){
        if(!helm.count&&!helmPaid)helmAura=v.aura;
        if(helm.count<helmCount)helm.entries[helm.count++]=contact;
        return 0;
    }
    // 53..55 are direct cuts. Set 56 is sampled independently by the host.
    if(boostMode()&&(amount>0||weak)){
        v.boostMeter=clamp(v.boostMeter+(weak?25:12),0,300);
        if(weak&&v.boostFrames>0)v.boostFrames=clamp(options.boostFrames,1,36000);
    }
    if(isDouble(v.variant)){
        if(fresh)gain(10);
    }else if(v.variant==RadianceFlash||v.variant==Pursuit){
        if(first)gain(50);
    }else if(v.variant==Flurry){
        if(fresh&&boostHits<8)++boostHits;
        flurryTargets.add(contact,v.overflows);
    }else if(v.variant==DashOut||v.variant==DashBack){
        flurryTargets.add(contact,v.overflows);
    }else if(i==252){
        drawn.add(contact,v.overflows);
        confirmed();
        if(v.confirmed&&iaiQ.age>=0&&iaiQ.epoch==v.epoch)iaiQ.targets=drawn;
    }else if(i==226||i==290){
        if(i==226&&!paid&&first)gain(10);
        confirmed();
    }else if(i==251){
        if(first)v.regenFrames=900;
    }else if(i==213||i==292||i==293||i==294){
        if(first&&(i==213||i==292||v.aura==3))raise();
    }else if(i==230){
        if(first&&v.aura>0){
            jumpReady=true;
            helmAura=v.aura;
        }
    }else if(focusStart(i)){
        if(first)gain(10);
    }else if(fresh){
        const auto* e=entry(i,options.useOverrides);
        if(e&&v.phase<e->phases){
            const Strike& s=strikes[e->first+v.phase];
            if((i>=195&&i<=202)||i==209||i==211||i==220||i==221||
               i==340||i==341||i==350||i==390||(!paid&&s.raw!=s.powered))gain(s.gain);
        }
    }
    return amount;
}

void Combat::enter(int i,float x,float z,int variant) noexcept {
    const int old=v.clip;
    const bool endedOff=!i&&roundStored(old,v.frame);
    boostLink=0;
    const Blend plan=transition(old,i,variant,v.frame);
    // An early exit must still pay for a committed descent. The landing clip
    // can start at F6, so F20 sheathe can precede the 15-tick cost by one.
    // A pre-trigger interruption pays the second level on exit. After
    // ActionTrg1 the handling timer owns the payment, even on interruption.
    if(old==295&&i!=295&&v.frame<80)setAura(v.aura-1);
    if(old==237&&i!=237&&!helmPaid&&helmAura>0){
        setAura(v.aura-1);
        helmPaid=true;
    }
    const bool keep=(old==317&&i==216)||(aerial(old)&&i>=340&&i<=393
        &&i!=340&&i!=342&&i!=345&&i!=348&&i!=390&&i!=391);
    const bool blueCarry=old==249&&i==250;
    doubleReturn=variant==ReturnBlue&&isDouble(v.variant);
    if(v.variant!=RadianceHold||variant!=RadianceHold){
        walkIntent=false;walkMeters=0;holdUsingRB=fireQueued=false;
    }
    v.dashFacing=false;v.dashYaw=0;
    dashReturning=v.variant==DashBack&&variant==ReturnBlue;
    if(variant!=Flurry)flurryExit=false;
    const bool preserveCharge=charge(i)&&charge(old);
    if(i!=237&&old==237&&i!=295&&i!=249&&i!=460&&i!=461&&i!=462)helmQ.age=-1;
    if(i!=0)wakeTime=v.rollFrames=0;
    if(i!=249&&i!=250){
        readyBlue=v.blue=false;
        v.blueFrames=0;
    }else if(!blueCarry){
        sheathTime=0;
        readyBlue=options.ascendance&&variant!=RadianceHold&&
            (variant==BlueSheath||variant==ReturnBlue||(boostMode()&&v.boostFrames>0));
        v.blue=false; v.blueFrames=0;
    }
    v.clip=i; v.epoch=nextEpoch(v.epoch); v.frame=plan.startFrame; v.lastFrame=last_frame(i);
    v.directionX=x; v.directionZ=z; v.variant=variant;
    v.confirmed=v.countered=false;
    if(variant==RadianceFlash){
        v.flashEvent=nextEpoch(v.flashEvent);
        startup=0;
        clashOwner=0;clashUsed=false;
        if(entryClash){
            v.confirmed=v.countered=true;
            raise();
        }
    }else if(variant!=RadianceHold)entryClash=false;
    v.dodge=false;v.forceSheathe=endedOff;
    v.woundConfirmed=false;
    v.phase=-1;
    v.rawMv=0;
    if(!keep){
        v.strikeEpoch=v.epoch;
        seen.count=0; lastPhase=-1; gainMask=0;
        hitOnce=paid=false;
        entryAura=v.aura;
    }
    if(!preserveCharge){
        v.charge=0;
        chargeReleased=false;chargeSubframe=0;
    }

    // A normal jump attack inherits its takeoff. A powered jump spirit
    // slash may launch again. A change to a ground clip ends this arc.
    if(!aerial(i)&&variant!=AirSheathe)terrainArc=0;
    if(i==232||(!helmAir(i)&&variant!=AirSheathe&&!terrainArc)){
        airAge=0;virtualLanded=false;
        v.verticalMeters=v.verticalVelocity=0.f;
        driftX=driftZ=0.f;
    }else if(i==233&&options.virtualFlight){
        v.verticalMeters=boundedPositive(options.climbMeters,50.f);
        v.verticalVelocity=jumpArc.vertical;
        driftX=driftZ=0.f;
        airAge=0;virtualLanded=false;
    }
    if(options.virtualFlight){
        if(i==90){terrainArc=90;v.verticalVelocity=ledgeFall.vertical;}
        if(i==91){terrainArc=91;v.verticalVelocity=slopeJump.vertical;}
        if(terrainArc&&(i==345||i==348)){
            terrainArc=i==348?348:v.aura==2?346:345;
            v.verticalVelocity=i==348?spiritJumpRed.vertical:
                v.aura==2?spiritJumpYellow.vertical:spiritJumpWhite.vertical;
        }
    }
    if(i!=230)jumpReady=false;
    if(i==230||i==232){
        helm.count=0;
        helmPaid=false;
        if(i==230){
            helmAura=0;
            helmScale=boostMode()?(v.boostFrames>0?1700:options.enhancedFinishers?1200:1000):1000;
        }
    }
    if(i==237)helmPaid=false;
    if(i==295){
        release.count=0;releaseMarks=0;releaseBoss=false;
        releaseCut={};helmMark={};
        if(old==237&&helmAura==3&&helm.count)helmMark=helm.entries[0];
        for(auto& d:issued)d={};
        releaseQ.epoch=0;
        releaseScale=boostMode()?(v.boostFrames>0?1700:options.enhancedFinishers?1200:1000):1000;
        releaseQ.age=-1;
    }
    if(i==252&&variant!=RadianceFlash&&variant!=DashOut&&variant!=DashBack){
        drawn.count=0;
        iaiQ.age=-1;
    }
    if(i!=466&&!focusEnd(i)){
        if(!breakCount)breakDelay=-1;
        registeredWounds=weakParts.count=weakCount=pointCount=0;focusMark={};pointPaid=false;
        focusHit=false;
    }
    buffered=single=frozen={};
    activeAge=speedRemainder=0;
    if(!preserveCharge)sequenceAge=0;
    if(!keep){
        const bool released=charge(old)&&(one(i)||two(i)||i==212||i==213||i==292||variant==Dividing);
        if(released&&entryAura==3){
            redChargeFrames=redChargeGuard;
            if(v.armorFrames<redChargeGuard)v.armorFrames=redChargeGuard;
        }
        int cost=0;
        if(one(i))cost=10;
        if(two(i))cost=15;
        if(i==212||variant==Dividing)cost=25;
        if(i==213||i==292||i==214||i==345||i==348||i==391)cost=20;
        if(i==342)cost=15;
        if(i==230)cost=10;
        if(cost>0){
            paid=v.aura==3||v.gauge+0.0001f>=float(cost);
            if(paid&&v.aura!=3){
                v.gauge-=float(cost);
                if(v.gauge<0)v.gauge=0;
            }
        }
        dryCharge=released&&!paid;
    }
    if(one(i)||i==342||i==343||i==344)stage=1;
    else if(two(i)||i==214||focusEnd(i)||i==345||i==346||i==347||i==351)stage=2;
    else if(i==212||variant==Dividing||i==348||i==349||i==391||i==392||i==393)stage=3;
    else if(i==251&&!isDouble(variant))stage=1;
    else if(i!=209&&i!=211&&!charge(i))stage=0;
    focusCounter=i==290&&v.focus;
    if(i==251&&isDouble(variant))v.staminaCost+=doubleCost();
    if(roll(i)){
        v.staminaCost+=rollStamina*(10-clamp(options.constitution,0,5))/10.f;
        v.armorFrames=redChargeFrames=0;
    }
    if(i==226||i==290){
        v.staminaCost+=mikiriStamina*(10-clamp(options.constitution,0,5))/10.f;
        staminaHold=1+clamp(options.staminaRecoveryDelay,0,180);
        counterLive=i==290||v.gauge>0;
        paid=counterLive;
        if(i==226)v.gauge=0;
        if(i==290&&v.aura==3){
            v.auraFrames=clamp(v.auraFrames-redCounterLoss,1,duration(3));
            if(v.auraFrames==1)v.auraHoldFrames=0;
        }
    }else counterLive=i==252&&(variant==Plain||variant==BlueIai);
    if(i==0){
        v.charge=0;v.variant=Plain;stage=0;
        // Natural recovery must not lose an unspent held trigger. A menu,
        // stagger or change of hand state still fences it through sync().
        if(old==2||old==3||old==253||old==295||sheath(old)||endedOff){
            rtArmed=false;rtTime=0;
        }
        chargeAt=0;
    }
    canWarmup=false;
    if(isDouble(variant))sequenceAge=0;
    if(i==253&&variant!=AirSheathe)v.forceSheathe=true;
    updatePhase();
}

void Combat::updatePhase() noexcept {
    const auto* e=entry(v.clip,options.useOverrides);
    v.partsBreakRate=1.f;
    v.phase=-1; v.requestSet=-1; v.rawMv=0; v.releaseQuery=false; v.aimTurn=false; v.aimRate=0;
    const int i=v.clip,f=v.frame;
    v.rootForwardRate=1.f;
    v.speed=charge(v.clip)?chargeRate()/100.f:playbackTenths()/10.f;
    if(!e)return;
    v.aimTurn=f<e->turn||i==234||i==250||charge(i)||v.variant==RadianceHold;
    v.rootForwardRate=movementRate(i,f,true,1.f);
    v.aimRate=aimRate(e->key,f);
    if(roll(i)){
        const int tickLimit=options.rollNoHitFrames<0?normalNoHit[clamp(options.evadeWindow,0,5)]:clamp(options.rollNoHitFrames,0,120);
        v.rollFrames=clamp(tickLimit-activeAge,0,tickLimit);
        v.aimTurn=v.aimRate>0.f;
        if(f<rollRegenLock[i-60])staminaHold=1+clamp(options.staminaRecoveryDelay,0,180);
    }
    if(!v.aimRate&&(i==234||i==250||charge(i)||v.variant==RadianceHold))v.aimRate=1.f;
    if(isDouble(v.variant)){
        const int cut=activeAge-(v.variant==DoubleForward?25:0);
        if(cut>=13&&cut<19){v.phase=0;v.rawMv=18;}
        if(cut>=33&&cut<38){v.phase=1;v.rawMv=13;}
    }else if(v.variant==RadianceFlash){
        if(activeAge>=8&&activeAge<23){v.phase=0;v.rawMv=60;}
    }else{
        for(int p=0;p<e->phases;++p){
            const Strike s=strikes[e->first+p];
            if(f<s.start||f>=s.end)continue;
            v.phase=p;
            v.rawMv=(paid||dryCharge)?s.powered:s.raw;
            if(i==252){
                // Raw request IDs 960..963, same blade volume and hitstop
                // family as 29..32. Do not multiply the entire action.
                constexpr int instantDirect[]={19,21,33,41};
                v.rawMv=(v.variant==BlueIai?instantDirect:iaiDirect)[entryAura];
            }
            if(v.variant==DashOut||v.variant==DashBack)v.rawMv=25;
            if(v.variant==Pursuit)v.rawMv=p==0?60:120;
            if(v.variant==Dividing)v.rawMv=67;
            if(v.variant==Flurry)v.rawMv=10;
            if(i==295)v.releaseQuery=true;
            break;
        }
    }
    if(v.phase>=0){
        v.requestSet=i==252?(v.variant==BlueIai?960:29)+entryAura:strikes[e->first+v.phase].set;
        v.partsBreakRate=collision(v).partsBreakRate;
        const int key=phaseKey(i,v.phase);
        if(key!=lastPhase){
            seen.count=0;
            lastPhase=key;
        }
    }
}

bool Combat::spirit(float x,float z,int next,bool charged) noexcept {
    const Dir d=direction(x,z,options.deadzone);
    int i=0;
    if(next<=1){
        i=d==Forward?222:d==Back?225:d==Left?223:d==Right?224:208;
        if(v.aura<3&&v.gauge+.0001f<10)i=208;
    }else if(next==2){
        if(!charged&&v.aura<3&&v.gauge+.0001f<15)return false;
        i=d==Forward?317:d==Back?207:d==Left?205:d==Right?206:210;
    }else if(next==3){
        if(!charged&&v.aura<3&&v.gauge+.0001f<25)return false;
        if(boostMode()&&v.boostFrames>0){enter(196,x,z,Dividing);return true;}
        i=212;
    }else{
        if(!charged&&v.aura<3&&v.gauge+.0001f<20)return false;
        i=v.aura==3?292:213;
    }
    enter(i,x,z);
    canWarmup=i==208&&rtArmed&&(d==NoneDir||!paid);
    return true;
}
void Combat::startCharge(float x,float z,bool full) noexcept {
    const int prior=stage;
    chargeVelocity=prior==2?13:10;
    chargeTier=full||prior>=3?4:prior==2?3:2;
    chargeAt=chargeTier==4?17400:0;
    chargeSubframe=0;
    const Dir d=direction(x,z,options.deadzone);
    const int pose=d==Forward?275:d==Left?276:d==Right?277:d==Back?278:
                   full?281:prior>=3?283:279;
    enter(pose,x,z);
    // The lower body may have a start-frame offset from the previous
    // motion. Sub0 owns phase changes and continues while changing walk.
    v.charge=chargeTier;
    rtArmed=false;
    updatePhase();
}
int Combat::activeLink() const noexcept {
    if(!boostMode()||downWas||airborneNow||slidingNow||v.boostFrames>0)return 0;
    if(boostLink>0&&v.countered&&(v.clip==226||v.clip==290))return v.clip==290?2:1;
    if(charge(v.clip)&&v.charge==4&&!exhaustedNow)return 3;
    return 0;
}
bool Combat::boostAllowed(bool radiance,bool pre) const noexcept {
    if(!boostMode()||downWas||airborneNow||slidingNow||helmAir(v.clip)||aerial(v.clip)||
       v.variant==RadianceHold||v.variant==RadianceFlash||v.variant==Flurry||
       v.variant==DashOut||v.variant==DashBack||v.variant==AirSheathe||isDouble(v.variant))return false;
    const bool full=charge(v.clip)&&v.charge==4;
    const bool fromIdle=!v.clip||(roundStored(v.clip,v.frame)&&window(v.clip,v.frame,Track::All).generic);
    if(!radiance){
        if(!v.clip&&v.boostFrames>0)return true;
        return !v.boostFrames&&v.boostMeter>=100&&(fromIdle||sheath(v.clip)||activeLink()!=0);
    }
    if(fromIdle&&(stowed||v.clip)&&!options.drawOnBoost)return false;
    if(!options.boostFromSheath&&sheath(v.clip))return false;
    const bool reuse=v.boostFrames>0&&standalone&&boostAge<=clamp(options.chordFrames,0,10);
    if(!reuse&&!(full&&v.boostFrames>0)&&v.boostMeter<100)return false;
    if(pre){
        if(!options.bufferBoost||!v.clip||full||sheath(v.clip)||charge(v.clip)||(standalone&&v.boostMeter<100))
            return false;
        const auto w=allowed(Track::Sheath,v.frame);
        return w.pre&&!w.execute;
    }
    return fromIdle||full||sheath(v.clip)||allowed(Track::Sheath,v.frame).execute;
}
int Combat::boostWait() const noexcept {
    if(!boostAllowed(true,true)||(v.clip==230&&jumpReady))return 0;
    // Use the same source pre-input and cancel keys as Special Sheathe.
    // No global one-second queue and no reservation across a move change.
    int f=v.frame,sub=speedRemainder;
    for(int n=1;n<=66;++n){
        const int speed=v.boostFrames>n?raisedRate(v.clip):10;
        sub+=speed;f+=sub/10;sub%=10;
        if(f>v.lastFrame)return 0;
        const auto w=allowed(Track::Sheath,f);
        if(w.execute)return n;
        if(!w.pre)return 0;
    }
    return 0;
}
BoostInfo Combat::boostInfo() const noexcept {
    BoostInfo out{};
    if(!boostMode())return out;
    out.clip=v.clip;out.frame=v.frame;out.variant=v.variant;out.activeFrames=activeAge;
    switch(v.variant){
    case RadianceHold:out.state=1;break;
    case RadianceFlash:out.state=2;break;
    case Pursuit:out.state=3;break;
    case Flurry:out.state=4;break;
    case DashOut:out.state=5;break;
    case DashBack:out.state=6;break;
    case ReturnBlue:out.state=7;break;
    default:out.state=v.boostFrames>0?8:0;break;
    }
    out.clashFrames=offsetRemaining();
    out.canClash=out.clashFrames>0&&!clashUsed;
    if(v.variant==RadianceFlash){
        const int end=clamp(options.flashEnd,0,53);
        const int begin=clamp(options.flashStart,0,end);
        if(begin<end&&activeAge<begin)out.flashIn=begin-activeAge;
    }
    out.canCancel=options.shortcutBoost&&!v.clip&&v.boostFrames>0&&boostAllowed(false);
    out.canShortcut=options.shortcutBoost&&!out.canCancel&&boostAllowed(false);
    out.link=activeLink();
    out.canLink=out.link&&boostAllowed(false);
    if(out.link)out.linkFrames=out.link==3?-1:boostLink;
    out.canStart=boostAllowed(true);
    out.startIn=out.canStart?0:boostWait();
    out.canQueue=out.startIn>0;
    out.queued=(buffered.kind==Track::Sheath&&(buffered.buttons&(RB|Boost)))||
        (frozen.kind==Track::Sheath&&(frozen.buttons&(RB|Boost)))||frozenBoost>1;
    out.heldByRB=v.variant==RadianceHold&&holdUsingRB;
    out.releasePending=v.variant==RadianceHold&&fireQueued;
    out.canFlash=out.canStart&&charge(v.clip)&&v.charge==4;
    if(out.canStart){
        out.startFrames=-1;
        const int hold=clamp(options.sheathHoldFrames,1,36000);
        if(sheath(v.clip)){
            int toLoop=0;
            if(v.clip==249){
                const int speed=playbackTenths();
                if(v.variant==ReturnBlue){
                    const int left=(dashReturning?28:24)-activeAge;
                    const int tail=doubleReturn?10:quickSheatheRate[clamp(options.quickSheathe,0,3)];
                    toLoop=left+((v.lastFrame-74)*10+tail-1)/tail;
                }else toLoop=((v.lastFrame+1-v.frame)*10-speedRemainder+speed-1)/speed;
            }
            out.startFrames=toLoop+hold-sheathTime;
        }else if(v.clip&&!out.canFlash&&!roundStored(v.clip,v.frame)){
            int f=v.frame;
            while(f<=v.lastFrame&&allowed(Track::Sheath,f).execute)++f;
            const int span=(f-v.frame)*10-speedRemainder;
            const int speed=playbackTenths();
            out.startFrames=clamp((span+speed-1)/speed,1,36000);
        }
        if(v.boostMeter<100){
            const int availability=out.canFlash?v.boostFrames:clamp(options.chordFrames,0,10)+1-boostAge;
            if(out.startFrames<0||availability<out.startFrames)out.startFrames=availability;
        }
    }
    out.canPursue=v.variant==RadianceFlash&&v.countered&&activeAge>=8;
    out.canFlurry=(v.variant==RadianceFlash||v.variant==Pursuit||
        ((v.clip==293||v.clip==294)&&hitOnce&&v.aura==3))&&v.boostFrames>0&&
        (allowed(Track::Spirit,v.frame).pre||allowed(Track::Spirit,v.frame).execute);
    out.canFinish=v.variant==Flurry;
    return out;
}
Suggestion Combat::suggest(unsigned buttons,float x,float z) const noexcept {
    Suggestion out{};
    if(!buttons||downWas)return out;
    // An independent value copy keeps timers, edge state, contacts, queued
    // damage, input reservations and event serials out of the live simulation.
    Combat p=*this;
    p.sync(0);
    p.options.chordFrames=p.options.spiritLagFrames=0;
    p.v.dodge=false;
    Input in{buttons,axis(x),axis(z)};
    in.sheathed=stowed;in.airborne=airborneNow;in.sliding=slidingNow;in.exhausted=exhaustedNow;in.stamina=staminaNow;
    const int before=v.epoch;
    int wait=0;
    if(v.variant==Flurry&&buttons==A)p.startDash(in);
    else if(v.variant==RadianceHold){
        if(!holdUsingRB||buttons!=Y)return out;
        p.fireQueued=true;
        if(v.clip==250||v.frame>=30)p.enter(252,in.x,in.z,RadianceFlash);
    }else p.sample(in,true);
    in.held=0;
    while(p.v.epoch==before&&p.v.boostEvent==v.boostEvent&&wait<240&&
          (p.buffered.active()||p.fireQueued||p.single.active())){
        ++wait;
        p.step(in);
    }
    const bool boosted=p.v.boostEvent!=v.boostEvent;
    if((p.v.epoch==before&&!boosted)||(!p.v.clip&&!p.v.dodge&&!boosted&&!p.v.forceSheathe))return out;
    out.execute=wait==0;out.pre=wait!=0;
    out.inFrames=wait;out.clip=p.v.clip;out.variant=p.v.variant;out.frame=p.v.frame;
    out.boost=boosted;out.nativeDodge=p.v.dodge;
    return out;
}
Suggestion Combat::project(unsigned buttons,float x,float z,bool freezeNext) const noexcept {
    Suggestion out{};
    if(!buttons||downWas)return out;
    Combat p=*this;
    // Do not manufacture an edge by clearing previous. For a repeat, try
    // an actual released poll first. A neutral poll can itself end the move.
    const bool repeat=(buttons&~previous)==0;
    const unsigned focus=previous&LT;
    Input in{focus,axis(x),axis(z)};
    in.airborne=airborneNow;in.sliding=slidingNow;in.exhausted=exhaustedNow;in.stamina=staminaNow;
    in.sheathed=stowed;
    if(repeat){
        if(freezeNext)p.freeze(in);
        else{p.step(in);p.step(in);}
        if(p.v.epoch!=v.epoch)return out;
    }
    const unsigned prior=p.accepted;
    in.held=buttons|focus;
    if(freezeNext&&!repeat)p.freeze(in);
    else p.step(in);
    if(p.accepted==prior)return out;
    const unsigned ticket=p.accepted;
    // Only this edge can claim the prediction. A transition caused by the
    // ground, a prior reservation or an automatic follow-up is not a match.
    for(int tick=0;tick<=240;++tick){
        if(p.lastLink.serial==ticket){
            out.pre=p.lastLink.pre;
            out.execute=!out.pre;
            out.retap=repeat;
            out.inFrames=tick+(repeat?2:0);
            out.clip=p.lastLink.dest;
            out.variant=p.lastLink.variant;
            out.frame=p.v.frame;
            out.nativeDodge=p.v.dodge;
            return out;
        }
        if(p.single.serial!=ticket&&p.buffered.serial!=ticket&&p.frozen.serial!=ticket)break;
        if(tick>=1||freezeNext)in.held=focus;
        p.step(in);
    }
    return {};
}
Suggestion Combat::holdCharge(float x,float z) const noexcept {
    if(downWas||exhaustedNow||sheath(v.clip)||charge(v.clip)||airborneNow||slidingNow||(!v.clip&&stowed)||roundStored(v.clip,v.frame))return {};
    // The originating move owns the hint. A held trigger may cross a
    // phase boundary, but must not be advertised through a different attack.
    const bool fromCounterChord=(v.clip==226||v.clip==290)&&!v.confirmed&&
        (previous&(RT|B|Y|A|X))==(RT|B);
    if((previous&RT)&&!rtArmed&&!fromCounterChord)return {};
    Combat p=*this;
    Input in{(previous&LT)|RT,axis(x),axis(z)};
    in.sheathed=stowed;
    const auto initial=v.epoch;
    bool recovered=false;
    for(int n=0;n<180;++n){
        p.step(in);
        if(charge(p.v.clip)){
            Suggestion out{};
            out.clip=p.v.clip;out.variant=p.v.variant;out.frame=p.v.frame;out.inFrames=n;out.execute=!recovered;out.pre=recovered;
            return out;
        }
        if(!p.rtArmed)break;
        if(!p.v.clip&&v.clip)recovered=true;
        if(p.v.epoch!=initial&&p.v.clip){
            // Neutral RT includes the opening part of I before it turns
            // into the charge. A directional slash or a slash initiated
            // from another combo is a real separate action.
            if(v.clip||p.v.clip!=208||!p.canWarmup)break;
        }
    }
    return {};
}
Suggestion Combat::releaseCharge(float x,float z) const noexcept {
    Suggestion out{};
    if(!charge(v.clip)||chargeReleased||!(previous&RT))return out;
    Combat p=*this;
    Input in{previous&LT,axis(x),axis(z)};
    in.exhausted=exhaustedNow;in.stamina=staminaNow;
    for(int n=0;n<=30;++n){
        p.step(in);
        if(!charge(p.v.clip)){
            if(!p.v.clip||p.lastLink.serial!=lastLink.serial)return {};
            out.clip=p.v.clip;out.variant=p.v.variant;out.frame=p.v.frame;
            out.inFrames=n;out.execute=!n;out.pre=n>0;
            return out;
        }
    }
    return {};
}
bool Combat::boost(bool radiance,float x,float z,bool rb) noexcept {
    if(!boostAllowed(radiance))return false;
    const bool full=charge(v.clip)&&v.charge==4;
    if(!radiance&&v.clip==0&&v.boostFrames>0){
        const int duration=clamp(options.boostFrames,1,36000);
        const int refund=(v.boostFrames*100+duration/2)/duration;
        v.boostMeter=clamp(v.boostMeter+refund,0,300);
        v.boostFrames=startup=0;standalone=false;
        return true;
    }
    const bool reuse=radiance&&v.boostFrames>0&&standalone&&boostAge<=clamp(options.chordFrames,0,10);
    const bool boostedFlash=radiance&&full&&v.boostFrames>0;
    boostLink=0;
    if(!reuse&&!boostedFlash){
        v.boostMeter-=100;
        v.boostFrames=clamp(options.boostFrames,1,36000);
        v.boostEvent=nextEpoch(v.boostEvent);
        boostAge=passive=0;
    }
    standalone=!radiance;
    entryClash=false;
    clashOwner=0;clashUsed=false;
    startup=clamp(radiance?options.radianceEntryFrames:options.boostStartupFrames,0,120);
    if(radiance){
        enter(full?252:249,x,z,full?RadianceFlash:RadianceHold);
        holdUsingRB=!full&&rb&&options.holdBoostWithRB;
    }
    else if(sheath(v.clip)&&v.variant!=RadianceHold){
        readyBlue=true;
        if(v.clip==250||v.frame>=75){v.blue=true;v.blueFrames=clamp(options.blueWindowFrames,1,3600);}
    }
    return true;
}
void Combat::startFlurry() noexcept {
    boostHits=0; flurryTargets.count=0;
    postHold=9;flurryExit=false;
    enter(288,v.directionX,v.directionZ,Flurry);
}

void Combat::startDash(Input in) noexcept {
    enter(252,v.directionX,v.directionZ,DashOut);
    dashOrigin=in.positionKnown&&std::isfinite(in.positionX)&&std::isfinite(in.positionZ);
    dashX=dashOrigin?in.positionX:0.f;dashZ=dashOrigin?in.positionZ:0.f;
    dashHome=std::isfinite(in.yaw)?in.yaw:0.f;
    const float distance=boundedPositive(options.flurryDashMeters,20.f);
    dashTravelX=std::sin(dashHome)*distance;dashTravelZ=std::cos(dashHome)*distance;
    v.dashFacing=true;v.dashYaw=dashHome;
}
void Combat::dashStep(Input in) noexcept {
    const bool returning=v.variant==DashBack;
    const float yaw=std::isfinite(in.yaw)?in.yaw:dashHome;
    const float sn=std::sin(yaw),cs=std::cos(yaw);
    v.dashFacing=true;
    v.dashYaw=dashHome+(returning?dashTurn*smooth(boundedPositive(activeAge/14.f,1.f)):0.f);
    // Submit a delta only. Terrain, walls and creature collision remain in
    // the host. Never catch up for a blocked step by setting world position.
    if(activeAge<=32){
        const float portion=smooth(activeAge/32.f)-smooth((activeAge-1)/32.f);
        v.lateralDeltaMeters=(cs*dashTravelX-sn*dashTravelZ)*portion;
        v.forwardDeltaMeters=(sn*dashTravelX+cs*dashTravelZ)*portion;
    }
    if(activeAge<40)return;
    if(!returning){
        if(dashOrigin&&in.positionKnown&&std::isfinite(in.positionX)&&std::isfinite(in.positionZ)){
            const float dx=dashX-in.positionX,dz=dashZ-in.positionZ;
            const float n=std::sqrt(mag2(dx,dz));
            const float limit=boundedPositive(options.flurryDashMeters,20.f);
            if(n<=limit+1.f){
                const float ratio=n>limit?limit/n:1.f;
                dashTravelX=dx*ratio;dashTravelZ=dz*ratio;
            }else dashTravelX=dashTravelZ=0;
        }else{
            dashTravelX=-dashTravelX;dashTravelZ=-dashTravelZ;
        }
        const float delta=std::atan2(dashTravelX,dashTravelZ)-dashHome;
        dashTurn=mag2(dashTravelX,dashTravelZ)>.0001f?std::atan2(std::sin(delta),std::cos(delta)):0.f;
        enter(252,-v.directionX,-v.directionZ,DashBack);
        v.dashFacing=true;v.dashYaw=dashHome;
    }else{
        if(boostHits>=2){
            Pending burst{};
            burst.targets=flurryTargets;
            burst.aura=entryAura;burst.epoch=v.epoch;burst.scale=factor(252);
            emit(burst,252,2,boostHits*10);
        }
        enter(249,in.x,in.z,ReturnBlue);
        v.dashFacing=true;v.dashYaw=dashHome+dashTurn;
    }
}
Window Combat::allowed(Track kind,int f) const noexcept {
    const int i=v.clip;
    if(i==0){
        if(stowed&&!airborneNow&&!slidingNow)
            return {false,kind==Track::Normal||kind==Track::Spirit||kind==Track::Dodge,false};
        const bool ok=(kind==Track::WpOff&&!stowed&&!airborneNow&&!slidingNow)||
            kind==Track::Normal||kind==Track::Thrust||kind==Track::Fade||
            kind==Track::Spirit||kind==Track::Dodge||kind==Track::SpiritThrust||
            kind==Track::Focus||kind==Track::Charge||
            (kind==Track::Sheath&&options.wakeSheath&&options.ascendance&&wakeTime>0);
        return {false,ok,false};
    }
    if(recovery(i)){
        // GET_UP maps the generic cancel to the initial five blade commands.
        // The early _PreAll key must never behave like _All. The dedicated
        // dodge and put-away tracks start earlier and retain their own keys.
        if(kind==Track::Dodge||kind==Track::WpOff||kind==Track::Move||kind==Track::Idle){
            auto out=window(i,f,kind,options.useOverrides);
            if(out.generic&&(kind==Track::Dodge||kind==Track::WpOff))out.execute=true;
            return out;
        }
        if(kind==Track::Normal||kind==Track::Thrust||kind==Track::Fade||
           kind==Track::Spirit||kind==Track::SpiritThrust)
            return window(i,f,Track::All,options.useOverrides);
        return {};
    }
    if(roundStored(i,f)){
        // The OFF key precedes _All. Once the blade is seated, _All returns
        // the idle draw set rather than reopening the weapon's combo tree.
        const bool generic=window(i,f,Track::All,options.useOverrides).generic;
        const bool ok=kind==Track::Normal||kind==Track::Spirit||kind==Track::Dodge;
        return {false,generic&&ok,generic};
    }
    if(isDouble(v.variant)||v.variant==Flurry||v.variant==DashOut||v.variant==DashBack||
       v.variant==RadianceHold)return {};
    if(v.variant==ReturnBlue){
        const bool draw=kind==Track::Draw||kind==Track::IaiSpirit;
        return {draw&&f<75,draw&&f>=75,false};
    }
    if(v.variant==RadianceFlash){
        // Retiming a donor pose must not shorten the flash's input windows.
        const int age=activeAge+(f>v.frame?1:0);
        if(kind==Track::Spirit)return {age>=2&&age<29,age>=29,false};
        return {age>=8&&age<24,age>=24,false};
    }
    if(doubleReturn&&i==249&&f>=75&&kind==Track::Dodge)return {false,true,false};
    if((roll(i)||rollLink(i))&&(kind==Track::Counter||kind==Track::Sheath))return {};
    if(i==250){
        return {false,kind==Track::Draw||kind==Track::IaiSpirit||kind==Track::Dodge,false};
    }
    if(i==234)return {false,kind==Track::Drop||kind==Track::WpOff,false};
    if(v.variant==AirSheathe)return {};
    if(helmAir(i)&&i!=233)return {};
    if(i==390||freeFall(i))return window(i,f,kind,options.useOverrides);
    if(aerial(i))return {};
    if(focusStart(i)&&focusHit)return {};
    if(i==466)return {};
    if(i==237&&kind==Track::Release&&(helmAura!=3||!helm.count))return {};
    if(i==290&&kind==Track::Spirit&&boostMode()&&v.aura==3&&
       (focusCounter||v.boostFrames>0)){
        const bool early=v.boostFrames>0&&v.confirmed;
        return {f>=15,f>=(early?40:80),false};
    }
    if((i==226||i==290)&&kind==Track::Counter)return {};
    if(i==213&&kind==Track::Counter)
        return window(292,f,kind,options.useOverrides);
    if(i==252&&!v.confirmed&&kind==Track::Sheath&&f<145)return {};
    if((i==293||i==294||v.variant==Pursuit)&&kind==Track::Spirit&&boostMode()&&v.boostFrames>0){
        const int start=(i==294?34:i==293?37:24);
        const int ready=(i==294?64:i==293?69:45);
        return {f>=start,f>=ready,false};
    }
    // The pack asks cWp03AttackSPInputTypeCheck on clean RT, even in
    // clips without _Pre_KIJIN_SLASH. PHASE_2 latches, PHASE_3
    // resolves. The matching action's own cancel must also be open.
    if(kind==Track::Spirit&&holdSpirit(i,f,options.useOverrides))return {true,false,false};
    Window w=window(i,f,kind,options.useOverrides);
    if(w.generic&&kind!=Track::Draw&&kind!=Track::IaiSpirit&&kind!=Track::Drop&&
        kind!=Track::Release&&kind!=Track::Move&&kind!=Track::Idle&&kind!=Track::WpOn&&
        kind!=Track::JumpSlash&&kind!=Track::JumpSpirit)w.execute=true;
    return w;
}

bool Combat::execute(const Request& r) noexcept {
    const int epoch=v.epoch, frame=v.frame;
    bool ok=dispatch(r);
    if(ok&&r.serial&&v.epoch!=epoch)lastLink={r.serial,r.buttons,r.source,r.pressedAt,frame,v.clip,v.variant,r.pre,r.paused};
    return ok;
}
float Combat::doubleCost() const noexcept {
    // Local tuning: start with one dodge. Not a claimed Ascendance data value.
    return rollStamina*(10-clamp(options.constitution,0,5))/10.f;
}
bool Combat::canDouble() const noexcept {
    return !exhaustedNow&&(staminaNow<0.f||staminaNow>=doubleCost());
}
bool Combat::dispatch(const Request& r,int prior) noexcept {
    const int i=prior?prior:v.clip;
    const float x=r.x,z=r.z;
    const bool red=v.aura==3;
    const bool extension=options.ascendance;
    const auto d=direction(x,z,options.deadzone);
    const bool active=mag2(x,z)>options.deadzone*options.deadzone;
    const bool back120=active&&z<0&&4*z*z>mag2(x,z);
    // All grounded Y re-draws have the same entry. Resolve rank when
    // the buffered request becomes legal, not when the key was pressed.
    const int crimsonStart=d==Forward?286:d==Back?287:285;
    const int drawStart=!active?1:red?crimsonStart:200;
    if(v.variant==RadianceFlash&&r.kind==Track::Normal&&v.countered){
        enter(251,x,z,Pursuit);
        return true;
    }
    if(slidingNow&&i==0){
        if(r.kind==Track::Normal){enter(390,x,z);return true;}
        if(r.kind==Track::Spirit){enter(391,x,z);return true;}
        if(r.kind==Track::Dodge){enter(91,x,z);return true;}
        return false;
    }
    if(airborneNow&&i==0&&!slidingNow){
        if(r.kind==Track::Normal){enter(340,x,z);return true;}
        if(r.kind==Track::Spirit){enter(red?348:v.aura?345:342,x,z);return true;}
        return false;
    }
    switch(r.kind){
    case Track::JumpSlash:
        if(i!=390&&!freeFall(i))return false;
        enter(340,x,z);return true;
    case Track::JumpSpirit:
        if(i!=390&&!freeFall(i))return false;
        enter(red?348:v.aura?345:342,x,z);return true;
    case Track::WpOn:
        if(i!=2&&i!=3&&i!=295)return false;
        if(r.buttons==RT)return spirit(x,z,1);
        if(r.buttons==Y){enter(drawStart,x,z);return true;}
        return false;
    case Track::Normal:
        if((!i&&stowed)||roundStored(i,v.frame)){enter(drawStart,x,z);return true;}
        if(red){
            if(i==285||i==286||i==287)enter(288,x,z);
            else if(i==288)enter(289,x,z);
            else enter(crimsonStart,x,z);
        }else enter(i==200?201:i==201?195:200,x,z);
        return true;
    case Track::Thrust:
        enter(!i||roundStored(i,v.frame)||roll(i)||rollLink(i)||recovery(i)||i==211||one(i)||(fade(i)&&r.buttons==(Y|B))?209:211,x,z);
        return true;
    case Track::Fade:{
        if(fade(i)){enter(209,x,z);return true;}
        // 60..135 degrees from forward. Avoid trigonometric noise at cardinal inputs.
        const bool side=active&&((z>=0&&4*z*z<=mag2(x,z))||(z<0&&z*z<=x*x));
        enter(side?(x>0?220:221):202,x,z);
        return true;
    }
    case Track::Spirit:
        if((v.variant==RadianceFlash||v.variant==Pursuit||i==293||i==294)&&boostMode()&&v.boostFrames>0){
            if((i==293||i==294)&&(!hitOnce||!red))return false;
            startFlurry();return true;
        }
        if(i==226)return v.confirmed&&spirit(x,z,4);
        if(i==290){
            if(boostMode()&&v.confirmed&&red){
                const bool held=rtArmed&&((previous&(Y|B|A|X|RT))==RT);
                const bool boosted=v.boostFrames>0;
                if(held&&rtTime>=clamp(options.redCounterChargeFrames,1,120)&&v.frame>=(boosted?40:80)){
                    startCharge(x,z,true);return true;
                }
                if(!held&&boosted&&!focusCounter&&r.pressedAt<80){
                    enter(d==Left?223:d==Right?224:d==Back?225:222,x,z);return true;
                }
                if(held||v.frame<80){
                    buffered=r;
                    return true;
                }
            }
            if(v.confirmed)return spirit(x,z,4);
            if(r.pressedAt<50)return false;
            // Preserve a held trigger across the first legal step. A tap
            // still selects KIJIN_FRONT, and a release before F80 is stored.
            if(!exhaustedNow&&rtArmed&&(previous&(RT|B|Y|A|X))==RT&&
               (rtTime>1||r.pre||options.spiritLagFrames>0)){
                if(rtTime>=clamp(options.chargeHoldFrames,1,180)){
                    startCharge(x,z);return true;
                }
                if(v.frame+1<v.lastFrame){buffered=r;return true;}
            }
            enter(214,x,z);return true;
        }
        if(i==252&&v.frame<145)return v.confirmed&&spirit(x,z,3);
        if(i==213||i==292){
            if(roundStored(i,v.frame))return spirit(x,z,1);
            if(red){enter(back120?294:293,x,z);return true;}
            if(v.frame<160)return false;
        }
        if(fade(i)){enter(214,x,z);return true;}
        if(i==289&&red&&boostMode())return spirit(x,z,4);
        if(charge(i))return spirit(x,z,v.charge<2?2:v.charge,true);
        if(focusEnd(i)||i==465)return spirit(x,z,3);
        if(i==237)return false;
        if(i==251)return spirit(x,z,2);
        return spirit(x,z,stage+1);
    case Track::Counter:
        if(i==0||i==226||i==290||sheath(i))return false;
        // A pre-input can precede a yellow-to-red promotion on the returning
        // blade. Resolve this gate at execution, never when the key was queued.
        if((i==213||i==292||i==293||i==294)&&!red)return false;
        enter(red?290:226,x,z);return true;
    case Track::Sheath:{
        if(r.buttons&(RB|Boost))return boost(true,x,z,(r.buttons&RB)!=0);
        if(sheath(i))return false;
        const bool blue=extension&&((i==252&&options.blueOnIaiCounter&&v.confirmed)||(i==0&&options.wakeSheath&&wakeTime>0)||
            (boostMode()&&v.boostFrames>0));
        enter(249,x,z,blue?BlueSheath:Plain);
        return true;
    }
    case Track::SpiritThrust:
        enter(230,x,z);return true;
    case Track::Draw:
        if(!sheath(i))return false;
        if((r.buttons&B)&&extension){
            if(!canDouble())return false;
            const float threshold=boundedPositive(options.doubleStepThreshold,1.f);
            enter(251,x,z,moved(x,z,threshold)?DoubleForward:Double);
        }
        else enter(251,x,z);
        return true;
    case Track::IaiSpirit:
        if(!sheath(i))return false;
        enter(252,x,z,v.blue?BlueIai:Plain);
        return true;
    case Track::Dodge:
        if(options.replaceDodge&&(!stowed||i)&&i!=2&&i!=3&&i!=253&&i!=295&&
           !roundStored(i,v.frame)){
            if(exhaustedNow)return false;
            const auto side=direction(x,z,.33f);
            enter(side==Back?60:side==Left?62:side==Right?63:61,x,z);
            v.rollOrigin=r.yaw;
            return true;
        }
        enter(0,x,z);v.armorFrames=redChargeFrames=0;v.dodge=true;
        v.rollFrames=options.rollNoHitFrames<0?normalNoHit[clamp(options.evadeWindow,0,5)]:clamp(options.rollNoHitFrames,0,120);
        if(i==2||i==3||i==295)v.forceSheathe=true;
        return true;
    case Track::Release:
        if(i!=237||helmAura!=3||!helm.count)return false;
        enter(295,x,z);return true;
    case Track::Charge:
        startCharge(x,z,i==290&&v.confirmed&&boostMode());
        return true;
    case Track::Focus:
        enter(d==Left?461:d==Right?462:460,x,z);return true;
    case Track::Drop:
        if(i!=233&&i!=234)return false;
        enter(235,x,z);return true;
    case Track::WpOff:
        if(i==233||i==234||freeFall(i)){
            // Airborne cancel before payment: no seven-cut payload.
            helm.count=0;
            if(options.virtualFlight)enter(253,x,z,AirSheathe);
            else{enter(0,x,z);v.forceSheathe=true;}
            return true;
        }
        if(i==2||i==3||i==253)return false;
        enter(active?3:2,x,z);return true;
    default:return false;
    }
}

bool Combat::terrainStep(const Input& input) noexcept {
    if(input.landed)return true;
    if(!options.virtualFlight)return false;
    // ActionTrg1 on the slide attacks. Before this event the feet remain
    // on the floor, including in the first presentation of a new attack.
    if(!terrainArc){
        if(v.clip==390&&v.frame>=5){terrainArc=390;v.verticalVelocity=slideUpArc.vertical;}
        else if(v.clip==391&&v.frame>=12){terrainArc=391;v.verticalVelocity=slideSpiritArc.vertical;}
        else return false;
    }
    const Arc& a=terrainArc==390?slideUpArc:terrainArc==391?slideSpiritArc:
        terrainArc==345?spiritJumpWhite:terrainArc==346?spiritJumpYellow:
        terrainArc==348?spiritJumpRed:terrainArc==91?slopeJump:ledgeFall;
    const float dt=a.rate/60.f;
    const float diff=std::isfinite(input.groundDrop)?input.groundDrop:0.f;
    v.verticalMeters+=(v.verticalVelocity-.5f*a.gravity*dt)*dt+diff;
    v.verticalVelocity-=a.gravity*dt;
    v.forwardDeltaMeters+=a.forward*dt;
    return v.verticalMeters<=0.f;
}

// 232 has a vertical root. The shape here is a smooth interpolation for hosts
// without root extraction. 233..236 use the measured action parameter vectors.
// The host supplies a touchdown event or opts into local flat-ground prediction.
bool Combat::flightStep(Input in) noexcept {
    const int i=v.clip;
    if(i==232){
        if(options.virtualFlight&&v.frame<=v.lastFrame){
            const float height=boundedPositive(options.climbMeters,50.f);
            const float next=height*smooth(float(v.frame)/v.lastFrame);
            v.verticalVelocity=(next-v.verticalMeters)*60.f;
            v.verticalMeters=next;
        }
        return false;
    }
    ++airAge;
    const bool sheathing=v.variant==AirSheathe;
    const bool jumping=i==233||i==234;
    const bool plunge=i==236||(i==235&&v.frame>=26);
    if((jumping||(i==235&&v.frame<=30))&&moved(in.x,in.z,options.deadzone)){
        v.directionX=in.x; v.directionZ=in.z;
    }
    if(in.landed)virtualLanded=true;
    if(options.virtualFlight&&!virtualLanded){
        if(i==233&&airAge==1){
            v.verticalMeters=boundedPositive(options.climbMeters,50.f);
            v.verticalVelocity=jumpArc.vertical;
        }
        const Arc& arc=plunge?dropArc:jumpArc;
        if(i==235&&v.frame==26)v.verticalVelocity=arc.vertical;
        const float dt=arc.rate/60.f;
        // The parameter supplies 2 m/s and the 1.3 time rate. Stick-scaled
        // motion, the 50/128 threshold and the 0.3 filter are from the prior
        // GU implementation, not a measurement of the Wilds steering code.
        const float yaw=std::isfinite(in.yaw)?in.yaw:0.f;
        const float sn=std::sin(yaw),cs=std::cos(yaw);
        if(plunge){
            driftX=driftZ=0.f;
        }else if(options.steerFromStick){
            const float m=std::sqrt(mag2(in.x,in.z));
            const float factor=m>=boundedPositive(options.airDeadzone,1.f)?
                arc.forward/(m>1.f?m:1.f):0.f;
            const float x=-in.x*factor,z=in.z*factor;
            const float w=boundedPositive(options.airSteerBlend,1.f);
            driftX+=(cs*x+sn*z-driftX)*w;
            driftZ+=(-sn*x+cs*z-driftZ)*w;
        }else{
            driftX=sn*arc.forward;
            driftZ=cs*arc.forward;
        }
        v.airWorldX=driftX*dt;v.airWorldZ=driftZ*dt;
        v.lateralDeltaMeters=cs*v.airWorldX-sn*v.airWorldZ;
        v.forwardDeltaMeters=sn*v.airWorldX+cs*v.airWorldZ;
        v.verticalMeters+=(v.verticalVelocity-.5f*arc.gravity*dt)*dt;
        v.verticalVelocity-=arc.gravity*dt;
        if(v.verticalMeters<=0)virtualLanded=true;
    }
    if(virtualLanded){
        v.verticalMeters=v.verticalVelocity=0;
        if(sheathing||(jumping&&!options.autoDrop)){
            enter(0,v.directionX,v.directionZ);v.forceSheathe=true;return true;
        }
        if((jumping&&(i==234||v.frame>=50))||i==235||i==236){
            // A real ground edge takes priority over the predicted descent.
            enter(237,v.directionX,v.directionZ);return true;
        }
    }
    if(sheathing){
        if(v.frame>v.lastFrame)v.frame=v.lastFrame;
        if(airAge>360){enter(0);v.forceSheathe=true;return true;}
        updatePhase();return true;
    }
    // No input keeps the jump active. PHASE_1 (233 F50) merely enables
    // cOnGroundToRequestAction. The 235 impulse requires an actual Y/RT.
    if(v.frame>v.lastFrame){
        if(i==233||i==235){enter(i+1,v.directionX,v.directionZ);return true;}
        v.frame=0;
    }
    if(airAge>360){interrupt();return true;}
    return false;
}

void Combat::advance(Input in) noexcept {
    const int i=v.clip;
    if(!i)return;
    if(activeAge<0x3fffffff)++activeAge;
    if(sequenceAge<0x3fffffff)++sequenceAge;
    if(i==230&&jumpReady&&v.frame>=clamp(options.thrustExitMinFrame,0,97)){
        enter(232,v.directionX,v.directionZ);return;
    }
    if(charge(i)){
        chargeSubframe+=chargeRate();
        v.frame+=chargeSubframe/100;
        chargeSubframe%=100;
    }else{
        const int increment=playbackTenths();
        speedRemainder+=increment;
        v.frame+=speedRemainder/10;
        speedRemainder%=10;
    }
    if(v.variant==RadianceHold){
        v.directionX=in.x; v.directionZ=in.z;
        // Native control: keep RB down, release it or press Y again to fire.
        // A short release edge is retained across a freeze and the draw-in.
        if(holdUsingRB&&(!(in.held&RB)||((in.held&~previous)&Y)))fireQueued=true;
        if((fireQueued||(!holdUsingRB&&!(in.held&(Y|B)))||in.exhausted)&&(i==250||v.frame>=30)){
            enter(252,in.x,in.z,RadianceFlash);return;
        }
        if(i==250||v.frame>=30){
            // GU stance: enter at 50/128, release at 43/128. Most of the
            // speed returns as the hunter aligns with the requested heading.
            const float mag=std::sqrt(mag2(in.x,in.z));
            walkIntent=mag>=(walkIntent?43.f:50.f)/128.f;
            float target=0;
            if(walkIntent){
                const float yaw=std::atan2(std::fabs(in.x),in.z);
                const float aligned=boundedPositive((1.570796327f-yaw)/1.047197551f,1.f);
                target=boundedPositive(options.radianceWalkMps,12.f)*boundedPositive(mag,1.f)*
                    (.24f+.76f*smooth(aligned))/60.f;
            }
            const float ramp=.007523f;
            if(target>walkMeters+ramp)walkMeters+=ramp;
            else if(target<walkMeters-ramp)walkMeters-=ramp;
            else walkMeters=target;
            v.forwardDeltaMeters=walkMeters;
        }
        if(v.frame>v.lastFrame){
            if(i==249)enter(250,in.x,in.z,RadianceHold);
            else v.frame=0;
        }
        updatePhase();return;
    }
    if(v.variant==RadianceFlash){
        if(activeAge>=53){enter(0);return;}
        v.frame=activeAge<8?activeAge*17/8:activeAge<23?17+(activeAge-8)*20/15:37+(activeAge-23)*3;
        updatePhase();return;
    }
    if(isDouble(v.variant)){
        const int offset=v.variant==DoubleForward?25:0;
        const int cut=activeAge-offset;
        // The donor 251 advances 3.53 m before its second impact. Its movement
        // is independent of the upright double slash. Use aggregate distances
        // and a smooth procedural ramp, with the first step settled by impact.
        if(offset&&activeAge<=offset+13){
            const float step=boundedPositive(options.doubleStepMeters,8.f);
            // One continuous transfer without stopping and launching again at tick 25.
            // Match both measured landmarks while sharing a single tangent at 25.
            const auto travel=[](int t){
                constexpr float p=.826075f,velocity=.019f;
                if(t<=25){float u=t/25.f;return p*smooth(u)+25*velocity*u*u*(u-1);}
                float u=(t-25)/13.f;return p+(1-p)*smooth(u)+13*velocity*u*(1-u)*(1-u);
            };
            v.forwardDeltaMeters=step*(travel(activeAge)-travel(activeAge-1));
        }
        if(cut>0&&cut<39){
            const float dt=smooth(cut/38.f)-smooth((cut-1)/38.f);
            v.lateralDeltaMeters=.05009f*dt;
            v.forwardDeltaMeters-=.13270f*dt;
        }
        if(cut>=39){enter(249,0,0,ReturnBlue);return;}
        // Re-time the existing 251 sample to the separately documented double.
        v.frame=cut<0?(activeAge*8+12)/25:cut<13?
            (offset?8+(cut*3+6)/13:(cut*11+6)/13):cut<19?11+(cut-13)*10/6:
            cut<33?21+(cut-19)*9/14:30+(cut-33)*10/5;
        updatePhase();return;
    }
    if(v.variant==Flurry){
        if(flurryExit||(in.held&~previous&A)){
            startDash(in);return;
        }
        if(in.held&(RT|Y))postHold=9;
        else if(postHold>0)--postHold;
        if(v.frame>=50){
            if(postHold>0&&boostHits<8&&v.boostFrames>0&&sequenceAge<240){
                const int age=sequenceAge;
                enter(288,v.directionX,v.directionZ,Flurry);
                sequenceAge=age;
                v.frame=20;
            }else startDash(in);
        }
        updatePhase();return;
    }
    if(v.variant==DashOut||v.variant==DashBack){
        dashStep(in);
        updatePhase();return;
    }
    if(charge(i)){
        if(!(in.held&RT)||in.exhausted)chargeReleased=true;
        if(chargeAt<22800)chargeAt+=chargeVelocity*(chargeAt>=3000?11:10);
        const int level=chargeAt>=17400?4:chargeAt>=9600?3:2;
        v.charge=level<chargeTier?chargeTier:level;
        // updateKijinCharge adds 0.1 per second of action time, also
        // during the mandatory wind-up after an early RT release.
        if(v.aura<3){
            v.gauge+=10.f/60.f;
            if(v.gauge>=99.999f)v.gauge=100.f;
        }
        const Dir d=direction(in.x,in.z,options.deadzone);
        const bool windup=i==279||i==283;
        const int desired=d==Forward?275:d==Left?276:d==Right?277:d==Back?278:
                          windup&&v.frame<=v.lastFrame?i:281;
        if(desired!=i){
            const Request reservation=buffered;
            enter(desired,in.x,in.z);
            chargeSubframe=0;
            buffered=reservation;
        }else if(v.frame>v.lastFrame)v.frame=0;
        const bool ready=window(v.clip,v.frame,Track::Spirit,options.useOverrides).execute;
        const unsigned edge=in.held&~previous;
        const bool shortcut=options.shortcutBoost&&(in.held&Boost);
        const bool primary=(in.held&(Y|B|A|X|RT))==(Y|B)&&((in.held&RB)||shortcut);
        const bool direct=(edge&B)&&!(edge&RB)&&!(in.held&(Y|A|X))&&!shortcut;
        const bool immediateFlash=boostMode()&&v.charge==4&&(v.boostMeter>=100||v.boostFrames>0)&&
            (direct||(primary&&(edge&(Y|B|RB|Boost))));
        if(chargeReleased&&ready&&!buffered.active()&&!immediateFlash){
            if(!spirit(in.x,in.z,v.charge<2?2:v.charge,true))enter(0);
        }
        updatePhase();return;
    }
    if(sheath(i)){
        if(v.variant==ReturnBlue){
            if(doubleReturn){
                const float dt=smooth(resheatheProgress(activeAge))-smooth(resheatheProgress(activeAge-1));
                v.lateralDeltaMeters=.00807f*dt;
                v.forwardDeltaMeters=.00878f*dt;
            }
            const int duration=dashReturning?28:24;
            if(dashReturning){
                v.dashFacing=true;
                v.dashYaw=dashHome+dashTurn*(1.f-smooth(boundedPositive(activeAge/28.f,1.f)));
            }
            v.frame=doubleReturn?int(75.f*resheatheProgress(activeAge)):activeAge*75/duration;
            if(activeAge>=duration){
                v.frame=75;
                v.variant=BlueSheath;
            }
        }
        if(dashReturning&&activeAge>28)v.dashFacing=false;
        if(i==249&&v.frame>=75&&readyBlue){
            v.blue=true;v.blueFrames=clamp(options.blueWindowFrames,1,3600);readyBlue=false;
        }else if(v.blueFrames>0&&--v.blueFrames==0){
            v.blue=false;
            if(v.variant==BlueSheath)v.variant=Plain;
        }
        if(i==250&&++sheathTime>=clamp(options.sheathHoldFrames,1,36000)){
            enter(253);return;
        }
        if(v.frame>v.lastFrame){
            if(i==249)enter(250,v.directionX,v.directionZ,v.blue?BlueSheath:Plain);
            else v.frame=0;
        }
        updatePhase();return;
    }
    if(terrainArc&&v.variant==AirSheathe){
        if(terrainStep(in)){enter(0);v.forceSheathe=true;return;}
        v.frame=clamp(v.frame,0,v.lastFrame);updatePhase();return;
    }
    if((helmAir(i)||v.variant==AirSheathe)&&flightStep(in))return;
    if(i==237){
        if(activeAge>=helmCost&&!helmPaid){
            if(helmAura>0)setAura(v.aura-1);
            helmPaid=true;
        }
        if(v.frame==16&&helm.count&&helmAura>0){
            helmQ.targets=helm;helmQ.rewarded=0;
            helmQ.age=activeAge; helmQ.next=0; helmQ.epoch=v.epoch;helmQ.aura=helmAura;
            helmQ.scale=(options.auraDamage?auraRate(helmAura):1000)*helmScale/1000;
        }
    }
    if(i==295){
        if(v.frame==80){releaseDebt=releaseCost;armRelease();}
    }
    if(focusStart(i)&&focusHit&&v.frame>=50){
        // Set 38/101 on the unused 465 has no matching RCOL. A second
        // scar cannot change the motion or create an extra flurry.
        enter(466,in.x,in.z);
        v.woundConfirmed=true;
        return;
    }
    if(i==466&&v.frame==8){
        for(int k=0;k<weakCount&&v.aura<3;++k)raise();
        gain(50);
    }
    if(i==466&&v.frame>=84){
        const Dir d=direction(in.x,in.z,options.deadzone);
        enter(d==Left?468:d==Right?469:d==Back?473:467,in.x,in.z);
        v.woundConfirmed=true;return;
    }
    if(aerial(i)){
        if(terrainStep(in)){
            const int land=i==340||i==341?350:i==342||i==343?344:i==345||i==346?347:i==348||i==349?351:
                i==391||i==392?393:0;
            enter(land,v.directionX,v.directionZ);return;
        }
        if(++airSeries>300){enter(0);return;}
        if(v.frame>v.lastFrame){
            if(i==340||i==342||i==345||i==348||i==391){
                enter(i+1,v.directionX,v.directionZ);return;
            }
            if(freeFall(i)||i==390){
                if(terrainArc){if(i==92)v.frame=0;else{enter(92,v.directionX,v.directionZ);return;}}
                else {enter(0);return;}
            }
            v.frame=0;
        }
    }else airSeries=0;
    if(v.frame>v.lastFrame){
        if(i==317)enter(216,v.directionX,v.directionZ);
        else if(i==232){virtualLanded=false;enter(233,v.directionX,v.directionZ);}
        else if(i==2||i==3||i==253||i==295){enter(0);v.forceSheathe=true;}
        else enter(0);
        return;
    }
    updatePhase();
}

void Combat::request(Request req,bool advancing) noexcept {
    const Window w=allowed(req.kind,v.frame);
    if(!w.pre&&!w.execute)return;
    if(!advancing){frozen=req;return;}
    // Pre-window taps survive release and are not assigned a blanket lifetime.
    // Ownership ends on transfer, on close of this pre-window, or on execution.
    if(w.execute){buffered={};execute(req);}
    else buffered=req;
}
void Combat::gather(Track kind,unsigned buttons,Input in,bool advancing) noexcept {
    if(kind==Track::Draw&&(buttons&B)&&options.ascendance&&!canDouble())return;
    Request req{kind,in.x,in.z,0,v.frame,buttons};
    req.yaw=in.yaw;
    const Window w=allowed(kind,v.frame);
    if(!w.pre&&!w.execute)return;
    if(++accepted==0)++accepted;
    req.serial=accepted; req.source=v.clip;
    req.pre=w.pre&&!w.execute;req.paused=!advancing;
    if(!advancing){
        single={};buffered={};
        frozen=req;
        return;
    }
    const bool chord=(buttons&(buttons-1))!=0;
    const auto ia=allowed(Track::Sheath,v.frame);
    const bool directRoll=kind==Track::Dodge&&options.replaceDodge&&!stowed&&!ia.pre&&!ia.execute;
    const int lag=directRoll?0:clamp(buttons==RT?options.spiritLagFrames:options.chordFrames,0,10);
    // Chord arbitration only delays an already executable single key. Queued
    // transitions still fire on the very first legal execution sample.
    const bool modifier=!v.clip&&(buttons==LT||buttons==RB||
        (buttons==(Y|B)&&boostMode()&&v.boostMeter>=100));
    if(modifier&&w.execute&&lag>0){
        req.due=timer+lag;single=req;buffered={};return;
    }
    if(w.execute&&!chord&&lag>0&&!sheath(v.clip)&&!charge(v.clip)&&
       kind!=Track::Drop&&kind!=Track::WpOff&&kind!=Track::Release&&
       kind!=Track::Focus&&kind!=Track::WpOn&&v.variant!=RadianceFlash&&!airborneNow&&!slidingNow&&
       (!v.clip||(v.frame+lag<=v.lastFrame&&allowed(kind,v.frame+lag).execute))){
        req.due=timer+lag;
        single=req;
        buffered={};
        return;
    }
    single={};
    request(req,advancing);
}

void Combat::sample(Input in,bool advancing) noexcept {
    const unsigned held=in.held;
    const unsigned edge=held&~previous;
    const unsigned core=held&(RT|Y|B|A|X);
    const unsigned pressed=edge&core;
    const bool fromCounterChord=(v.clip==226||v.clip==290)&&!v.confirmed&&
        (previous&(RT|B|Y|A|X))==(RT|B);
    previous=held;
    exhaustedNow=in.exhausted;staminaNow=in.stamina;
    v.focus=(held&LT)!=0;
    if(v.clip==290&&v.focus)focusCounter=true;
    airborneNow=in.airborne&&!in.landed;
    slidingNow=in.sliding&&!in.landed;
    stowed=in.sheathed||v.forceSheathe;
    const bool movement=moved(in.x,in.z,options.deadzone);
    const bool runSheathe=(held&RB)&&!(held&LT)&&movement&&((edge&RB)||!wasMoving)&&!core;
    wasMoving=movement;
    if(in.down){
        if(!downWas)interrupt();
        downWas=true;
        if(options.ascendance&&options.wakeSheath&&core==(RT|A)&&pressed){
            wakeQueued=true;
            wakeTime=clamp(options.wakeFrames,1,240);
        }
        if(!wakeTime)wakeQueued=false;
        return;
    }
    if(downWas&&advancing){
        const bool now=wakeRequested();
        downWas=false;
        wakeQueued=false;
        wakeTime=clamp(options.wakeFrames,1,240);
        if(now){
            enter(249,in.x,in.z,BlueSheath);return;
        }
        if(in.naturalRise==161||in.naturalRise==165){
            const int base=in.naturalRise;
            enter(movement?riseDirection(base,in.x,in.z):base,in.x,in.z);
            return;
        }
    }
    if(v.variant==RadianceHold){
        if(holdUsingRB&&(!(held&RB)||(edge&Y)))fireQueued=true;
        return;
    }
    if(v.variant==RadianceFlash&&v.countered&&(edge&RB)&&!core&&!(held&LT)){
        gather(Track::Normal,RB,in,advancing);
        return;
    }
    if(!boostMode()&&core==(Y|B)&&(held&(RB|Boost))){
        single=buffered=frozen={};
        return;
    }
    const bool stick=boostMode()&&options.stickBoost&&(held&(LS|RS))==(LS|RS);
    const bool shortcut=boostMode()&&options.shortcutBoost&&(held&Boost);
    const bool radianceKeys=core==(Y|B)&&((held&RB)||shortcut||stick);
    const bool naked=core==0||core==RT||(core==(RT|B)&&!(edge&B));
    const bool fastBoost=(edge&RB)&&!(held&LT)&&naked&&activeLink()!=0;
    const bool boostEdge=(shortcut&&(edge&Boost))||fastBoost||(stick&&(edge&(LS|RS)));
    const bool chargedB=charge(v.clip)&&v.charge==4&&(edge&B)&&!(edge&RB)&&
        (core==B||core==(RT|B))&&!shortcut;
    const bool radiancePress=(radianceKeys&&(pressed||boostEdge||(edge&RB)))||chargedB;
    if(boostMode()&&radiancePress){
        single=buffered=frozen={};
        if(!boostAllowed(true)&&radianceKeys&&boostWait()>0){
            const unsigned keys=Y|B|((held&RB)?RB:Boost);
            request({Track::Sheath,in.x,in.z,0,v.frame,keys},advancing);
            return;
        }
        if(advancing){
            if(boost(true,in.x,in.z,(held&RB)!=0))return;
            if(radianceKeys)return;
        }
    }
    if(!advancing&&boostMode()&&(radiancePress||boostEdge)){
        if(!boostAllowed(radiancePress))return;
        frozenBoost=radiancePress?((held&RB)?3:2):1;
        frozenBoostX=in.x;frozenBoostZ=in.z;
        return;
    }
    if(advancing&&boostEdge&&boostMode()){
        boost(false,in.x,in.z);
        return;
    }
    // A leading trigger edge can arrive entirely inside hitstop. Arm it
    // immediately but count hold duration only on actual simulation ticks.
    if(core==RT){
        if((edge&RT)||fromCounterChord){rtArmed=true;rtTime=0;}
        if(advancing&&rtArmed&&rtTime<3600)++rtTime;
    }else{
        rtTime=0;
        rtArmed=false;
        canWarmup=false;
    }
    if(v.variant==Flurry&&!advancing){
        if(edge&A)flurryExit=true;
        else if(edge&(Y|RT))postHold=9;
    }
    if(v.variant==Flurry||v.variant==DashOut||v.variant==DashBack||isDouble(v.variant))return;
    // During insertion, an attack tap survives release. A dodge before
    // the weapon seats replaces the tap but cannot become a delayed dodge.
    if(doubleReturn&&v.clip==249&&((core&A)||shortcut))single=buffered=frozen={};
    const bool helmControls=v.clip==233||v.clip==234;
    if(advancing&&!v.clip&&options.virtualFlight&&in.stepDown>0&&!in.down&&!stowed){
        enter(90,in.x,in.z);v.verticalMeters=boundedPositive(in.stepDown,12.f);
    }
    if(pressed||((edge&(RB|LT))&&(held&(LT|RB))==(LT|RB))){
        const bool combination=core&&(core&(core-1));
        if(combination||(held&(LT|RB))==(LT|RB)){
            // Third-key contamination disarms both a pending solo and a chord.
            single=buffered=frozen={};
        }
        if(helmControls){
            if((pressed&(A|X))||(edge&RB))gather(Track::WpOff,held,in,advancing);
            else if(pressed&(Y|RT))gather(Track::Drop,core,in,advancing);
        }else if(v.clip==390||freeFall(v.clip)){
            if(core==X&&freeFall(v.clip))gather(Track::WpOff,X,in,advancing);
            else if(core==Y)gather(Track::JumpSlash,Y,in,advancing);
            else if(core==RT)gather(Track::JumpSpirit,RT,in,advancing);
        }else if((v.clip==2||v.clip==3||v.clip==295)&&
                 (core==Y||core==RT)){
            gather(Track::WpOn,core,in,advancing);
        }else if(sheath(v.clip)){
            if(core==RT)gather(Track::IaiSpirit,RT,in,advancing);
            else if(core==Y||(options.ascendance&&core==B))gather(Track::Draw,core,in,advancing);
            else if(core==A)gather(Track::Dodge,A,in,advancing);
        }else if((held&(LT|RB))==(LT|RB)&&!core)gather(Track::Focus,LT|RB,in,advancing);
        else if(core==(RT|B))gather(Track::Counter,core,in,advancing);
        else if(core==(RT|A))gather(Track::Sheath,core,in,advancing);
        else if(core==(RT|Y))gather(Track::SpiritThrust,core,in,advancing);
        else if(core==(Y|B))gather(fade(v.clip)?Track::Thrust:Track::Fade,core,in,advancing);
        else if(core==Y)gather(Track::Normal,Y,in,advancing);
        else if(core==B)gather(Track::Thrust,B,in,advancing);
        else if(core==RT&&!charge(v.clip))gather(v.clip==237?Track::Release:Track::Spirit,RT,in,advancing);
        else if(core==A)gather(Track::Dodge,A,in,advancing);
        else if(core==X)gather(Track::WpOff,X,in,advancing);
    }else if((edge&RB)&&helmControls)gather(Track::WpOff,RB,in,advancing);
    else if(runSheathe)gather(Track::WpOff,RB,in,advancing);

    if(!advancing)return;
    if(single.active()&&((held&single.buttons)!=single.buttons||timer>=single.due||
       !allowed(single.kind,v.frame+(speedRemainder+playbackTenths())/10).execute)){
        const auto s=single;single={};
        const int before=v.epoch;
        request(s,true);
        if(v.epoch!=before)return;
    }
    if(buffered.kind==Track::Sheath&&(buffered.buttons&(RB|Boost))&&(held&(RT|A|X)))buffered={};
    if(buffered.active()){
        const auto w=allowed(buffered.kind,v.frame);
        const bool heldPre=buffered.kind==Track::Spirit&&buffered.pre&&core==RT&&
            holdSpirit(v.clip,buffered.pressedAt,options.useOverrides);
        if(w.execute&&!heldPre){
            const auto b=buffered;buffered={};
            if(execute(b))return;
        }else if(!w.pre&&!w.execute)buffered={};
    }
    if(rtArmed&&core==RT&&!exhaustedNow&&!charge(v.clip)&&!sheath(v.clip)&&!airborneNow&&!slidingNow&&
       rtTime>=clamp(options.chargeHoldFrames,1,180)){
        if(canWarmup&&v.clip==208&&v.frame<47&&!hitOnce){
            if(paid&&v.aura<3)gain(10);
            stage=0;
            startCharge(in.x,in.z);
            return;
        }
        // A held RT can rescue a missed return from the first legal
        // spirit cancel. It starts ordinary charge, never a free roundslash.
        if((v.clip==226||v.clip==290)&&!v.confirmed&&
           window(v.clip,v.frame,Track::Spirit,options.useOverrides).execute){
            startCharge(in.x,in.z);return;
        }
        if(v.clip==290&&v.confirmed&&boostMode()&&v.frame>=80){
            startCharge(in.x,in.z,true);return;
        }
        if((v.clip&&allowed(Track::Charge,v.frame).execute)||
           (!v.clip&&!stowed&&!single.active()&&!buffered.active())){
            startCharge(in.x,in.z);
            return;
        }
    }
    if(v.clip&&v.variant!=AirSheathe&&!pressed&&!single.active()&&!buffered.active()&&!sheath(v.clip)&&
       !charge(v.clip)&&!aerial(v.clip)&&!helmAir(v.clip)){
        const bool closing=v.clip==2||v.clip==3||v.clip==253||v.clip==295;
        if(recovery(v.clip)){
            const bool stationary=v.clip==161||v.clip==165;
            if(stationary&&movement&&window(v.clip,v.frame,Track::Move,options.useOverrides).execute){
                enter(riseDirection(v.clip,in.x,in.z),in.x,in.z);
            }else if((!stationary&&window(v.clip,v.frame,Track::Idle,options.useOverrides).execute)||
                     (stationary&&movement&&window(v.clip,v.frame,Track::All,options.useOverrides).execute)){
                enter(0);
            }
            return;
        }
        if(rollLink(v.clip)&&((v.clip==64&&v.frame>=24)||(v.clip==65&&v.frame>=25))){
            enter(0);return;
        }
        if(v.clip==61&&v.frame<=41&&movement&&window(61,v.frame,Track::Move,options.useOverrides).execute&&
           !(in.held&(RT|RB|LT))&&mag2(in.x,in.z)>=.88f*.88f){
            // cDodgeToRun opens on the first move key. Its two clips only
            // continue the previous roll. Neither spends stamina or re-arms.
            // The dodge path now follows the stick exactly. Test the same
            // 35-degree gate in the original command frame, not its rotated
            // presentation: an oblique roll must not earn a free dash.
            const float offset=in.yaw-v.rollOrigin;
            const float z=in.z*std::cos(offset)+in.x*std::sin(offset);
            if(z*z>=.67101007f*mag2(in.x,in.z)){
                enter(z>=0?64:65,in.x,in.z);
                return;
            }
        }
        // Ordinary roundslash permits Move at 128, but seats the blade at 150.
        const bool seating=(v.clip==213||v.clip==292)&&!roundStored(v.clip,v.frame);
        if((movement&&!seating&&window(v.clip,v.frame,Track::Move,options.useOverrides).execute)||
           (!movement&&closing&&window(v.clip,v.frame,Track::Idle,options.useOverrides).execute)){
            enter(0);
            if(closing)v.forceSheathe=true;
        }
    }
}
// Called only once the host has returned to grounded weapon-ready control.
// Enter on this same logic step. No phantom prior slash, hit credit, guard
// frames during native recovery, or free meter for the weapon change.
bool Combat::fromStock(const Input& in) noexcept {
    if(!in.followStock||in.sheathed||in.down||in.airborne||in.naturalRise||
       v.clip||v.dodge||v.forceSheathe||downWas)return false;
    const unsigned key=in.followStock;
    Request req{};req.buttons=key;req.x=in.x;req.z=in.z;req.yaw=in.yaw;
    switch(key){
    case Y:req.kind=Track::Normal;break;
    case B:req.kind=Track::Thrust;break;
    case Y|B:req.kind=Track::Fade;break;
    case RT:req.kind=Track::Spirit;break;
    case RT|Y:req.kind=Track::SpiritThrust;break;
    case RT|A:req.kind=Track::Sheath;break;
    case RT|B:req.kind=Track::Counter;break;
    case LT|RB:req.kind=Track::Focus;break;
    case A:if(in.exhausted)return false;req.kind=Track::Dodge;break;
    default:return false;
    }
    sync(in.held);
    stowed=slidingNow=airborneNow=false;stage=0;v.focus=(in.held&LT)!=0;
    if(key==RT){rtArmed=true;rtTime=0;}
    // The native flip mirrors Fade Slash. For a normal hybrid exit the
    // intervening native cut already supplies the setup for the reverse cut.
    // Only thrusts and the red chain resume their previous Wilds cursor.
    if(in.stockPrevious==202)return dispatch(req,202);
    if(key==Y&&v.aura<3){enter(195,in.x,in.z);return true;}
    if((key==Y||key==B)&&in.stockPrevious)return dispatch(req,in.stockPrevious);
    if(key==(RT|B)){enter(v.aura==3?290:226,in.x,in.z);return true;}
    if(key==B&&in.afterHeavy){enter(211,in.x,in.z);return true;}
    return dispatch(req);
}
void Combat::step(Input in) noexcept {
    in.x=axis(in.x);in.z=axis(in.z);
    v.dodge=v.forceSheathe=false;
    v.staminaCost=0;
    v.airWorldX=v.airWorldZ=v.lateralDeltaMeters=v.forwardDeltaMeters=0;
    if(timer>=0x7ffff000){
        if(single.active())single.due-=timer;
        timer=0;
    }
    ++timer;
    exhaustedNow=in.exhausted;staminaNow=in.stamina;
    clocks(in.held,in.art);
    in.landed|=frozenLanding;
    frozenLanding=false;
    const int old=v.epoch;
    if(in.followStock)fromStock(in);
    if(frozenBoost){
        const bool radiance=frozenBoost>=2,rb=frozenBoost==3;
        frozenBoost=0;
        if(!in.down&&boostMode())boost(radiance,frozenBoostX,frozenBoostZ,rb);
    }
    if(frozen.active()&&!in.down){
        const auto f=frozen;frozen={};
        request(f,true);
    }
    if(v.epoch==old&&!in.down)advance(in);
    sample(in,true);
    if(charge(v.clip)&&!chargeReleased&&(in.held&RT)&&!in.exhausted){
        constexpr float marathon[]={1.f,.85f,.7f,.5f};
        v.staminaCost+=chargeStamina*marathon[clamp(options.marathonRunner,0,3)]/60.f;
        staminaHold=1+clamp(options.staminaRecoveryDelay,0,180);
    }
    // 465 opens specific cancels on the same frame as the directional finisher.
    // Resolve both fresh and queued inputs before choosing the default exit.
    if(v.clip==465&&v.frame>=130&&!single.active()&&!in.down){
        const Dir d=direction(in.x,in.z,options.deadzone);
        enter(d==Left?468:d==Right?469:d==Back?473:467,in.x,in.z);
        v.woundConfirmed=true;
    }
}
bool Combat::afterZanshin(unsigned request) noexcept {
    if(v.clip||downWas||v.dodge||v.forceSheathe||airborneNow||
       (request!=Y&&request!=RT&&request!=(RT|A)))return false;
    sync(request==(RT|A)?request:0u);
    enter(250);
    return true;
}
bool Combat::dischargeReady() const noexcept {
    const int i=v.clip;
    // A hold can last indefinitely. There is no previous swing to wait
    // for at rest, in the guard stance or while charging.
    if(!i||sheath(i)||charge(i))return true;
    if(helmAir(i)||aerial(i)||v.variant==AirSheathe)return false;
    // F16 arms the cut. A missed landing has no pulse to arm.
    if(i==237&&v.frame<16)return false;
    return allowed(Track::Sheath,v.frame).execute;
}
void Combat::hostStep(unsigned held,int art,bool discharge) noexcept {
    // Called instead of step() on each unpaused, unfrozen native tick.
    // Hold back old button edges, movement and guard windows. During a
    // native roll we need its configured no-hit countdown to keep advancing.
    if(v.clip||startup||clashArmor||v.armorFrames||(!discharge&&helmQ.age>=0)||releaseQ.age>=0){
        const int recovery=staminaHold,roll=v.rollFrames;
        // A legal discharge is the same handoff as special sheath. Do
        // not delete an already-paid Helm Breaker's seven timed pulses.
        const int landed=helmQ.age;
        interrupt();
        if(discharge)helmQ.age=landed;
        staminaHold=recovery;v.rollFrames=roll;
    }
    sync(held);
    downWas=false;wakeTime=0;
    wasMoving=(held&RB)!=0;
    airborneNow=slidingNow=stowed=false;
    v.dodge=v.forceSheathe=v.focus=false;
    v.staminaCost=0;
    v.airWorldX=v.airWorldZ=v.lateralDeltaMeters=v.forwardDeltaMeters=0;
    clocks(0,art);
}
void Combat::freeze(Input in) noexcept {
    if(!boostMode())clearBoost();
    v.staminaCost=0;
    if(in.landed&&(aerial(v.clip)||helmAir(v.clip)||v.variant==AirSheathe))frozenLanding=true;
    v.airWorldX=v.airWorldZ=v.lateralDeltaMeters=v.forwardDeltaMeters=0;
    in.x=axis(in.x);in.z=axis(in.z);
    sample(in,false);
}
} // namespace kls
