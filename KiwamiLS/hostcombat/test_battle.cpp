#include "player.hpp"
#include "roll.hpp"
#include "blend.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

using namespace tkls::host;
using namespace tkls::host::detail;
template<class T> static void put(Address a,T x) {std::memcpy(reinterpret_cast<void*>(a),&x,sizeof x);}
static bool eq(float a,float b,float epsilon=.001f){return std::fabs(a-b)<epsilon;}

// Only local byte arrays. No native game function is invoked in this test.
struct TestEngine {
    inline static unsigned shapeCalls=0,markCalls=0,strikeCalls=0;
    inline static bool enabled=true;
    inline static Address cutTarget=0;
    inline static unsigned cuts=0,cutPart=0;
    static bool inscribe(Image,Address p,Address target,unsigned part,const Event& paid) noexcept {
        assert(paid.data[0] && paid.data[0]==byteAt(p,0x630));
        assert(storesCut(byteAt(p,0x630)));
        cutTarget=target;cutPart=part;++cuts;
        return true;
    }
    inline static EventInput last{};
    static bool supports(Image m) noexcept {return Native::supports(m);}
    static bool shapes(Image m,Address actor,Pool& pool) noexcept {
        ++shapeCalls;
        if(!enabled) return false;
        pool.used=0x40+0x80+0x90;
        assert(pool.start%16==0 && pool.used<=pool.capacity);
        std::memset(reinterpret_cast<void*>(pool.start),0,pool.used);
        pool.head=pool.start;
        const Address sphere=pool.start+0x40,capsule=sphere+0x80;
        put(pool.head+0x20,sphere);put(pool.head+0x28,actor);
        const Vec3 root=read<Vec3>(actor+0x40);
        put(sphere,m.at(0x686410));put(sphere+8,capsule);put(sphere+0x10,0u);
        put(sphere+0x50,U8(1));put(sphere+0x60,root);put(sphere+0x70,10.f);
        put(capsule,m.at(0x6863f8));put(capsule+0x10,1u);put(capsule+0x50,U8(1));
        put(capsule+0x60,add(root,{35,10,0}));put(capsule+0x70,Vec3{0,1,0});
        put(capsule+0x80,20.f);put(capsule+0x84,5.f);
        return true;
    }
    inline static bool allowFinisher=true;
    static bool eligible(Image,Address,Address,Address row,Address,U32 shape) noexcept {
        return shape==1 && (allowFinisher || wordAt(row,0xe)!=250);
    }
    inline static bool immune=false;
    inline static int reactions=0;
    static bool react(Image,const EventInput& in) noexcept {
        if(immune) return false;
        ++reactions;
        assert(in.row==stockStrike(in.attacker,true) && !in.hits && !in.bullet);
        put(in.defender+0x84,25.f);put(in.defender+0x610,123);return true;
    }
    static bool mark(Image,Address history,U32 id,U32 part) noexcept {
        assert(history && !id && part==3);
        ++markCalls;return true;
    }
    inline static bool bypassPart=false,plated=false;
    static void __fastcall fakePart(Address ctx,Address u,Address a,Address row,U8 remote,
                                   Address flags,U8 index) {
        assert(!remote && flags && index==1 && ref(ctx,8)==u && ref(a,0x168)==u && row==ref(ctx,0x10));
        const auto table=ref(ref(u,0x90),0x238);
        const int loss=int(read<float>(ctx+0x30)*read<float>(ctx+0x34));
        put(table+10,U16((std::max)(0,int(wordAt(table,10))-loss)));
        put(ctx+0x68,7u); // native output independent of the part-only input
    }
    static void __fastcall fakeEvent(void* event) {
        const Address ctx=reinterpret_cast<Address>(event)+0x88;
        const Address flags=ctx+0x70,unit=ref(ctx,8),actor=ref(ref(unit,0x90),0xe0);
        const float original=read<float>(ctx+0x30);
        if(bypassPart) fakePart(ctx,unit,actor,ref(ctx,0x10),0,flags,1);
        else partDamage(ctx,unit,actor,ref(ctx,0x10),0,flags,1);
        assert(read<float>(ctx+0x30)==original && uintAt(ctx,0x68)==7);
    }
    static bool submit(Image,const EventInput& init,float scale,PartRequest& part,Event& paid) noexcept {
        paid.data[0]=byteAt(init.attacker,0x630);
        assert(init.attacker && init.defender && !init.effect && !init.bullet && !init.unit);
        assert(init.point.w==1 && init.direction.w==0);
        if(wordAt(init.row,0xe)==250) assert(uintAt(init.row,0)==0x22038082u && scale==1.f);
        else assert(init.row==stockStrike(init.attacker));
        assert(eq(length(init.direction.v),1.f) && init.direction.v.y==0 && init.joint<2);
        assert(init.hits==0 && !init.special && scale>0);
        ++strikeCalls;
        if(byteAt(init.row,0x2c) && (byteAt(init.row,4)&0x40)) put(init.attacker+0x6d8,4.f);
        if(byteAt(init.row,0x2c) && (byteAt(init.row,4)&0x80)) put(init.defender+0x6d8,4.f);
        last=init;
        const auto p=ref(ref(init.defender,0x168),0x90)+0x228;
        const int hp=read<int>(p),damage=int(std::lround(wordAt(init.row,0xe)*scale));
        if(nativeParts && part.table) {
            Event event{};
            const Address ctx=reinterpret_cast<Address>(&event)+0x88;
            put(ctx,ref(init.attacker,0x168));put(ctx+8,ref(init.defender,0x168));put(ctx+0x10,init.row);
            put(ctx+0x18,init.joint);put(ctx+0x30,float(damage));put(ctx+0x34,1.f);
            assert(!pendingPart);
            resolveEvent(fakeEvent,&event,part);
            assert(!pendingPart && !part.context);
        }
        if(!plated)put(p,(std::max)(0,hp-damage));
        return true;
    }
};

struct Scene {
    const TypeMap& t=supported_types[0];
    std::vector<U8> data=std::vector<U8>(t.image_size);
    Address base=reinterpret_cast<Address>(data.data());
    Address queue=base+0x10000,world=base+0x20000,mgr=base+0x21000,allies=base+0x30000;
    Address player=base+0x40000,unit=allies+16,pstatus=base+0x50000;
    Address resource=base+0x60000,row=base+0x64000,phys=base+0x70000;
    Address small=base+0x80000,boss=base+0x90000,npc=base+0xa0000;
    Address attacks=base+0xb0000,scene=base+0xc0000,frame=base+0xc0100,menu=base+0xc1000;
    Address mission=base+0xc7000,state=base+0xc8000,alg=base+0xc9000;
    Address health(Address actor){return ref(ref(actor,0x168),0x90)+0x228;}
    Address entry(unsigned i){return queue+entriesOff+sizeof(HitEntry)*i;}
    void count(unsigned n){put(queue+countOff,n);}
    void hit(unsigned i,Address attacker,Address defender,U32 kind=0){
        const Address a=attacks+i*0x40;
        put(a,attacker);put(a+0x10,a+0x4000);put(a+0x18,row);
        HitEntry h{};
        h.attack=a;h.target=defender;h.joint=0;h.kind=kind;h.unknown=i;
        h.point={{1,2,3},1};h.metric=30;
        put(entry(i),h);
    }
    void enemy(Address actor,unsigned slot,Vec3 pos){
        Address u=actor+0x2000,s=actor+0x3000;
        put(mgr+0x100+8*slot,actor);put(actor,base+(slot<20 ? t.CActUnitZako : t.CActUnitBoss));
        put(actor+0x40,pos);put(actor+0x160,slot+1);put(actor+0x168,u);
        put(actor+0x178,slot<20 ? 24u : 25u);put(actor+0x680,actor+0x4200);put(actor+0x610,0xffffu);
        put(actor+0xa0,actor+0x4000);put(actor+0x688,actor+0x4100);
        put(u,base+t.CUnitEnemy);put(u+0x54,U8(0x81));put(u+0x68,phys);put(u+0x90,s);
        put(s+0xe0,actor);put(s+0x224,420u);put(s+0x228,420u);
        put(s+0x22c,6u);put(s+0x230,s+0x300);put(s+0x238,s+0x340);put(s+0x300+5*2,U16(100));
    }
    Scene(){
        put(base,0x5a4d);put(base+0x3c,0x100);put(base+0x100,0x4550);put(base+0x104,0x8664);
        put(base+0x118,0x20b);put(base+0x108,t.timestamp);put(base+0x150,t.image_size);
        put(base+t.CActUnitPlayerTachi,base+0x8b250);put(base+t.CActUnitPlayerTachi+161*8,base+0x855f0);
        put(base+t.CActUnitPlayerTachi+162*8,base+0x855f0);
        put(base+t.CActDmgCollRegister+8,base+0x19cb0);put(base+t.CActDmgCollRegister+16,base+0x19d80);
        put(base+0x798a30,world);put(world+0x70,mgr);put(mgr+0x480,base+t.CActUnitLinkList);
        put(mgr+0xe0,player);put(base+0x798b18,allies);put(allies,base+t.CUnitAllyManager);
        put(unit,base+t.CUnitAlly);put(unit+0x54,U8(0x81));put(unit+0x28c8,U8(3));
        put(unit+0x90,pstatus);put(pstatus+0xe0,player);put(unit+0xbc,1000.f);
        put(player,base+t.CActUnitPlayerTachi);put(player+0x168,unit);put(player+0x178,1u);
        put(player+0x1980,base+t.CActTachiAction);put(player+0x1988,player);
        put(player+0x198,resource);
        put(resource+0x40,resource+0x100);put(resource+0x48,U16(500));put(resource+0x4a,U16(10));
        put(resource+0x100+202,U16(3));put(resource+0x38,resource+0x1000);
        put(resource+0x1000+3*0x74+0x5c,U8(2));put(resource+0x58,resource+0x2000);
        put(resource+0x60,U16(256));put(resource+0x62,U16(125));put(resource+0x2000+4,U16(5));
        put(resource+0x50,row-5*0x34);put(row,0x02210000u);put(row+0xe,U16(20));
        put(resource+0x100+214,U16(4));put(resource+0x1000+4*0x74+0x5c,U8(5));
        put(resource+0x2000+10,U16(6));put(row+0x34,0x02210000u);
        put(row+0x34+0xe,U16(27));put(row+0x34+0x1a,U8(25));
        put(base+0x8473d8,scene);put(scene,base+t.CBattleMain);put(scene+8,7);
        put(scene+0x30,frame);put(frame,base+t.CBattleFrame);put(frame+0x28,menu);
        put(menu,base+t.CBattlePauseWin);put(menu+0x4b98,13);
        put(base+0x798b60,mission);put(mission,U16(0x100));put(base+0x798ad8,state);put(state+0x30,7);
        put(pstatus+0xe8,alg);put(player+0x170,alg);put(alg,base+t.CAlgUnitPlayer);
        put(alg+8,unit);put(alg+0x10,player);
        put(phys+8,U8(1));put(phys+0x18,U8(2));put(phys+0x19,U8(2));
        put(phys+0x28,phys+0x100);put(phys+0x30,phys+0x200);
        put(phys+0x100+0x16+1,U8(1));put(phys+0x200+7,U8(3));
        put(phys+0x200+0x2a,U8(0x40));put(phys+0x200+0x2a+7,U8(5));
        put(unit+0x68,phys);
        enemy(small,0,{100,0,0});enemy(boss,22,{520,0,0});put(npc,base+t.CActUnitHumanTachi);
    }
};

