#pragma once
#include "combat/stock.h"

namespace engine {
// The original release is two native phases. Never leave it early or advance
// the draw's counter frames while the host still owns the blade.
struct ZanshinReturn {
    bool window=false,aborted=false,accepted=false;
    unsigned request=0,previous=0;
    static constexpr unsigned hold=kls::RT|kls::A;
    static constexpr auto normal=kls::stock::route(203,203);
    static constexpr auto step=kls::stock::route(206,209);
    // The engine also starts a discharge on its own at zero stamina.
    // Identify the live tachi motion, not the RB that may have ended long ago.
    static constexpr bool discharge(int action,int motion) noexcept {
        return ((action==203||action==204)&&motion>=201&&motion<=204)||
               (action==205&&motion==206)||
               ((action==206||action==207)&&motion>=207&&motion<=210);
    }
    static bool returning(int action,int motion,float frame){
        // The next action becomes visible one update before its motion.
        return ((action==203||action==204)&&motion==203&&frame>=normal.pre)||
               (motion==204&&(action==204||(action>=0&&action<=5)))||
               // Advancing discharge has its own impact, followed by m209.
               // Do not steal the strike or transfer its attack window.
               ((action==206||action==207)&&motion==209&&frame>=step.pre)||
               (motion==210&&(action==207||(action>=0&&action<=5)));
    }
    static bool seated(int action,int motion,float frame){
        // Stationary m203 sits at the hip around F84..100; m209 keeps
        // the same hold at F120..134. The bright cut has already landed.
        return (action==203&&motion==203&&frame>=normal.chain)||
               (action==206&&motion==209&&frame>=step.chain);
    }
    bool bridges(int action,int motion)const{
        return accepted&&window&&(action>=0&&action<=5)&&(motion==203||motion==209);
    }
    unsigned sample(unsigned keys,bool recovery,bool free,bool cancel){
        using namespace kls;
        const unsigned face=keys&(Y|B|X|A|RT);
        const unsigned next=face&~previous;
        previous=face;
        // An interrupted recovery cannot re-open on the very same animation.
        if(cancel||aborted||(!recovery&&!(window&&free))){
            aborted=recovery&&(cancel||aborted);
            accepted=window=false;request=0;return 0;
        }
        if(next){
            if(face==hold||face==Y||face==RT)request=face;
            else {request=0;aborted=recovery;accepted=window=false;return 0;}
        }
        window=recovery;
        if(recovery)return 0;
        // m204 / m210 already sheathed the sword. No extra input, replay
        // of the insertion, repeat damage or premature counter start.
        accepted=false;
        const unsigned out=request?request:hold;
        request=0;
        return out;
    }
};
} // namespace engine
