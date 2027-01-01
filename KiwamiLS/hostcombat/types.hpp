#pragma once
#include "game_types.hpp"
#include <cstddef>

namespace tkls::host {
using Address=std::uintptr_t;

// Re-identification is also used by native hand-offs and hit dispatch.
inline Address verifiedPresentationModule=0;
struct Image {
    Address base=0;
    const TypeMap* type=nullptr;
    Address renderR26=0; // Set only for the verified original TW60 R26 module.
    constexpr explicit operator bool() const noexcept { return base && type; }
    constexpr Address at(std::uint32_t rva) const noexcept {
        return bool(*this) && rva && rva < type->image_size ? base + rva : 0;
    }
    constexpr bool matches(Address vt, std::uint32_t rva) const noexcept {
        return vt && vt == at(rva);
    }
    constexpr bool tachi(Address vt) const noexcept {
        return bool(*this) && matches(vt,type->CActUnitPlayerTachi);
    }
    constexpr bool oni(Address vt) const noexcept {
        return bool(*this) && (matches(vt,type->CActUnitZako) || matches(vt,type->CActUnitBoss));
    }
};

#ifdef _MSC_VER
// For live instances only. A type test never authorizes out-of-frame access.
template<class T> inline T read(Address p,T absent={}) noexcept {
    if (p<0x10000ULL || p>0x00007fffffffffffULL-sizeof(T)) return absent;
    __try { return *reinterpret_cast<const T*>(p); }
    __except(1) { return absent; }
}
inline Address ref(Address p,std::size_t offset=0) noexcept {
    return p ? read<Address>(p+offset) : 0;
}
inline Image identify(Address base) noexcept {
    if (read<std::uint16_t>(base)!=0x5a4d) return {};
    const auto delta=read<std::uint32_t>(base+0x3c);
    if (delta < 64 || delta > 0x1000) return {};
    const auto nt=base+delta;
    if (read<std::uint32_t>(nt)!=0x4550 || read<std::uint16_t>(nt+4)!=0x8664 || read<std::uint16_t>(nt+24)!=0x20b) return {};
    const auto t=lookup_types(read<std::uint32_t>(nt+8),read<std::uint32_t>(nt+24+56));
    if(!t) return {};
    Image module{base,t,verifiedPresentationModule};
    const auto vt=module.at(t->CActUnitPlayerTachi);
    if(ref(vt)!=base+0x8b250 || ref(vt,161*8)!=base+0x855f0 || ref(vt,162*8)!=base+0x855f0) return {};
    return module;
}
#endif
} // namespace tkls::host
