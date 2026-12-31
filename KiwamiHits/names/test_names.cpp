#include "move_names.hpp"
#include <cassert>
#include <cwchar>
#include <string_view>

namespace names = kh::names;
using names::Weapon;

static constexpr bool is(const wchar_t* label, std::wstring_view expected) {
    return label && std::wstring_view(label) == expected;
}

static_assert(names::weapon(0x690C88u, 0x5608987Eu) == Weapon::Tachi);
static_assert(names::weapon(0x690C88u, 0x56089783u) == Weapon::Unknown);
static_assert(names::weapon(0x68BC38u) == Weapon::Tachi);
static_assert(names::weapon(0x68A048u) == Weapon::Tachi);
static_assert(names::weapon(0x6895F8u) == Weapon::Unknown); // Camp
static_assert(names::weapon(0x691268u) == Weapon::Unknown); // Non-player human
static_assert(names::weapon(0u) == Weapon::Unknown);
static_assert(names::logicalRow(Weapon::Tachi, 7) == 8);
static_assert(names::logicalRow(Weapon::Tachi, 10) == 11);
static_assert(names::logicalRow(Weapon::Tachi, 23) == 25);
static_assert(is(names::move(Weapon::Tachi, 101, 2), L"速攻击❶"));
static_assert(is(names::move(Weapon::Tachi, 150, 0), L"拔刀攻击"));
static_assert(is(names::move(Weapon::Tachi, 112, 6), L"速攻击❷"));
static_assert(is(names::move(Weapon::Tachi, 105, 4), L"速攻击❸"));
static_assert(is(names::move(Weapon::Tachi, 121, 10), L"强攻击❶"));
static_assert(is(names::move(Weapon::Tachi, 184, 7), L"翻身斩"));
static_assert(is(names::move(Weapon::Tachi, 164, 23), L"真空斩"));
static_assert(is(names::move(Weapon::Tachi, 173, 16), L"真空斩·追击"));
static_assert(is(names::move(Weapon::Tachi, 173, -1), L"真空斩·追击"));
static_assert(is(names::move(Weapon::Tachi, 173, -1, 48), L"真空斩·追击"));
static_assert(is(names::move(Weapon::Tachi, 157, 16), L"拔刀攻击"));
static_assert(is(names::move(Weapon::Tachi, 101, -1, 95), L"解放残心"));
static_assert(is(names::move(Weapon::Tachi, 101, -1, 32), L"速攻击❶"));
static_assert(is(names::move(Weapon::Tachi, 188, -1), L"翻身斩"));
static_assert(is(names::move(Weapon::Tachi, 0, -1, 114), L"鬼千切"));
static_assert(is(names::move(Weapon::DoubleSword, 159, -1, 56), L"地袭"));
static_assert(is(names::move(Weapon::DoubleSword, 132, -1, 51), L"双突"));
static_assert(is(names::move(Weapon::DoubleSword, 172, -1, 70), L"飞燕"));
static_assert(is(names::move(Weapon::Spear, 260, -1, 53), L"枪衾"));
static_assert(is(names::move(Weapon::Spear, 242, -1, 106), L"鬼千切"));
static_assert(is(names::move(Weapon::Spear, 0, -1, 113), L"鬼千切·极"));
static_assert(is(names::move(Weapon::Fist, 172, -1, 56), L"百烈拳"));
static_assert(is(names::move(Weapon::Fist, 0, -1, 71), L"百烈拳·炸破"));
static_assert(is(names::move(Weapon::ChainSickle, 195, -1, 45), L"后跃袭打"));
static_assert(is(names::move(Weapon::Bow, 0, -1, 53), L"齐射❷"));
static_assert(is(names::move(Weapon::Bow, 114, -1, 78), L"印记箭·爆炸"));
static_assert(is(names::move(Weapon::Rod, 184, -1, 149), L"破溃❸"));
static_assert(is(names::move(Weapon::PoleSword, 196, -1, 22), L"黄昏"));
static_assert(is(names::move(Weapon::Rifle, 183, -1, 0), L"狙击弹"));
static_assert(!names::move(Weapon::Bow, 115, -1));
static_assert(!names::move(Weapon::Bow, 115, -1, 150));
static_assert(!names::move(Weapon::Bow, 246, -1, 160));
static_assert(is(names::move(Weapon::PoleSword, 196, -1, 21), L"黄昏"));
static_assert(!names::move(Weapon::Tachi, 500, -1));
static_assert(!names::move(Weapon::Tachi, 101, -2));
static_assert(!names::move(Weapon::Tachi, 101, 185));
static_assert(!names::move(Weapon::Tachi, 101, 2, 255));
static_assert(!names::move(Weapon::Tachi, 101, 2, 1));
static_assert(!names::move(Weapon::Unknown, 101, 2));
static_assert(!names::move(static_cast<Weapon>(255), 101, 2));

