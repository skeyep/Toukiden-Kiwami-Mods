#pragma once
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <cwchar>

namespace kh {
struct World {float x=0,y=0,z=0;};
inline bool valid(World p) noexcept {
    return std::fabs(p.x)<1e7f && std::fabs(p.y)<1e7f && std::fabs(p.z)<1e7f;
}
struct Hit {
    World point{};
    const wchar_t* move=nullptr;  // backed by immutable plugin tables only
    unsigned damage=0;
    bool critical=false,partOnly=false;
    uint64_t born=0;
};
struct Loss {
    unsigned hp=0, part=0;
    static constexpr unsigned delta(unsigned before,unsigned after) noexcept {
        return before<=0x7fffffffu && after<before ? before-after : 0;
    }
    constexpr unsigned amount(bool includeParts) const noexcept {
        return hp ? hp : (includeParts ? part : 0u);
    }
};
// No rounding, manual zeros or locale-dependent formatting.
inline bool caption(const Hit& h,wchar_t(&text)[48]) noexcept {
    if(!h.move || !*h.move || !h.damage) return false;
    int n=swprintf_s(text,L"%ls %u",h.move,h.damage);
    return n>0&&n<48;
}
} // namespace kh
