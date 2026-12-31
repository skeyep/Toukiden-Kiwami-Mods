#pragma once
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <cmath>

namespace kh::ls {
// The optional sword mod submits many distinct moves through ONE native row.
// Its currently bound clip can be recognised by its length and coefficient prefix.
// Never call into its DLL, read its log, change its buffers or touch its hooks.
struct Clip {
    unsigned id;
    const wchar_t* label;
    unsigned frames = 0, bones = 0;
    unsigned char prefix[768]{};
    // 341 and 349 have identical prefixes. Their first differing record also
    // changes with grip length. This later record stays fixed for each move.
    static constexpr unsigned branchOffset=28896;
    unsigned char branch[32]{};
    bool fork() const noexcept {return id==341u || id==349u;}
    bool matches(const unsigned char* data) const noexcept {
        return !std::memcmp(data,prefix,sizeof(prefix)) &&
            (!fork() || !std::memcmp(data+branchOffset,branch,sizeof(branch)));
    }
};
inline Clip clips[] = {
    {195,L"逆袈裟斩"},{196,L"气刃分断斩"},{200,L"踏步斩"},{201,L"直斩"},{202,L"袈裟斩"},
    {205,L"左移气刃斩Ⅱ"},{206,L"右移气刃斩Ⅱ"},{207,L"后退气刃斩Ⅱ"},{208,L"气刃斩Ⅰ"},
    {209,L"突刺"},{210,L"气刃斩Ⅱ"},{211,L"上挑斩"},{212,L"气刃斩Ⅲ"},
    {213,L"气刃大回旋斩"},{214,L"气刃踏步斩"},{216,L"前进气刃二连斩"},
    {220,L"右移斩"},{221,L"左移斩"},{222,L"前进气刃斩Ⅰ"},{223,L"左移气刃斩Ⅰ"},
    {224,L"右移气刃斩Ⅰ"},{225,L"后退气刃斩Ⅰ"},{226,L"见切斩"},{230,L"气刃突刺"},
    {232,L"登龙起跳"},{233,L"登龙腾空"},{234,L"登龙腾空"},{235,L"气刃兜割"},
    {236,L"气刃兜割"},{237,L"气刃兜割·落地"},{251,L"居合拔刀斩"},{252,L"居合拔刀气刃斩"},
    {285,L"赤刃斩Ⅰ"},{286,L"前进赤刃斩Ⅰ"},{287,L"后退赤刃斩Ⅰ"},{288,L"赤刃斩Ⅱ"},
    {289,L"赤刃斩Ⅲ"},{290,L"见切斩·旋"},{292,L"红刃大回旋斩"},
    {293,L"赤刃旋转斩"},{294,L"后退赤刃旋转斩"},{295,L"练气解放无双斩"},
    {317,L"前进气刃二连斩"},{340,L"跳跃斩"},{341,L"跳跃斩"},{342,L"跳跃气刃斩"},
    {343,L"跳跃气刃斩"},{344,L"跳跃气刃斩"},{345,L"跳跃气刃二连斩"},{346,L"跳跃气刃二连斩"},
    {347,L"跳跃气刃二连斩"},{348,L"跳跃气刃三连斩"},{349,L"跳跃气刃三连斩"},{350,L"跳跃斩"},
    {351,L"跳跃气刃三连斩"},{390,L"滑行上挑斩"},{391,L"滑行气刃斩"},{392,L"滑行气刃斩"},
    {393,L"滑行气刃斩"},{460,L"集中突刺·无尽"},{461,L"左移集中突刺"},{462,L"右移集中突刺"},
    {465,L"集中追击"},{466,L"伤口破坏"},{467,L"集中追击·前"},{468,L"集中追击·左"},
    {469,L"集中追击·右"},{473,L"集中追击·后"}
};
inline unsigned loaded{};
inline unsigned loadCache(const wchar_t* cache) noexcept {
    loaded=0;
    for(auto& c:clips)c.frames=c.bones=0;
    wchar_t file[MAX_PATH+80]{};
    if(!cache || wcslen(cache)+16>=_countof(file) ||
       GetFileAttributesW(cache)==INVALID_FILE_ATTRIBUTES) return 0;
    for(auto& c:clips) {
        swprintf_s(file,L"%s\\%u.g2a",cache,c.id);
        FILE* stream=nullptr;
        if(_wfopen_s(&stream,file,L"rb")) continue;
        unsigned h[7]{};
        if(fread(h,sizeof(h),1,stream)==1 && !memcmp(h,"_A2G0300",8) &&
           h[2]<8u*1024*1024 && h[3]==0x42700000u && (h[4]>>20)<=66 &&
           (h[4]&0xfffffu)<=20000 && h[5]<0x40000 && h[6]>=24) {
            const unsigned start=28+4*(h[4]>>20)+h[5];
            if(uint64_t(start)+uint64_t(h[6])*32==h[2] && !fseek(stream,long(start),SEEK_SET) &&
               fread(c.prefix,sizeof(c.prefix),1,stream)==1 &&
               (!c.fork() || (start+Clip::branchOffset+sizeof(c.branch)<=h[2] &&
                   !fseek(stream,long(start+Clip::branchOffset),SEEK_SET) &&
                   fread(c.branch,sizeof(c.branch),1,stream)==1))){
                c.frames=h[4]&0xfffffu;
                c.bones=h[4]>>20;
                ++loaded;
            }
        }
        fclose(stream);
    }
    return loaded;
}
inline unsigned load(HMODULE self) noexcept {
    wchar_t root[MAX_PATH+1]{},cache[MAX_PATH+80]{};
    DWORD n=GetModuleFileNameW(self,root,MAX_PATH);
    wchar_t* cut=n && n<MAX_PATH?wcsrchr(root,L'\\'):nullptr;
    if(!cut) return loadCache(nullptr);
    *cut=0;
    swprintf_s(cache,L"%s\\KiwamiLS\\motion\\cache\\inplace",root);
    return loadCache(cache);
}
// KiwamiLS uses the stock sword row and passes mv/basePower in its game
// event. Use this only as a label discriminator. It is never a damage value.
inline int motionValue(float ratio,unsigned basePower) noexcept {
    float value=ratio*float(basePower);
    if(!(value>0.f && value<=65535.f))return 0;
    int rounded=int(value+.5f);
    return std::fabs(value-float(rounded))<.01f?rounded:0;
}
inline int distinguish(int id,int mv) noexcept {
    switch(id){
        case 295:
            // In KiwamiLS 0.9.0, only the red helm can enter release.
            // Its remaining pulses use round(23 * 1.10) = 25. Release itself
            // uses 5, 10, 15, 22 or 35 before scaling, never 25 after it.
            if(mv==25)return 237;
            break;
        // These three pairs have byte-identical motion files, but the
        // integer strike budgets differ after aura scaling.
        case 213: case 292:
            // Red round slash is entered at red gauge (42 * 1.10).
            if(mv==46)return 292;
            if(mv==38||mv==40||mv==41||mv==42||mv==19||mv==20)return 213;
            break;
        case 344: case 393:
            if((mv>=26&&mv<=29)||mv==48||mv==50||mv==52||mv==53)return 393;
            if((mv>=16&&mv<=18)||mv==30||mv==32||mv==33)return 344;
            break;
        case 350: case 351:
            // 350 comes from 340/341, which have no spirit cost. The
            // 348/349 continuation 351 inherits its paid or unpaid state.
            if(mv==13||mv==14||(mv>=24&&mv<=26))return 351;
            if(mv>=18&&mv<=20)return 350;
            break;
        default: break;
    }
    return id;
}
inline const wchar_t* variant(int& id,int mv,const wchar_t* original) noexcept {
    if(id==252&&(mv==27||mv==32||mv==53||mv==69||mv==92||mv==124||mv==151))
        return L"居合拔刀气刃斩·刹那";
    int chosen=distinguish(id,mv);
    if(chosen!=id){
        const Clip *from=nullptr,*to=nullptr;
        for(const auto& c:clips){
            if(int(c.id)==id)from=&c;
            if(int(c.id)==chosen)to=&c;
        }
        if(!from || !to || !from->frames || !to->frames)return original;
        // Keep the cross-move exception local to the known pair. No timer or
        // target history, so a miss, a pause or a second enemy cannot shift it.
        const bool lateHelm=id==295 && chosen==237 && from->frames==373 && to->frames==147 &&
                            from->bones==65 && to->bones==65;
        const bool sameMotion=from->frames==to->frames && from->bones==to->bones &&
                              !std::memcmp(from->prefix,to->prefix,sizeof(to->prefix));
        if(id==295 ? lateHelm : sameMotion){
            id=chosen;
            return to->label;
        }
    }
    return original;
}
// Only invoked from the guarded read of a validated local sword event.
inline const wchar_t* match(uintptr_t actor,int& id) noexcept {
    if(!loaded) return nullptr;
    auto model=*(const uintptr_t*)(actor+0xa0);
    if(!model) return nullptr;
    auto m=*(const uintptr_t*)(model+0x98), original=*(const uintptr_t*)(actor+0xd8);
    if(!m || !original || m==original || *(const uintptr_t*)m!=*(const uintptr_t*)original ||
       *(const float*)(m+0x18)!=60.f || *(const unsigned char*)(model+0xb8)!=2) return nullptr;
    auto n=*(const unsigned*)(m+0x1c), bones=*(const unsigned*)(m+0x20);
    auto data=*(const unsigned char* const*)(m+0x40);
    if(!n || !data || bones>66 || !bones) return nullptr;
    for(const auto& c:clips)
        if(c.frames==n && c.bones==bones && c.matches(data)) {
            id=int(c.id);
            return c.label;
        }
    return L"太刀追击";
}
} // namespace kh::ls
