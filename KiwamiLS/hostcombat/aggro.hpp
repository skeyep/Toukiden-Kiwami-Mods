#pragma once
#include "gates.hpp"

// TW 791838 only. No game object is written. Run after the original score
// getter, in the live local combat tick, with the real caller return address.
namespace tkls::host::aggro {
using Score = int(__fastcall*)(Address enemyUnit, int ally, unsigned char raw);
inline constexpr std::uint32_t getterRva=0xda8c0;
inline constexpr std::uint32_t scoreCompare=0xdaa3d, scoreRemember=0xdaa90;
inline constexpr std::uint32_t bossAlgVt=0x692cc8, enemyVarsVt=0x693310;
inline constexpr int scale(int original,float weight) noexcept {
    if(original<=0 || original>=254 || !(weight>1.f && weight<=2.f)) return original;
    const int rounded=static_cast<int>(static_cast<float>(original)*weight+.5f);
    return rounded>254 ? 254 : rounded;
}
inline int adjust(Image m,Address caller,Address actor,Address enemyUnit,
                  int slot,unsigned char raw,int original,float weight) noexcept {
    // DAA38 queries the candidate. DAA8B re-queries the winning candidate
    // to set the benchmark for the next iteration. Keep both consistent.
    const int weighted=scale(original,weight);
    if(weighted==original || !m || !actor || !enemyUnit || raw || slot<0 || slot>3 ||
       (caller!=m.at(scoreCompare) && caller!=m.at(scoreRemember))) return original;
    const Address allies=ref(m.at(0x798b18));
    const Address local=ref(actor,0x168);
    if(!allies || local!=allies+0x10+0x2a20*static_cast<unsigned>(slot) ||
       read<unsigned char>(local+0xa0,255)!=slot || !soloBattle(m,actor) ||
       !m.matches(ref(actor,0x1980),m.type->CActTachiAction) || ref(actor,0x1988)!=actor)
        return original;
    // Skip detached, protected, subordinate or non-boss objects. Normal
    // B7480 clears BD8 before B7533 enters the highest-score selector.
    const Address status=ref(enemyUnit,0x90),boss=ref(status,0xe0),ai=ref(status,0xe8);
    if(!m.matches(ref(enemyUnit),m.type->CUnitEnemy) || !m.matches(ref(status),enemyVarsVt) ||
       !m.matches(ref(boss),m.type->CActUnitBoss) || !m.matches(ref(ai),bossAlgVt) ||
       ref(boss,0x168)!=enemyUnit || ref(boss,0x170)!=ai || ref(ai,8)!=enemyUnit ||
       ref(ai,0x10)!=boss || read<Address>(ai+0xbd8,~Address{})!=0 ||
       (read<unsigned>(enemyUnit+0x128,~0u)&3u)!=1 ||
       (read<unsigned>(enemyUnit+0x54,~0u)&0x0160100du)!=1 ||
       read<unsigned>(boss+0x610)!=0xffffu)
        return original;
    const auto hp=read<unsigned>(status+0x228);
    const unsigned area=read<unsigned char>(local+0x16,255);
    if(!hp || hp>read<unsigned>(status+0x224) || area==255 ||
       read<unsigned char>(enemyUnit+0x16,255)!=area) return original;
    const Address mgr=ref(ref(m.at(0x798a30)),0x70);
    bool linked=false;
    for(unsigned k=0;k<23;++k) if(ref(mgr,0x100+8*k)==boss) {linked=true;break;}
    if(!linked) return original;
    bool other=false;
    for(int k=0;k<4;++k) {
        const auto unit=allies+0x10+0x2a20*static_cast<unsigned>(k);
        const auto flags=read<unsigned>(unit+0x54,~0u);
        if(!(flags&1)) continue;
        // Don't affect rescue situations or the native priority, suppression
        // and exclusion effects at DA9A3..DA9F2. Ally vslot B8 returns +2328.
        // B6C10..B6C23 also reject a retained target with bits 8..10 set.
        if((flags&0x170cu) || !(read<float>(unit+0xbc)>0.f)) return original;
        for(unsigned char j=0;j<4;++j)
            if(read<unsigned char>(unit+0x2328+0x561+j,255)) return original;
        if(read<unsigned char>(unit+0x16,255)!=area) continue;
        const float score=read<float>(status+0x240+4*k,-1.f);
        if(k==slot) {
            if(!(score>=0.f && score<=254.f) || static_cast<int>(score)!=original) return original;
        } else if(score>=0.f && score<=254.f) other=true;
    }
    return other ? weighted : original;
}
} // namespace tkls::host::aggro
