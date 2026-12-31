#pragma once
namespace ki_motion {
// Additional visual Y offset, in centimeters. The source actor position,
// attack geometry and rotation stay untouched. Only applies to a 30-tick
// exit from a yaw-neutral turn back into the 143-sample idle.
struct TurnExit {
    static constexpr int duration=30;
    int row=-1,phase=0;
    bool active() const noexcept { return row>=0; }
    void reset() noexcept { row=-1;phase=0; }
    void start(int outgoingId,int outgoingFrame,int incomingFrame0) noexcept {
        reset();
        if((outgoingId!=247&&outgoingId!=248)||outgoingFrame<0||outgoingFrame>360)return;
        row=(outgoingId==248?361:0)+outgoingFrame;
        const int x=incomingFrame0%143;
        phase=(x<0?x+143:x)/8;
    }
    float height(int elapsedTicks) const noexcept {
        if(!active()||row>=722||phase<0||phase>=18||elapsedTicks<=0||elapsedTicks>=duration)return 0.f;
        static constexpr unsigned char coverage[722][18][29]={
#include "facing_height.inc"
        };
        return float(coverage[row][phase][elapsedTicks-1])*(1.f/32.f);
    }
};
} // namespace ki_motion
