#pragma once

#include <cstdint>

// C++17, UTF-8 source (/utf-8). No allocation, game reads or startup work.
namespace kh::names {
enum class Weapon : std::uint8_t {
    Unknown = 0, Tachi, DoubleSword, Spear, Fist, ChainSickle, Bow, Rod, PoleSword, Rifle
};
namespace detail {
struct NativeTable {
    Weapon kind;
    const wchar_t* label;
    std::uint32_t vtable[3]; // TW, EN, JA. Relative to the executable base.
    unsigned physicalCount;
    std::uint8_t logical[256];
    std::uint8_t name[256];
    std::uint8_t action[500];
};
#include "move_data.inc"
inline constexpr const NativeTable* table(Weapon kind) noexcept {
    const unsigned i = static_cast<unsigned>(kind);
    if (i == 0 || i > sizeof(tables)/sizeof(tables[0])) return nullptr;
    return tables[i-1].kind == kind ? &tables[i-1] : nullptr;
}
} // namespace detail

// Only call with a validated local player's primary vtable. Pass the PE timestamp
// as well for strict per-build matching. This lookup alone does not validate a PE.
inline constexpr Weapon weapon(std::uint32_t playerVtableRva,
                               std::uint32_t exeTimestamp = 0) noexcept {
    for (unsigned i = 0; i < 3; ++i) {
        if (exeTimestamp && detail::timestamps[i] != exeTimestamp) continue;
        for (const auto& t : detail::tables)
            if (t.vtable[i] == playerVtableRva) return t.kind;
    }
    return Weapon::Unknown;
}

inline constexpr const wchar_t* label(Weapon kind) noexcept {
    const auto* t = detail::table(kind);
    return t ? t->label : L"攻击";
}

// The engine compacts its 256 attack slots. A physical index is relative to
// *(resource + 0x50), stride 0x34. Supplied native mapping wins if available.
inline constexpr int logicalRow(Weapon kind, int physical) noexcept {
    const auto* t = detail::table(kind);
    return t && static_cast<unsigned>(physical) < t->physicalCount
           ? static_cast<int>(t->logical[physical]) : -1;
}

// action = actor + 0xD0 (current action ID, not the underlying clip number).
// physical = compact attack row, logical = original row ID; use -1 for absent.
// Delayed hits must retain their own attack family after the player moves on.
// An explicit but unsupported row never falls back to the current animation.
// An unrelated or modded row should be handled by its provider before this call.
inline constexpr const wchar_t* move(Weapon kind, int action, int physical,
                                    int logical = -1) noexcept {
    const auto* t = detail::table(kind);
    if (!t) return nullptr;
    if (physical == -1 && logical == -1) {
        // Detached bow/rifle projectiles can land many actions after release.
        if (kind == Weapon::Bow || kind == Weapon::Rifle ||
            static_cast<unsigned>(action) >= 500) return nullptr;
        return detail::titles[t->action[action]];
    }
    const int id = logical == -1 ? logicalRow(kind, physical) : logical;
    if (static_cast<unsigned>(id) >= 255) return nullptr;
    // The projectile and blade of the charged follow-up do not share a row.
    // The blade uses the same profile as a running heavy opener.
    if (kind == Weapon::Tachi && action == 173 && (id == 18 || id == 48))
        return detail::titles[t->name[29]];
    if (kind == Weapon::Fist && action == 155 && id == 1)
        return detail::titles[t->name[2]];
    return detail::titles[t->name[id]];
}
} // namespace kh::names
