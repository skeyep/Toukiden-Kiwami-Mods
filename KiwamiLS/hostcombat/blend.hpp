#pragma once

namespace tkls::host {
// TW 791838 CMotionBlender at model+0x90. The first three fields are
// seconds at model+0xa8, +0xac, +0xb0. Weight is diagnostic only.
// Always assign the three fields individually, never copy sizeof(BlendStep).
struct BlendStep {
    float remaining=0, duration=0, delta=0, weight=1;
    constexpr bool active() const noexcept {return remaining<0;}
};

// Frame units are the source's 60 Hz clock. elapsed includes this step.
// 0x3bd20 sets duration once. 0x3c5c7 updates remaining and delta.
// 0xa3260 blends onto the previous LOCAL pose with this incremental weight.
// Supplying delta=0 while the countdown is negative keeps the previous pose.
// A completed or disabled transition falls back to normal direct sampling.
inline constexpr BlendStep blendStep(int total,int elapsed,int step) noexcept {
    if(total<=0 || elapsed>=total) return {};
    if(elapsed<0) elapsed=0;
    if(step<0) step=0;
    if(step>elapsed) step=elapsed;
    const int left=total-elapsed;
    return {-float(left)/60.f,-float(total)/60.f,float(step)/60.f,
            float(step)/float(left+step)};
}

// Optional clock. Restart on a new outgoing -> incoming pose pair, even
// when the same clip is reused. Pass a stable simulation tick ID, including
// during repeated evaluation. A paused or frozen tick consumes no time.
// If the native evaluator runs twice without rebinding the model, the host
// can clear only +0xb0 after the first evaluation of an active transition.
class BlendClock {
    int total_=0,elapsed_=0;
    unsigned last_=0;
    bool seen_=false;
public:
    constexpr void start(int total) noexcept {
        total_=total>0 ? total : 0;
        elapsed_=0;seen_=false;
    }
    constexpr void reset() noexcept {start(0);}
    constexpr int elapsed() const noexcept {return elapsed_;}
    constexpr bool active() const noexcept {return elapsed_<total_;}
    constexpr BlendStep hold() const noexcept {return blendStep(total_,elapsed_,0);}
    constexpr BlendStep next(unsigned tick,int step) noexcept {
        if(!active() || (seen_ && tick==last_)) return hold();
        seen_=true;last_=tick;
        if(step<=0) return hold();
        if(step>total_-elapsed_) step=total_-elapsed_;
        elapsed_+=step;
        return blendStep(total_,elapsed_,step);
    }
};
} // tkls::host
