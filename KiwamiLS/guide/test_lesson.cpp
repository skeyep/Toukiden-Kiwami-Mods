#include <cassert>
#include <cstring>
#include <vector>
#include "pages.hpp"
int main(){
    using namespace ki_guide;
    using namespace tkls::host;
    static_assert(actionSlot(0,42,200)==0 && actionSlot(0,42,209)==1);
    static_assert(actionSlot(1,42,195)==0 && actionSlot(1,42,211)==1);
    static_assert(actionSlot(2,8,221)==1 && actionSlot(3,9,208)==0 && actionSlot(3,9,230)<0 && actionSlot(4,10,252)==1);
    static_assert(actionSlot(0,42,285)==0&&actionSlot(0,42,286)==0&&actionSlot(0,42,287)==0);
    static_assert(actionSlot(1,42,288)==0&&actionSlot(0,42,288)<0&&actionSlot(2,8,286)<0);
    Practice drill;
    for(int clip:{226,290,252}){
        assert(!drill.observe(clip,clip,false,true,1));
        assert(!drill.observe(clip,clip,true,false,2));
        assert(drill.observe(clip,clip,true,true,3));
        assert(!drill.observe(clip,clip,true,true,4));
    }
    assert(drill.iai&&drill.foresight);
    for (int i=-1;i<10;++i) {
        for(int row=-1;row<82;++row) {
            for(int clip=0;clip<500;++clip) {
                auto slot=actionSlot(i,row,clip);
                if(slot<0) continue;
                assert(slot<4 && unsigned(i)<5 && tachi(row));
                assert(prompt[i]==row && rules[i][slot]>0);
            }
        }
    }
#ifdef _MSC_VER
    std::vector<std::uint8_t> bytes(0x920000);
    auto base=reinterpret_cast<Address>(bytes.data());
    auto set=[](Address at, auto v) { std::memcpy(reinterpret_cast<void*>(at),&v,sizeof(v)); };
    Image g{base,&supported_types[0]};
    auto spr=base+0x10000;
    set(base+managerRva,spr);set(spr,base+spriteType);set(spr+0xBAB0,spr);
    set(spr+0xBF24,3);set(spr+0xBF4C,42);
    assert(currentRow(g,spr)==42);
    assert(!suppress(g,spr,false));
    assert(suppress(g,spr,true));
    for (int i=0;i<540;++i)assert(read<unsigned char>(spr+i*stride+8)==0x80);
    assert(read<unsigned char>(spr+540*stride+8)==0);
    set(spr+0xBF4C,43);assert(!suppress(g,spr,true));
    assert(trainingStep(g)<0);
    auto mgr=base+0x30000,checker=base+0x31000,table=base+0x32000;
    set(base+0x798A30,mgr);set(mgr+0xE0,checker);set(checker+8,table);
    for(unsigned i=0;i<5;++i){
        for(unsigned j=0;j<4;++j){
            int action=rules[i][j];
            set(table+24*i+4*j,action<0?0xFFFFu:0x10000u|unsigned(action));
        }
        set(table+24*i+16,1u);
    }
    for(int i=0;i<5;++i){set(checker+0x10,i);assert(trainingStep(g)==i);}

    Pages pages;
    set(base+textureRva,std::uint64_t(0xC74850EC83485740ULL));
    assert(supportsPages(g));
    auto source=base+0x100000;
    set(base+0x798B30,source);
    set(source,std::uint64_t(0x3030363047315447ULL));
    set(source+8,pixelBytes+textureHeader);set(source+36,0x00AB5B10u);
    set(base+0x746FF0,15);
    assert(pages.select(g,source,pageBytes)==source);
    set(base+titleTableRva,base+0x45000);
    set(base+bannerTableRva,base+0x50000);
    for (auto& c:pages.captions) {
        auto node=ref(base+c.table);
        set(node,0x1144cu);set(node+4,0x40078u);set(node+8,0x4000u);set(node+12,20u);
        unsigned offset=480+c.key*0x80u;
        set(node+20+c.key*4,offset);
        assert(strlen(c.from)==strlen(c.to));
        std::memcpy(reinterpret_cast<char*>(node+20+offset),c.from,strlen(c.from)+1);
    }
    pages.refreshTitles(g);
    for(unsigned i=0;i<7;++i)assert(bool(pages.captions[i].current)==(i>=5));
    for(auto& tex:pages.texture) tex.resize(pageBytes);
    pages.refreshTitles(g);
    for(auto& c:pages.captions) assert(c.current && !std::strcmp(reinterpret_cast<char*>(c.current),c.to));
    for (unsigned i=12;i<=22;++i){
        set(base+0x746FF0,i);
        auto out=pages.select(g,source,pageBytes);
        if (15<=i && i<=19) {
            assert(out==reinterpret_cast<Address>(pages.texture[i-15].data()));
            assert(!std::memcmp(reinterpret_cast<void*>(source),reinterpret_cast<void*>(out),textureHeader));
        } else assert(out==source);
        assert(pages.select(g,source,pageBytes-1)==source);
        assert(pages.select(g,source+4,pageBytes)==source+4);
    }
    auto edited=pages.captions[0].current;
    auto other=pages.captions[1].current;
    set(edited,std::uint8_t('?'));
    pages.restoreTitles(g);
    assert(read<char>(edited)=='?');
    assert(!std::strcmp(reinterpret_cast<char*>(other),pages.captions[1].from));
    for(auto& c:pages.captions) assert(!c.current);
    set(table+12,0u);assert(trainingStep(g)<0);
    assert(lessonHit(g,0,200)==0);
    g.type=&supported_types[1];assert(currentRow(g,spr)<0 && !suppress(g,spr,true));
#endif
}
