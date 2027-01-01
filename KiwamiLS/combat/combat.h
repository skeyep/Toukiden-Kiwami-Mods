#pragma once
// KiwamiLS | deterministic combat core, one instance per active local hunter.
// Integrate this header and combat.cpp. No engine or platform dependencies.
#include <cstdint>

namespace kls {
using Token = std::uint64_t;  // Nonzero, generation-stamped host entity identifier.
enum Button : unsigned {
    Y=1u, B=2u, RT=4u, A=8u, LT=16u, RB=32u, X=64u,
    Boost=128u, LS=256u, RS=512u
};
struct Input {
    unsigned held=0;
    float x=0, z=0;           // Right, forward in the hunter's pre-turn frame.
    bool landed=false;        // Real touchdown, not the stationary grounded flag.
    bool down=false;          // Native knockdown. Wakeup input survives the edge.
    bool airborne=false;      // Actual ledge / non-helm jump.
    bool exhausted=false;     // No stamina for continued charge or Ascendance stance.
    bool sheathed=false;      // Native idle weapon state, does not cancel an active action.
    bool sliding=false;
    float stepDown=0;        // Height in metres when leaving a traversable ledge.
    float groundDrop=0;      // Signed floor displacement since the previous active sample.
    float yaw=0;              // Heading in radians used to construct this step's x,z.
    bool positionKnown=false;
    float positionX=0,positionZ=0; // Settled world coordinates in metres before this step.
    unsigned followStock=0;  // One-shot, only on the acknowledged neutral tick.
    bool afterHeavy=false;
    int stockPrevious=0;      // Thrust / crimson cursor. 202 selects the native flip route.
    int art=0;                // Native residual stance, 0 / 1 / 2.
    int naturalRise=0;        // Only at the host's own wake-up, blade drawn. 161 prone, 165 supine.
    float stamina=-1.f;       // Source units. Negative only for isolated logic without a host.
};
struct Options {
    bool ascendance=false;
    bool wakeSheath=false;     // Optional knockdown branch. Off for the two-move preset.
    bool boostEnabled=false;   // Keep only Blue Iai and B double when Ascendance is enabled.
    int blueWindowFrames=60;   // GU timing after the blade seats. Freeze during hitstop.
    bool blueOnIaiCounter=true; // Successful Iai + real contact -> special sheath.
    bool useOverrides=true;   // Effective MOT slots 286/287, otherwise legacy tracks.
    int chordFrames=4;        // Host chord grace (60 Hz), 0 = immediate singles.
    int sheathHoldFrames=270;
    int boostFrames=1500;
    int boostStartupFrames=16; // G / single RB contact grace chosen for this host, 0 disables it.
    int radianceEntryFrames=2; // Initial stance F0..1.
    int flashStart=8, flashEnd=24;
    int clashArmorFrames=14;   // ceil(60 * 0.22), prior GU integration.
    bool staggerAlways=false;  // Request every eligible clash without applying resistance.
    int wakeFrames=45;
    int redFrames=2700;
    int redHoldFrames=300;    // _AuraStopTime on reaching red and the first red roundslash.
    int yellowFrames=8100;
    int whiteFrames=11700;
    int wildDamagePercent=100; // Keep source playback neutral. Host preset is 120.
    int chargeHoldFrames=36;
    int redCounterChargeFrames=11; // ceil(.18*60), optional successful red-counter link.
    int spiritLagFrames=6;
    int redCounterStart=5;    // 290 ActionTrg1. Adjustable pending host collision order.
    int evadeWindow=0;        // 0..5, applies to dodge protection, not the counter shell.
    int foresightNoHitFrames=-1; // -1 = player table. 24 reverts to shell-only.
    int rollNoHitFrames=-1;   // -1 = player table. 0 delegates entirely to native rolls.
    int staminaRecoveryDelay=0; // Extra 60 Hz ticks to suppress native regen after a spend.
    bool enhancedFinishers=false; // Optional +20% outside Boost, preserving baseline by default.
    bool virtualFlight=false; // Host with no vertical controller: scripted ballistic fallback.
    int thrustExitMinFrame=94; // Mot230 PHASE_2. Test-only overrides isolate vault position.
    bool stopOnThrustHit=true; // Freeze forward root while completing the thrust wind-up.
    bool autoDrop=true;        // Auto slash at the end of a virtual jump. Off = land at no cost.
    int jointPartShift=0;      // Set to 16 for joint=(part<<16)|sphere, plain IDs use 0.
    bool steerFromStick=true;       // GU horizontal interpretation, false = fixed forward.
    float airSteerBlend=.30f, airDeadzone=50.f/128.f;
    float climbMeters=2.41236f; // End of 232 above local terrain. No vertical root double-add.
    float doubleStepThreshold=.2f; // Strictly above this magnitude, any directional B steps.
    float doubleStepMeters=3.19248f; // Extra lunge of the optional forward two-cut.
    bool auraDamage=true;     // Include the attack bonus in the integer returned by hit/pop.
    float deadzone=0.35f;
    // Explicit levels only. The host must not also apply these multipliers.
    int quickSheathe=0, powerProlonger=0; // 0..3
    int constitution=0, marathonRunner=0; // 0..5, 0..3 respectively.
    int evadeExtender=0;       // 0..3. Red Foresight has its own constant-rate table.
    int evadeExtenderEnd=80;   // Last scaled root delta of a normal Foresight.
    float radianceWalkMps=6.5f; // GU stance estimate. 0 retains stationary movement.
    float flurryDashMeters=12.f; // Outward only. Return distance follows resolved motion.
    bool replaceDodge=false;   // Roll in weapon stance using 60..63 instead of native roll.
    bool stickBoost=false;     // Legacy mod shortcut. Disabled by default.
    int boostLinkFrames=24;    // Host estimate after a successful evade.
    bool drawOnBoost=false;     // Hold with RB+Y+B while stowed, subject to guard state.
    bool boostFromSheath=false; // Official test report. G retains the community shortcut.
    bool holdBoostWithRB=true; // Release RB or press Y again. False keeps the older Y/B hold.
    bool pauseBoostOnCharge=true; // Beta player report. Pause only while RT is held.
    bool bufferBoost=true;     // Use the current action's legal Special Sheathe pre-input.
    bool shortcutBoost=true;   // G, including G+Y+B and the community Special Sheathe link.
};
enum Variant : int {
    Plain, BlueSheath, Double, DoubleForward, ReturnBlue, BlueIai,
    RadianceHold, RadianceFlash, Pursuit, Flurry, DashOut, DashBack, Dividing, AirSheathe
};
struct View {
    int clip=0, frame=0, epoch=0, aura=0, phase=-1, mv=0;
    int strikeEpoch=0;        // Preserved across split clips of one physical cut.
    float gauge=0;
    bool invulnerable=false, armor=false, dodge=false, confirmed=false;
    bool counterWindow=false, staminaLocked=false;
    int noHitFrames=0, rollFrames=0; // Including the current logic tick.
    float staminaCost=0;       // Sum each step exactly once. 25 source units per roll.
                               // Excludes native dodge cost and host Radiance drain.
    bool superArmor=false, hyperArmor=false; // Source SA (minor flinch) and HA separately.
    int lastFrame=0, auraFrames=0, auraHoldFrames=0, regenFrames=0, armorFrames=0;
    bool countered=false, blue=false, boosted=false, focus=false;
    int boostFrames=0, charge=0, spiritStep=0, variant=0;
    bool seatingDouble=false;
    int chargePose=0;
    float chargeFill=0;
    int boostMeter=0, blueFrames=0, rawMv=0, activeFrames=0;
    bool staminaDrain=false, woundConfirmed=false, powered=false, chargeReady=false;
    float attackRate=1, speed=1;
    float damageTakenRate=1.f;    // Incoming damage only. Red charged release armor.
    float directionX=0, directionZ=0;  // Captured request direction.
    float rollOrigin=0;                 // World basis of the dodge press.
    bool aimTurn=false, releaseQuery=false, forceSheathe=false;
    int boostEvent=0, flashEvent=0, clashEvent=0; // Persistent serial numbers, not frame pulses.
    int clashFrames=0, clashStock=0, clashLimit=0;
    Token clashTarget=0;              // Validated enemy of the last successful clash.
    bool clashWindow=false, clashStagger=false;
    bool pending=false;              // Input reservation, includes chord grace and hitstop.
    float verticalMeters=0;          // Height above local terrain. Absolute, not a delta.
    float verticalVelocity=0;        // Metres per source simulation second.
    float rootScale=1;               // Multiply horizontal motion root before adding deltas.
    float rootForwardRate=1;         // Additional local-Z rate, applied only to source root.
    float lateralDeltaMeters=0;      // Same sign as the rig's local X.
    float forwardDeltaMeters=0;      // Add once per step, independently of horizontal root.
    // Alternative world-space representation of the SAME airborne step.
    // Use these OR rotate the two local deltas by Input.yaw, never both.
    float airWorldX=0, airWorldZ=0;
    float partsBreakRate=1.f;       // Parts only. Do not scale main HP or MV.
    float counterPartsBonus=1.f;    // Separate Iai bonus. Stacking is unverified.
    int requestSet=-1;             // Current physical request, -1 outside active windows.
    float aimRate=0;                // Aim-turn track multiplier. Interpolation is estimated.
    unsigned overflows=0;            // Telemetry for too many simultaneous contacts.
    bool fullArmor=false;            // Hard flinch protection. SA alone never enables this.
    int auraMaxHoldFrames=0;
    int auraMaxFrames=0;             // Timed portion of the rank, excluding auraHoldFrames.
    float rollDistanceRate=1.f;     // Optional native dodge adjustment, no double application.
    bool dashFacing=false;          // Heading override. Extra motion uses Input.yaw.
    float dashYaw=0;
};
struct BoostInfo {
    bool canStart=false,canLink=false,canShortcut=false,canFlash=false,canClash=false;
    int link=0;   // 1 Foresight, 2 red Foresight, 3 maximum Spirit Charge.
    int state=0;  // 1 hold, 2 flash, 3 pursuit, 4 flurry, 5 dash, 6 return, 7 seat, 8 boost.
    int linkFrames=0,clashFrames=0,startFrames=0; // Includes this tick. -1 = sustained.
    bool canCancel=false,canPursue=false,canFlurry=false,canFinish=false;
    int flashIn=0;   // Logic steps until flash clash opens. 0 when active or unavailable.
    int clip=0,variant=0,frame=0,activeFrames=0;
    bool canQueue=false,queued=false,heldByRB=false,releasePending=false;
    int startIn=0; // Legal pre-input only. Logic steps until activation with no interruptions.
};
struct Link {
    unsigned serial=0, buttons=0;
    int source=0, press=0, dispatch=0, dest=0, variant=0;
    bool pre=false,frozen=false;
};
struct Suggestion {
    bool execute=false,pre=false;
    int clip=0,variant=0,frame=0,inFrames=0;
    bool nativeDodge=false,boost=false;
    bool retap=false; // Already held. Requires a release and a new button edge.
};
const wchar_t* moveName(int clip, int variant=Plain) noexcept;
struct Capsule {float startCm=0, endCm=0, radiusCm=0;};
struct Collision {
    int count=0, group=-1;
    Capsule caps[2]{};               // Axial distances along +Z from the weapon socket.
    int hitStopId=0, hitStopFrames=0; // Curve end time, never a hard-pause duration.
    float equivalentPauseFrames=0;   // Estimate by integrating the speed deficit.
    bool resolved=false;             // Set 38 reuses the break volume, without native attack data.
    float partsBreakRate=1.f;
};
Collision collision(const View& view) noexcept;
Collision collision_set(int requestSet) noexcept;
struct Blend {
    int startFrame=0, sourceFrames=0, safeFrames=0;
    int curve=0, mode=0;
    bool matched=false;              // Has a MotionConnect record.
};
Blend transition(int fromClip, int toClip, int variant=Plain, int fromFrame=-1) noexcept;
struct Turn {
    int type=0, primaryFrames=24, comboFrames=24;
    float leverDeg=10, maxDeg=10, speedDeg=450;
    bool custom=false;
    float middleDeg=0, startDeg=0, endDeg=0;
};
Turn turn(int clip, int frame=-1) noexcept;
// A source key-time unit is treated as one 60 Hz tick by default. Rate is
// averaged over this tick, not sampled only at its left edge. 65536 == 1.0.
int hitstopRateQ16(int hitStopId, int wallTick, int durationPermille=1000,
                   int strengthPermille=1000) noexcept;
class HitStop {
public:
    int durationPermille=1000; // 0 off. 600 tests a centisecond interpretation.
    int strengthPermille=1000; // 0 off. 1000 uses the full source speed variation.
    void reset() noexcept;
    // Call only after physical damage has been delivered. Same-phase hits
    // on additional enemies do not restart the curve. A new phase replaces it.
    bool trigger(const View& state) noexcept;
    // One call per 60 Hz wall tick, including native hitstop. Skip menu ticks.
    // 0: freeze(input), 1 or 2: step(input) + contact for each logical step.
    // A one-step host can pass maxSteps=1 at the cost of clipped recovery.
    int advance(bool nativeFrozen=false, int maxSteps=2) noexcept;
    bool active() const noexcept {return age<duration;}
    float rate() const noexcept {return lastRate/65536.f;}
    int remaining() const noexcept {return duration-age;}
    int id() const noexcept {return profile;}
private:
    int profile=0, age=0, duration=0, lastRate=65536, carry=32768;
    int epoch=-1, phase=-1, nativeCredit=0, scale=1000, strength=1000;
    int openSteps=0;
    bool nativeSeen=false;
};
struct Damage {
    Token target=0;
    std::uint32_t joint=0;
    int mv=0, clip=0, phase=0, aura=0, epoch=0, rawMv=0;
    float partsBreakRate=1.f,counterPartsBonus=1.f;
    int shellSet=-1;                // wp03_shell.rcol, separate namespace from View::requestSet.
    bool wound() const noexcept {return clip>=460&&clip<=473;}
};
enum class Track : unsigned {
    Normal, Thrust, Fade, Spirit, Counter, Sheath, SpiritThrust, Draw,
    IaiSpirit, Dodge, Release, Charge, Focus, Drop, WpOff, Move, All,
    JumpSlash, JumpSpirit, WpOn, Idle, Count
};
struct Window { bool pre=false, execute=false, generic=false; };
Window window(int clip, int frame, Track target, bool useOverrides=true) noexcept;
int last_frame(int clip) noexcept;
constexpr bool recovery(int id) noexcept {return id>=161&&id<=168;}
int weaponOffFrame(int clip) noexcept; // First source OFF key, -1 if absent.

class Combat {
public:
    Options options{};
    // No allocations or callbacks. step advances one logical frame, then
    // processes the current input sample. New actions start on the authored
    // MotionConnect frame. Do not add the skipped root offset on entry.
    // Call twice per 30 Hz tick with the same held bits, sampling each substep.
    // During pause do not advance. During hitstop freeze() latches inputs only.
    void step(Input in) noexcept;
    // Native takeover. No input processing, but timers and already confirmed
    // Iai follow-ups keep running. Continue to drain pop() every logical step.
    void hostStep(unsigned held,int art=0,bool discharge=false) noexcept;
    // Stamina exhaustion uses the committed sheath link, never _Pre.
    bool dischargeReady() const noexcept;
    void hostGain(int value) noexcept { if(!v.clip)gain(value); }
    // The native release has already seated the blade. Do not repeat clip 249.
    bool afterZanshin(unsigned request) noexcept;
    void freeze(Input in) noexcept;
    View view() const noexcept;
    BoostInfo boostInfo() const noexcept;
    // Fresh chord projected from this frame, assuming no new hits or interruptions.
    Suggestion suggest(unsigned buttons, float x=0, float z=0) const noexcept;
    // Next physical press from the actual held state. A gamepad sample lasts
    // two logic ticks. It may include hitstop and chord arbitration.
    Suggestion project(unsigned buttons,float x=0,float z=0,bool freezeNext=false) const noexcept;
    Suggestion holdCharge(float x=0,float z=0) const noexcept;
    float doubleCost() const noexcept;
    bool canDouble() const noexcept;
    unsigned queuedKeys() const noexcept {return frozen.active()?frozen.buttons:buffered.active()?buffered.buttons:0;}
    Suggestion releaseCharge(float x=0,float z=0) const noexcept;
    Link link() const noexcept {return lastLink;}
    bool wakeRequested() const noexcept {
        return downWas&&wakeQueued&&wakeTime>0&&options.ascendance&&options.wakeSheath;
    }
    void rejectDodge() noexcept {v.rollFrames=0;v.dodge=false;}
    // True for a counter, active dodge protection, or eligible boost clash.
    // Only View.countered indicates a successful counter.
    // eligible applies to boost clashes only. Pass false for projectiles / hazards.
    bool incoming(Token attacker=0, bool eligible=true) noexcept;
    // Call only after the host has accepted a stagger on the same live enemy.
    bool confirmStagger(Token attacker, int clashEvent) noexcept;
    // Only pass enemy contacts after terrain / allegiance / hurtbox filtering.
    // -1 = rejected, 0 = contact-only, >0 = nominal MV for physical damage.
    // weak means a wound / qualifying part, not generic proximity.
    int hit(Token target, std::uint32_t joint=0, bool weak=false) noexcept;
    // A single living enemy anchors release. A large oni supersedes a
    // small one. A new sweep on that enemy may contribute a second joint.
    bool collect(Token target, std::uint32_t joint=0, bool boss=false, bool oldGone=false) noexcept;
    bool acceptsOpening(Token id) const noexcept {return id&&weakParts.count<Capacity;}
    bool canClaimOpening(Token id,std::uint32_t joint) const noexcept;
    int openingCount() const noexcept {return weakCount;}
    void rememberReleaseCut(Token t,std::uint32_t joint) noexcept {
        if(v.clip==295&&t&&v.frame<80&&!releaseCut.target)releaseCut={t,joint};
    }
    void rememberFocus(Token t,std::uint32_t joint) noexcept {
        if(!t||!focusHit||!v.woundConfirmed||!weakParts.count)return;
        // The collision key can be a logical core alias. Keep the native
        // joint from this precise contact for its own wound damage event.
        if(weakParts.entries[weakParts.count-1].target==t&&registeredWounds<weakParts.count){
            registeredWounds=weakParts.count;
            armWound(t,joint);
        }
        if(weakParts.entries[0].target!=t)return;
        if(!focusMark.target)focusMark={t,joint};
        // The wide edge can enter several wounds in one 30 Hz game frame.
        // Keep their *actual* shapes for the narrower, one-shot point test.
        if(!thrustPoint()||weakParts.entries[weakParts.count-1].target!=t||
           pointCount>=weakParts.count||pointCount>=Capacity)return;
        for(int k=0;k<pointCount;++k)if(pointJoints[k]==joint)return;
        pointJoints[pointCount++]=joint;
    }
    Token followTarget() const noexcept {
        const int i=v.clip;
        return focusHit&&v.woundConfirmed&&v.phase>=0&&v.rawMv>0&&
            (i==466||(i>=467&&i<=469)||i==473)?focusMark.target:0;
    }
    std::uint32_t followJoint() const noexcept {return focusMark.joint;}
    // Set 100 is the narrower point contact, distinct from the main
    // thrust (37). The first wounded enemy remains the anchor.
    Token thrustPoint() const noexcept;
    int pointCandidates() const noexcept {return thrustPoint()?pointCount:0;}
    std::uint32_t pointJoint(unsigned index) const noexcept {
        return index<static_cast<unsigned>(pointCandidates())?pointJoints[index]:~0u;
    }
    int pointValue(Token target,std::uint32_t joint) const noexcept;
    bool confirmPoint(Token target,std::uint32_t joint) noexcept;
    void retryFocus(Token target) noexcept;
    std::uint32_t releaseJoint() const noexcept {return release.count?release.entries[0].joint:0;}
    Token releaseAnchor() const noexcept {return release.count?release.entries[0].target:0;}
    int releaseEpoch() const noexcept {return releaseQ.epoch;}
    // Drain each substep, validating target and joint again at time of delivery.
    bool pop(Damage& out) noexcept;
    // Confirm an actual hit. A spatial release can miss its first sample
    // and report later. No more than one spirit reward per pulse.
    bool confirmDamage(const Damage& delivered) noexcept;
    void interrupt() noexcept;   // Hitstun / native action takeover.
    void reset() noexcept;       // Death, weapon switch or scene change.
    void sync(unsigned held) noexcept; // Absorb stale input after menu transitions.

private:
    friend struct TestAccess;
    friend struct HintPlan;
    struct Contact { Token target=0; std::uint32_t joint=0; };
    static constexpr int Capacity=32, Queue=128;
    struct Set {
        Contact entries[Capacity]{};
        int count=0;
        bool add(Contact c, unsigned& overflow) noexcept;
    };
    struct Pending {
        Set targets{};
        int age=-1, next=0, aura=0, epoch=0, scale=1000;
        unsigned rewarded=0;
        bool instant=false;
    };
    struct Request {
        Track kind=Track::Count;
        float x=0,z=0;
        int due=0, pressedAt=0;
        unsigned buttons=0;
        unsigned serial=0;
        int source=0;
        bool pre=false,paused=false;
        float yaw=0;
        bool active() const noexcept {return kind!=Track::Count;}
    };
    View v{};
    Set seen{}, helm{}, release{}, drawn{};
    Pending iaiQ{}, helmQ{}, releaseQ{};
    Damage queue[Queue]{}, lastPopped{}, issued[12]{};
    bool releaseBoss=false;
    unsigned releaseMarks=0;
    Contact releaseCut{},helmMark{},focusMark{};
    bool pointPaid=false;
    int pointCount=0;
    std::uint32_t pointJoints[Capacity]{};
    int head=0, size=0;
    Request buffered{}, single{}, frozen{};
    unsigned accepted=0;
    Link lastLink{};
    unsigned previous=0;
    int timer=0, stage=0, chargeAt=0, chargeTier=0, rtTime=0, sequenceAge=0;
    int chargeSubframe=0;
    int redUses=0, wakeTime=0, helmAura=0, entryAura=0, sheathTime=0;
    int lastPhase=-1, airAge=0, activeAge=0, airSeries=0;
    int boostHits=0, passive=0, speedRemainder=0, releaseScale=1000, helmScale=1000;
    int lastPassiveGain=300, redIaiUses=0, chargeVelocity=10;
    int postHold=0, gainMask=0, weakCount=0;
    int releaseDebt=0; // Second rank is charged 0.15s after 295 ActionTrg1.
    bool flurryExit=false,walkIntent=false;
    float walkMeters=0;
    bool dashOrigin=false,dashReturning=false;
    float dashX=0,dashZ=0,dashHome=0,dashTurn=0,dashTravelX=0,dashTravelZ=0;
    void startDash(Input in) noexcept;
    void dashStep(Input in) noexcept;
    Set weakParts{}, flurryTargets{};
    // Only one opening delay per Focus Strike. Queued wounds remain bound
    // to the original generation even after the sword leaves its collider.
    struct BreakHit {Token token=0;std::uint32_t joint=0;int ordinal=0,clip=0,epoch=0;};
    BreakHit breaks[Capacity]{};
    int breakCount=0,breakDelay=-1,registeredWounds=0;
    void armWound(Token,std::uint32_t) noexcept;
    void deliverWounds() noexcept;
    struct Resistance {Token target=0;int stock=0,limit=1;};
    Resistance resistance[Capacity]{};
    int startup=0, replaceResistance=0, boostAge=0,boostLink=0,clashArmor=0;
    bool clashUsed=false, entryClash=false, standalone=false;
    bool holdUsingRB=false,fireQueued=false;
    Token clashOwner=0;
    bool boostMode() const noexcept {return options.ascendance&&options.boostEnabled;}
    void clearBoost() noexcept;
    int offsetRemaining() const noexcept;
    bool offset(Token attacker) noexcept;
    bool readyBlue=false, canWarmup=false;
    bool rtArmed=false, virtualLanded=false;
    bool airborneNow=false, slidingNow=false, stowed=false, wasMoving=false,exhaustedNow=false;
    float staminaNow=-1.f;
    float driftX=0,driftZ=0;  // Horizontal velocity in the world reference frame.
    bool downWas=false, wakeQueued=false, frozenLanding=false;
    int frozenBoost=0;
    float frozenBoostX=0,frozenBoostZ=0;
    bool counterLive=false, paid=false, hitOnce=false, focusHit=false;
    bool chargeReleased=false, jumpReady=false, helmPaid=false;
    bool dryCharge=false;
    int redChargeFrames=0, staminaHold=0;
    bool doubleReturn=false, focusCounter=false;
    int terrainArc=0;
    bool terrainStep(const Input& in) noexcept;
    bool flightStep(Input in) noexcept;
    bool incomingEnabled() const noexcept;
    int noHitRemaining() const noexcept;
    int duration(int rank) const noexcept;
    int prolong(int ticks) const noexcept;
    int playbackTenths() const noexcept;
    int chargeRate() const noexcept;
    void setAura(int rank) noexcept;
    void raise() noexcept;
    void confirmed() noexcept;
    void gain(int value) noexcept;
    void startCharge(float x, float z, bool full=false) noexcept;
    bool spirit(float x, float z, int next, bool charged=false) noexcept;
    bool boost(bool radiance, float x, float z, bool rb=false) noexcept;
    int activeLink() const noexcept;
    bool boostAllowed(bool radiance, bool pre=false) const noexcept;
    int boostWait() const noexcept;
    void startFlurry() noexcept;
    void armRelease() noexcept;
    void gather(Track kind, unsigned buttons, Input in, bool advancing) noexcept;
    void emit(Pending& pending, int clip, int phase, int mv) noexcept;
    void delays() noexcept;
    void clocks(unsigned held=0,int art=0) noexcept;
    void enter(int clip, float x=0, float z=0, int variant=0) noexcept;
    void updatePhase() noexcept;
    void advance(Input in) noexcept;
    void sample(Input in, bool advancing) noexcept;
    void request(Request request, bool advancing) noexcept;
    bool fromStock(const Input& in) noexcept;
    bool execute(const Request& request) noexcept;
    bool dispatch(const Request& request,int prior=0) noexcept;
    Window allowed(Track kind, int frame) const noexcept;
    int factor(int clip, int rank=-1) const noexcept;
    int scaled(int raw, int clip) const noexcept;
};
} // namespace kls
