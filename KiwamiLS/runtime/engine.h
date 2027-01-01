#pragma once
#include "bridge.h"
#include "hostcombat/types.hpp"
#include "hostcombat/gates.hpp"
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <array>
#include <vector>
#include <string>

namespace engine {
using namespace tkls::host;
inline KlsBridge* api=nullptr;
inline Image game{};
inline std::wstring dir;
inline bool simplified=false;
inline bool fromChineseLauncher(const wchar_t* bin){
    wchar_t cwd[32768]{},here[32768]{},target[32768]{};
    auto n=GetCurrentDirectoryW(DWORD(std::size(cwd)),cwd);
    if(!n||n>=std::size(cwd))return false;
    // R26 starts a private executable while the original Simplified Chinese
    // launcher keeps its own asset directory. Recognize that exact suffix
    // only after the R26 module has been verified. No path from the environment.
    if(game.renderR26){
        const std::wstring suffix=L"\\KiwamiZH\\assets";
        const size_t len=wcslen(cwd);
        if(len>suffix.size()&&!_wcsicmp(cwd+len-suffix.size(),suffix.c_str()))return true;
    }
    const auto expected=std::wstring(bin)+L"KiwamiZH\\assets";
    auto a=GetLongPathNameW(cwd,here,DWORD(std::size(here)));
    auto b=GetLongPathNameW(expected.c_str(),target,DWORD(std::size(target)));
    return a&&a<std::size(here)&&b&&b<std::size(target)&&!_wcsicmp(here,target);
}
inline void initDir(){
    wchar_t buf[MAX_PATH]={}; GetModuleFileNameW(nullptr,buf,MAX_PATH);
    auto s=wcsrchr(buf,L'\\');if(s)s[1]=0;
    simplified=fromChineseLauncher(buf);
    dir=std::wstring(buf)+L"KiwamiLS\\";
#ifdef KLS_QA
    FILE* file=nullptr;
    if(!_wfopen_s(&file,(std::wstring(buf)+L"qa-root.txt").c_str(),L"rb")){
        char path[1024]={};fgets(path,sizeof(path),file);fclose(file);
        path[strcspn(path,"\r\n")]=0;
        if(*path&&MultiByteToWideChar(CP_UTF8,0,path,-1,buf,MAX_PATH))dir=std::wstring(buf)+L"\\";
    }
#endif
}
template<class T> inline T& field(Address p,int off){return *reinterpret_cast<T*>(p+off);}
inline bool changeAddress(Address slot,Address expected,Address value){
    DWORD old;
    if(!slot||!expected||!value||read<Address>(slot)!=expected)return false;
    if(!VirtualProtect((void*)slot,8,PAGE_READWRITE,&old))return false;
    auto prev=InterlockedCompareExchangePointer((void*volatile*)slot,(void*)value,(void*)expected);
    VirtualProtect((void*)slot,8,old,&old);
    return prev==(void*)expected;
}
struct VSlot{
    Address addr=0,was=0,to=0;
    bool hook(unsigned index,Address fn,unsigned expect){
        addr=game.at(game.type->CActUnitPlayerTachi)+8*index;
        was=game.at(expect);to=fn;
        if(changeAddress(addr,was,to))return true;
        api->log("slot %u mismatch (%p != %p)",index,ref(addr),was);addr=0;return false;
    }
    void stop(){if(addr)changeAddress(addr,to,was);addr=0;}
    template<class F> F orig(){return (F)was;}
};
inline Address battleScene(){return ref(game.base+0x847380+0x58);}
inline bool inBattle(){return game.matches(ref(battleScene()),game.type->CBattleMain);}
inline Address localPlayer(){
    if(!inBattle())return 0;
    auto a=ref(game.base+0x798b18);
    if(!a)return 0;
    for(unsigned i=0;i<4;++i){
        auto u=a+16+i*0x2a20;
        if(!(read<BYTE>(u+0x54)&1)||!(read<BYTE>(u+0x28c8)&1))continue;
        auto p=ref(ref(u,0x90),0xe0);
        if(!p||!game.tachi(ref(p))||ref(p,0x168)!=u||read<int>(p+0x178)!=1)continue;
        if(!game.matches(ref(p,0x1980),game.type->CActTachiAction)||ref(p,0x1988)!=p)continue;
        return soloBattle(game,p,true)?p:0;
    }
    return 0;
}
inline int motionId(Address p){return read<int>(p+0xd0);}
inline float motionTime(Address p){return read<float>(p+0xe0);}
struct alignas(16) Matrix{float m[16];};
inline Matrix bone(Address actor,int n){
    Matrix out{};
    if(actor&&ref(actor,0xa0))((void(*)(Address,Matrix*,int))game.at(0x3d9b0))(actor,&out,n);
    return out;
}
inline bool hasSwordAttachment(Address p){
    for(unsigned i=1;i<4;i++){
        auto a=ref(p,0x690+i*8);
        if(!a||!game.matches(ref(a),game.type->CActWeapon)||ref(a,0x168)!=p)continue;
        auto o=ref(a,0xa0),parts=ref(o,0x30);
        if(o&&game.matches(ref(parts),0x692878)&&ref(parts,0x98)==o&&ref(o,0x58)==ref(p,0xa0)&&
           read<int>(parts+0x6c)==22)return true;
    }
    return false;
}
inline void visibleSword(Address p,unsigned bits,bool helper=true){
    for(unsigned i=0;i<4;i++){
        auto a=ref(p,0x690+i*8);
        if(!a||!game.matches(ref(a),game.type->CActWeapon)||ref(a,0x168)!=p)continue;
        auto o=ref(a,0xa0);
        if(o){
            auto parts=ref(o,0x30);
            if(i&&game.matches(ref(parts),0x692878)&&ref(parts,0x98)==o&&ref(o,0x58)==ref(p,0xa0)){
                auto& joint=field<int>(parts,0x6c);
                if(joint==2||joint==22)joint=helper?22:2;
            }
            auto& flags=field<unsigned>(o,0x78);
            flags=(flags&~4u)|((bits&(1u<<i))?0:4u);
        }
    }
}
struct Motion {
    struct Obj {
        Address vtable,rc,allocator;
        float fps;
        uint32_t samples,bones,unk[3];
        void *desc,*times,*data;
    };
    static_assert(sizeof(Obj)==0x48);
    alignas(16) Obj obj{};
    std::vector<unsigned char> storage;
    bool load(int id,bool inplace=true,bool neutralYaw=false,bool standard=false){
        std::wstring path=dir+L"motion\\cache\\"+(standard?L"standard\\":L"")+(neutralYaw?L"facing\\":inplace?L"inplace\\":L"")+std::to_wstring(id)+L".g2a";
        FILE* f=nullptr;
        if(_wfopen_s(&f,path.c_str(),L"rb"))return false;
        fseek(f,0,SEEK_END);long sz=ftell(f);rewind(f);
        if(sz<300||sz>8*1024*1024){fclose(f);return false;}
        storage.resize(size_t(sz)+64);
        auto data=storage.data();bool ok=fread(data,sz,1,f)==1;fclose(f);
        uint32_t h[7];memcpy(h,data,sizeof h);
        unsigned count=h[4]>>20, samples=h[4]&0xfffff;
        size_t offset=28+4*count;size_t keys=offset+size_t(h[5]);
        if(!ok||memcmp(data,"_A2G0300",8)||sz!=long(h[2])||h[3]!=0x42700000u||samples<1||samples>20000||count>66||count==0||h[6]>0x40000||keys+size_t(h[6])*32!=sz)return false;
        for(unsigned i=0;i<count;i++){
            uint32_t tag;memcpy(&tag,data+28+i*4,4);
            if(((tag>>4)&1023)>=66||(tag&15)>3)return false;
            size_t k=offset+4*(tag>>16);
            for(unsigned j=0;j<(tag&15);++j){
                uint16_t channel,n;uint32_t start;
                if(k+8>keys)return false;
                memcpy(&channel,data+k,2);memcpy(&n,data+k+2,2);memcpy(&start,data+k+4,4);
                if(channel>2||n<1||n>samples+1||size_t(start)+n>h[6])return false;
                k+=8+((n+1u)&~1u)*2;
                if(k>keys)return false;
            }
        }
        // The compressed coefficient stream is read with aligned SIMD loads.
        auto align=[](BYTE* x){return (BYTE*)(((uintptr_t)x+15)&~uintptr_t(15));};
        BYTE* desc=align(data+28);
        BYTE* times=desc+4*count;
        BYTE* values=align(times+h[5]);
        memmove(values,data+keys,sz-keys);
        memmove(desc,data+28,keys-28);
        obj.fps=60;obj.samples=samples;obj.bones=count;obj.desc=desc;obj.times=times;obj.data=values;
        return true;
    }
    bool bind(Address p,int frame,int prev){
        auto o=ref(p,0xa0),source=ref(p,0xd8);
        if(!obj.desc||!o||!source||!game.matches(ref(source),0x6443b8)||!game.matches(ref(o,0x90),game.type->CMotionBlender))return false;
        obj.vtable=ref(source);obj.rc=1;obj.allocator=ref(source,16);
        field<Address>(o,0x98)=(Address)&obj;
        field<float>(o,0xa0)=std::clamp(prev,0,int(obj.samples)-1)/60.f;
        field<float>(o,0xa4)=std::clamp(frame,0,int(obj.samples)-1)/60.f;
        for(int off:{0xa8,0xac,0xb0})field<float>(o,off)=0;
        field<BYTE>(o,0xb8)=2;
        field<unsigned>(o,0x78)&=~1u;
        return true;
    }
    void unbind(Address p){
        auto o=ref(p,0xa0);
        if(o&&ref(o,0x98)==(Address)&obj){
            field<Address>(o,0x98)=ref(p,0xd8);
            field<float>(o,0xa0)=field<float>(o,0xa4)=motionTime(p)/60.f;
            for(int off:{0xa8,0xac,0xb0})field<float>(o,off)=0;
            field<unsigned>(o,0x78)&=~1u;
        }
    }
};
} // namespace engine
