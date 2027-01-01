#pragma once
#include "library.h"
#include "roll_heading.h"
#include "motion/turn.hpp"
#include <initializer_list>
namespace engine {
// The terrain solver still owns elevation, wall contacts and floor transitions.
// The actor, the next command and the render pose share the same heading.
// Presentation clips with recorded yaw use the matching neutral visual.
struct Stride {
    static constexpr float pi=3.14159265f;
    static constexpr float rad=pi/180.f;
    RollPlant plant{};
    int id=-1,frame=0,running=0;
    float heading=0,fraction=0,beat=0;
    float lastWish=0,launchAngle=0;
    int bankTime=0,straightTime=0;
    int resume=0,savedPhase=0,savedSpeed=0,rollExit=0;
    bool tracking=false;
    bool focus=false;
    static bool aimStep(int i){return i>=443&&i<=446;}
    static bool aimWalk(int i){return i>=430&&i<=433;}
    static bool aimEntry(int i){return i==434||i==449||i==451;}
    static bool aimStop(int i){return i==447||i==448;}
    static bool arc(int i){return i==36||i==37;}
    static bool run(int i){return (i>=30&&i<=33)||arc(i);}
    bool moving()const{return run(id)||aimWalk(id)||aimStep(id);}
    bool active()const{return id>=0;}
    void reset(){*this={};}
    float facing(Library&)const{return heading;}
    void start(int i,int f=0){
        id=i;frame=f;fraction=0;
    }
    static float turnToward(float from,float to,float rate){
        return wrap(from+std::clamp(wrap(to-from),-rate,rate));
    }
    static int transition(int from,int to){
        if(aimStep(to))return to==443?10:20;
        if(aimWalk(to))return aimWalk(from)||aimStep(from)?8:12;
        if(aimStop(to))return 10;
        if(aimStop(from)&&to==436)return 20;
        if(arc(to)||arc(from))return 12;
        if(to==30&&from>=31&&from<=33)return 12;
        if(from==60&&to==30)return 16;
        if((from==62||from==63)&&(to==32||to==33))return from==62?12:14;
        if(to==30&&(from==64||from==65))return 8;
        if(from==0&&to==31)return 2;
        if(from==34||from==35)return to?10:2;
        return 10;
    }
    // Stance phases measured from the paired boots of the neutral poses.
    // The right arc loops in 45 samples, the left in 46 with the other foot.
    static int arcPeriod(int i){return i==36?45:46;}
    static int arcOffset(int i){return i==36?-2:26;}
    static int fromArc(int i,int at){
        int n=arcPeriod(i);
        return ((at%n*50+n/2)/n+arcOffset(i)+50)%50;
    }
    static int intoArc(int i,int phase){
        int n=arcPeriod(i);
        return (((phase-arcOffset(i)+50)%50)*n+25)/50%n;
    }
    static int foot(int from,int at){
        if(from==30)return at%50;
        if(from==31)return 38;
        if(from==32)return 39;
        if(from==33)return 17;
        if(arc(from))return fromArc(from,at);
        if(from==60)return 2;
        if(from==64)return 28;
        if(from==65)return 42;
        return 26;
    }
    // Nearest boot to the ground, sampled at the changes of support. Each
    // interval is one half-cycle. The four aim loops have different periods.
    // Range [0,1) means the left boot supports the body, [1,2) the right.
    static float support(int from,int at){
        auto phase=[&at](bool left,std::initializer_list<int> keys){
            int prev=*keys.begin();
            for(int stop:keys){
                if(stop==prev)continue;
                if(at<stop)return (left?0.f:1.f)+float(std::max(0,at-prev))/(stop-prev);
                left=!left;prev=stop;
            }
            return left?0.f:1.f;
        };
        switch(from){
        case 430:return phase(false,{-14,12,34,57,78,101,121,147});
        case 431:return phase(false,{-13,13,38,63,90,114,138,164});
        case 432:return phase(true,{-7,17,36,52,78,93,118,133,155,173,192,216});
        case 433:return phase(false,{-8,12,39,58,79,102,122,142});
        case 443:return phase(true,{3,16,37,55,80,102});
        case 444:return phase(false,{2,14,46,66,92});
        case 445:return phase(true,{3,18,47,65,87});
        case 446:return phase(false,{3,13,41,62,87});
        case 31:return phase(true,{0,11,28,47});
        case 32:return phase(true,{0,17,39,57});
        case 33:return phase(false,{0,17,37,56});
        default:
            at=foot(from,at);
            return phase(true,{-15,12,35,62});
        }
    }
    static int loopFrame(int from,int at,int to){
        const float p=support(from,at);
        auto map=[p](int left,int right,int end,int period){
            float f=p<1?left+p*(right-left):right+(p-1)*(end-right);
            return int(f+.5f)%period;
        };
        switch(to){
        case 430:return map(12,34,57,135);
        case 431:return map(114,138,164,151);
        case 432:return map(36,52,78,199);
        case 433:return map(58,79,102,130);
        default:return map(35,62,85,50);
        }
    }
    // Turn lean follows sustained intent. A snap across the stick or noise at
    // centre must not reset the gait cycle or start a fixed-radius yaw turn.
    void chooseArc(float wish,int ticks){
        float omega=tracking?wrap(wish-lastWish)/(ticks*rad):0.f;
        tracking=true;lastWish=wish;
        int sign=omega>0?1:-1;
        bool flick=fabsf(omega)>35.f;
        if(flick)launchAngle=0;
        if(fabsf(omega)>=1.25f)rollExit=0;
        if(!flick&&fabsf(omega)>=1.25f){
            bankTime=sign*std::min(8,ticks+std::max(sign*bankTime,0));
            straightTime=0;
        }else if(flick||fabsf(omega)<.6f){
            straightTime=flick?6:std::min(6,straightTime+ticks);
            if(straightTime>=4)bankTime=0;
        }else straightTime=0;
        int desired=bankTime>=4?37:bankTime<=-4?36:30;
        if(arc(id)&&((id==36&&bankTime>=0)||(id==37&&bankTime<=0))){
            frame=fromArc(id,frame);id=30;
        }
        if(id==30&&desired!=30){
            frame=intoArc(desired,frame);id=desired;
        }
    }
    // Advance over an endpoint only when time remains to step into the
    // successor. Preserve the fractional sample at all cyclic transitions.
    void prepare(Library& bank){
        auto c=bank.get(id);
        if(!c){start(0);return;}
        if(aimStep(id)&&frame>=85){
            constexpr int phase[]={17,131,34,37};
            frame=phase[id-443];id-=13;
        }else if(frame+1>=int(c->frames.size())||(id==31&&frame>=30)||((id==32||id==33)&&frame>=40)){
            if(id>=31&&id<=33){frame=foot(id,frame);id=30;}
            else if(aimEntry(id)||aimStop(id))start(436);
            else if(id==34||id==35||id==437)start(0);
            else frame=0;
        }
    }
    // Decouple root distance from integer pose sampling. At partial stick the
    // pose can last several ticks while the actor keeps moving each tick.
    float aimTravel(Library& bank,float amount){
        float distance=0;
        while(amount>0){
            prepare(bank);
            const Vec3 d=detail::sub(bank.at(id,frame+1).root,bank.at(id,frame).root);
            const int axis=aimStep(id)?id-13:id;
            const float step=axis==431?d.x:axis==432?-d.x:axis==433?-d.z:d.z;
            const float part=std::min(amount,1.f-fraction);
            distance+=part*std::max(0.f,step);
            amount-=part;fraction+=part;
            if(fraction>=1.f){fraction=0;++frame;}
        }
        return distance;
    }
    void update(Library& bank,int previous,float yaw,float camera,float wish,
                float power,bool aim,int ticks,Vec3& delta){
        if(ticks<=0)return;
        const bool move=power>.245f;
        power=std::clamp(power,0.f,1.f);
        const bool wasFocus=focus;
        focus=aim;
        if(!active()){
            heading=yaw;
            if(move&&!aim&&(previous==60||previous==64||previous==65)){
                start(30,foot(previous,0));
                if(previous==60)rollExit=60;
                else running=12;
            }else start(0);
        }
        if(!move&&!aim&&(id==30||arc(id))){
            savedPhase=foot(id,frame);savedSpeed=running;resume=5;
        }
        if(aim)resume=0;
        else if(!move)resume=std::max(0,resume-ticks);
        if(!move||aim){rollExit=running=bankTime=straightTime=0;tracking=false;beat=0;}
        if(aim){
            if(move){
                const int next=ki_motion::TurnSelector::focusMove(wrap(wish-camera),id);
                if(next!=id&&next+13!=id){
                    if(moving()){frame=loopFrame(id,frame,next);id=next;}
                    else start(next+13,next==430?(aimStop(id)?5:10):0);
                }
            }else if(!wasFocus){
                start(ki_motion::TurnSelector::focusEntry(wrap(camera-heading)));
            }else if(aimWalk(id)||aimStep(id)){
                start(support(id,frame)<1.f?447:448);
            }else if(!aimStop(id)&&!aimEntry(id)&&id!=436)start(436);
        }else if(move){
            if(!run(id)){
                const float turn=wrap(wish-heading);
                const bool side=fabsf(turn)>60.f*rad&&fabsf(turn)<135.f*rad;
                if(resume){
                    // Crossing centre for a poll during a reversal must not
                    // replay the full launch or drop back to idle pace.
                    start(30,savedPhase);running=savedSpeed;resume=0;
                }else if(wasFocus&&moving()){
                    start(30,loopFrame(id,frame,30));
                }else{
                    if(side&&(previous==62||previous==63))rollExit=previous;
                    launchAngle=side&&!rollExit?turn:0.f;
                    start(side?(turn<0?32:33):31);
                }
            }
            chooseArc(wish,ticks);
        }else if(wasFocus)start(437);
        else if(moving()){
            const int phase=foot(id,frame);
            const bool shortStop=frame<12&&id!=30&&!arc(id);
            start(shortStop?0:phase<13||phase>=38?34:35);
        }
        float distance=0;
        for(int i=0;i<ticks;++i){
            if(aim){
                heading=turnToward(heading,camera,aimEntry(id)?500.f*rad/60.f:.19634954f);
                if(move){distance+=aimTravel(bank,power);continue;}
            }else if(move){
                // Yaw follows the live world tangent on the 60 Hz clock,
                // regardless of stick radius or the arc's authored yaw rate.
                // Match native m5 speed and launch ramp. Only run poses are
                // paced to the 359 cm / 50 sample gait, never combat clips.
                beat+=500.f/359.f;
                const int steps=int(beat);beat-=steps;
                running=std::min(120,running+steps);
                float desired=wish;
                if((id==32||id==33)&&running<14){
                    // Match the shape of the lateral push-off, never carrying
                    // its authored 90 degrees through the next action.
                    const float completed=fabsf(bank.at(id,running).angle)/(pi*.5f);
                    desired=wrap(wish-launchAngle*(1.f-completed));
                }
                // A recovering shoulder carries the full length of the blade.
                // Ease its pivot without delaying travel or the next command.
                float limit=24.f;
                if(rollExit==60)limit=10.f;
                else if(rollExit)limit=(rollExit==62?7.f:5.f)*std::max(.75f,power);
                heading=turnToward(heading,desired,limit*rad);
                if(fabsf(wrap(heading-desired))<.001f)rollExit=0;
                distance+=std::min(10.f,6.f+.36f*running)*power;
                fraction+=steps*power;
                while(fraction>=1.f){fraction-=1.f;prepare(bank);++frame;}
                continue;
            }
            prepare(bank);++frame;
        }
        if(distance>0)delta=detail::add(delta,rotate({0,0,distance},wish));
    }
};
} // namespace engine
