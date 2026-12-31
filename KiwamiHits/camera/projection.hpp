#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>

namespace khcam {

struct Screen {
    float x, y, depth;
};

struct Frame {
    // World point [x y z 1] times the row-major view-projection transform.
    float m[4][4];
};
static_assert(sizeof(Frame) == 64);

// Upper-left origin in back-buffer pixels. Leaves output untouched on failure.
inline bool project(const Frame& frame, float x, float y, float z,
                    float width, float height, Screen& out) noexcept {
    if (!(width > 0.0f && height > 0.0f && std::isfinite(width) && std::isfinite(height))) return false;
    const auto& m = frame.m;
    const float w = x*m[0][3] + y*m[1][3] + z*m[2][3] + m[3][3];
    if (!(w > 0.0001f && std::isfinite(w))) return false;
    const float cx = x*m[0][0] + y*m[1][0] + z*m[2][0] + m[3][0];
    const float cy = x*m[0][1] + y*m[1][1] + z*m[2][1] + m[3][1];
    const float cz = x*m[0][2] + y*m[1][2] + z*m[2][2] + m[3][2];
    if (!(cx >= -w && cx <= w && cy >= -w && cy <= w && cz >= 0.0f && cz <= w)) return false;
    out = { (1.f + cx/w) * .5f * width, (1.f - cy/w) * .5f * height, cz/w };
    return true;
}

namespace detail {
using Address = std::uintptr_t;

// Only called from capture(), under an access-violation guard. No ownership
// of game objects, no internal function calls, no cached pointer to a scene.
template<typename T> inline T read(Address p) noexcept {
    T v;
    std::memcpy(&v, reinterpret_cast<const void*>(p), sizeof(T));
    return v;
}
struct Build {
    std::uint32_t timestamp, imageSize;
    std::uint32_t managerVt, viewVt, managerDtor;
    std::uint32_t dataBegin, dataEnd;
};
inline constexpr Build builds[] = {
    {0x5608987e,0x922000,0x69d4f0,0x69d4b8,0x2d1e60,0x73c000,0x849328}, // TW
    {0x560897f6,0x91e000,0x697ef0,0x697eb8,0x2d6b30,0x737000,0x845e68}, // EN
    {0x56089783,0x917000,0x6968c0,0x696888,0x2d2380,0x735000,0x83e848}, // JA
};
inline const Build* identify(Address base) noexcept {
    if (read<std::uint16_t>(base) != 0x5a4d) return nullptr;
    const auto e = read<std::uint32_t>(base+0x3c);
    if (e < 0x40 || e > 0x1000 || read<std::uint32_t>(base+e) != 0x4550 ||
        read<std::uint16_t>(base+e+4) != 0x8664) return nullptr;
    const auto time = read<std::uint32_t>(base+e+8);
    const auto size = read<std::uint32_t>(base+e+0x50);
    for (const auto& b : builds) {
        if (time == b.timestamp && size == b.imageSize &&
            read<Address>(base+b.managerVt) == base+b.managerDtor) return &b;
    }
    return nullptr;
}
inline Address managerSlot(Address base, const Build& b) noexcept {
    if (b.timestamp == builds[0].timestamp) return base+0x799ab0;
    // EN/JA: the same functions and sizes are present in .pdata. Require
    // both the RTTI-backed manager vtable and two references to one slot.
    const Address f = base+b.managerDtor;
    const auto refs = [&](unsigned offset, std::uint32_t op, unsigned len) {
        const Address a = f+offset;
        if ((read<std::uint32_t>(a) & 0x00ffffffu) != op) return Address(0);
        return a + len + static_cast<Address>(read<std::int32_t>(a+3));
    };
    if (refs(0x95,0x058d48,7) != base+b.managerVt) return 0;
    const auto slot = refs(0xd1,0x1d8948,7);
    if (slot < base+b.dataBegin || slot > base+b.dataEnd-sizeof(Address) || slot%8 ||
        refs(0xda,0x05c748,11) != slot || read<std::uint32_t>(f+0xe1) != 0) return 0;
    return slot;
}
inline Address pointer(Address slot) noexcept {
    // The render thread must re-read both live links after copying the matrix.
    return *reinterpret_cast<const volatile Address*>(slot);
}
inline bool captureImpl(Address base, Frame& out) noexcept {
    const auto* b = identify(base);
    if (!b) return false;
    const auto slot = managerSlot(base,*b);
    if (!slot) return false;
    const Address manager = pointer(slot);
    if (!manager || manager%8 || read<Address>(manager) != base+b->managerVt) return false;
    const Address view = pointer(manager+0x60);
    if (!view || view%16 || read<Address>(view) != base+b->viewVt) return false;
    const Frame candidate = read<Frame>(view+0x100);
    if (pointer(slot) != manager || pointer(manager+0x60) != view) return false;
    for (const auto& row : candidate.m)
        for (float v : row)
            if (!std::isfinite(v)) return false;
    const auto& m = candidate.m;
    const float w2 = m[0][3]*m[0][3]+m[1][3]*m[1][3]+m[2][3]*m[2][3];
    if (!(w2 > .98f && w2 < 1.02f)) return false;
    out = candidate;
    return true;
}
} // namespace detail

// Capture once at Present and reuse the copied matrix for all active labels.
// Check the result. During menus or a level transition there may be no view.
inline bool capture(std::uintptr_t base, Frame& out) noexcept {
    if (!base) return false;
#if defined(_MSC_VER) && defined(_WIN64)
    __try { return detail::captureImpl(base, out); }
    __except (1) { return false; }
#else
    (void)out;
    return false; // Live capture requires the x64 Windows build and SEH.
#endif
}

inline bool project(std::uintptr_t base, float x, float y, float z,
                    float width, float height, Screen& out) noexcept {
    Frame frame{};
    return capture(base, frame) && project(frame, x, y, z, width, height, out);
}

} // namespace khcam