static void identity(){
    Scene s;BasicBattle<TestEngine> b;
    assert(!b.begin(0,s.queue,s.player) && !b.begin(s.base,0,s.player));
    assert(!b.begin(s.base,s.queue,s.npc));
    assert(activeLocalTachi(s.base)==s.player);
    auto reject=[&](Address a,auto bad){
        auto good=read<decltype(bad)>(a);
        put(a,bad);assert(!b.begin(s.base,s.queue,s.player));put(a,good);
    };
    reject(s.world+0x68,1u);reject(s.mgr,U8(1));reject(s.unit+0x54,U8(0));
    reject(s.unit+0x28c8,U8(0));reject(s.unit+0xbc,0.f);
    reject(s.player,s.base+s.t.CActUnitHumanTachi);reject(s.player,s.base+s.t.CActUnitPlayerCamp);
    reject(s.player+0x1988,s.npc);reject(s.player+0x1980,Address(0));reject(s.player+0x168,s.npc);
    reject(s.player+0x198,Address(0));reject(s.row+0xe,U16(21));
    reject(s.resource+0x100+202,U16(0xffff));reject(s.resource+0x2000+4,U16(0xffff));
    reject(s.queue+countOff,59u);reject(s.queue+countOff,~0u);
    reject(s.base+0x108,0u);reject(s.base+s.t.CActDmgCollRegister+8,Address(0));
    assert(b.begin(s.base,s.queue));assert(!b.begin(s.base,s.queue));
    assert(b.localActor()==s.player && b.localHp()==1000 && b.enemyCount()==2);
    b.end();assert(!b.localActor() && !b.enemyCount() && !b.localHp());
}
static void queueTest(){
    Scene s;BasicBattle<TestEngine> b;
    s.hit(0,s.player,s.small);s.hit(1,s.npc,s.small);s.hit(2,s.small,s.player);
    s.hit(3,s.player,s.boss,2);s.hit(4,s.boss,s.player,3);s.hit(5,s.boss,s.npc);
    s.hit(6,s.player,s.boss,3);s.hit(7,s.boss,s.player,1);s.hit(8,s.player,s.npc);
    s.hit(9,s.boss,s.player,4);s.hit(10,s.boss,s.player,5);s.count(11);
    assert(b.begin(s.base,s.queue,s.player));
    const FilterResult f=b.filter([&](const Incoming& h){
        assert(h.target==s.player && h.joint==0 && h.row==s.row && h.point.y==2);
        return h.source==s.small;
    });
    assert(f.incoming==2 && f.total==11 && f.removed==3 && f.dodged==1 && f.marked==1);
    assert(uintAt(s.queue,countOff)==8 && TestEngine::markCalls==1);
    unsigned k=0;for(unsigned i:{1,3,4,5,7,8,9,10}) assert(read<HitEntry>(s.entry(k++)).unknown==i);
    assert(!b.filter([](const Incoming&){assert(false);return false;}).total);
    b.end();
    s.count(58);
    for(unsigned i=0;i<58;i++) s.hit(i,i%2?s.player:s.small,i%2?s.small:s.player);
    assert(b.begin(s.base,s.queue));
    const auto first=b.filter([](const Incoming&){return true;},false);
    assert(first.dodged==29 && first.removed==29 && uintAt(s.queue,countOff)==29);
    for(unsigned i=0;i<29;i++) assert(read<HitEntry>(s.entry(i)).unknown==2*i+1);
    b.end();
    assert(b.begin(s.base,s.queue));
    assert(b.filter([](const Incoming&){return false;}).removed==29);
    assert(!uintAt(s.queue,countOff));b.end();
}
static void zanshinTest(){
    Scene s;BasicBattle<TestEngine> b;
    assert(b.begin(s.base,s.queue));
    const auto c=b.nearest({135,5,0},5);
    assert(c && c.part==5 && c.actor==s.small);
    TestEngine::cuts=0;
    assert(!b.strike(c,12).inscribed);
    put(s.player+0x630,U8(1));
    const auto a=b.strike(c,18);
    assert(a.damaged()&&a.inscribed&&TestEngine::cuts==1&&TestEngine::cutTarget==s.small&&TestEngine::cutPart==5);
    assert(!b.strike(c,0).inscribed);
    assert(b.strike(c.token,c.joint,10).inscribed&&TestEngine::cuts==2);
    put(s.player+0x630,U8(3));
    assert(!b.strike(c,15).inscribed);
    put(s.player+0x630,U8(1));
    put(s.small+0x160,21u);
    assert(!b.strike(c,12).sent);
    assert(TestEngine::cuts==2);
    b.end();
    assert(b.begin(s.base,s.queue));
    const auto d=b.nearest({135,5,0},5);
    assert(d&&d.token!=c.token);
    const auto end=b.strike(d,500);
    assert(end.hpAfter==0&&!end.inscribed&&TestEngine::cuts==2);
    b.end();
    TestEngine::strikeCalls=0;
    Scene plated;BasicBattle<TestEngine> guard;
    put(plated.player+0x630,U8(2));
    const Address now=ref(ref(ref(plated.boss,0x168),0x90),0x238);
    put(now+10,U16(100));
    assert(guard.begin(plated.base,plated.queue));
    auto armor=guard.nearest({555,5,0},5);
    assert(armor&&armor.part==5);
    TestEngine::plated=true;
    assert(!guard.strike(armor,22).inscribed&&TestEngine::cuts==2);
    nativeParts=TestEngine::fakePart;
    const auto first=guard.strike(armor,22);
    assert(!first.damaged()&&first.partBefore==100&&first.partAfter==78&&first.inscribed&&TestEngine::cuts==3);
    TestEngine::plated=false;
    const auto both=guard.strike(armor,31);
    assert(both.damaged()&&both.partAfter==47&&both.inscribed&&TestEngine::cuts==4);
    nativeParts=nullptr;guard.end();TestEngine::strikeCalls=0;
    puts("PASS Zanshin: HP, armor, both, neither, follow-up, invalid MV, release, identity and kill");
}
static void hitTest(){
    Scene s;BasicBattle<TestEngine> b;
    assert(b.begin(s.base,s.queue));
    int parts=0,nearby=0,sweeps=0;
    assert(b.checkNative);b.checkNative=false;
    b.eachPart([&](const Contact& c){
        ++parts;assert(c.maxHp==420 && c.hp==420 && c.token && c.shape<2 && c.joint==((c.part<<16)|c.shape));
        assert(c.shape ? c.weak && c.part==5 : !c.weak && c.part==3);
    });
    assert(parts==4);
    const auto pools=ref(ref(s.small,0x168),0x90);
    const auto maxPart=ref(pools,0x230),nowPart=ref(pools,0x238);
    put(maxPart+10,U16(0));assert(!b.nearest({135,5,0},5).weak);put(maxPart+10,U16(100));
    put(pools+0x238,Address(0));assert(!b.nearest({135,5,0},5).weak);
    put(pools+0x238,Address(8));assert(!b.nearest({135,5,0},5).weak);
    put(pools+0x238,nowPart);assert(b.nearest({135,5,0},5).weak);
    b.checkNative=true;parts=0;
    b.eachPart([&](const Contact& c){++parts;assert(c.shape==1);});
    assert(parts==2);b.checkNative=false;
    parts=0;
    b.sweep({{0,0,-600},{0,0,600},{700,0,-600},{700,0,600},2},[&](const Contact& c){
        assert((parts&1) ? c.weak && c.shape==1 : !c.weak && c.shape==0);
        ++parts;
    },true);
    assert(parts==4);
    b.nearby({100,0,0},33,[&](const Contact& c){assert(c.actor==s.small);++nearby;});
    assert(nearby==1);assert(!b.nearest({0,0,0},89));assert(b.nearest({0,0,0},90));
    auto a=b.nearest({0,0,0},1000);auto c=b.nearest({155,5,0},20);
    assert(a.actor==s.small && a.shape==0 && !a.weak && eq(a.distance,90));
    assert(c.actor==s.small && c.shape==1 && c.weak && eq(c.distance,15));
    assert(c.token==a.token && c.token!=b.nearest({520,0,0},1).token);
    b.sweep({{0,0,-600},{0,0,600},{700,0,-600},{700,0,600},2},[&](const Contact& h){
        assert(h.shape==0 && h.actor==(sweeps ? s.boss : s.small) && h.time>0 && h.time<1);
        const auto res=b.strike(h,30);++sweeps;
        assert(res.sent && res.damaged() && res.hpBefore==420 && res.hpAfter==390 && res.scale==1.5f);
    });
    assert(sweeps==2 && b.hp(c.token)==390 && !b.strike(c,0).sent && !b.strike(c,-1).sent);
    assert(!b.strike(c.token,33,20).sent && !b.strike(0,1,20).sent);
    b.end();assert(!b.strike(a,20).sent && b.hp(c.token)<0);
    assert(b.begin(s.base,s.queue));assert(!b.strike(c,10).sent);assert(b.strike(c.token,c.joint,10).hpAfter==380);
    assert(TestEngine::last.joint==1 && eq(TestEngine::last.point.v.x,135));
    TestEngine::enabled=false;
    assert(!b.nearest({100,0,0},1000) && !b.strike(c,20).sent && !b.strike(c.token,c.joint,20).sent);
    TestEngine::enabled=true;
    put(s.small+0xa0,s.base+0xd0000);
    assert(!b.strike(c.token,c.joint,20).sent);
    b.end();assert(b.begin(s.base,s.queue));
    auto fresh=b.nearest({100,0,0},1);
    assert(fresh.token && fresh.token!=a.token && !b.strike(c.token,c.joint,20).sent);
    assert(b.strike(fresh,500).hpAfter==0 && !b.strike(fresh,1).sent);
    assert(!b.nearest({100,0,0},1) && !b.strike(fresh.token,0,1).sent);
    b.end();assert(b.begin(s.base,s.queue) && b.enemyCount()==1);b.end();
    put(s.health(s.small),300u);
    assert(b.begin(s.base,s.queue));const auto revived=b.nearest({100,0,0},1);
    assert(revived && revived.token!=fresh.token);b.reset();
    assert(b.begin(s.base,s.queue));assert(!b.strike(revived,1).sent);
    const auto renewed=b.nearest({100,0,0},1);assert(renewed && renewed.token!=revived.token);
    put(s.unit+0xbc,0.f);assert(!b.strike(renewed,1).sent);b.end();
    assert(TestEngine::strikeCalls==4);
}

