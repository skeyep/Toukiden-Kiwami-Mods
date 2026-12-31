#include "src/combat.hpp"
#include "src/layout.hpp"
#include <array>
#include <cassert>
#include <limits>
#include <string_view>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace kh;
struct Fake {
    std::array<unsigned char,0x3000> storage{};
    Addr ptr(unsigned i=0) noexcept {return Addr(storage.data()+i);}
    template<class T> void put(unsigned at,T val) noexcept {
        assert(at+sizeof(T)<=storage.size());
        std::memcpy(storage.data()+at,&val,sizeof(T));
    }
    void link(unsigned at,Fake& other,unsigned offset=0) noexcept {put(at,other.ptr(offset));}
};
Fake us,enemy,player,oni,local,stats,table,attack,indices,event,body,joints,desc,pool;
unsigned calls=0, begins=0, ends=0, hpAfter=101;
void fakePrepare(Addr calc,Addr ev) {
    assert(calc==ev+0x88 && ev==event.ptr()); ++begins;
}
void fakeFinalize(Addr calc) {
    assert(calc==event.ptr(0x88)); ++ends;
}
unsigned short mainAfter=100,partAfter=80;
void fakeCommit(Addr calc) {
    assert(calc==event.ptr(0x88)); ++calls;
    stats.put(0x228,hpAfter); pool.put(0,mainAfter); pool.put(2,partAfter);
}
void arrangeSample(unsigned build) {
    base=0x140000000ull; version=&versions[build]; realPrepare=fakePrepare;realFinalize=fakeFinalize;
    us.put(0,base+names::detail::tables[0].vtable[build]);us.link(0x168,player);
    enemy.put(0,base+version->boss);enemy.link(0x168,oni);
    player.put(0,base+version->ally);
    player.put(0x28c8,1u);player.put(0x54,1u);
    player.link(0x90,local);local.link(0xe0,us);
    oni.put(0,base+version->oni);oni.put(0x54,1u);
    oni.link(0x90,stats);stats.link(0xe0,enemy);
    stats.put(0x228,132u);stats.put(0x224,420u);
    stats.put(0x22c,2u);stats.link(0x238,pool);
    pool.put(0,static_cast<unsigned short>(125)); pool.put(2,static_cast<unsigned short>(94));
    oni.link(0x68,body);body.put(8,1u);body.put(0x18,0x201u);
    body.link(0x28,joints);joints.put(1,1u);body.link(0x30,desc);desc.put(0x2a+7,1u);
    us.put(0xd0,105);us.link(0x198,table);table.link(0x50,attack);table.link(0x58,indices);
    table.put(0x60,0x00b90100u);
    indices.storage.fill(0xff);indices.put(8,static_cast<unsigned short>(4));
    event.put(0,0u);event.link(8,us);event.link(0x10,enemy);
    event.link(0x28,attack,4*52);event.put(0x30,World{100,200,300});event.put(0x3c,1.f);
    event.put(0x60,0u);
    event.link(0x88,player);event.link(0x90,oni);event.link(0x98,attack,4*52);
    event.put(0xb0,1u);event.link(0xf8,event);
    event.put(0xb8,9999.f); event.put(0xbc,1.f);
    enabled=true;parts=true;hpAfter=101;mainAfter=100;partAfter=80;
}
void settlement() {
    static_assert(Loss::delta(33,0)==33 && Loss::delta(33,34)==0);
    static_assert(Loss::delta(33,33)==0 && Loss::delta(33,0xffffffffu)==0);
    static_assert(Loss{31,80}.amount(true)==31 && Loss{0,80}.amount(false)==0);
    const auto calc=event.ptr(0x88);
    Hit queue[64]{};
    auto invoke=[&](unsigned want) {
        begins=calls=ends=0;
        prepare(calc,event.ptr());
        fakeCommit(calc);  // Native call is independent of the plugin.
        finalize(calc);
        assert(begins==1 && calls==1 && ends==1 && !observation.depth);
        assert(mailbox.drain(queue)==want && !mailbox.drain(queue));
    };
    for(unsigned i=0;i<3;++i){
        arrangeSample(i); invoke(1);
        auto& h=queue[0];
        assert(h.damage==31 && h.critical && !h.partOnly && h.point.y==200);
        assert(std::wstring_view(h.move)==L"速攻击❸");
        arrangeSample(i);hpAfter=132;event.put(0xb0,0u);invoke(1);
        assert(h.damage==25 && !h.critical && h.partOnly);
        arrangeSample(i);hpAfter=132;partAfter=12;invoke(1);
        assert(h.damage==82 && h.partOnly);
        arrangeSample(i);hpAfter=132;parts=false;invoke(0);
        arrangeSample(i);hpAfter=132;mainAfter=125;partAfter=94;invoke(0);
        arrangeSample(i);enemy.put(0,base+version->zako);hpAfter=0;invoke(1);
        assert(h.damage==132);
        arrangeSample(i);player.put(0x28c8,0x20u);invoke(0);
        arrangeSample(i);oni.put(0x54,9u);invoke(0);
        arrangeSample(i);us.put(0,base+0x112233);invoke(0);
        arrangeSample(i);event.put(0xf8,Addr(0));invoke(0);
        arrangeSample(i);enabled=false;invoke(0);
        arrangeSample(i);event.put(0x3c,0.f);enemy.put(0x40,World{45,55,65});invoke(1);
        assert(h.point.x==45 && h.point.y==165 && h.point.z==65);
    }
    arrangeSample(0);
    observation.begin(calc,event.ptr());
    observation.begin(0,0); // A nested, unrelated event must not eat the outer hit.
    fakeCommit(calc);
    observation.end(0); observation.end(calc); observation.end(calc);
    assert(mailbox.drain(queue)==1 && queue[0].damage==31);
    arrangeSample(0);
    observation.begin(calc,event.ptr());
    observation.end(calc+1);
    fakeCommit(calc);
    observation.end(calc);
    assert(!mailbox.drain(queue) && !observation.depth);
    arrangeSample(0);
    observation.begin(calc,event.ptr());
    for(unsigned i=0;i<18;++i)observation.begin(0,0);
    for(unsigned i=0;i<18;++i)observation.end(0);
    fakeCommit(calc);observation.end(calc);
    assert(!observation.depth && mailbox.drain(queue)==1 && queue[0].damage==31);
    arrangeSample(0);observation.begin(calc,event.ptr());enabled=false;
    fakeCommit(calc);observation.end(calc);assert(!mailbox.drain(queue));
    Sample sample;
    assert(!before(0,&sample));
    for(unsigned n=1;n<=70;++n){Hit h{};h.damage=n;mailbox.send(h);}
    assert(mailbox.drain(queue)==64 && queue[0].damage==7 && queue[63].damage==70);
}
// Release may already be bound when the previous red helm is still landing.
// Drive the normal sampler with independently chosen motion values, losses,
// and critical flags. These fake blocks never reference a running game.
void delayedHelm() {
    auto clip=[](unsigned id)->ls::Clip& {
        for(auto& c:ls::clips)if(c.id==id)return c;
        std::abort();
    };
    auto& helm=clip(237);auto& release=clip(295);
    helm.frames=147;release.frames=373;helm.bones=release.bones=65;
    ls::loaded=2;
    Fake model,active,baseClip;
    us.link(0xa0,model);us.link(0xd8,baseClip);
    model.link(0x98,active);model.put(0xb8,static_cast<unsigned char>(2));
    active.put(0x18,60.f);active.put(0x1c,373u);active.put(0x20,65u);
    active.put(0x40,Addr(release.prefix));
    auto run=[&](unsigned build,int mv,unsigned loss,bool crit,bool late) {
        arrangeSample(build);
        const auto calc=event.ptr(0x88);
        indices.put(4,static_cast<unsigned short>(2));
        event.link(0x28,attack,2*52);event.link(0x98,attack,2*52);
        attack.put(2*52+0xe,static_cast<unsigned short>(20));
        event.put(0x100,float(mv)/20.f);
        event.put(0xb0,unsigned(crit));
        Sample s{};
        assert(before(calc,&s) && s.mv==mv && s.clip==(late?237:295));
        assert(std::wstring_view(s.hit.move)==(late?helm.label:release.label));
        hpAfter=132-loss;fakeCommit(calc);
        assert(after(calc,&s) && s.hit.damage==loss && s.hit.critical==crit);
        wchar_t text[48]{};
        assert(caption(s.hit,text));
        if(late && loss==39)assert(std::wstring_view(text)==L"气刃兜割·落地 39");
    };
    for(unsigned lang=0;lang<3;++lang){
        // Switching at different moments can leave any suffix of the seven hits.
        for(int remaining=0;remaining<=7;++remaining){
            for(int i=0;i<remaining;++i)run(lang,25,i==0?39u:7u,i%2!=0,true);
            for(int mv:{5,6,10,11,15,16,17,22,23,24,35,37,38,39})run(lang,mv,25,false,false);
        }
        helm.frames=0;run(lang,25,39,false,false);
        helm.frames=146;run(lang,25,39,false,false);
        helm.frames=147;helm.bones=64;run(lang,25,39,false,false);
        helm.bones=65;
    }
    us.put(0xa0,Addr(0));us.put(0xd8,Addr(0));ls::loadCache(nullptr);
    std::puts("Late helm, release hits, cap, critical flags and missing/changed cache passed.");
}
void letters() {
    Hit hit{{0,0,.5f},L"速攻击❷",31,false,false,100};
    wchar_t line[48]{};
    assert(caption(hit,line) && std::wstring_view(line)==L"速攻击❷ 31");
    ui::Text text{};
    assert(text.make(hit) && text.length==7 && text.cells[4]==~0u);
    hit.damage=0;
    assert(!caption(hit,line) && !text.make(hit));
    hit.damage=2147483647u;
    for(const auto* title:names::detail::titles){
        if(!title)continue;
        hit.move=title; assert(text.make(hit));
    }
    for(auto& weapon:names::detail::tables){hit.move=weapon.label;assert(text.make(hit));}
    for(auto& clip:ls::clips){hit.move=clip.label;assert(text.make(hit));}
    hit.move=L"太刀追击";assert(text.make(hit));
    int iai=252;
    hit.move=ls::variant(iai,53,L"居合拔刀气刃斩");
    assert(std::wstring_view(hit.move)==L"居合拔刀气刃斩·刹那"&&text.make(hit));
    assert(ls::motionValue(.9f,20)==18 && ls::motionValue(2.3f,20)==46);
    assert(!ls::motionValue(.94f,20)&&!ls::motionValue(-1,20)&&!ls::motionValue(1,0));
    assert(!ls::motionValue(std::numeric_limits<float>::quiet_NaN(),20));
    assert(!ls::motionValue(std::numeric_limits<float>::infinity(),20));
    for(int v:{38,40,41,42,19,20})assert(ls::distinguish(213,v)==213);
    assert(ls::distinguish(213,46)==292);
    for(int v:{16,17,18,30,32,33})assert(ls::distinguish(344,v)==344);
    for(int v:{26,27,28,29,48,50,52,53})assert(ls::distinguish(344,v)==393);
    for(int v:{13,14,24,25,26})assert(ls::distinguish(350,v)==351);
    for(int v:{18,19,20})assert(ls::distinguish(350,v)==350);
    auto findClip=[](int id)->ls::Clip*{for(auto& e:ls::clips)if(int(e.id)==id)return &e;return nullptr;};
    for(auto pair:std::array<std::array<int,3>,3>{{{213,292,46},{344,393,28},{350,351,26}}}){
        auto* first=findClip(pair[0]);auto* second=findClip(pair[1]);assert(first&&second);
        int id=pair[0];
        assert(ls::variant(id,pair[2],first->label)==first->label && id==pair[0]);
        first->frames=second->frames=128;
        ++second->prefix[12];
        assert(ls::variant(id,pair[2],first->label)==first->label && id==pair[0]);
        --second->prefix[12];
        assert(ls::variant(id,pair[2],first->label)==second->label && id==pair[1]);
        first->frames=second->frames=0;
    }
    std::puts("Shared sword motions, MV, long labels and missing-cache fallback passed.");
    hit.move=L"无 字";assert(!text.make(hit));
    ls::Clip c{349,L"跳跃气刃斩"};
    unsigned char data[ls::Clip::branchOffset+32]{};
    assert(c.matches(data));
    // Changing only the grip-specific record must not alter the move name.
    static_assert(ls::Clip::branchOffset>18400);
    ++data[18400]; assert(c.matches(data));
    ++data[ls::Clip::branchOffset]; assert(!c.matches(data));
}
void geometry() {
    khcam::Frame camera={{{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}}};
    Settings cfg{};
    Hit h{{0,0,.5f},L"强攻击❸",62,true,false,100};
    ui::Layer layer{}; static ui::Quads q{};
    layer.push(h);
    layer.expire(99,1.05f); layer.arrange(camera,1280,720,99,cfg);
    assert(layer.visible==1 && layer.shown[0].age==0);
    layer.arrange(camera,1280,720,157,cfg);
    const auto first=layer.shown[0];
    assert(first.contact.x==640 && first.contact.y==360 && first.box.y<360);
    q.start(1280,720,true); layer.paint(q,cfg);
    unsigned glints=0,streaks=0,embers=0,letters=0,numbers=0;
    for(unsigned j=0;j<q.count;j+=6) {
        const auto& v=q.verts[j];assert(v.span<0 && v.opacity>0);
        glints+=v.kind==5;streaks+=v.kind==4;embers+=v.kind==6;letters+=v.kind==2;numbers+=v.kind==3;
    }
    assert(glints==1 && streaks==2 && embers==9 && letters==4 && numbers==2);
    cfg.criticalEffects=false; q.start(1280,720,false);layer.paint(q,cfg);
    assert(q.count==6*6 && q.verts[0].span>0);
    layer.arrange(camera,3840,2160,157,cfg);
    assert(std::fabs(layer.shown[0].scale-3*first.scale)<.01f);
    layer.arrange(camera,1280,720,1040,cfg);
    assert(layer.shown[0].fade<1 && layer.shown[0].box.y<first.box.y);
    layer.expire(1150,1.05f);assert(!layer.size);
    h.point.x=2;layer.push(h);layer.arrange(camera,1280,720,180,cfg);assert(!layer.visible);
    layer.clear(); h.point.x=std::numeric_limits<float>::quiet_NaN();layer.push(h);assert(!layer.size);
    h.point.x=0;
    for(unsigned i=1;i<=44;++i){h.damage=i;layer.push(h);}
    assert(layer.size==ui::maxHits);
    for(const auto res:{ui::Vec{1280,720},ui::Vec{1920,1080},ui::Vec{3440,1440},ui::Vec{3840,2160}}){
        layer.arrange(camera,res.x,res.y,185,cfg);
        assert(layer.visible>=16 && layer.shown[0].item->hit.damage==44);
        for(unsigned i=0;i<layer.visible;++i){
            const auto& box=layer.shown[i].box;
            assert(box.x>=box.w/2 && box.y>=box.h/2 && box.x+box.w/2<=res.x && box.y+box.h/2<=res.y);
            for(unsigned j=0;j<i;++j)assert(!box.collides(layer.shown[j].box));
        }
    }
}
}
int main() {
    settlement(); delayedHelm(); letters(); geometry();
    std::puts("Settlement, local attacker, labels, glyphs, critical FX, layout and lifetime passed.");
}
