// Read-only tests against the user's optional KiwamiLS data.
// Only the primary set is loaded into the lookup, just as at game startup.
#include "src/longsword.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace fs=std::filesystem;
namespace ls=kh::ls;
template<size_t N> struct Block {
    alignas(uintptr_t) unsigned char bytes[N]{};
    template<typename T> void put(size_t i,T value) {
        assert(i+sizeof(T)<=N);
        std::memcpy(bytes+i,&value,sizeof(T));
    }
    uintptr_t addr() const {return reinterpret_cast<uintptr_t>(bytes);}
};

static int motionValue(int id) {
    switch(id) {
        case 213:return 38;
        case 292:return 46;
        case 344:return 16;
        case 393:return 48;
        case 350:return 18;
        case 351:return 13;
        default:return 0;
    }
}

static void check(const fs::path& folder) {
    Block<0xe0> actor;
    Block<0xc0> model;
    Block<0x50> active,base;
    actor.put(0xa0,model.addr());
    actor.put(0xd8,base.addr());
    model.put(0x98,active.addr());
    model.put(0xb8,static_cast<unsigned char>(2));
    active.put(0x18,60.f);
    unsigned passed=0;
    for(const auto& clip:ls::clips) {
        const auto path=folder/(std::to_wstring(clip.id)+L".g2a");
        std::ifstream input(path,std::ios::binary);
        unsigned h[7]{};
        assert(input.read(reinterpret_cast<char*>(h),sizeof h));
        size_t start=28u+4u*(h[4]>>20)+h[5];
        assert(start<=h[2] && h[2]<8u*1024u*1024u && h[2]==fs::file_size(path));
        std::vector<unsigned char> data(h[2]-start);
        assert(data.size()>=sizeof(clip.prefix));
        assert(!clip.fork() || data.size()>=ls::Clip::branchOffset+sizeof(clip.branch));
        input.seekg(static_cast<std::streamoff>(start));
        assert(input.read(reinterpret_cast<char*>(data.data()),static_cast<std::streamsize>(data.size())));
        active.put(0x1c,h[4]&0xfffffu);
        active.put(0x20,h[4]>>20);
        active.put(0x40,data.data());
        int id=-1;
        const wchar_t* name=ls::match(actor.addr(),id);
        if(name)name=ls::variant(id,motionValue(static_cast<int>(clip.id)),name);
        if(!name || id!=static_cast<int>(clip.id) || std::wstring_view(name)!=clip.label) {
            std::cerr<<"Unexpected label on clip "<<clip.id<<", got "<<id<<"\n";
            std::exit(1);
        }
        if(clip.id==295){
            for(int budget:{5,11,16,23,24,25,37}){
                int observed=-1;
                auto raw=ls::match(actor.addr(),observed);
                assert(raw && observed==295);
                const auto label=ls::variant(observed,budget,raw);
                assert(observed==(budget==25?237:295));
                assert(std::wstring_view(label)==(budget==25?L"气刃兜割·落地":L"练气解放无双斩"));
            }
        }
        ++passed;
    }
    std::cout<<passed<<" native clip names matched.\n";
}
int wmain(int argc,wchar_t** argv) {
    if(argc!=2)return 2;
    fs::path root(argv[1]);
    const auto primary=root/L"inplace",standard=root/L"standard"/L"inplace";
    assert(ls::loadCache(primary.c_str())==_countof(ls::clips));
    check(primary);
    if(fs::exists(standard))check(standard);
    assert(ls::loadCache(nullptr)==0);
    int id=-1;
    assert(ls::match(0,id)==nullptr);
    return 0;
}
