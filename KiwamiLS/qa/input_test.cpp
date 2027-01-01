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
    e[0]={18,128,100,5};e[1]={38,128,103,6};e[2]={40,128,104,7};e[3]={18,0,111,8};e[4]={34,128,250,9};
    ++stub.frame;
    TEST(poll(5)==3);TEST(e[0].dwOfs==18&&e[0].dwTimeStamp==100);
    TEST(e[1].dwOfs==18&&e[1].dwTimeStamp==111);TEST(e[2].dwOfs==34&&e[2].dwSequence==9);
    TEST(input().held==(Y|RT));TEST(input().z==0);
    ++stub.frame;
    TEST(poll(0,1,false)==1);TEST(e[0].dwOfs==38&&e[0].dwData==128); // Menu transition.
    TEST(poll(0,1,false)==1);TEST(e[0].dwOfs==40&&e[0].dwData==128);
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
        stub.route.update(stub.pad.Gamepad,stub.frame,c.focus);
        XINPUT_STATE host=stub.pad;
        c.filterActive(&host);c.poll();
        return host.Gamepad;
    };
    TEST(!pad(0x8000).wButtons&&input().held==Y);
    TEST(!pad(0x2000).wButtons&&input().held==B);
    TEST(pad(0xa200).wButtons==0xa000&&!input().held&&c.original);
    pad();stub.keyboard[34]=128;TEST(input().held==0);stub.keyboard[34]=0;
    stub.keyboard[17]=stub.keyboard[57]=128;TEST(!input().held&&c.utility);
    stub.keyboard[17]=stub.keyboard[57]=0;input();
    TEST(!pad(0x1000,0,255).bRightTrigger&&input().held==(RT|A));
    TEST(!pad(0x0200,255).wButtons&&input().held==(LT|RB));
    TEST(!pad(0x2000,0,255).wButtons&&input().held==(RT|B));
    TEST(pad(0x4000).wButtons==0x4000&&!input().held&&c.original);
    c.canRun=true;
    for(int frame=0;frame<40;++frame){
        TEST(pad(0x0200).wButtons==0&&input().held==0&&c.original&&!c.utility);
        ++stub.frame;
    }
    TEST(pad(0x8200).wButtons==0x8000&&input().held==0&&c.original);
    pad();input();pad();input();
    TEST(!pad(0x0100,0,0,0,30000).wButtons&&!input().held);
    TEST(!pad(0x0300,0,0,0,30000).wButtons);
    TEST(!pad(0x0200,255,0,0,30000).wButtons&&input().held==(LT|RB));
    for(int i=0;i<25;++i){
        auto locked=pad(0x100,255,0,0,30000);
        TEST(!locked.wButtons&&!locked.bLeftTrigger&&input().held==LT);
    }
    TEST(!pad(0x300,255,0,0,30000).wButtons&&input().held==(LT|RB));
    for(int i=0;i<12;++i){
        auto released=pad(0x200,0,0,0,i<6?30000:0);
        TEST(!released.wButtons&&!input().held&&!c.utility);
    }
    pad();input();
    TEST(pad(0x200,0,0,0,30000).wButtons==0x200&&!input().held&&c.original);
    TEST(pad(0x200,0,0,0,8000).wButtons==0&&!input().held&&c.original&&!c.utility);
    pad();input();pad();input();
    for(WORD f:{0x1200,0x2200,0x4200,0x8200}){
        TEST(pad(f).wButtons==(f&0xf000)&&!input().held&&!c.utility&&c.original);
        pad();input();pad();input();
    }
    // R + movement: the host needs Space for running after sheathing,
    // while the physical key must never invoke a synthetic prayer.
    pad();input();
    ++stub.frame;e[0]={19,128,126,1};
    TEST(poll(1)==0&&!input().held&&c.original&&!c.utility&&!keyboard.sent[57]);
    ++stub.frame;e[0]={17,128,127,2};
    TEST(poll(1)==2&&e[0].dwOfs==17&&e[1].dwOfs==57&&e[1].dwData==128);
    TEST(!input().held&&c.original&&!c.utility&&!stub.keyboard[57]);
    ++stub.frame;e[0]={47,128,128,3};
    TEST(poll(1)==2&&e[0].dwOfs==17&&!e[0].dwData&&e[1].dwOfs==57&&!e[1].dwData);
    TEST(input().held==(LT|RB)&&input().z>.99f);
    ++stub.frame;e[0]={47,0,129,4};c.canRun=false;
    TEST(poll(1)==1&&e[0].dwOfs==17&&e[0].dwData==128&&!keyboard.sent[57]&&!input().held);
    ++stub.frame;c.canRun=true;
    TEST(!poll(0)&&!input().held&&!c.utility&&!keyboard.sent[57]&&!c.original);
    ++stub.frame;e[0]={19,0,128,1};TEST(poll(1)==0);input();
    ++stub.frame;e[0]={19,128,129,2};
    TEST(poll(1)==1&&e[0].dwOfs==57&&e[0].dwData==128&&!input().held&&c.original&&!c.utility);
    ++stub.frame;e[0]={17,0,130,5};
    TEST(poll(1)==2&&e[1].dwOfs==57&&!e[1].dwData);
    ++stub.frame;e[0]={19,0,131,6};
    TEST(poll(1)==0&&!input().held&&!c.utility);
    TEST(pad(0x0200,0,0,0,30000).wButtons==0x200);
    input();
    auto move=pad(0x8200,0,0,0,30000);
    TEST(move.wButtons==0x8000&&move.sThumbLY==30000&&!input().held&&c.original);pad();input();
    pad();input();
    auto right=pad(0xa000,0,0,32767,0);
    TEST(!right.sThumbLX&&!right.wButtons&&input().held==(Y|B)&&input().x>.99f);
    TEST(!pad(0x0040).wButtons);TEST(!pad(0x0040).wButtons);
    TEST(!pad(0xc0).wButtons&&input().held==(LS|RS));
    TEST(!pad(0x40).wButtons);TEST(!pad().wButtons&&c.guide==0);
    for(int i=0;i<120;++i){TEST(!pad(0x80).wButtons);input();TEST(!c.guide);}
    TEST(!pad().wButtons&&!c.guide);input();
    stub.keyboard[59]=128;pad();TEST(!c.guide);stub.keyboard[59]=0;pad();
    auto menu=[&](WORD b=0,BYTE t=0,short z=0){
        ++stub.frame;stub.pad.Gamepad={b,0,t,0,z,0,0};
        auto out=stub.pad.Gamepad;c.navigate(out);c.pollMenu(true);return out;
    };
    TEST(menu(0,0,31000).wButtons==1);
    TEST(!menu(0,0,-31000).sThumbLY&&c.menuFence);
    menu();TEST(!menu(0,255).bRightTrigger&&c.guide==1);menu();
    for(int step=1;step<=Controls::pages;++step){
        int n=step%Controls::pages+1;
        TEST(!menu(8).wButtons&&c.guide==n);
        TEST(!menu(8).wButtons&&c.guide==n);menu();
    }
    TEST(!menu(0x100).wButtons&&c.guide==Controls::pages);menu();
    TEST(!menu(0x2000).wButtons&&!c.guide);
    TEST(!menu(0x2000).wButtons&&!c.guide);menu();
    TEST(menu(0x4000).wButtons==0x4000);
    menu();stub.keyboard[59]=128;menu();TEST(c.guide==1);
    stub.keyboard[59]=0;menu();stub.keyboard[205]=128;menu();TEST(c.guide==2);
    stub.keyboard[205]=0;menu();stub.keyboard[1]=128;menu();TEST(!c.guide);
    stub.keyboard[1]=0;menu();
    menu(0x10);TEST(c.usePad);menu();
    stub.keyboard[15]=128;menu();TEST(!c.usePad);stub.keyboard[15]=0;menu();
    menu(0,0,-30000);TEST(c.usePad);menu();
    menu(0,255);TEST(c.guide==1);menu();
    TEST(!menu(0x1000).wButtons&&!c.guide);
    TEST(!menu(0x1000).wButtons&&!c.guide);menu();
    TEST(menu(0x1000).wButtons==0x1000);menu();
    for(int i=0;i<10;i++){
        TEST(!pad(0x8000,0,0,0,30000).sThumbLY&&!input().held&&c.menuFence);
    }
    pad();input();TEST(!c.menuFence);
    TEST(input().held==0);
    c.canRun=false;
    // Movement is forwarded to stock sprint immediately, even if a face
    // key may arrive in a later poll.
    for(int wait=0;wait<=18;++wait)for(WORD chord:{0x4000,0x8000,0x2000,0xa000}){
        for(int t=0;t<wait;++t){
            TEST(pad(0x200,0,0,0,30000).wButtons==0x200&&!input().held);
        }
        TEST(pad(chord|0x200,0,0,0,30000).wButtons==chord&&!input().held&&c.original);
        for(int t=0;t<9;++t)TEST(!pad(0x200,0,0,0,30000).wButtons&&!input().held);
        pad();input();
    }
    for(WORD chord:{0x4000,0x8000,0x2000,0xa000}){
        pad(0x200,0,0,21500,-21480);input();
        auto edge=pad(0x200|chord);
        TEST(edge.wButtons==chord&&edge.sThumbLX==21500&&edge.sThumbLY==-21480);
        input();edge=pad(0x200|chord);
        TEST(edge.wButtons==chord&&!edge.sThumbLX&&!edge.sThumbLY);
        input();pad();input();
        pad(0x200,0,0,30000,0);input();TEST(!pad(0x200).sThumbLX);input();
        pad();input();
    }
    TEST(pad(0x4000,0,0,0,30000).wButtons==0x4000&&!input().held&&c.original);
    TEST(!pad(0,0,0,0,30000).wButtons&&!input().held&&!c.original);
    pad();input();TEST(!c.original);
    TEST(pad(0x4000).wButtons==0x4000&&!input().held&&c.original);pad();input();
    c.airX=true;c.lockMove=true;c.canUse=false;
    TEST(!pad(0x4000).wButtons&&input().held==X);pad();input();
    c.airX=false;
    TEST(!pad(0x4000).wButtons&&!input().held&&!c.original);
    pad();input();c.link.early=0xc000;
    TEST(!pad(0x4000,0,0,-24000).wButtons&&!input().held&&c.link.reserved==0x4000);
    pad();input();TEST(c.link.reserved==0x4000);
    c.link.now=c.link.early;c.link.early=0;
    TEST(pad().wButtons==0x4000&&!input().held&&c.original&&!c.link.reserved);
    c.link={};c.lockMove=false;c.canUse=true;pad();input();
    for(int direction:{0,17,30,31,32}){
        keyboard.reset(stub.keyboard);
        e[0]={45,128,300,1};e[1]={45,0,301,2};e[2]={unsigned(direction),128,302,3};
        ++stub.frame;poll(direction?3:2);
        TEST(!keyboard.sent[45]&&!keyboard.sent[57]&&keyboard.sent[38]);
        TEST(!input().held&&c.original);
        ++stub.frame;poll(0);
        TEST(!keyboard.sent[38]&&!keyboard.sent[57]&&!input().held);
    }
    keyboard.reset(stub.keyboard);pad();input();
    for(int locked:{0,1})for(unsigned b:{0x2000u,0x1000u,0x8000u}){
        const unsigned bits=RT|(b==0x2000?B:b==0x1000?A:Y);
        c.canUse=!locked;c.lockMove=locked;
        for(int rb:{0,0x200}){
            TEST(!pad(WORD(b|rb),0,255).wButtons&&input().held==bits&&!c.original);
            TEST(!pad(WORD(b|rb)).wButtons&&input().held==(bits&~RT)&&!c.original);
            pad();input();
            TEST(!pad(WORD(b|rb),0,255).wButtons&&input().held==bits&&!c.original);
            TEST(!pad(WORD(rb),0,255).wButtons&&input().held==RT&&!c.original);
            pad();input();
        }
        c.queuedRT=true;
        TEST(!pad(0x200).wButtons&&!input().held&&!c.original);
        c.queuedRT=false;
        pad();input();c.lockMove=false;c.canUse=true;
    }
    c.seat=true;
    for(int i=0;i<50;++i)TEST(!pad(0x200).wButtons&&!input().held&&!c.original);
    TEST(!pad(0x8200).wButtons&&input().held==Y&&!c.original);
    TEST(!pad(0x200,0,255).wButtons&&input().held==RT&&!c.original);
    TEST(!pad(0x2200).wButtons&&!input().held&&!c.original);
    c.seat=false;pad();input();
    for(auto face:{0x1000,0x2000,0x4000,0x8000}){
        for(int held:{0,2,7,30}){
            for(int i=0;i<held;++i){
                auto out=pad(0x100);
                TEST(out.wButtons==(i>=ki_lock::Pad::hold?0x200:0));
                TEST(!input().held&&!c.original);
            }
            const bool led=held>ki_lock::Pad::hold;
            TEST(pad(WORD(0x100|face)).wButtons==(led?0x200|face:0x200));
            TEST(!input().held&&c.utility&&c.prayer);
            if(!led)TEST(pad(WORD(face)).wButtons==(0x200|face)&&!input().held&&c.utility);
            TEST(!pad(WORD(face)).wButtons&&!input().held&&!c.original&&!stub.route.pendingCenter);
            pad();input();pad();input();
        }
    }
    // A face tap during run-in can be eaten by the game's 7 -> 9 -> idle
    // transition. One replay at neutral, never a second stock attack.
    for(WORD chord:{0x4000,0x8000,0x2000,0xa000}){
        for(int stop=0;stop<=4;++stop){
            TEST(pad(WORD(0x200|chord)).wButtons==chord&&!input().held);
            c.observeRun(6,7,false);
            TEST(c.cancel.face==chord&&!c.cancel.live);
            TEST(!pad(0x200).wButtons&&!input().held);
            c.observeRun(9,9,false);
            TEST(c.cancel.face==chord&&!c.cancel.live);
            if(stop==3)pad(0x200,255);else pad();
            input();c.observeRun(stop==2?100:0,0,stop==1);
            if(stop==4)c.suspend();
            if(stop){
                TEST(!c.cancel.face&&!pad().wButtons);input();
            }else{
                TEST(c.cancel.live&&pad().wButtons==chord&&!input().held);
                c.observeRun(100,100,false);
                TEST(!c.cancel.face&&!pad().wButtons);input();
            }
            pad();input();
        }
        for(int release=0;release<4;++release){
            c.lockMove=true;c.canUse=false;c.link.early=0xe000;
            TEST(!pad(WORD(0x200|chord)).wButtons&&!input().held&&c.link.reserved==chord);
            TEST(!pad(release==2?chord:release?0:0x200,release==3?255:0).wButtons);
            input();TEST(c.link.reserved==(release==3?0:chord));
            c.link.now=c.link.early;c.link.early=0;
            TEST(pad(release?0:0x200).wButtons==(release==3?0:chord));
            input();TEST(!c.link.reserved);
            c.link={};c.canUse=true;c.lockMove=false;pad();input();
        }
    }
    TEST(pad(0x4200).wButtons==0x4000&&!input().held);
    c.observeRun(219,495,false);TEST(c.cancel.face==0x4000&&!c.cancel.live);
    pad();input();c.observeRun(219,495,false);TEST(c.cancel.face);
    c.observeRun(150,150,false);TEST(!c.cancel.face);pad();input();
    c.lockMove=true;TEST(!pad(0x8200).wButtons&&!input().held);
    c.lockMove=false;TEST(!pad(0x8000).wButtons&&!input().held);
    pad();input();TEST(!pad(0x8000).wButtons&&input().held==Y);
    pad();input();c.canRun=true;
    TEST(!pad(0x40).wButtons);TEST(!pad(0x40).wButtons);
    TEST(pad(0x40).wButtons==0x200);TEST(pad(0x8040).wButtons==0x8200);
    TEST(!(input().held&Y));pad();input();
    TEST(pad(0x2040).wButtons==0x2200);TEST(!(input().held&B));
    pad();input();pad();input();
    TEST(pad(0x0100,255).bLeftTrigger==255&&!input().held);
    TEST(pad(0x0100,0,255).bRightTrigger==255&&!input().held);
    TEST(pad(0x0020).wButtons==0x20);
    TEST(!pad(0x0100).wButtons);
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