static void stopTest(){
    Scene s;BasicBattle<TestEngine> b;
    put(s.row+4,0xe0u);put(s.row+0x2c,U8(4));put(s.player+0x6d8,-1.f);
    const auto m=identify(s.base);
    assert(b.begin(s.base,s.queue));
    const auto c=b.nearest({135,10,0},1);
    assert(c);
    const auto a=b.strike(c,10);
    assert(a.sent && a.stopBefore==-1 && a.stopAfter==4 && !a.stopRestored && read<float>(s.player+0x6d8)==4);
    put(s.player+0x6d8,-1.f);put(s.small+0x6d8,-1.f);
    const auto custom=b.strike(c,10,false);
    assert(custom.sent && custom.stopRestored && custom.stopBefore==-1 && custom.stopAfter==4);
    assert(read<float>(s.player+0x6d8)==-1 && read<float>(s.small+0x6d8)==4);
    for(float old:{-1.f,0.f,2.f,4.f,6.25f}) {
        put(s.player+0x6d8,old);
        for(int i=0;i<7;++i) {
            put(s.small+0x6d8,-1.f);
            const auto delayed=b.strike(c.token,c.joint,1);
            assert(delayed.sent && delayed.stopBefore==old && delayed.stopAfter==4);
            assert(delayed.stopRestored==(old!=4.f));
            assert(read<float>(s.player+0x6d8)==old && read<float>(s.small+0x6d8)==4);
        }
    }
    assert(!restoreAttackerStop(m,s.player,s.unit,s.row,-1.f,4.f));
    assert(read<float>(s.player+0x6d8)==6.25f);
    assert(!restoreAttackerStop(m,s.player,s.unit+4,s.row,-1.f,6.25f));
    put(s.row+4,0xa0u);
    assert(!restoreAttackerStop(m,s.player,s.unit,s.row,-1.f,6.25f));
    const auto noStop=b.strike(c,10,false);
    assert(noStop.sent && !noStop.stopRestored && read<float>(s.player+0x6d8)==6.25f);
    b.end();
    std::puts("hitstop: native, source curve, 35 delayed strikes, existing stop and defender preserved");
}

// Independent execution of the 51330 -> 49120 Boolean branches.
// The original routine returns true before consulting a roll row for
// several status and quest immunities. Duration skills are additive only
// when the duration is nonzero.
static bool nativeEvade(Address row,float frame,int additive=0,bool unit=false,
                        bool actor=false,bool innate=false) {
    if(actor || unit || (uintAt(row,0)&0x800u) || innate) return true;
    const int duration=wordAt(row,0x3c),start=wordAt(row,0x16);
    return duration>0 && frame<=duration+(start==65535 ? 0 : start)+additive;
}
static void rollTest(){
    Scene s;
    auto game=identify(s.base);
    const auto caller=s.base+rollLookupReturn;
    put(caller-6,U16(0x90ffu));put(caller-4,0x2a0u);
    assert(rollCall(game,caller));
    int samples=0;
    const Address row=s.resource+0x1000+8*0x74;
    const int normal[6]={13,15,17,19,22,25};
    for(const int action:{7,16,33}) {
        const int motion=action==33 ? 35 : 6;
        const int offset=action==33 ? 2 : 6;
        put(s.player+0x60c,action);put(s.player+0xd0,motion);
        put(s.resource+0x100+motion*2,U16(8));
        put(row,0x240u);put(row+4,motion==35 ? 0x60000000u : 0x40000000u);
        put(row+0x16,U16(offset));put(row+0x3c,U16(12));
        put(row+0x70,U16(motion));put(row+0x72,U16(200));
        U8 snapshot[0x74];std::memcpy(snapshot,reinterpret_cast<const void*>(row),sizeof snapshot);
        auto view=[&](int age,int limit) {
            return rollRow(game,caller,s.player,motion,row,age,limit,true);
        };
        assert(nativeEvade(row,float(offset+12)) && !nativeEvade(row,float(offset+12)+.01f));
        assert(view(-1,13)==row && view(0,-1)==row && view(0,121)==row);
        assert(!nativeEvade(view(0,0),-2.f,100));
        assert(rollRow(game,caller,s.player,motion,row,10,13,false)==row);
        assert(rollRow(game,caller+3,s.player,motion,row,10,13,true)==row);
        assert(rollRow(game,caller,s.npc,motion,row,10,13,true)==row);
        assert(rollRow(game,caller,s.player,5,row,10,13,true)==row);
        assert(rollRow(game,caller,s.player,motion,row+0x74,10,13,true)==row+0x74);
        for(int level=0;level<=5;++level) {
            int visibleBatches=0;
            for(int age=0;age<=32;++age) {
                const float frame=age ? float(offset-2+age) : -2.f;
                put(s.player+0xe0,frame);
                const bool shouldProtect=age<normal[level];
                if(age%2==0 && shouldProtect)++visibleBatches;
                for(int modifier:{-10,0,4,22}) {
                    const auto rule=view(age,normal[level]);
                    assert(rule!=row && nativeEvade(rule,frame,modifier)==shouldProtect);
                    assert(nativeEvade(rule,frame,modifier,true) && nativeEvade(rule,frame,modifier,false,true));
                    assert(nativeEvade(rule,frame,modifier,false,false,true));
                    assert(wordAt(rule,0x16)==offset && wordAt(rule,0x72)==200);
                    assert(view(age,normal[level])==rule);
                    assert(!std::memcmp(snapshot,reinterpret_cast<const void*>(row),sizeof snapshot));
                    ++samples;
                }
            }
            assert(visibleBatches==(normal[level]+1)/2);
        }
        auto reject=[&](Address a,auto bad){
            const auto old=read<decltype(bad)>(a);put(a,bad);assert(view(0,13)==row);put(a,old);
        };
        reject(s.mission,U16(0x101));reject(s.menu+0x4b98,0);reject(s.state+0x30,2);
        reject(s.player+0x60c,0);reject(s.player+0xd0,0);
        reject(s.player,s.base+s.t.CActUnitHumanTachi);reject(s.unit+0xbc,0.f);
        reject(s.unit+0x54,0x1081u);reject(s.unit+0x28c8,0x22u);
        reject(row,0xa40u);reject(row+0x72,U16(0));reject(caller-4,0x290u);
        assert(rollRow(game,caller,s.player,motion,row,0,13,true)!=row);
    }
    std::printf("roll: %d probes, 13 / 15 / 17 / 19 / 22 / 25 logical ticks, 7 / 8 / 9 / 10 / 11 / 13 native samples; shared rows unchanged\n",samples);
}

static void stanceTest(){
    Scene s;
    const auto m=identify(s.base);
    const Address table=s.base+0xe0000;
    put(s.player+0x5d0,s.base+s.t.CActActionStatus);
    put(s.player+0x5d8,s.player);put(s.player+0x5e0,table);
    put(s.player+0x610,0xffff);put(s.player+0x6d8,-1.f);
    for(int slot:{0,5,220,225}) {
        const int motion=slot>=220 ? slot+260 : slot;
        const int index=slot==0 ? 0 : (slot==5 ? 1 : (slot==220 ? 2 : 5));
        const Address a=table+0x1000+slot*0x10;
        put(table+0x18+slot*8,a);put(a,U16(motion));put(a+8,U16(slot));
        put(s.resource+0x100+motion*2,U16(index));
        put(s.resource+0x1000+index*0x74+4,slot>=220 ? 0x20000000u : 0u);
    }
    auto goal=[&](bool drawn){return stanceAction(m,playerState(s.base,s.player),drawn);};
    for(int slot:{0,5,220,225}) {
        put(s.player+0x60c,slot);put(s.player+0xd0,slot>=220 ? slot+260 : slot);
        assert(goal(slot>=220)==(slot>=220 ? slot-220 : slot+220));
        assert(goal(slot<220)==-1);
    }
    put(s.player+0x6d8,2.f);assert(goal(true)==-1);put(s.player+0x6d8,-1.f);
    put(s.player+0x610,33);assert(goal(true)==-1);put(s.player+0x610,0xffff);
    put(s.player+0x60c,7);put(s.player+0xd0,6);put(s.resource+0x100+6*2,U16(7));
    const Address roll=s.resource+0x1000+7*0x74;
    put(roll,0x240u);put(roll+0x16,U16(6));put(roll+0x3c,U16(12));put(roll+0x72,U16(200));
    const auto st=playerState(s.base,s.player);
    assert(st.nativeRoll && st.baseEvadeEnd==18 && !st.nativeSheathed);
    assert(!requestStance(s.base,s.player,true) && !requestStance(s.base,s.player,false));
    put(s.player+0x60c,33);put(s.player+0xd0,35);put(s.resource+0x100+35*2,U16(7));
    put(roll+4,0x60000000u);put(roll+0x16,U16(2));
    const auto sheathed=playerState(s.base,s.player);
    assert(sheathed.nativeSheathed && sheathed.nativeRoll && sheathed.baseEvadeEnd==14);
    assert(goal(true)==-1);
    std::puts("stance: idle and run pairs, pending action and stop excluded, native rolls 6 / 35");
    auto wake=[&](){return wakeAllowed(m,playerState(s.base,s.player));};
    assert(!wake());
    for(int slot:{47,48,49,50,462,463,464,465}) {
        const bool sheathedLoop=slot>=462;
        const int face=(slot-(sheathedLoop ? 462 : 47))%2;
        const int motion=(sheathedLoop ? 405 : 66)+face, next=(sheathedLoop ? 466 : 51)+face;
        const Address a=table+0x1000+slot*0x10;
        put(table+0x18+slot*8,a);put(a,U16(motion));put(a+8,U16(next));
        put(s.resource+0x100+motion*2,U16(8));put(s.resource+0x1000+8*0x74+8,0x400480u);
        const auto flags=s.resource+0x1000+8*0x74+4;
        put(s.player+0x60c,slot);put(s.player+0xd0,motion);
        put(flags,sheathedLoop?0u:0x20000000u);assert(!wake());
        put(flags,sheathedLoop?0x20000000u:0u);assert(wake());
        const auto idle=ref(table,0x18+(sheathedLoop?220:0)*8);
        put(idle+8,U16(3));assert(!wake());put(idle+8,U16(sheathedLoop?220:0));assert(wake());
        const auto prone=playerState(s.base,s.player);
        assert(prone.down && !prone.rising && prone.hitstun && prone.nativeSheathed==sheathedLoop);
        for(int pending:{0,next,499,500,65534,-1}) {
            put(s.player+0x610,pending);assert(!wake());
        }
        put(s.player+0x610,0xffff);put(a+8,U16(0));assert(!wake());put(a+8,U16(next));
        put(s.player+0x6d8,2.f);assert(!wake());put(s.player+0x6d8,-1.f);
        put(s.menu+0x4b98,0);assert(!wake());put(s.menu+0x4b98,13);
        put(s.player+0x5d8,s.npc);assert(!wake());put(s.player+0x5d8,s.player);
        assert(wake());
        put(s.player+0x60c,next);
        const auto bridge=playerState(s.base,s.player);
        assert(!wake()&&!bridge.down&&!bridge.rising);
        assert(detail::keepsProne(prone,bridge)==!sheathedLoop);
        assert(detail::keepsProne(bridge,bridge)==!sheathedLoop);
        put(s.player+0xd0,motion+4);
        const auto up=playerState(s.base,s.player);
        assert(!wake() && up.rising);
        assert(detail::startsDrawnRise(prone,up)==!sheathedLoop);
        assert(detail::startsDrawnRise(bridge,up)==!sheathedLoop);
        for(int action:{0,next,46,47,48,49,50,53,54,220,466,467}){
            const bool valid=!sheathedLoop&&(action==next||!action);
            assert(detail::continuesDrawnRise(action,up.motion)==valid);
        }
        auto tail=up;
        tail.rising=false;tail.action=0;
        assert(!detail::startsDrawnRise(prone,tail));
        assert(!detail::startsDrawnRise(bridge,tail));
        auto other=prone;
        for(int k=0;k<3;k++){
            other=prone;
            if(k==0)other.actor=s.npc;
            if(k==1)other.motion+=1;
            if(k==2)other.action=57;
            assert(!detail::keepsProne(other,bridge)&&!detail::startsDrawnRise(other,up));
        }
    }
    for(int a:{55,56,61,64,426,430,447,470,476,479,482,484,492}) {
        put(s.player+0x60c,a);put(s.player+0xd0,405);
        const auto locked=playerState(s.base,s.player);
        assert(!locked.down && !locked.rising && locked.hitstun && !wake());
    }
    std::puts("wake: eight drawn/sheathed prone pairs, stance-specific idle, empty request; forced/status loops excluded");
}

