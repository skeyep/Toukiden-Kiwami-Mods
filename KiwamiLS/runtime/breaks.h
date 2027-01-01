#pragma once
#include <algorithm>
#include <cstdint>
namespace engine {
// Normalize an authored wound payout in host damage units from an already
// accepted cut. Do not extrapolate a blocked hit or a finishing blow.
// TW has no RawScar difficulty row. Training uses 100, field bosses scale
// from the common reference (first wound approx. 0.45% of maximum life).
struct WoundScale {
    struct Receipt {std::uint64_t id;float perPoint;};
    Receipt receipts[32]{};
    int count=0,epoch=-1;
    void begin(int action){
        if(epoch!=action){epoch=action;count=0;}
    }
    void observe(std::uint64_t token,int mv,int before,int after){
        if(!token||mv<=0||before<=after||after<=1)return;
        const float rate=float(before-after)/float(mv);
        if(rate<.125f||rate>32.f)return;
        for(int k=0;k<count;++k)if(receipts[k].id==token){
            // Prefer an unboosted hit over a critical in the same thrust.
            receipts[k].perPoint=std::min(receipts[k].perPoint,rate);return;
        }
        if(count<32)receipts[count++]={token,rate};
    }
    static float value(int base,unsigned maximum,bool boss){
        const float reference=boss?std::max(1.f,float(maximum)*.00015f):1.f;
        return std::clamp(base*reference,1.f,65535.f);
    }
    float motion(std::uint64_t token,float value) const{
        for(int k=0;k<count;++k)if(receipts[k].id==token)
            return std::clamp(value/receipts[k].perPoint,1.f,65535.f);
        return value;
    }
};
}
