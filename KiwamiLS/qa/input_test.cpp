#include "runtime/controls.h"
#include "runtime/keyboard.h"
#include <cstdio>
#include <cstdlib>
#include <random>

using namespace engine;
using namespace kls;
struct Event{unsigned dwOfs,dwData,dwTimeStamp,dwSequence;};
static unsigned tested;
#define TEST(x) do { ++tested; if(!(x)){std::fprintf(stderr,"line %d %s\n",__LINE__,#x);std::exit(1);} }while(0)
int main(){
    KlsBridge stub{};
    api=&stub;
    Controls c;
    Keyboard keyboard;
    Event e[256]{};
    auto poll=[&](unsigned count,unsigned cap=32u,bool on=true){
        return keyboard.update(stub.frame,stub.keyboard,e,count,cap,50,[&](BYTE* s){
            if(on)c.filterActive(s);
        });
    };
    auto input=[&](){return c.sampleAt(0,0);};
    // Deliberately hold, release, and deliver a full tap within a single DI poll.
    e[0]={38,128,20,1};e[1]={38,0,21,2};e[2]={25,128,23,3};e[3]={25,0,24,4};
    TEST(poll(4)==0);TEST(input().held==(Y|B));
    TEST(poll(0)==0);TEST(input().held==(Y|B));
    ++stub.frame;TEST(poll(0)==0);TEST(input().held==0);
    e[0]={40,128,20,1};e[1]={39,128,21,2};
    TEST(!poll(2));TEST(input().held==(RT|A));
    ++stub.frame;TEST(!poll(0));TEST(input().held==(RT|A));
    ++stub.frame;
    e[0]={40,0,30,3};e[1]={39,0,31,4};
    TEST(!poll(2));TEST(!input().held);
    // Unowned hotkeys preserve their order and timestamps.
    e[0]={18,128,100,5};e[1]={38,128,103,6};e[2]={19,128,104,7};e[3]={18,0,111,8};e[4]={15,128,250,9};
    ++stub.frame;
    TEST(poll(5)==3);TEST(e[0].dwOfs==18&&e[0].dwTimeStamp==100);
    TEST(e[1].dwOfs==18&&e[1].dwTimeStamp==111);TEST(e[2].dwOfs==15&&e[2].dwSequence==9);
    TEST(input().held==(Y|RB));TEST(input().z==0);
    ++stub.frame;
    TEST(poll(0,1,false)==1);TEST(e[0].dwOfs==19&&e[0].dwData==128); // Menu transition.
    TEST(poll(0,1,false)==1);TEST(e[0].dwOfs==38&&e[0].dwData==128);
    TEST(poll(0,1,false)==0);
    ++stub.frame;TEST(poll(0,32,true)==2);
    keyboard.reset(stub.keyboard);
    TEST(input().held==0);
    c.allowRoll=true;
    TEST(poll(0)==1);TEST(e[0].dwOfs==39&&e[0].dwData==128);
    TEST(!input().held);
    ++stub.frame;c.allowRoll=false;
    TEST(poll(0)==1);TEST(e[0].dwOfs==39&&e[0].dwData==0);
    // Do not convert or reorder unowned events, even at capacity.
    std::minstd_rand gen(7219);
    for(unsigned round=0;round<8000;round++){
        keyboard.reset(stub.keyboard);
        const unsigned n=1+gen()%64;
        Event orig[64];
        for(unsigned j=0;j<n;j++)orig[j]=e[j]={gen()%256,128*(gen()%2),gen(),j};
        ++stub.frame;
        TEST(poll(n,n,false)==n);TEST(std::memcmp(orig,e,n*sizeof(Event))==0);
        TEST(std::memcmp(keyboard.held,keyboard.sent,256)==0);
    }
    keyboard.reset(stub.keyboard);stub.connected=true;
    auto pad=[&](WORD b=0,BYTE l=0,BYTE r=0,short x=0,short z=0){
        ++stub.frame;
        stub.pad.Gamepad={b,l,r,x,z,0,0};
        XINPUT_STATE host=stub.pad;
        c.filterActive(&host);c.poll();
        return host.Gamepad;
    };
    TEST(!pad(0x8000).wButtons&&input().held==Y);
    TEST(!pad(0x2000).wButtons&&input().held==B);
    TEST(!pad(0xa200).wButtons&&input().held==(RB|Y|B));
    pad();stub.keyboard[34]=128;TEST(input().held==0);stub.keyboard[34]=0;
    stub.keyboard[17]=stub.keyboard[57]=128;TEST(!input().held&&c.utility);
    stub.keyboard[17]=stub.keyboard[57]=0;input();
    TEST(!pad(0x1000,0,255).bRightTrigger&&input().held==(RT|A));
    TEST(!pad(0x0200,255).wButtons&&input().held==(LT|RB));
    TEST(!pad(0x2000,0,255).wButtons&&input().held==(RT|B));
    TEST(!pad(0x4000).wButtons&&input().held==X);
    c.canRun=true;
    // R + movement: the host needs Space for running after sheathing,
    // while the mod must continue seeing RB, not its synthetic Space.
    pad();input();
    ++stub.frame;e[0]={19,128,126,1};
    TEST(poll(1)==0&&input().held==RB&&!c.utility&&!keyboard.sent[57]);
    ++stub.frame;e[0]={17,128,127,2};
    TEST(poll(1)==2&&e[0].dwOfs==17&&e[1].dwOfs==57&&e[1].dwData==128);
    TEST(input().held==RB&&input().z>.99f&&!c.utility&&!stub.keyboard[57]);
    ++stub.frame;e[0]={47,128,128,3};
    TEST(poll(1)==2&&e[0].dwOfs==17&&!e[0].dwData&&e[1].dwOfs==57&&!e[1].dwData);
    TEST(input().held==(LT|RB)&&input().z>.99f);
    ++stub.frame;e[0]={47,0,129,4};c.canRun=false;
    TEST(poll(1)==1&&e[0].dwOfs==17&&e[0].dwData==128&&!keyboard.sent[57]&&input().held==RB);
    ++stub.frame;c.canRun=true;
    TEST(poll(0)==1&&e[0].dwOfs==57&&e[0].dwData==128&&input().held==RB&&!c.utility);
    ++stub.frame;e[0]={17,0,130,5};
    TEST(poll(1)==2&&e[1].dwOfs==57&&!e[1].dwData);
    ++stub.frame;e[0]={19,0,131,6};
    TEST(poll(1)==0&&!input().held&&!c.utility);
    TEST(pad(0x0200,0,0,0,30000).wButtons==0x200);
    input();
    auto move=pad(0x8200,0,0,0,30000);
    TEST(!move.wButtons&&!move.sThumbLY&&(input().held&Y)&&input().z>.91f);
    pad();input();
    auto right=pad(0xa000,0,0,32767,0);
    TEST(!right.sThumbLX&&!right.wButtons&&input().held==(Y|B)&&input().x>.99f);
    TEST(!pad(0x0040).wButtons);TEST(!pad(0x0040).wButtons);
    TEST(!pad(0xc0).wButtons&&input().held==(LS|RS));
    TEST(!pad(0x40).wButtons);TEST(!pad().wButtons&&c.guide==0);
    TEST(!pad(0x80).wButtons);TEST(!pad().wButtons&&c.guide==1);
    TEST(!pad(0x40).wButtons);TEST(!pad(0x40).wButtons);
    TEST(pad(0x40).wButtons==0x200);TEST(pad(0x8040).wButtons==0x8200);
    TEST(!(input().held&Y));pad();input();
    TEST(pad(0x2040).wButtons==0x2200);TEST(!(input().held&B));
    pad();input();pad();input();
    TEST(pad(0x0100,255).bLeftTrigger==255&&!input().held);
    TEST(pad(0x0100,0,255).bRightTrigger==255&&!input().held);
    TEST(pad(0x0020).wButtons==0x20);
    TEST(pad(0x0100).wButtons==0x100);
    TEST(!pad(0,0,0,6553).wButtons&&input().x==0);
    TEST(!pad(0,0,0,6554).wButtons&&input().x>.2f);
    c.canInteract=true;
    TEST(pad(0x1000).wButtons==0x1000&&input().held==0&&c.interacting);
    c.canInteract=false;
    TEST(pad(0x1000).wButtons==0x1000&&input().held==0&&c.interacting);
    pad();input();pad();input();
    c.canInteract=true;
    TEST(!pad(0x1000,0,255).wButtons&&input().held==(RT|A)&&!c.interacting);
    pad();input();
    TEST(!pad(0x1000,0,0,0,31573).wButtons&&input().held==A&&!c.interacting);
    pad();input();
    stub.connected=false;
    e[0]={39,128,333,340};
    TEST(poll(1)==1&&e[0].dwOfs==39&&c.interacting&&input().held==0);
    ++stub.frame;e[0]={39,0,345,341};
    TEST(poll(1)==1&&!c.interacting);
    std::printf("OK %u checks, including 8000 unmodified buffered keyboard batches and controller chords\n",tested);
}