static void releaseTest(){
    Scene s;
    const auto m=identify(s.base);
    const Address model=s.base+0x10a000,source=model+0x250,patch=source+0x100;
    put(s.player+0xa0,model);put(s.player+0xd8,source);
    put(model+0x40,model+0x200);put(model+0x200,model);
    put(model+0x90,s.base+s.t.CMotionBlender);put(model+0x98,patch);
    put(source,s.base+0x6443b8);put(patch,s.base+0x6443b8);
    auto owned=[&](){return ownsBoundMotion(m,s.player,patch,model,s.unit);};
    assert(owned());
    put(s.unit+0xbc,0.f);put(s.unit+0x54,0x89u);
    assert(!soloBattle(m,s.player) && owned());
    put(s.scene+8,2);put(s.mgr+0xe0,Address(0));
    assert(!soloBattle(m,s.player) && owned());
    const auto attached=[&](){return ownsBoundModel(m,s.player,model,s.unit);};
    assert(!attached() && ownsBoundModel(m,s.player,model,s.unit,patch));
    put(model+0x98,source);assert(!owned() && attached());
    assert(!ownsBoundModel(m,s.player,model+1,s.unit) && !ownsBoundModel(m,s.player,model,s.unit+1));
    assert(!ownsBoundModel(m,s.player,0,s.unit) && !ownsBoundModel(m,s.player,model,0));
    put(model+0x200,Address(0));assert(!attached());put(model+0x200,model);
    put(model+0x98,source+1);assert(!attached() && !ownsBoundModel(m,s.player,model,s.unit,patch));
    put(model+0x98,patch);
    put(model+0x200,Address(0));assert(!owned());put(model+0x200,model);
    put(s.player+0xd8,Address(0));assert(!owned());put(s.player+0xd8,source);
    assert(!ownsBoundMotion(m,s.player,patch,model+1,s.unit));
    assert(!ownsBoundMotion(m,s.player,patch,model,s.unit+1));
    assert(!ownsBoundMotion(m,s.npc,patch));
    put(s.player+0xa0,Address(0));assert(!owned());
    std::puts("ownership: restore after KO/scene exit, reject replaced motion, owner and detached models");
}
static void playerTest(){
    Scene s;
    put(s.unit+0xc0,1000.f);put(s.unit+0xc4,720.f);
    put(s.unit+0xb0,1100.f);put(s.player+0x60,100.f);
    put(s.player+0x40,Vec3{1,100,2});
    auto x=playerState(s.base,s.player);
    assert(x && !x.airborne && !x.down && !x.exhausted && x.maxStamina==1000 && x.stamina==720);
    put(s.unit+0x286f,U8(1));put(s.unit+0xc4,0.f);
    put(s.player+0x60c,47);put(s.player+0xd0,66);
    const auto row=detail::motionRow(s.player,66);assert(row);put(row+8,0x400480u);
    x=playerState(s.base,s.player);
    assert(x && x.down && x.hitstun && !x.rising && x.exhausted && x.maxStamina==1500);
    put(s.player+0x60c,51);put(s.player+0xd0,70);
    x=playerState(s.base,s.player);
    assert(x && !x.down && x.rising);
    put(s.player+0x60c,12);put(s.player+0xd0,12);put(s.player+0x44,152.f);
    put(row,0x18u);x=playerState(s.base,s.player);
    assert(x && x.airborne && x.height==52.f && !x.hitstun);
    put(s.player+0x44,100.f);const auto y=playerState(s.base,s.player);
    assert(y.landedFrom(x) && !y.landedFrom(y));
    const Address ev=s.base+0xd0000;
    put(ev+8,s.small);put(ev+0x10,s.player);put(ev+0x28,s.row);
    assert(guardReaction(s.base,s.player,ev,true) && !guardReaction(s.base,s.player,ev,false));
    put(ev+8,s.npc);assert(!guardReaction(s.base,s.player,ev,true));
    put(ev+8,s.boss);put(ev+0x10e,U8(1));assert(!guardReaction(s.base,s.player,ev,true));
    put(ev+0x10e,U8(0));assert(guardReaction(s.base,s.player,ev,true));
    put(s.unit+0xbc,0.f);
    assert(!guardReaction(s.base,s.player,ev,true) && !playerState(s.base,s.player));
    assert(spendStamina(s.base,s.player,1.f)<0 && !requestWake(s.base,s.player));
}

static void gateTest(){
    Scene s;const Image m=identify(s.base);
    assert(soloBattle(m,s.player));
    auto gate=[&](Address a,auto bad,PlayGate expected){
        const auto good=read<decltype(bad)>(a);put(a,bad);
        assert(playGate(m,s.player)==expected);put(a,good);
    };
    gate(s.scene+8,1,PlayGate::Scene);
    gate(s.frame,Address(0),PlayGate::Frame);
    gate(s.menu+0x4b98,10,PlayGate::Menu);
    const auto initialFlags=read<unsigned>(s.state);
    put(s.menu+0x4b98,0);put(s.state,0x8040u);
    assert(!soloBattle(m,s.player)&&soloTick(m,s.player));
    put(s.mission,U16(0x101));assert(!soloTick(m,s.player));put(s.mission,U16(0x100));
    put(s.state,0x8050u);assert(!soloTick(m,s.player));
    put(s.state,0x8040u);put(s.menu+0x4b98,1);assert(!soloTick(m,s.player));
    put(s.menu+0x4b98,13);put(s.state,initialFlags);
    gate(s.mission,U16(0x101),PlayGate::Mode);
    gate(s.mission,U16(0x000),PlayGate::Mode);
    gate(s.unit+0x54,0x1081u,PlayGate::Party);
    gate(s.unit+0x28c8,5u,PlayGate::Player);
    gate(s.unit+0x28c8,7u,PlayGate::Player);
    gate(s.mgr+0xe8,s.player,PlayGate::Party);
    gate(s.state+0x30,5,PlayGate::Transition);
    gate(s.state,0x800u,PlayGate::Transition);
    gate(s.state,2u,PlayGate::Transition);
    gate(s.unit+0xbc,0.f,PlayGate::Player);
    gate(s.unit+0x54,0x89u,PlayGate::Player);
    gate(s.mgr+0xe0,Address(0),PlayGate::Player);
    gate(s.world+0x68,1,PlayGate::Camp);
    gate(s.alg,s.base+s.t.CAlgUnitNpc,PlayGate::Player);
    put(s.menu+0x4b98,10);
    assert(!soloBattle(m,s.player) && soloBattle(m,s.player,true));put(s.menu+0x4b98,13);
    const Address u=s.unit+0x2a20,st=s.pstatus+0x400,alg=s.alg+0x200;
    put(u,s.base+s.t.CUnitAlly);put(u+0x54,1);put(u+0x90,st);
    put(st+0xe0,s.npc);put(st+0xe8,alg);put(s.npc+0x168,u);put(s.npc+0x170,alg);
    put(alg,s.base+s.t.CAlgUnitNpc);put(alg+8,u);put(alg+0x10,s.npc);
    put(s.mgr+0xe8,s.npc);put(u+0x28c8,0x20u);
    assert(soloBattle(m,s.player));
    gate(u+0x28c8,4u,PlayGate::Party);
    gate(s.mgr+0xf0,s.npc,PlayGate::Party);
    gate(u+0x54,0u,PlayGate::Party);
    gate(alg,s.base+s.t.CAlgUnitPlayer,PlayGate::Party);
    gate(u+0x54,0x1001u,PlayGate::Party);
    gate(u+0x28c8,U8(1),PlayGate::Party);
}
static void clashTest(){
    Scene s;BasicBattle<TestEngine> b;
    auto tryClash=[&](Address source,Address bullet=0,bool attached=false){
        s.hit(0,source,s.player);put(s.attacks+8,bullet);s.count(1);
        const auto incomingRow=s.base+0xff000;
        put(s.attacks+0x18,incomingRow);put(incomingRow,0x2u);
        put(incomingRow+4,0x180c8u);put(incomingRow+0xe,U16(20));put(incomingRow+0x12,U8(3));
        assert(b.begin(s.base,s.queue));
        ClashResult result{};
        b.filter([&](const Incoming& hit){
            assert(hit.token && (hit.eligible==(!bullet || attached)));
            result=b.clash(hit);
            if(result.sent)assert(!b.clash(hit).sent);
            return false;
        });
        b.end();
        assert(!b.clash({}).sent);
        return result;
    };
    assert(!tryClash(s.boss).sent);
    assert(!tryClash(s.small,s.attacks+0x100).sent);
    TestEngine::immune=true;assert(!tryClash(s.small).sent);TestEngine::immune=false;
    for(unsigned protectedFlags:{0x200081u,0x400081u,0x1000081u}) {
        put(s.small+0x2000+0x54,protectedFlags);
        assert(!tryClash(s.small).sent);
    }
    put(s.small+0x2000+0x54,0x81u);
    put(s.small+0xe9d,U8(1));assert(!tryClash(s.small).sent);put(s.small+0xe9d,U8(0));
    put(s.small+0x610,42u);assert(!tryClash(s.small).sent);put(s.small+0x610,0xffffu);
    put(s.mission,U16(0x101));assert(!b.begin(s.base,s.queue));put(s.mission,U16(0x100));
    // Real one-frame claw volume, not a free projectile. Its descriptor
    // has bit 0x800 and must point back to this attacker and this attack.
    const auto body=s.attacks+0x100, desc=s.attacks+0x400;
    put(body,541.5f);put(body+4,100.f);put(body+8,81.f);put(body+12,1.f);
    put(body+0x88,desc);put(body+0x90,s.base+0xff000);put(body+0xb0,s.small);
    put(desc,0x07000002u);assert(!tryClash(s.small,body).sent);
    put(desc,0x07000802u);
    put(body+0xb0,s.boss);assert(!tryClash(s.small,body).sent);
    put(body+0xb0,s.small);put(body+0x90,s.row);assert(!tryClash(s.small,body).sent);
    put(body+0x90,s.base+0xff000);
    const auto r=tryClash(s.small,body,true);
    assert(r.sent && r.staggered && r.interrupted && r.pushed && r.nextAction==123);
    assert(r.speedBefore==0 && r.speedAfter==25 && r.hpBefore==420 && r.hpAfter==420);
    assert(TestEngine::reactions==1 && TestEngine::strikeCalls==0);
}

static void damageScaleTest(){
    // Exercise the adapter between the real event constructor and resolver
    // independently of TestEngine's lightweight HP model.
    Event evt{};
    const Address b=reinterpret_cast<Address>(evt.data);
    for(const float baseAttack:{1.f,1.13f}) for(int mv:{1,13,18,20,24,40,60,90,120}){
        put(b+0x100,1.f);put(b+0x104,baseAttack);
        scaleDamage(evt,mv/20.f);
        const float damageChannel=read<float>(b+0x100),attackStat=read<float>(b+0x104);
        assert(attackStat==baseAttack);
        assert(eq(damageChannel*attackStat*20.f,baseAttack*mv));
    }
}

