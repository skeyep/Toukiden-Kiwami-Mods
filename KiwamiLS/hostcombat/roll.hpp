#pragma once
#include "player.hpp"

namespace tkls::host {
// The engine checks eligibility before creating queue entries. A late queue
// filter cannot remove the game's own dodge immunity once it rejected a hit.
// 1803A and E027 call vslot 50. Its 51330 -> 49120 path queries the player's
// motion via vslot 84 at 49184. Only this specific read is specialized.
using RollLookup=Address(__fastcall*)(Address,int);
inline constexpr std::uint32_t rollLookupRva=0x47560;
inline constexpr std::uint32_t rollLookupReturn=0x4918a;
inline constexpr unsigned rollLookupSlot=84;

// Input time is elapsed 60 Hz logic ticks since confirmed roll entry. A
// 30 Hz battle update can only decide at ages 0,2,4,... . Both endpoints
// of a held tick must give the same answer, including repeated native probes.
inline constexpr bool rollProtected(int age,int limit) noexcept {
    return age>=0 && age<limit && limit<=120;
}

namespace detail {
// A copied row lives past return from vslot 84 and is read only by 49120.
// Never attach it to the resource table, model or actor. The caller does not
// retain this pointer, even when the early invincibility branch is taken.
struct RollCopy { U8 data[0x74]; };
alignas(16) inline thread_local RollCopy rollCopy{};
inline bool rollSignature(Address row,int motion,int action) noexcept {
    const bool drawn=motion==6 && (action==7 || action==16);
    const bool sheathed=motion==35 && action==33;
    if(!row || (!drawn && !sheathed)) return false;
    return (uintAt(row,0)&0x200u)!=0 &&
        ((uintAt(row,4)&0x20000000u)!=0)==sheathed &&
        wordAt(row,0x16)==(drawn ? 6u : 2u) && wordAt(row,0x3c)==12u &&
        wordAt(row,0x70)==unsigned(motion) && wordAt(row,0x72)==200u;
}
inline bool rollCall(Image game,Address caller) noexcept {
    if(!game || caller!=game.at(rollLookupReturn)) return false;
    // FF 90 A0 02 00 00      call qword ptr [rax + 2A0h]
    return read<U16>(caller-6)==0x90ff && read<U32>(caller-4)==0x2a0u;
}
} // detail

// Pass the address captured with _ReturnAddress() in the outer native hook.
// 'confirmed' is true only for this local actor's accepted roll. -1 disables
// replacement, while an explicit limit of zero removes just roll protection.
// During the window, the original unconditional row bit takes 49197. After
// the window, a zero duration takes 4932C. The game's unit bit, script flags,
// actor condition EA0 and innate 56D/56E immunities keep their precedence.
inline Address rollRow(Image game,Address caller,Address actor,int motion,Address original,
                       int age,int limit,bool confirmed) noexcept {
    using namespace detail;
    if(!confirmed || !actor || !original || (motion!=6 && motion!=35) ||
       age<0 || limit<0 || limit>120 || !rollCall(game,caller) || !Native::supports(game) ||
       !game.tachi(ref(actor)) || read<int>(actor+0xd0,-1)!=motion ||
       motionRow(actor,motion)!=original ||
       !rollSignature(original,motion,read<int>(actor+0x60c,-1)) ||
       !soloBattle(game,actor) || localTachi(game,activeManager(game),actor)!=actor)
        return original;
    const bool protect=rollProtected(age,limit);
    if(uintAt(original,0)&0x800u) return original;
    __try {
        std::memcpy(rollCopy.data,reinterpret_cast<const void*>(original),sizeof rollCopy.data);
        if(protect) rollCopy.data[1]|=8u;
        else rollCopy.data[0x3c]=rollCopy.data[0x3d]=0;
        return reinterpret_cast<Address>(rollCopy.data);
    } __except(1) {return original;}
}
} // tkls::host
