#pragma once
#include "types.hpp"
#include <cmath>

namespace tkls::host {
// Optional game-thread adapter for the TW build. Hook the native durability
// resolver (RVA BE60) only. B680 resolves general HP separately.
using PartResolver=void(__fastcall*)(Address,Address,Address,Address,
                                     std::uint8_t,Address,std::uint8_t);
inline PartResolver nativeParts=nullptr;

namespace detail {
// The contact can authorize exactly one durability call inside a private
// 115D0 event. It does not authorize a different part, another attack, a
// secondary body pass, or a deferred effect.
inline bool scalesDurability(float rate) noexcept {
    return rate==.9f || rate==1.5f || rate==3.f;
}
struct PartRequest {
    Address owner=0,unit=0,actor=0,row=0;
    Address status=0,table=0,context=0;
    std::uint32_t shape=0,index=0,part=0;
    float rate=1.f;
    bool applied=false;
    bool matches(Address ctx,Address u,Address a,Address r,std::uint8_t remote,
                 Address flags,std::uint8_t slot) const noexcept {
        if(applied || !ctx || ctx!=context || !u || u!=unit || !a || a!=actor ||
           !r || r!=row || remote || !flags || slot!=index || !owner || !status || !table ||
           !scalesDurability(rate) || read<std::uint8_t>(flags+3,1)!=0 ||
           ref(ctx)!=owner || ref(ctx,8)!=unit || ref(ctx,0x10)!=row ||
           read<std::uint8_t>(ctx+0x18)!=shape || ref(actor,0x168)!=unit ||
           ref(unit,0x90)!=status || ref(status,0xe0)!=actor || ref(status,0x238)!=table ||
           part>=read<std::uint32_t>(status+0x22c) ||
           !read<std::uint16_t>(table+2*part)) return false;
        const auto data=ref(unit,0x68),shapes=ref(data,0x28),parts=ref(data,0x30);
        return shapes && parts && shape<read<std::uint8_t>(data+0x18) &&
            index<read<std::uint8_t>(data+0x19) &&
            index==read<std::uint8_t>(shapes+shape*0x16+1) &&
            part==read<std::uint8_t>(parts+index*0x2a+7);
    }
};
inline thread_local PartRequest* pendingPart=nullptr;
using ResolveEvent=void(__fastcall*)(void*);
inline void resolveEvent(ResolveEvent resolve,void* event,PartRequest& part) {
    auto* prior=pendingPart;
    part.context=reinterpret_cast<Address>(event)+0x88;
    pendingPart=scalesDurability(part.rate) ? &part : nullptr;
    __try {
        resolve(event);
    } __finally {
        pendingPart=prior;
        part.context=0;
    }
}
} // detail

// BF99..BFC8 computes capped part loss from context[30h]*context[34h].
// Only [30h] of our own stack object is borrowed, including during SEH.
// Preserve the resolver's other output fields and the original HP scale.
inline void __fastcall partDamage(Address ctx,Address unit,Address actor,Address row,
                                  std::uint8_t remote,Address flags,std::uint8_t index) {
    const auto original=nativeParts;
    if(!original) return;
    auto* request=detail::pendingPart;
    if(request && request->matches(ctx,unit,actor,row,remote,flags,index)) {
        volatile float* const channel=reinterpret_cast<volatile float*>(ctx+0x30);
        const float initial=*channel,amount=initial*request->rate;
        const float product=amount*read<float>(ctx+0x34);
        if(std::isfinite(amount) && amount>0 && product>0 && product<2147483648.f) {
            request->applied=true;
            *channel=amount;
            __try {
                original(ctx,unit,actor,row,remote,flags,index);
            } __finally {
                *channel=initial;
            }
            return;
        }
    }
    original(ctx,unit,actor,row,remote,flags,index);
}
} // tkls::host