static void lifecycleTest(){
    Scene s;BasicBattle<TestEngine> b;
    b.checkNative=false;
    assert(b.begin(s.base,s.queue));
    const auto first=b.nearest({100,0,0},1);
    assert(first.shape==0 && first.part==3 && first.token);
    b.end();
    put(s.menu+0x4b98,3);
    assert(!b.begin(s.base,s.queue));
    put(s.menu+0x4b98,13);
    assert(b.begin(s.base,s.queue) && b.hp(first.token)==420);
    // A replacement on the same body part may receive delayed damage,
    // while the direct contact with its obsolete shape is rejected.
    b.checkNative=true;
    assert(!b.strike(first.token,first.joint,10).sent);
    put(s.phys+0x200+0x2a+7,U8(3));
    assert(!b.strike(first,10).sent);
    assert(b.strike(first.token,first.joint,10).hpAfter==410 && TestEngine::last.joint==1);
    b.end();
    put(s.state+0x30,5);
    assert(!b.begin(s.base,s.queue));
    put(s.state+0x30,7);
    assert(b.begin(s.base,s.queue) && b.hp(first.token)<0);
    assert(!b.strike(first.token,first.joint,20).sent);
    const auto current=b.nearest({100,0,0},100);
    assert(current && current.actor==first.actor && current.token!=first.token);
    put(s.mission,U16(0x101));
    assert(!b.strike(current,20).sent);
    assert(!b.nearest({100,0,0},100));
    b.end();
}

static void geometry(bool stress){
    Hull sphere{};sphere.radius=10;Impact impact{};
    assert(swept({{-20,0,0},{-20,0,0},{20,0,0},{20,0,0},2},sphere,impact));
    assert(eq(impact.time,.2f) && eq(impact.point.x,-10.f));
    assert(!swept({{-20,12.1f,0},{-20,12.1f,0},{20,12.1f,0},{20,12.1f,0},2},sphere,impact));
    assert(!swept({{},{},{},{},-1},sphere,impact));
    Hull capsule{};capsule.form=Form::Capsule;capsule.axis={0,1,0};capsule.half=50;capsule.radius=3;
    assert(swept({{-70,47,0},{-68,90,0},{26,47,0},{28,90,0},1},capsule,impact));
    auto c=capsule.closest({9,0,0},{9,35,0});assert(eq(c.distance(),6));
    Hull graze=capsule;graze.axis=unit({1,.00012f,0});graze.half=250;graze.radius=25;
    const Vec3 left{-250,50,0},right{250,50,0};
    const auto fwd=graze.closest(left,right).distance(),rev=graze.closest(right,left).distance();
    std::printf("near-parallel capsule: %.6f / %.6f cm\n",fwd,rev);
    assert(eq(fwd,24.97f) && eq(rev,fwd));
    assert(swept({left,right,left,right,25},graze,impact));
    assert(swept({right,left,right,left,25},graze,impact));
    assert(!swept({left,right,left,right,24.95f},graze,impact));
    for(float slope:{0.f,1e-7f,1e-6f,1e-5f,1e-4f,.0002f,.0005f,.001f,.002f}) {
        for(float sign:{1.f,-1.f}) {
            graze.axis=unit({1.f,sign*slope,0.f});
            const auto l=graze.closest(left,right).distance(),r=graze.closest(right,left).distance();
            assert(eq(l,r,.0001f) && eq(l,25.f-250.f*std::fabs(graze.axis.y)));
        }
    }
    Hull cylinder=capsule;cylinder.form=Form::Cylinder;
    assert(eq(cylinder.closest({0,55,0},{0,65,0}).distance(),5));
    assert(eq(capsule.closest({0,55,0},{0,65,0}).distance(),2));
    Hull box{};box.form=Form::Box;box.axis={0,0,1};box.v={0,1,0};box.w={1,0,0};box.extent={7,6,5};
    assert(eq(box.closest({10,0,0},{12,0,0}).distance(),5));
    assert(swept({{-20,0,-10},{-20,0,10},{20,0,-10},{20,0,10},1},box,impact));
    assert(eq(impact.time,.35f));
    Hull tri{};tri.form=Form::Triangle;tri.axis={10,0,0};tri.v={0,10,0};
    assert(eq(tri.closest({1,1,3},{15,1,3}).distance(),3));
    assert(eq(tri.closest({1,1,3},{1,1,-3}).distance(),0));
    std::mt19937 rng(791838);
    std::uniform_real_distribution<float> v(-180.f,180.f),r(1.f,20.f);
    auto pos=[&](){return Vec3{v(rng),v(rng),v(rng)};};
    int hits=0,references=0;
    const int paths=stress ? 150000 : 3000;
    for(int i=0;i<paths;++i){
        const Sweep s{pos(),pos(),pos(),pos(),r(rng)};
        const Hull& h=i%2?capsule:sphere;
        const bool hit=swept(s,h,impact);
        float d=1e9f;
        for(int j=0;j<=256;++j){
            const float t=j/256.f;
            d=(std::min)(d,h.closest(lerp(s.prevGrip,s.grip,t),lerp(s.prevTip,s.tip,t)).distance());
        }
        if(d<s.radius-.05f){++references;assert(hit);}
        if(hit){
            ++hits;
            const float t=impact.time;
            assert(t>=0 && t<=1 && h.closest(lerp(s.prevGrip,s.grip,t),lerp(s.prevTip,s.tip,t)).distance()<s.radius+.011f);
        }
    }
    std::printf("sweep stress: %d paths, %d hits, %d positive dense references\n",paths,hits,references);
    if(!stress) return;
    int convexHits=0;
    for(const auto& h:{tri,cylinder,box}) for(int i=0;i<1000;++i) {
        auto nearPos=[&](){return mul(pos(),.25f);};
        Sweep s{nearPos(),nearPos(),nearPos(),nearPos(),r(rng)};
        const bool hit=swept(s,h,impact);
        for(int j=0;j<=160;++j){
            const float t=j/160.f;
            if(h.closest(lerp(s.prevGrip,s.grip,t),lerp(s.prevTip,s.tip,t)).distance()<s.radius-.05f) {
                assert(hit);++convexHits;break;
            }
        }
        if(hit) {
            const float t=impact.time;
            assert(t>=0 && t<=1 && h.closest(lerp(s.prevGrip,s.grip,t),lerp(s.prevTip,s.tip,t)).distance()<s.radius+.011f);
        }
    }
    std::printf("triangle, cylinder, oriented box: 3000 paths, %d positive dense references\n",convexHits);
}
// Independent scalar execution of the arithmetic at A3277..A32E4.
static float nativeWeight(const BlendStep& v,bool reset=false){
    const float before=v.duration,current=v.remaining,step=v.delta;
    if(reset || current<before || current>=0) return 1;
    if(step<=0) return 0;
    const float count=std::fabs(before)/step,progress=((before-current)/before)*count;
    return progress>count ? 1 : 1.f/(count-progress+1);
}
static void blendTest(){
    unsigned tests=0;
    BlendClock timer;
    assert(!timer.active() && timer.hold().weight==1);
    for(int span:{1,2,3,5,10,11,20,29,30,31,45,60,90,120}) {
        for(int stride:{1,2,3,5,8,11}) {
            timer.start(span);
            assert(timer.hold().weight==0 && timer.hold().active());
            float pose=0;
            unsigned id=~3u;
            while(timer.active()) {
                const int before=timer.elapsed();
                const auto frozen=timer.next(id++,0);
                assert(frozen.active() && frozen.delta==0 && nativeWeight(frozen)==0 && timer.elapsed()==before);
                const auto transition=timer.next(id,stride);
                const float w=nativeWeight(transition);
                assert(eq(w,transition.weight,1e-5f));
                assert(nativeWeight(transition,true)==1);
                pose=pose*(1-w)+w;
                assert(eq(pose,float(timer.elapsed())/span,1e-5f));
                const auto duplicate=timer.next(id++,stride);
                if(timer.active()){
                    assert(duplicate.active() && duplicate.delta==0 && nativeWeight(duplicate)==0);
                    assert(eq(duplicate.remaining,transition.remaining) && eq(duplicate.duration,-float(span)/60.f));
                }else assert(!duplicate.active() && duplicate.weight==1 && duplicate.duration==0);
                ++tests;
            }
            assert(eq(pose,1.f) && timer.elapsed()==span);
        }
    }
    timer.start(10);
    const auto first=timer.next(0,2);
    const float naive=1.f-(1.f-first.weight)*(1.f-first.weight);
    assert(eq(first.weight,.2f) && eq(naive,.36f) && timer.next(0,2).weight==0);
    timer.start(30);
    assert(eq(timer.next(0,2).weight,1.f/15.f));
    timer.reset();
    assert(timer.elapsed()==0 && !timer.active() && !timer.next(1,2).active());
    assert(blendStep(0,0,0).weight==1 && blendStep(-1,-1,-1).weight==1);
    assert(blendStep(10,4,-1).weight==0 && blendStep(10,-1,8).weight==0);
    std::printf("native blend: %u advancing, frozen and duplicate evaluations; 10f first=%.3f duplicate-naive=%.3f\n",tests,first.weight,naive);
}

