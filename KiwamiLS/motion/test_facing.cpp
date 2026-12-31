// Regression for the actual constexpr table and the selector's hold clock.
#include "facing.hpp"
#include "turn.hpp"
#include "visibility.hpp"
#include <cassert>
#include <algorithm>
#include <cstdio>
#include <cstdint>
#include <vector>
#include <cmath>

int main(){
    using ki_motion::TurnExit;
    TurnExit turn{};
    assert(!turn.active()&&turn.height(15)==0.f);
    turn.start(250,5,12);
    assert(!turn.active());
    turn.start(247,-1,12);
    assert(!turn.active());
    turn.start(248,361,12);
    assert(!turn.active());
    std::uint64_t poses=0;
    for(int id:{247,248}){
        double total=0;
        float peak=0,velocity=0;
        for(int p=0;p<=360;++p){
            assert(ki_motion::mask(id,p)==4);
            for(int frame=0;frame<143;++frame){
                turn.start(id,p,frame);
                assert(turn.active()&&turn.height(-1)==0&&turn.height(0)==0&&turn.height(30)==0);
                TurnExit wrapped{};
                wrapped.start(id,p,frame-143);
                for(int age=1;age<TurnExit::duration;++age){
                    float y=turn.height(age);
                    assert(y==wrapped.height(age));
                    assert(y>=0.f&&y<=6.6f);
                    peak=std::max(peak,y);
                    velocity=std::max(velocity,std::fabs(y-turn.height(age-2)));
                    total+=y;
                    ++poses;
                }
                turn.reset();
                assert(!turn.active()&&turn.height(15)==0);
            }
        }
        assert(peak==(id==247?2.65625f:6.5625f));
        std::printf("id %d peak %.5f cm max 30 Hz step %.5f cm sum %.5f\n",id,peak,velocity,total);
    }
    assert(poses==2994134);
    std::printf("PASS: %llu turn-exit offsets, wrapping, bounds and reset\n",
                static_cast<unsigned long long>(poses));
}