static_assert(is(names::move(Weapon::Tachi, 107, -1, 35), L"速攻击❹"));
static_assert(is(names::move(Weapon::Tachi, 131, -1, 23), L"强攻击❷"));
static_assert(is(names::move(Weapon::Tachi, 134, -1, 14), L"强攻击❸"));
static_assert(is(names::move(Weapon::Tachi, 207, -1, 16), L"跨步劈斩解放残心"));
static_assert(is(names::move(Weapon::Tachi, 219, -1, 110), L"发动影残心"));
static_assert(is(names::move(Weapon::DoubleSword, 104, -1, 14), L"速攻击❸"));
static_assert(is(names::move(Weapon::DoubleSword, 104, -1, 15), L"速攻击❸"));
static_assert(is(names::move(Weapon::Spear, 108, -1, 6), L"突刺攻击❸"));
static_assert(is(names::move(Weapon::Fist, 155, -1, 1), L"殴打攻击❷"));
static_assert(is(names::move(Weapon::Fist, 215, -1, 20), L"赤热打击❸"));
static_assert(is(names::move(Weapon::ChainSickle, 190, -1, 42), L"瞬落"));
static_assert(is(names::move(Weapon::Bow, 120, -1, 0), L"单箭射击"));
static_assert(is(names::move(Weapon::Rod, 103, -1, 4), L"挥舞攻击❷"));
static_assert(is(names::move(Weapon::PoleSword, 105, -1, 5), L"速攻击❺"));

int main() {
    unsigned checked = 0, mapped = 0;
    for (auto& t : names::detail::tables) {
        for (int i = 0; i < 3; ++i) {
            assert(names::weapon(t.vtable[i], names::detail::timestamps[i]) == t.kind);
            assert(names::weapon(t.vtable[i]) == t.kind);
        }
        assert(names::logicalRow(t.kind, -1) == -1);
        assert(names::logicalRow(t.kind, int(t.physicalCount)) == -1);
        assert(is(names::move(t.kind, 100, -1, 100), L"祓鬼"));
        for (int j = 0; j < 5; ++j) {
            assert(is(names::move(t.kind, 100, -1, 210+j), L"追驱"));
            assert(is(names::move(t.kind, 100, -1, 220+j), L"连升"));
            assert(is(names::move(t.kind, 100, -1, 230+j), L"破敌之法"));
        }
        assert(is(names::move(t.kind, 100, -1, 240), L"祓殿"));
        assert(is(names::move(t.kind, 100, -1, 248), L"虚空之颚"));
        assert(is(names::move(t.kind, 100, -1, 250), L"天岩户·威压"));
        assert(is(names::move(t.kind, 100, -1, 254), L"鬼千切·极"));
        int last = -1;
        for (unsigned r = 0; r < t.physicalCount; ++r) {
            const int id = names::logicalRow(t.kind, int(r));
            assert(id > last && id < 255);
            last = id;
            auto* x = names::move(t.kind, 0, int(r));
            auto* y = names::move(t.kind, 0, -1, id);
            assert((!x && !y) || (x && y && !std::wcscmp(x, y)));
            if (x) {
                assert(*x && !std::wcspbrk(x, L" \t\r\n0123456789"));
                ++mapped;
            }
            ++checked;
        }
    }
    assert(checked == 1046);
    assert(mapped == 753);
}
