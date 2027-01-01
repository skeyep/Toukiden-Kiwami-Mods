#pragma once
#include "native.hpp"

// Training only. Commands 7000/7014 in the instructor's script retain full
// authority over completion, transitions, enemy status and any rewards.
namespace ki_guide {
inline constexpr int rules[5][4] = {
    {101,150,151,102}, {121,155,156,131}, {181,180,-1,-1},
    {172,171,176,-1}, {203,206,-1,-1}
};
inline constexpr int prompt[5] = {42,42,8,9,10};
inline constexpr int actionSlot(int step,int row,int clip) noexcept {
    if (unsigned(step)>=5 || prompt[step]!=row) return -1;
    switch (step) {
    case 0:
        switch (clip) { case 200:case 285:case 286:case 287:return 0; case 209:return 1;
                        case 201:return 3; default:return -1; }
    case 1:
        switch (clip) { case 195:case 288:return 0; case 211:return 1; case 212:return 3;
                        default:return -1; }
    case 2:
        switch (clip) { case 202:return 0; case 220:case 221:return 1;
                        default:return -1; }
    case 3: return clip==208||(clip>=222&&clip<=225) ? 0 : -1;
    case 4: return clip==251 ? 0 : clip==252 ? 1 : -1;
    default:return -1;
    }
}

// A stationary dummy cannot attack. These practice checks run alongside
// the host lessons and never write completion bits or issue a false hit.
struct Practice {
    int epoch=-1,kind=0;
    unsigned seen=0;
    bool foresight=false,iai=false;
    bool observe(int clip,int serial,bool parry,bool returned,unsigned tick) noexcept {
        if(serial==epoch||!parry||!returned||(clip!=226&&clip!=290&&clip!=252))return false;
        epoch=serial;kind=clip;seen=tick;
        if(clip==252)iai=true;else foresight=true;
        return true;
    }
};
#ifdef _MSC_VER
// 0xA4550 reads the action ID and uses CActUnitPlayer::isLocalPlayer (+0x210)
// which only compares owner->ID at (+0x168)->(+0xA0). No borrowed actor
// state is mutated. Both calls take place synchronously in the battle update.
struct alignas(16) TrainingAction {
    Address vtable;
    std::uint8_t reserved[0x168-sizeof(Address)];
    Address owner;
    std::uint8_t tail[0x60C-0x168-sizeof(Address)];
    int id;
};
static_assert(offsetof(TrainingAction,owner)==0x168);
static_assert(offsetof(TrainingAction,id)==0x60C);

inline int trainingStep(Image game) noexcept {
    using namespace tkls::host;
    if (!targetBuild(game)) return -1;
    const Address checker=ref(ref(game.at(0x798A30)),0xE0);
    const Address list=ref(checker,8);
    if (!list) return -1;
    const int step=read<int>(checker+0x10,-1);
    if (unsigned(step)>=5) return -1;
    // Disallow all other missions and all other weapon tutorials.
    for (unsigned i=0;i<5;++i) {
        auto row=list+i*24;
        if (read<unsigned>(row+16)!=1u) return -1;
        for (unsigned j=0;j<4;++j) {
            const int id=rules[i][j];
            const unsigned key=id<0 ? 0xFFFFu : (0x10000u|unsigned(id));
            if (read<unsigned>(row+4*j)!=key) return -1;
        }
    }
    return step;
}

// Call once for an actual successful direct contact on a training target.
// No action or input simulation and no forced script state changes.
inline int lessonHit(Image game,Address player,int clip) noexcept {
    using namespace tkls::host;
    if (!targetBuild(game) || !player || !game.tachi(ref(player))) return 0;
    const auto row=currentRow(game,ref(game.at(managerRva)));
    if (!tachi(row)) return 0;
    const int step=trainingStep(game);
    const int slot=actionSlot(step,row,clip);
    if (slot<0) return 0;
    const Address owner=ref(player,0x168);
    if (!owner || ref(ref(player),0x210)!=game.at(0x57FB0)) return 0;
    const Address checker=ref(ref(game.at(0x798A30)),0xE0);
    const int action=rules[step][slot];
    if (!checker || read<int>(checker+0x10,-1)!=step ||
        read<std::uint16_t>(checker+0x28+slot*0x18)&1u ||
        read<std::uint64_t>(game.at(0xA4550))!=0x83485710245C8948ULL ||
        read<std::uint64_t>(game.at(0xA4CC0))!=0x6C894810245C8948ULL) return 0;
    TrainingAction event{};
    event.vtable=ref(player);
    event.owner=owner;
    event.id=action;
    using Started=void(*)(Address,const TrainingAction*);
    using Contact=void(*)(Address,int,int,int);
    auto started=reinterpret_cast<Started>(game.at(0xA4550));
    auto contacted=reinterpret_cast<Contact>(game.at(0xA4CC0));
    started(checker,&event);
    if (!read<unsigned char>(checker+0x18+slot*0x18)) return 0;
    contacted(checker,slot,0,action);
    return read<std::uint16_t>(checker+0x28+slot*0x18)&1u ? action : 0;
}
#endif
} // namespace ki_guide
