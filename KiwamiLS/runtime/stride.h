#pragma once
#include "library.h"
#include "motion/turn.hpp"
namespace engine {
// The terrain solver still owns elevation, wall contacts and floor transitions.
// Heading is the root basis. The retargeted pelvis carries the recorded yaw.
struct Stride {
    static constexpr float pi=3.14159265f;
    static constexpr float rad=pi/180.f;
    int id=-1,frame=0,running=0;
    float heading=0,fraction=0,stopping=0;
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
    float facing(Library& bank)const{
        const bool hasYaw=id==32||id==33||arc(id)||id==449||id==451;
        return wrap(heading+(hasYaw?bank.at(id,frame).angle:0.f));
    }
    void start(int i,int f=0){
        id=i;frame=f;fraction=0;
    }
    static float turnToward(float from,float to,float rate){
        return wrap(from+std::clamp(wrap(to-from),-rate,rate));
    }
    static int transition(int from,int to){
        if(aimStep(to))return to==443?10:20;
        if(aimWalk(to))return to==430?15:to==433?20:25;
        if(aimStop(to))return 10;
        if(aimStop(from)&&to==436)return 20;
        if(to==30&&arc(from))return 30;
        if(to==30&&from>=31&&from<=33)return 15;
        if(from==0&&to==31)return 2;
        if(from==34||from==35)return to?10:2;
        return 10;
    }
    static int foot(int from,int at){
        if(from==30)return at%50;
        if(from==31||from==32)return 39;
        if(from==33)return 15;
        if(arc(from))return (at+16-(from==36?18:19)+50)%50;
        return 26;
    }
    static bool rightFoot(int from,int at){
        constexpr int f[]={15,18,11,5,4,4,5,6};
        int index=from>=443?from-439:from-430;
        if(index<0||index>7)return false;
        bool firstRight=index==5;
        return firstRight!=(((at-f[index]+200)/25&1)!=0);
    }
    void update(Library& bank,int previous,float yaw,float camera,float wish,
                float power,bool aim,int ticks,Vec3& delta){
        const bool move=power>.245f;
        const bool wasFocus=focus;
        focus=aim;
        if(!active()){
            heading=yaw;
            if(move&&!aim&&(previous==64||previous==65))start(30,26);
            else start(0);
        }
        const float body=facing(bank);
        if(!move||aim)running=0;
        if(aim){
            if(move){
                int next=ki_motion::TurnSelector::focusMove(wrap(wish-camera),id);
                if(next!=id&&next+13!=id){
                    int at=!aimWalk(id)&&!aimStep(id)?(aimStop(id)?5:10):8;
                    heading=body;start(next+13,next==430?at:0);
                }
            }else if(!wasFocus){
                heading=body;
                start(ki_motion::TurnSelector::focusEntry(wrap(camera-body)));
            }else if(aimWalk(id)||aimStep(id)){
                heading=body;start(rightFoot(id,frame)?447:448);
            }else if(!aimStop(id)&&!aimEntry(id)&&id!=436){
                heading=body;start(436);
            }
        }else if(move){
            float turn=wrap(wish-body);
            if(arc(id)){
                const bool sign=(turn<0)==(id==36);
                if(!sign||fabsf(turn)<15.f*rad){
                    heading=body;
                    start(30,foot(id,frame));
                }
            }
            if(!run(id)){
                const bool side=fabsf(turn)>60.f*rad&&fabsf(turn)<135.f*rad;
                if(side){
                    start(turn<0?32:33);
                    heading=wrap(wish-(turn<0?-pi*.5f:pi*.5f));
                }else{
                    start(31);heading=wish;
                }
            }else if(id==30&&running>=60&&fabsf(turn)>=22.f*rad&&fabsf(turn)<95.f*rad){
                const int next=turn<0?36:37,at=(foot(id,frame)+(next==36?2:3))%50;
                start(next,at);heading=wrap(body-bank.at(id,frame).angle);
            }else if(!arc(id)){
                const float axis=id==32?-pi*.5f:id==33?pi*.5f:0.f;
                float steer=wrap(wish-heading-axis);
                if(fabsf(steer)>1.18f){
                    running=0;start(31);
                    heading=wish;
                }
            }
        }else if(wasFocus){
            start(437);heading=body;
        }else if(moving()){
            stopping=(id==30||arc(id))?1.f:std::min(1.f,frame/28.f);
            int phase=foot(id,frame);
            const bool shortStop=frame<12&&id!=30&&!arc(id);
            start(shortStop?0:phase<13||phase>=38?34:35);
            heading=body;
        }
        for(int i=0;i<ticks;++i){
            if(aim){
                const float target=id==449?camera-pi*.5f:id==451?camera+pi*.5f:camera;
                if(!aimStop(id)||frame<25)
                    heading=turnToward(heading,wrap(target),aimEntry(id)?500.f*rad/60.f:.19634954f);
            }else if(move){
                running=std::min(running+1,120);
                if(!arc(id)){
                    auto axis=id==32?-pi*.5f:id==33?pi*.5f:0.f;
                    heading=turnToward(heading,wrap(wish-axis),.174532925f);
                }
            }
            float speed=moving()&&power<.995f?std::clamp(power,.28f,1.f):1.f;
            fraction+=speed;
            if(fraction<1.f)continue;
            fraction-=1.f;
            auto c=bank.get(id);
            if(!c){start(0);continue;}
            if(aimStep(id)&&frame>=85){
                constexpr int phase[]={17,131,34,37};
                start(id-13,phase[id-443]);
            }else if(frame+1>=int(c->frames.size())||(id==31&&frame>=30)||((id==32||id==33)&&frame>=40)){
                if(id>=31&&id<=33){
                    heading=facing(bank);
                    start(30,foot(id,frame));
                }else if(aimEntry(id)||aimStop(id)){
                    heading=facing(bank);start(436);
                }else if(id==34||id==35||id==437)start(0);
                else {if(arc(id))heading=facing(bank);frame=0;}
            }
            auto a=bank.at(id,frame),b=bank.at(id,frame+1);
            auto d=detail::sub(b.root,a.root);d.y=0;
            if(id==34||id==35)d=detail::mul(d,stopping);
            float basis=heading;
            if(aimWalk(id)||aimStep(id)){
                int axisId=aimStep(id)?id-13:id;
                const float axis=axisId==431?pi*.5f:axisId==432?-pi*.5f:axisId==433?pi:0.f;
                basis=wrap(wish-axis);
            }
            delta=detail::add(delta,rotate(d,basis));
            ++frame;
        }
    }
};
} // namespace engine
