#include "combat/stock.h"
#include <cstdio>
#include <initializer_list>
#include <cstdlib>
using namespace kls;
using namespace kls::stock;
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL %d %s\n",__LINE__,#x);std::exit(2);}}while(0)
int main(){
    Meter m;Combat c;
    c.reset();
    for(int i:{101,102,103,104}){
        auto r=route(i,0);
        m.observe(r.move,2);
        CHECK(!m.credit(i,false));
        m.observe(r.move,26);
        auto amount=m.credit(i,true);
        CHECK(amount==Meter::value(r.move)&&amount>0);
        c.hostGain(amount);
        for(int j=0;j<50;++j){
            m.observe(r.move,j<30?26:float(j));
            CHECK(!m.credit(i,true));
        }
    }
    CHECK(c.view().gauge==100&&c.view().aura==0);
    c.hostGain(35);CHECK(c.view().gauge==100&&c.view().aura==0);
    m.observe(Move::StepBurst,18);CHECK(m.credit(207,true)==23);
    m.observe(Move::StepBurst,22);CHECK(!m.credit(207,true));
    m.observe(Move::StepBurst,76);CHECK(m.credit(208,true)==23);
    m.observe(Move::StepBurst,84);CHECK(!m.credit(209,true));
    m.observe(Move::Burst,46);CHECK(m.credit(202,true)==23);
    m.observe(Move::Burst,55);CHECK(!m.credit(203,true));
    for(auto action:{Move::None,Move::Art,Move::Shadow,Move::Charge}){
        m.observe(action,0);CHECK(!m.credit(0,true));
    }
    m.observe(Move::Wave,40);CHECK(m.credit(165,true)==40);
    m.observe(Move::Wave,39);CHECK(!m.credit(165,true));
    m.observe(Move::Wave,0);CHECK(m.credit(165,true)==40);
    c.reset();
    c.step(Input{Y});c.step(Input{});
    CHECK(c.view().clip);const auto old=c.view().gauge;
    c.hostGain(50);CHECK(c.view().gauge==old);
    std::printf("native damage meter %d checks passed\n",checks);
}