static void trainingTest(){
    Scene s;BasicBattle<TestEngine> b;
    const auto e=ref(s.small,0x168),status=ref(e,0x90),guide=s.base+0xf0000;
    const auto checker=s.base+0xd0000,list=checker+0x200;
    const auto special=s.row+0x34*(100-5);
    put(s.mgr+0x100+8*22,Address(0));
    put(s.base+0x798b20,guide);put(guide,s.base+ki_guide::spriteType);
    put(guide+0xbab0,guide);put(guide+0xbf24,3u);put(guide+0xbf4c,11);
    put(s.world+0xe0,checker);put(checker+8,list);put(checker+0x10,4);
    put(checker+0x40,U16(1));
    for(unsigned lesson=0;lesson<5;++lesson){
        for(unsigned j=0;j<4;++j){
            const int id=ki_guide::rules[lesson][j];
            put(list+lesson*24+4*j,id<0 ? 0xffffu : 0x10000u|unsigned(id));
        }
        put(list+lesson*24+16,1u);
    }
    put(e+0x54,0x400081u);put(e+0x16,U8(6));put(s.unit+0x16,U8(6));
    put(s.unit+0xc8,1000.f);put(s.unit+0xcc,1000.f);
    put(s.phys+0x18,U8(7));put(s.phys+0x19,U8(1));put(s.phys+0x100+0x16+1,U8(0));
    put(s.resource+0x100+2*190,U16(7));put(s.resource+0x100+2*192,U16(7));
    put(s.resource+0x1000+7*0x74+0x5c,U8(114));put(s.resource+0x1000+7*0x74+8,0x08000242u);
    put(s.resource+0x2000+2*114,U16(100));
    put(special,0x22038082u);put(special+4,0xa0u);put(special+0xe,U16(250));
    const auto m=identify(s.base);
    assert(trainingAttack(m,s.player,s.small)==special);
    auto reject=[&](Address target,auto wrong) {
        const auto good=read<decltype(wrong)>(target);put(target,wrong);
        assert(!trainingAttack(m,s.player,s.small));put(target,good);
    };
    reject(guide+0xbf4c,10);reject(guide+0xbf24,0u);reject(guide+0xbab0,Address(0));
    reject(checker+0x10,3);reject(checker+0x40,U16(0));reject(list+4*24+4,0xffffu);
    reject(s.unit+0x16,U8(5));reject(e+0x16,U8(5));reject(e+0x54,0x81u);
    reject(e+0x54,0x600081u);reject(s.small+0x160,2u);reject(status+0x224,430u);
    reject(status+0x228,0u);reject(s.unit+0xcc,999.f);reject(s.unit+0xc8,1500.f);
    reject(special,0x22030082u);reject(special+0xe,U16(249));
    reject(s.resource+0x1000+7*0x74+8,0x08000202u);reject(s.mission,U16(0x101));
    put(e+0x10,U16(4));put(s.phys+0x200,0x23u);put(s.phys+0x207,U8(0));
    put(status+0x22c,1u);
    assert(b.begin(s.base,s.queue));
    int epoch=1;
    auto thrust=[&](int clip,int sequence,bool expected,bool aim=true){
        const auto hp=uintAt(status,0x228);
        const auto energy=read<float>(s.unit+0xcc);
        const auto flags=uintAt(e,0x54);
        const auto page=uintAt(guide,0xbf4c);
        const auto calls=TestEngine::strikeCalls;
        const auto z=aim?0.f:300.f;
        const Sweep path{{60,10,z},{65,10,z},{220,10,z},{225,10,z},1};
        unsigned count=0;
        b.sweep(path,[&](const Contact& hit){
            ++count;
            const auto copy=hit;
            assert(!b.trainingFocus(copy,clip,sequence));
            assert(b.trainingFocus(hit,clip,sequence)==expected);
            assert(!std::memcmp(&hit,&copy,sizeof hit));
        },true);
        assert(count<=1 && (!expected || count==1) && (aim || count==0));
        assert(uintAt(status,0x228)==hp && uintAt(e,0x54)==flags && read<float>(s.unit+0xcc)==energy);
        assert(uintAt(guide,0xbf4c)==page && TestEngine::strikeCalls==calls);
    };
    thrust(460,epoch,false);
    put(s.health(s.small),316);thrust(460,++epoch,false);
    put(s.health(s.small),315);thrust(460,epoch,false);
    b.end();assert(b.begin(s.base,s.queue));thrust(460,epoch,false);
    thrust(460,++epoch,false,false);thrust(460,epoch,true);thrust(460,epoch,true);
    const auto late=b.nearest({135,10,0},1);
    assert(late && !late.weak && !b.trainingFocus(late,460,epoch));
    for(int clip:{461,462})thrust(clip,++epoch,true);
    for(int clip:{0,200,459,463,465,466,467,469,473})thrust(clip,++epoch,false);
    thrust(460,0,false);
    auto denyFocus=[&](Address p,auto wrong) {
        const auto good=read<decltype(wrong)>(p);put(p,wrong);
        thrust(460,++epoch,false);put(p,good);
    };
    denyFocus(guide+0xbf4c,10);denyFocus(guide+0xbf24,0u);denyFocus(checker+0x10,3);
    denyFocus(checker+0x40,U16(0));denyFocus(list,0u);denyFocus(e+0x10,U16(5));
    denyFocus(e+0x16,U8(5));denyFocus(s.unit+0x16,U8(5));denyFocus(e+0x54,0x81u);
    denyFocus(e+0x54,0x00200081u);denyFocus(e+0x54,0x00600081u);
    denyFocus(s.phys+0x200,0x63u);denyFocus(s.phys+0x19,U8(2));denyFocus(s.phys+0x18,U8(8));
    denyFocus(status+0x22c,2u);denyFocus(status+0x230,Address(0));denyFocus(status+0x238,Address(0));
    denyFocus(ref(status,0x230),U16(100));denyFocus(ref(status,0x238),U16(1));
    denyFocus(s.mission,U16(0x101));denyFocus(s.menu+0x4b98,3u);denyFocus(s.state+0x30,3u);
    put(s.health(s.small),1);thrust(461,++epoch,true);
    put(e+0x54,0x00200081u);
    for(int step=0;step<5;++step){
        put(checker+0x10,step);put(guide+0xbf4c,ki_guide::prompt[step]);
        thrust(460,++epoch,true);
        denyFocus(guide+0xbf4c,11);
    }
    b.end();s.enemy(s.boss,22,{520,0,0});
    assert(b.begin(s.base,s.queue));thrust(460,++epoch,false);
    b.end();put(s.mgr+0x100+8*22,Address(0));put(e+0x54,0x400081u);
    put(guide+0xbf4c,11);put(s.health(s.small),420);
    assert(b.begin(s.base,s.queue));
    std::puts("focus practice: 316/315 boundary, 460/461/462, first contact only, no queue bypass or state writes");
    const auto c=b.nearest({135,10,0},1);
    assert(c && c.shape==1);
    auto player=playerState(s.base,s.player);
    assert(player.weaponGauge==1000.f && player.maxWeaponGauge==1000.f && player.weaponFull);
    const auto target=b.targetState(c.token);
    assert(target && target.hp==420 && target.maxHp==420 && target.canHit && target.trainingReady);
    assert(!target.preventsKill && target.needsOniStrike && !target.needsUnitedStrike);
    put(e+0x54,0x1200081u);
    const auto locked=b.targetState(c.token);
    assert(locked.preventsKill && !locked.needsOniStrike && locked.needsUnitedStrike && !locked.trainingReady);
    put(e+0x54,0x400081u);put(s.unit+0xcc,987.f);
    assert(!playerState(s.base,s.player).weaponFull && !b.targetState(c.token).trainingReady);
    auto r=b.trainingFinisher(c,14);
    assert(r.sent && !r.finisher && r.hpAfter==406 && read<float>(s.unit+0xcc)==987.f);
    put(s.unit+0xcc,1000.f);
    TestEngine::allowFinisher=false;
    r=b.trainingFinisher(c,14);
    assert(r.sent && !r.finisher && r.hpAfter==392 && read<float>(s.unit+0xcc)==1000.f);
    TestEngine::allowFinisher=true;
    put(guide+0xbf4c,10);
    r=b.trainingFinisher(c,14);
    assert(r.sent && !r.finisher && r.hpAfter==378 && read<float>(s.unit+0xcc)==1000.f);
    put(guide+0xbf4c,11);
    assert(!b.trainingFinisher(c,0).sent);
    assert(b.strike(c,14).hpAfter==364 && read<float>(s.unit+0xcc)==1000.f);
    put(s.health(s.small),1);
    r=b.trainingFinisher(c,14);
    assert(r.sent && r.finisher && r.chargeSpent && r.hpBefore==1 && r.hpAfter==0 && r.scale==1.f);
    assert(TestEngine::last.row==special && read<float>(s.unit+0xcc)==0.f);
    assert(!b.trainingFinisher(c,14).sent);
    b.end();
    std::puts("training: final lesson, row 11, checker, original charge, lethal row and normal fallback");
}
static int resolvedImpacts=0;
static void __fastcall fakeImpact(Address ctx) {
    ++resolvedImpacts;
    const auto target=ref(ctx,8);
    const auto amount=read<float>(ctx+0x30)*read<float>(ctx+0x34);
    const auto before=read<float>(target+0xbc);
    put(target+0xbc,(std::max)(0.f,before-std::trunc(amount)));
    put(ctx+0x68,17u);
}

static void gradedArmorTest(){
    Scene s; Event event{};
    const auto e=reinterpret_cast<Address>(&event),row=s.attacks+0x500,volume=s.attacks+0x100;
    const auto foe=ref(s.small,0x168),status=ref(foe,0x90);
    put(e+8,s.small);put(e+0x10,s.player);put(e+0x28,row);
    put(row+0xe,U16(30));put(row+0x12,U8(3));put(row+4,0x180c8u);
    const auto denied=ReactionGrade::Native,light=ReactionGrade::Flinch;
    const auto heavy=ReactionGrade::Recoil,launch=ReactionGrade::Launch;
    auto check=[&](ReactionGrade expected){
        const auto saved=event;
        const auto before=read<float>(s.unit+0xbc);
        for(bool sa:{false,true})for(bool ha:{false,true}){
            const bool block=guardReaction(s.base,s.player,e,sa,ha);
            assert(block==(expected!=denied && (ha || (sa && expected==light))));
        }
        assert(guardReaction(s.base,s.player,e,true)==(expected!=denied));
        assert(!guardReaction(s.base,s.player,e,false));
        assert(read<float>(s.unit+0xbc)==before && !std::memcmp(&event,&saved,sizeof event));
    };
    assert(reactionGrade(0)==denied);
    // Exhaust the complete byte space, including unknown/scripted reactions.
    for(unsigned i=0;i<256;++i) {
        put(row+0x18,U8(i));
        auto expected=denied;
        if(i==0 || i==4)expected=heavy;
        if(i==3 || i==255)expected=light;
        if(i==1 || i==2 || i==5 || i==8 || i==9)expected=launch;
        assert(reactionGrade(row)==expected);
        check(expected);
    }
    put(row+0x18,U8(3));put(row,0x200u);check(heavy);
    put(row,2u);put(row+0x1b,U8(10));check(launch);
    put(row+4,0x181c8u);check(light);
    put(row+4,0x180c8u);put(row+0x1b,U8(0));check(light);
    auto reject=[&](Address p,auto bad) {
        auto original=read<decltype(bad)>(p);
        put(p,bad);check(denied);put(p,original);
    };
    for(unsigned i=0;i<16;++i){
        put(e+0x120,U16(1u<<i));check((0x05c2u&(1u<<i)) ? denied : light);
    }
    put(e+0x120,U16(0));
    for(auto bits:{2u,0x100000u}) reject(row+4,bits);
    reject(row+0x12,U8(4));reject(row+0xe,U16(0));reject(e+0x28,Address(0));
    reject(e,1u);reject(e,2u);reject(e+8,s.npc);reject(e+8,s.player);
    reject(e+0x10,s.npc);reject(e+0x10e,U8(1));reject(e+0x111,U8(1));reject(e+0x12e,U8(1));
    reject(foe,s.base+s.t.CUnitAlly);reject(foe+0x54,0x1081u);reject(status+0xe0,s.boss);
    reject(s.mission,U16(0x101));reject(s.state+0x30,2u);reject(s.menu+0x4b98,3u);
    reject(s.unit+0xbc,0.f);reject(s.unit+0x54,0x89u);
    // A foe's own projectile can be armored. Other owners never inherit it.
    put(e+0x58,volume);put(volume+0x90,row);put(volume+0xb0,s.small);check(light);
    reject(volume+0x90,s.row);reject(volume+0xb0,s.boss);
    reject(volume+0xb0,s.player);reject(volume+0xb0,s.npc);reject(e+8,s.npc);
    // TW CActUnitHumanBow in the second allied slot. An ally projectile
    // receives no counter, iframe consumption or redirection.
    BasicBattle<TestEngine> b;
    const Address ally=s.unit+0x2a20,record=s.pstatus+0x400,ai=s.alg+0x200;
    put(s.npc,s.base+0x68b3d8);put(ally,s.base+s.t.CUnitAlly);put(ally+0x54,0x81u);
    put(ally+0x90,record);put(record+0xe0,s.npc);put(record+0xe8,ai);
    put(s.npc+0x168,ally);put(s.npc+0x170,ai);put(ally+0x28c8,0x20u);
    put(ai,s.base+s.t.CAlgUnitNpc);put(ai+8,ally);put(ai+0x10,s.npc);
    put(s.mgr+0xe8,s.npc);put(volume+0xb0,s.npc);put(e+8,s.npc);
    assert(soloBattle(identify(s.base),s.player));check(denied);
    for(unsigned i=0;i<2;++i) {
        s.hit(i,s.npc,s.player,i?3u:0u);
        put(s.attacks+0x40*i+8,volume);put(s.attacks+0x40*i+0x18,row);
    }
    s.count(2);assert(b.begin(s.base,s.queue));
    const auto f=b.filter([](const Incoming&){assert(false);return true;});
    assert(f.total==2 && !f.removed && !f.incoming && !f.dodged && !f.marked);
    for(unsigned i=0;i<2;++i) {
        const auto h=read<HitEntry>(s.entry(i));
        assert(h.unknown==i && h.target==s.player && ref(h.attack)==s.npc && ref(h.attack,8)==volume);
    }
    b.end();
    // If actor and projectile disagree, preserve the complete event unchanged.
    put(s.attacks,s.small);put(s.attacks+0x40,s.small);
    assert(b.begin(s.base,s.queue));
    auto report=b.filter([](const Incoming&){assert(false);return true;});
    assert(report.total==2 && !report.removed && !report.incoming);
    b.end();
    // Foe projectiles can trigger ordinary evasion, but never a body clash.
    put(volume+0xb0,s.small);
    assert(b.begin(s.base,s.queue));
    report=b.filter([&](const Incoming& incoming){
        assert(incoming.source==s.small && incoming.bullet==volume && !incoming.eligible);
        return true;
    });
    assert(report.incoming==2 && report.removed==2 && report.dodged==2);
    b.end();
    std::puts("graded armor: 256 keys x 4 tiers, 16 status bits, forced events, ownership, ally projectile pass-through");
}

