#include "turn.hpp"
#include "visibility.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
#include <algorithm>
#include <limits>
#include <cmath>
#include <array>
using namespace ki_motion;
struct Sample {float x,y,z,angle,p[6];};
static_assert(sizeof(Sample)==40);
struct Bank {
    std::array<std::vector<Sample>,512> samples;
    void load(int id){
        char path[128]={};
        std::snprintf(path,sizeof path,"cache/tracks/%d.bin",id);
        FILE* f=nullptr;
        if(fopen_s(&f,path,"rb")||!f)std::abort();
        Sample v{};
        while(std::fread(&v,sizeof v,1,f)==1)samples[id].push_back(v);
        std::fclose(f);
    }
    Sample at(int clip,int frame) const {
        if(clip<0||clip>=512||samples[clip].empty())return {};
        return samples[clip][std::clamp(frame,0,int(samples[clip].size()-1))];
    }
};
int main(){
    using S=TurnSelector;
    constexpr float r=S::rad;
    Bank bank;
    assert(S::phase(bank,1.f).clip==0);
    for(int id:{247,248,434,449,451,213,292,295,249,250,251,252,253,1,2,3})bank.load(id);
    for(int clip:{247,248}){
        assert(bank.samples[clip].size()==361);
        float worst=0.f;
        const float sign=clip==247?1.f:-1.f;
        for(int i=1;i<360;++i){
            auto q=S::phase(bank,bank.at(clip,i).angle);
            assert(q.clip==clip&&q.frame==i&&q.angle==bank.at(clip,i).angle);
        }
        for(int i=1;i<=72000;++i){
            float yaw=sign*float(i)*.01f*r;
            auto q=S::phase(bank,yaw);
            assert(q.clip==clip&&q.frame>=0&&q.frame<=360);
            const float residual=std::remainder(yaw-q.angle,std::fabs(bank.at(clip,360).angle));
            worst=std::max(worst,std::fabs(residual));
            const float base=S::signedAngle(yaw-q.angle);
            assert(std::fabs(S::signedAngle(base+q.angle-yaw))<.000006f);
        }
        std::printf("%d nearest-frame maximum %.5f deg\n",clip,double(worst/r));
        assert(worst<.713f*r);
    }
    assert(S::focusEntry(89.f*r)==434&&S::focusEntry(90.f*r)==449&&S::focusEntry(-90.f*r)==451);
    assert(S::focusEntry(370.f*r)==434&&S::focusEntry(-145.f*r)==451);
    assert(S::focusMove(39.f*r,430)==430&&S::focusMove(39.f*r,431)==431);
    assert(S::focusMove(-46.f*r,430)==430&&S::focusMove(-46.f*r,432)==432);
    assert(S::focusMove(128.f*r,433)==433&&S::focusMove(128.f*r,431)==431);
    assert(S::focusMove(-138.f*r,433)==433&&S::focusMove(-138.f*r,432)==432);
    for(int i=0;i<4;++i)for(int a=-180;a<=180;++a)
        assert(S::focusMove(float(a)*r,i+430)==S::focusMove(float(a)*r,i+443));
    S turn;
    assert(!turn.iai(bank,true,19.f*r,1.f*r).clip);
    assert(turn.iai(bank,true,20.f*r,2.f*r).clip==247);
    assert(turn.iai(bank,true,6.f*r,2.f*r).clip==247);
    assert(!turn.iai(bank,true,5.f*r,1.f*r).clip);
    assert(turn.iai(bank,true,-30.f*r,-2.f*r).clip==248);
    assert(turn.iai(bank,true,28.f*r,2.f*r).clip==247);
    assert(!turn.iai(bank,false,30.f*r,2.f*r).clip);
    assert(!turn.iai(bank,true,std::numeric_limits<float>::quiet_NaN(),2.f*r).clip);
    for(int i=0;i<20000;i++){
        auto q=turn.iai(bank,true,90.f*r,1.f*r);
        if(q.clip)assert(q.clip==247);
        assert(std::fabs(turn.travelled)<4.f*S::pi);
    }
    for(int id:{213,292,295}){
        const int change=id==295?101:144;
        const int close=id==295?105:150;
        for(int f=0;f<int(bank.samples[id].size());++f){
            unsigned current=mask(id,f);
            assert(current==(f<change?3u:(f<close?9u:4u)));
            for(int next:{0,1,2,3,60,61,62,63,195,200,208,230,247,248,249,250,251,252,253}){
                unsigned v=mask(next,0);
                assert(v==3u||v==4u);
                assert(((v&1u)!=0)!=((v&4u)!=0));
            }
        }
    }
    std::puts("turns and visibility tables OK");
}
