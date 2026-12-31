#pragma once
// Exercise the real runtime handoff over private fixture arrays only.
// This test never loads game code and never attaches to a running process.
#include "../runtime/hunter.h"
#include <cassert>
#include <cstdio>
#include <memory>
#include <vector>

namespace {
using namespace engine;
struct Fixture {
    std::vector<unsigned char> memory;
    Address base,player,unit,model,source,resource,rows;
    std::unique_ptr<Hunter> hunter=std::make_unique<Hunter>();
    Motion motion;
    Fixture():memory(0x922000),base(Address(memory.data())),player(base+0x1000),
        unit(base+0x4000),model(base+0x5000),source(base+0x5400),
        resource(base+0x5800),rows(base+0x6000){
        const auto type=lookup_types(0x5608987e,0x922000);
        assert(type);
        game={base,type};
        field<Address>(game.at(type->CActDmgCollRegister),8)=game.at(0x19cb0);
        field<Address>(game.at(type->CActDmgCollRegister),16)=game.at(0x19d80);
        field<Address>(player,0)=game.at(type->CActUnitPlayerTachi);
        field<Address>(player,0x1980)=game.at(type->CActTachiAction);
        field<Address>(player,0x1988)=player;
        field<int>(player,0x178)=1;
        field<Address>(player,0x168)=unit;
        field<Address>(unit,0)=game.at(type->CUnitAlly);
        field<Address>(player,0xa0)=model;
        field<Address>(player,0xd8)=source;
        field<Address>(source,0)=game.at(0x6443b8);
        field<Address>(model,0x40)=model+0x200;
        field<Address>(model,0x200)=model;
        field<Address>(model,0x90)=game.at(type->CMotionBlender);
        field<Address>(model,0x98)=source;
        field<Address>(player,0x198)=resource;
        field<Address>(resource,0x38)=rows;
        field<Address>(resource,0x40)=resource+0x100;
        field<unsigned short>(resource,0x48)=500;
        field<unsigned short>(resource,0x4a)=2;
        const auto rowOffset=0x74;
        field<unsigned>(rows,rowOffset+4)=0x20000000u;
        field<unsigned short>(resource,0x100+480*2)=1;
        field<unsigned short>(resource,0x100+405*2)=1;
        field<float>(player,0xe0)=15.f;
        for(int i=0;i<4;i++){
            auto a=base+0x10000+0x1000*i;
            auto m=a+0x300,parts=a+0x600;
            field<Address>(player,0x690+8*i)=a;
            field<Address>(a,0)=game.at(type->CActWeapon);
            field<Address>(a,0x168)=player;
            field<Address>(a,0xa0)=m;
            field<Address>(m,0x30)=parts;
            field<Address>(m,0x58)=model;
            field<Address>(m,0x78)=0x80;
            field<Address>(parts,0)=game.at(0x692878);
            field<Address>(parts,0x98)=m;
            field<int>(parts,0x6c)=i?2:21;
        }
        motion.obj.desc=&motion;
        motion.obj.samples=400;
        hunter->actor=player;
    }
    Address gear(int i) const{return ref(ref(player,0x690+i*8),0xa0);}
    int& socket(int i){return field<int>(ref(gear(i),0x30),0x6c);}
    void assertGear(unsigned wanted,int joint){
        unsigned bits=0;
        for(int i=0;i<4;i++){
            assert(socket(i)==(i?joint:21));
            const unsigned value=read<unsigned>(gear(i)+0x78);
            assert((value&~4u)==0x80);
            if(!(value&4))bits|=1u<<i;
        }
        assert(bits==wanted);
    }
    void attach(int clip,int frame){
        hunter->bound=&motion;
        hunter->bindUnit=unit;
        hunter->bindModel=model;
        assert(motion.bind(player,frame,frame-1));
        auto bits=ki_motion::mask(clip,frame);
        visibleSword(player,bits);
        assertGear(bits,22);
        assert(hasSwordAttachment(player));
    }
    void test(int clip,int frame,int target,bool interrupted){
        attach(clip,frame);
        field<int>(player,0xd0)=target;
        if(interrupted){
            field<Address>(model,0x98)=source;
            field<float>(model,0xa4)=.82f;
        }
        hunter->unbind(player);
        assertGear(target==480||target==405?4u:3u,2);
        assert(!hasSwordAttachment(player));
        assert(ref(model,0x98)==source);
        assert(read<float>(model+0xa4)==(interrupted?.82f:.25f));
        assert(!hunter->bound&&!hunter->bindModel&&!hunter->bindUnit);
    }
    void reject(){
        for(int j=0;j<4;j++){
            attach(213,145);
            field<Address>(model,0x98)=source;
            if(j==0)hunter->bindUnit++;
            if(j==1)hunter->bindModel++;
            if(j==2)field<Address>(model,0x98)=source+0x100;
            if(j==3)field<Address>(model,0x200)=0;
            hunter->unbind(player);
            assertGear(9,22);
            field<Address>(model,0x200)=model;
        }
        // The host already rebound the gear and selected its own mask.
        attach(295,105);
        field<Address>(model,0x98)=source;
        for(int i=1;i<4;i++)socket(i)=2;
        field<int>(player,0xd0)=0;
        hunter->unbind(player);
        assertGear(4,2);
    }
};
}