static void armorTest(){
    Scene s;BasicBattle<TestEngine> b;
    Event event{};
    const Address e=reinterpret_cast<Address>(&event),ctx=e+0x88;
    const auto row=s.attacks+0x500, volume=s.attacks+0x100;
    s.hit(0,s.small,s.player);s.count(1);
    put(s.attacks+8,volume);put(s.attacks+0x18,row);put(row+0xe,U16(20));put(row+0x12,U8(3));
    put(volume+0xb0,s.small);put(volume+0x90,row);
    put(e+8,s.small);put(e+0x10,s.player);put(e+0x28,row);put(e+0x58,volume);
    put(ctx,ref(s.small,0x168));put(ctx+8,s.unit);put(ctx+0x10,row);put(ctx+0x70,e);
    auto attempt=[&](float rate,bool active,float amount,int expected,bool applied,float factor=1.f){
        put(ctx+0x30,amount);put(ctx+0x34,factor);put(ctx+0x40,40.f);put(ctx+0x5c,3.f);put(ctx+0x68,0u);
        put(s.unit+0xbc,80.f);
        const int calls=resolvedImpacts;
        const auto r=b.impact(fakeImpact,ctx,active,rate);
        assert(resolvedImpacts==calls+1 && r.applied==applied);
        assert(read<float>(s.unit+0xbc)==80.f-expected);
        assert(read<float>(ctx+0x30)==amount && read<float>(ctx+0x34)==factor);
        assert(read<float>(ctx+0x40)==40.f && read<float>(ctx+0x5c)==3.f && uintAt(ctx,0x68)==17);
        if(applied) assert(r.hpBefore==80.f && r.hpAfter==80.f-expected &&
            eq(r.raw,amount*factor) && int(r.scaled)==expected);
    };
    assert(b.begin(s.base,s.queue));
    attempt(.3f,true,20,20,false);
    b.filter([&](const Incoming&){
        attempt(.3f,true,20,20,false);return false;
    });
    attempt(.3f,true,20,6,true);
    attempt(.3f,true,3,1,true);
    attempt(.3f,true,1,1,false);
    attempt(.3f,true,20,3,true,.5f);
    attempt(.3f,false,20,20,false);
    for(float f:{0.f,1.f,-1.f,.5f,std::numeric_limits<float>::quiet_NaN()})
        attempt(f,true,20,20,false);
    auto reject=[&](Address p,auto bad) {
        const auto original=read<decltype(bad)>(p);
        put(p,bad);attempt(.3f,true,20,20,false);put(p,original);
    };
    reject(e,1u);reject(e+0x10,s.npc);reject(e+8,s.boss);
    reject(e+0x28,s.row);reject(e+0x58,volume+8);reject(e+0x60,1u);
    reject(e+0x10e,U8(1));reject(e+0x111,U8(1));reject(e+0x12e,U8(1));
    reject(ctx,ref(s.boss,0x168));reject(ctx+0x70,e+8);reject(ctx+0x18,1u);
    reject(s.mission,U16(0x101));reject(row+0x12,U8(4));reject(row+0xe,U16(0));
    reject(s.entry(0)+0x34,4u);reject(s.health(s.small),0u);
    reject(s.attacks,s.boss);reject(s.attacks+0x18,s.row);reject(s.attacks+8,volume+8);
    reject(volume+0xb0,s.npc);reject(volume+0xb0,s.player);reject(volume+0x90,s.row);
    reject(s.state+0x30,2u);reject(s.menu+0x4b98,3u);
    b.end();
    attempt(.3f,true,20,20,false);
    assert(b.begin(s.base,s.queue));
    assert(b.filter([](const Incoming&){return true;}).removed==1);
    attempt(.3f,true,20,20,false);
    b.end();
    std::puts("armor: local 0.3 rate, 20->6, 3->1, status preserved; stale, foreign, consumed, scripted and inactive hits excluded");
}

