#pragma once
#include "../hostcombat/types.hpp"
#include <cstddef>
#include <cstdint>

namespace ki_guide {
using tkls::host::Address;
using tkls::host::Image;
inline constexpr unsigned drawRva = 0xEB8A0;
inline constexpr unsigned drawCallerRva = 0x30CB79;
inline constexpr unsigned managerRva = 0x798B20;
inline constexpr unsigned panelTableRva = 0x79B228;
inline constexpr unsigned titleTableRva = 0x79B258;
inline constexpr unsigned spriteType = 0x69D898;
inline constexpr size_t stride = 0x48;
inline constexpr unsigned columns = 2, glyphs = 270;
static_assert(stride * glyphs == 0x4BF0);

inline constexpr bool tachi(int row) noexcept {
    return row == 42 || (row >= 6 && row <= 11);
}
inline constexpr bool targetBuild(Image game) noexcept {
    return game && game.type->timestamp == 0x5608987E && game.type->image_size == 0x922000;
}
// Succeeds only on the inspected Steam TW executable, before installing the detour.
#ifdef _MSC_VER
inline bool isSupported(Image game) noexcept {
    if (!targetBuild(game)) return false;
    const auto fn = game.at(drawRva);
    const auto site = game.at(drawCallerRva);
    return tkls::host::read<std::uint64_t>(fn) == 0xB98350EC83485740ULL &&
           tkls::host::read<std::uint32_t>(fn+8) == 0xBF24 &&
           tkls::host::read<std::uint8_t>(site) == 0xE8 &&
           site + 5 + tkls::host::read<std::int32_t>(site+1) == fn;
}
inline int currentRow(Image game, Address self) noexcept {
    using namespace tkls::host;
    if (!targetBuild(game) || !self || ref(game.at(managerRva)) != self ||
        ref(self) != game.at(spriteType) || ref(self,0xBAB0) != self ||
        !read<unsigned>(self+0xBF24)) return -1;
    return read<int>(self+0xBF4C,-1);
}
// Call only at the native guide drawing entry. The original function first
// hides both arrays and then populates them. Preserve the clearing step so that
// sprites from the previous instruction cannot remain on screen.
inline bool suppress(Image game, Address self, bool localTachi) noexcept {
    if (!localTachi || !tachi(currentRow(game,self))) return false;
    __try {
        auto sprites = reinterpret_cast<volatile std::uint8_t*>(self);
        for (unsigned i=0; i<columns*glyphs; ++i) {
            const size_t flag = i*stride+8;
            sprites[flag] = static_cast<std::uint8_t>(sprites[flag] | 0x80u);
        }
        return true;
    } __except (1) {
        return false;
    }
}
#endif
} // namespace ki_guide
