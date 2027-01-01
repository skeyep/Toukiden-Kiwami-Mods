#pragma once
#include "boss_guard.hpp"

namespace tkls::host::recoil {
using detail::uintAt;
using detail::byteAt;
using detail::wordAt;
struct Choice {
    unsigned action=0xffff,motion=0xffff,priority=0;
    explicit operator bool() const noexcept {return action<500 && motion<500;}
};
// Validate that a simple explicit key can only lead to a non-looping
// reaction with an immediate return to the ordinary idle command. No rule,
// action or motion data is modified here.
inline Choice simpleKey(const TargetCheck& hit,unsigned key) noexcept {
    if(!hit || key>=255) return {};
    const auto rules=ref(hit.actor,0x680),first=ref(rules,0x10);
    const auto count=uintAt(rules,0x18);
    if(!first || !count || count>255)return {};
    Choice winner{};
    bool safe=false;
    for(unsigned sid=0;sid<255;++sid) {
        const auto index=read<unsigned>(rules+0x1c+4*sid,~0u);
        if(index>=count)continue;
        const auto row=first+16*index;
        const auto priority=unsigned(byteAt(row,2));
        if(priority<winner.priority) continue;
        bool direct=false,unknown=false,no=false;
        for(unsigned i=0;i<6;++i) {
            const unsigned field=byteAt(row,4+2*i),v=byteAt(row,5+2*i);
            // E060 receives current HP and no attack, status or element.
            // The guard checked a grounded, live, ordinary large oni.
            switch(field) {
                case 0: case 11:no=!v;break;
                case 1: case 17: case 24:no=!!v;break;
                case 2: case 8: case 21: case 28:no=true;break;
                case 3:direct=true;no=v!=key;break;
                case 9:no=bool(uintAt(hit.movement,0)&0x20)!=bool(v);break;
                case 10:no=v!=hit.action;break;
                case 14:no=v!=1;break;
                case 16:no=bool(uintAt(hit.movement,4)&0x04000000u)!=bool(v);break;
                case 18:no=bool(byteAt(hit.movement,0x10)&1)!=bool(v);break;
                case 25:no=byteAt(hit.movement,0x6f)<v;break;
                case 26:no=byteAt(hit.movement,0x6f)>v;break;
                default:unknown|=field<=28;break;
            }
            if(no)break;
        }
        if(no)continue;
        // Unknown conditions may match. Treat such a possible winner as
        // unsafe unless a later, definitely matching rule supersedes it.
        const auto action=unsigned(wordAt(row,0));
        const auto cmd=command(hit.table,action);
        const auto motion=cmd?unsigned(wordAt(cmd,0)):0xffffu;
        winner={action,motion,priority};
        safe=direct && !unknown && action!=0 && action!=hit.action && motion!=hit.motion &&
             cmd && wordAt(cmd,8)==0 && detail::motionRow(hit.actor,int(motion));
    }
    const auto idle=command(hit.table,0);
    if(!safe || !winner || !idle || wordAt(idle,8)!=0 || !detail::motionRow(hit.actor,wordAt(idle,0)))return {};
    return winner;
}
} // namespace tkls::host::recoil