static void partsTest(){
    Scene s;BasicBattle<TestEngine> b;
    const auto u=ref(s.boss,0x168),status=ref(u,0x90),table=ref(status,0x238);
    put(table+10,U16(100));
    nativeParts=TestEngine::fakePart;
    assert(b.begin(s.base,s.queue));
    const auto hit=b.nearest({555,5,0},5);
    assert(hit && !hit.weak && hit.actor==s.boss && hit.part==5 && hit.shape==1);
    const auto check=[&](float rate,bool delayed,bool scaled){
        put(table+10,U16(100));
        const auto r=delayed ? b.strike(hit.token,hit.joint,20,false,rate) : b.strike(hit,20,false,rate);
        assert(r.sent && r.damaged() && r.hpBefore-r.hpAfter==20 && r.partsApplied==scaled);
        assert(r.partBefore==100 && r.partAfter==100-(scaled ? int(20.f*rate) : 20));
    };
    for(bool delayed:{false,true}) {
        for(float rate:{.9f,1.f,1.5f,3.f,-1.f,1.3f,4.f,std::numeric_limits<float>::quiet_NaN()})
            check(rate,delayed,rate==.9f || rate==1.5f || rate==3.f);
        TestEngine::bypassPart=true;check(1.5f,delayed,false);TestEngine::bypassPart=false;
    }
    put(table+10,U16(0));
    const auto depleted=b.strike(hit,20,false,3.f);
    assert(!depleted.partsApplied && depleted.partBefore==0 && depleted.partAfter==0);
    assert(depleted.hpBefore-depleted.hpAfter==20);
    nativeParts=nullptr;
    b.end();
    Event event{};
    const Address ctx=reinterpret_cast<Address>(&event)+0x88,flags=ctx+0x70;
    put(table+10,U16(100));put(ctx,s.unit);put(ctx+8,u);put(ctx+0x10,s.row);put(ctx+0x18,1u);
    PartRequest request{s.unit,u,s.boss,s.row,status,table,ctx,1,1,5,1.5f};
    const auto eligible=[&](){return request.matches(ctx,u,s.boss,s.row,0,flags,1);};
    assert(eligible());
    assert(!request.matches(ctx,u,s.boss,s.row,1,flags,1));
    assert(!request.matches(ctx,u,s.boss,s.row,0,flags,0));
    assert(!request.matches(ctx,u,s.boss,s.row+1,0,flags,1));
    assert(!request.matches(ctx+8,u,s.boss,s.row,0,flags,1));
    put(flags+3,U8(1));assert(!eligible());put(flags+3,U8(0));
    put(ctx,s.small);assert(!eligible());put(ctx,s.unit);
    put(ctx+0x18,0u);assert(!eligible());put(ctx+0x18,1u);
    put(status+0x238,table+8);assert(!eligible());put(status+0x238,table);
    assert(eligible());request.applied=true;assert(!eligible());
    std::printf("parts: direct + delayed 20 MV, durability 18 / 20 / 30 / 60, HP 20; isolated event, table, shape, ownership\n");
}
struct FocusEngine : TestEngine {
    static bool eligible(Image,Address,Address,Address,Address,U32) noexcept {return true;}
};
static void woundTest(){
    Scene s;BasicBattle<FocusEngine> b;
    assert(b.begin(s.base,s.queue));
    const auto untrackedBoss=b.nearest({555,10,0},1);
    const auto minor=b.nearest({135,10,0},1);
    assert(untrackedBoss && untrackedBoss.actor==s.boss && !untrackedBoss.weak);
    assert(minor && minor.actor==s.small && minor.weak);
    b.end();
    const Address a=s.boss,u=ref(a,0x168),st=ref(u,0x90),d=s.phys;
    const Address table=a+0x5000,parts=ref(d,0x30),shapes=ref(d,0x28);
    const Address max=ref(st,0x230),now=ref(st,0x238);
    put(s.mgr+0x100,Address(0));put(u+0x128,0x51u);put(a+0x688,st+0x160);
    put(st+0x170,table);put(st+0x1b0,u);put(st+0x22c,12u);
    put(d+0x19,U8(33));put(d+0x1e,U8(12));put(a+0x6e0,U8(12));
    const auto map=[&](unsigned pool,unsigned i,unsigned flags,unsigned link){
        for(int j=0;j<3;++j)put(table+pool*3+j,U8(i));
        put(parts+i*42,U16(flags));put(parts+i*42+7,U8(pool));put(parts+i*42+8,U8(link));
        put(max+2*pool,U16(2592));put(now+2*pool,U16(0));
    };
    map(0,0,0x123,255);map(10,19,0x103,0);map(11,20,0x103,0);
    put(shapes+1,U8(0));put(shapes+0x16+1,U8(19));
    auto next=[&](){b.end();assert(b.begin(s.base,s.queue));};
    auto root=[&](){return b.nearest({520,0,0},1);};
    auto limb=[&](){return b.nearest({555,10,0},1);};
    next();assert(!root().weak && !limb().weak);
    put(st+0x221,U8(1));assert(!root().weak); // the batch that opened it cannot consume it
    next();assert(root().weak && root().bodyOpening && limb().weak && limb().bodyOpening);
    assert(limb().joint==((10u<<16)|1) && limb().focusJoint()==1 && root().focusJoint()==0);
    put(shapes+0x16+1,U8(20));assert(limb().part==11 && limb().weak && limb().focusJoint()==1);
    auto reject=[&](Address p,auto bad){
        auto good=read<decltype(bad)>(p);put(p,bad);assert(!limb().weak);put(p,good);
    };
    reject(u+0x128,0x50u);reject(u+0x16,U8(3));reject(a+0x688,Address(0));
    reject(st+0x1b0,Address(0));reject(st+0x221,U8(0));reject(now,U16(1));
    reject(now+22,U16(1));reject(max,U16(0));reject(max+22,U16(1700));
    reject(parts+20*42+8,U8(255));reject(parts+20*42,U16(0x03));
    put(parts+20*42,U16(0x43));assert(!limb().bodyOpening && !limb().weak);
    put(parts+20*42,U16(0x103));
    reject(table+11*3+2,U8(0));reject(d+0x1e,U8(11));reject(st+0x170,Address(0));
    const auto c=limb();
    assert(!b.consumeFocus(c,460));
    assert(b.locate(c.token,c.joint).joint==c.joint && b.locate(c.token,c.joint).point.x==555.f);
    assert(b.locate(c.token,11u<<16).joint==c.joint); // fallback, same part
    assert(!b.locate(0,c.joint) && !b.locate(c.token,15u<<16));
    assert(!b.locate(c.token,(11u<<16)|0xffffu));
    put(a+0x40,Vec3{530,0,0});assert(b.locate(c.token,c.joint).point.x==565.f);
    put(a+0x40,Vec3{520,0,0});
    int seen=0;
    b.sweep({{0,0,-600},{0,0,600},{700,0,-600},{700,0,600},2},[&](const Contact& hit){
        ++seen;assert(hit.bodyOpening && hit.weak && hit.focusJoint()<=1);
        auto copy=hit;assert(!b.consumeFocus(copy,460) && !b.consumeFocus(hit,200));
        assert(b.consumeFocus(hit,460));assert(!b.consumeFocus(hit,460));
    },true);
    assert(seen==1 && !root().weak && !limb().weak);
    next();assert(!root().weak);
    b.end();put(s.menu+0x4b98,1);assert(!b.begin(s.base,s.queue));put(s.menu+0x4b98,13);
    next();assert(!root().weak);
    put(st+0x221,U8(0));next();put(st+0x221,U8(1));next();assert(!root().weak);
    put(st+0x221,U8(0));put(now,U16(2592));next();assert(!root().weak && !limb().weak);
    put(st+0x221,U8(1));put(now,U16(0));next();assert(root().weak && limb().weak);
    b.nearby({555,10,0},1,[&](const Contact& hit){assert(b.consumeFocus(hit,467));});
    assert(!limb().weak);put(a+0x160,48u);next();assert(limb().weak && limb().token!=c.token);
    assert(!b.locate(c.token,c.joint));
    const auto alive=limb();b.end();assert(!b.locate(alive.token,alive.joint));
    assert(uintAt(st,0x228)==420 && wordAt(now,0)==0 && wordAt(now,22)==0);
    std::puts("wounds: one mark for pools 0/10/11, same-batch deny, stale alias/owner veto, menu, rearm and generation");
    // F46947: a leg hit changes pool 7 from 25 to 0. The native transition
    // selects descriptor 14 and resets durability, preserving shape list 13.
    map(7,13,0x43,255);put(max+14,U16(756));put(now+14,U16(25));
    put(parts+14*42,U16(0x386));put(parts+14*42+7,U8(7));put(parts+14*42+8,U8(255));
    put(shapes+0x16+1,U8(13));put(now,U16(1311));put(st+0x221,U8(0));next();
    assert(!limb().weak && !root().weak);
    for(U16 hp:{U16(756),U16(378),U16(25),U16(1)}){
        put(now+14,hp);next();
        auto hit=limb();
        assert(hit.partHp==hp&&!hit.weak&&!hit.severed&&!hit.bodyOpening);
    }
    std::puts("attached pool 7: full, half, 25/756 and 1/756 are ordinary physical hits");
    put(now+14,U16(0));assert(!limb().weak);
    // The raw break flag remains set at zero durability. If this boss
    // lacks owner, links, mapped pool or base, it still accepts ordinary
    // physical contact but must never grant an untracked focus credit.
    const auto veto=[&](Address p,auto bad){
        const auto good=read<decltype(bad)>(p);
        put(p,bad);next();
        const auto hit=limb();
        assert(hit && hit.part==7 && hit.partHp==0 && hit.maxPartHp==756);
        assert(!hit.weak && !hit.severed && !hit.bodyOpening);
        put(p,good);next();assert(!limb().weak);
    };
    veto(st+0x1b0,Address(0));veto(st+0x170,Address(0));
    veto(a+0x6e0,U8(7));veto(table+7*3,U8(255));veto(u+0x128,0x50u);
    std::puts("boss focus: no raw zero-HP credit on missing owner, link, slot, base or guard");
    put(table+7*3+2,U8(14));put(now+14,U16(756));put(now,U16(1220));put(st+0x221,U8(1));
    assert(!limb().weak);next();
    assert(!root().weak && limb().weak && limb().severed && !limb().bodyOpening);
    // The leading crossing is armored shape 0. A later contact in the
    // same capsule is the actual exposed leg, shape 1 / pool 7.
    const Sweep crossing{{0,0,-600},{0,0,600},{700,0,-600},{700,0,600},2};
    U32 order[2]{};int n=0;
    const auto collect=[&](const Contact& h){assert(n<2);order[n++]=h.part;};
    b.sweep(crossing,collect,true);
    assert(n==2 && order[0]==0 && order[1]==7);n=0;
    b.sweep(crossing,collect,false,true);assert(n==1 && order[0]==0);n=0;
    b.sweep(crossing,collect,true,true);assert(n==1 && order[0]==7);n=0;
    b.sweep({{520,0,0},{520,0,0},{520,0,0},{520,0,0},1},collect,true,true);
    assert(n==1 && order[0]==0);
    std::puts("focus preference: default armor first, same-capsule leg first, missed leg never selected");
    // Second thrust volume must intersect this exact hit shape independently.
    const auto picked=limb();
    const auto again=b.sweptJoint(picked.token,picked.joint,crossing);
    assert(again && again.token==picked.token && again.joint==picked.joint &&
           again.part==7 && again.weak && again.actor==s.boss);
    const Sweep nearPlate{{520,0,0},{520,0,0},{520,0,0},{520,0,0},1};
    assert(b.sweptJoint(picked.token,root().joint,nearPlate));
    assert(!b.sweptJoint(picked.token,picked.joint,nearPlate));
    assert(!b.sweptJoint(0,picked.joint,crossing));
    assert(!b.sweptJoint(minor.token,picked.joint,crossing));
    assert(!b.sweptJoint(picked.token,0xffffffffu,crossing));
    assert(!b.consumeFocus(again,460) && !b.consumeFocus(again,465));
    b.end();
    assert(!b.sweptJoint(picked.token,picked.joint,crossing));
    assert(b.begin(s.base,s.queue));
    std::puts("focus 100: exact token and joint required, missed plate, stale and closed sweep rejected");
    assert(limb().focusJoint()==((7u<<16)|1));
    put(st+0x221,U8(0));put(now+14,U16(634));put(a+0x6e0,U8(10));next();
    assert(limb().weak && !root().weak);
    reject(parts+14*42+7,U8(6));reject(parts+14*42,U16(0x106));
    reject(parts+14*42,U16(0x382));reject(now+14,U16(757));
    reject(table+7*3+2,U8(255));reject(st+0x238,Address(0));
    b.nearby({555,10,0},1,[&](const Contact& hit){
        assert(b.consumeFocus(hit,465) && !b.consumeFocus(hit,466));
    });
    next();assert(limb().severed && !limb().weak);
    put(st+0x221,U8(1));put(now,U16(0));next();assert(root().weak && !limb().weak);
    put(table+7*3+2,U8(13));put(now+14,U16(0));next();
    put(table+7*3+2,U8(14));put(now+14,U16(756));next();assert(!limb().weak);
    put(table+7*3+2,U8(13));next();put(table+7*3+2,U8(14));next();
    assert(root().weak && limb().weak);
    seen=0;
    b.sweep({{0,0,-600},{0,0,600},{700,0,-600},{700,0,600},2},[&](const Contact& hit){
        ++seen;
        assert((hit.bodyOpening!=hit.severed) && hit.weak && b.consumeFocus(hit,473));
    },true);
    assert(seen==2 && !root().weak && !limb().weak);
    assert(wordAt(now,14)==756 && wordAt(now,0)==0 && uintAt(st,0x228)==420);
    std::puts("sever: independent leg, 25->0->756, replacement descriptor, exposure end, no repeated credit");
}
static void interactionTest(){
    Scene s;
    const Image game=identify(s.base);
    const Address p=s.player,status=p+0x5d0,table=s.base+0xe0000;
    const Address objects=s.base+0x100000,desc=s.base+0x110000;
    const auto row=[&](unsigned a){return table+0x1000+0x90*a;};
    const auto map=[&](unsigned a,unsigned motion,U32 flags){
        const Address r=row(a);
        put(table+0x18+a*8,r);put(r,U16(motion));put(r+0x14,flags);
    };
    map(0,0,0xfb80b670u);map(220,480,0xf460b6f6u);
    map(1,1,0xf800b670u);map(7,6,0x1f678u);
    map(30,40,0);map(31,41,0);map(217,445,0);map(218,446,0);
    put(status,game.at(s.t.CActActionStatus));put(status+8,p);
    put(status+0x10,table);put(status+0x40,0xffff);
    put(game.at(0x798ae8),objects);put(s.unit+0x16,U8(6));
    const auto select=[&](unsigned slot,unsigned kind){
        const Address entry=objects+6*0x400+slot*0x40;
        put(p+0xeb8,slot);put(entry+1,U8(kind));put(entry+2,U8(1));
        put(entry+0x20,desc);put(desc,U8(0));put(desc+2,U8(1));
        return entry;
    };
    const auto action=[&](unsigned a){put(status+0x3c,a);put(p+0xd0,unsigned(wordAt(row(a),0)));};
    const auto goal=[&](){return interactionAction(game,p);};
    for(unsigned k=0;k<2;++k){
        for(unsigned i=0;i<16;++i){
            select(i,k);action(0);assert(goal()==int(30+k));
            action(220);assert(goal()==int(217+k));
            action(1);assert(!nativeInteraction(game,p));
            action(7);assert(!nativeInteraction(game,p));
        }
    }
    action(220);const Address e=select(15,1);
    const auto reject=[&](Address at,auto bad){
        const auto good=read<decltype(bad)>(at);put(at,bad);
        assert(!nativeInteraction(game,p));put(at,good);assert(goal()==218);
    };
    reject(p+0xeb8,16u);reject(p+0xeb8,~0u);reject(s.unit+0x16,U8(7));
    reject(s.unit+0x54,0x1081u);reject(s.unit+0x28c8,0x2u);reject(s.unit+8,0x38u);
    reject(s.unit+8,0x3bu);reject(s.unit+0xbc,0.f);reject(status+8,Address(0));
    reject(p+0xd0,0);reject(status+0x40,7);reject(status+0x3c,500);
    reject(status+0x10,Address(0));reject(row(218),U16(445));
    reject(s.mission,U16(0x101));reject(s.menu+0x4b98,0);
    reject(game.at(0x798ae8),Address(0));reject(e+0x20,Address(0));reject(e+1,U8(2));
    reject(e+2,U8(0));reject(desc+2,U8(0));
    for(unsigned type=0;type<8;++type){
        put(desc,U8(type));put(desc+0x42,U16(0));
        assert(nativeInteraction(game,p)==(type!=2 && type!=3 && type!=5));
        put(desc+0x42,U16(0x200));assert(goal()==218);
    }
    assert(!nativeInteraction(game,s.npc) && !nativeInteraction({},p));
    std::puts("interaction: 16 slots x 2 commands x 2 stances, type/uses, local party and action vetoes");
}
int main(int argc,char** argv){
    zanshinTest();woundTest();
    interactionTest();
    partsTest();TestEngine::strikeCalls=0;gradedArmorTest();armorTest();TestEngine::markCalls=0;
    blendTest();releaseTest();stanceTest();rollTest();
    geometry(argc==2 && !std::strcmp(argv[1],"--stress"));damageScaleTest();gateTest();clashTest();playerTest();identity();queueTest();hitTest();lifecycleTest();trainingTest();stopTest();
    std::printf("PASS: linear MV, solo/party gates, clash, player states, scene and local identity, queue ordering, incoming, sweep, strike, delayed, death, reuse; Battle %zu bytes\n",sizeof(Battle));
}
