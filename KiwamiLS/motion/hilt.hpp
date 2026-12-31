#pragma once
#include "../hostcombat/geometry.hpp"
#include <cstddef>
#include <cstring>

namespace ki_motion {
using tkls::host::Vec3;
struct HiltVertex {
    Vec3 pos;
    float weights[4];
    unsigned joints;
    Vec3 normal;
    float uv[2];
    Vec3 tangent;
    float sign;
};
static_assert(sizeof(HiltVertex)==68 && offsetof(HiltVertex,normal)==32 && offsetof(HiltVertex,tangent)==52);
struct HiltKey{unsigned n,open,m,closed;};
constexpr HiltKey hiltKeys[]={
#include "hilt_keys.inc"
};
inline bool knownPair(unsigned n,unsigned open,unsigned m,unsigned closed){
    for(auto k:hiltKeys)if(k.n==n&&k.m==m&&k.open==open&&k.closed==closed)return true;
    return false;
}
inline unsigned positionOrder(const HiltVertex* v,unsigned n){
    unsigned id=2166136261u;
    for(unsigned j=0;j<n;++j){
        unsigned q[3];std::memcpy(q,&v[j].pos,12);
        for(auto bits:q)id=(id^bits)*16777619u;
    }
    return id;
}
// The sheathed assembly uses the scabbard coordinate system. Transform
// along the original sword axis in both models. Leave the guard, blade,
// UVs, skinning, cap decoration and all tangential dimensions intact.
inline unsigned fitHilt(HiltVertex* vertices,unsigned count,bool sheathed){
    using namespace tkls::host::detail;
    const auto axis=sheathed?Vec3{.34192342f,.93584416f,.08534684f}:Vec3{1,0,0};
    unsigned changed=0;
    for(unsigned j=0;j<count;++j){
        auto& v=vertices[j];
        float x=dot(axis,v.pos)+(sheathed?64.21404f:0.f);
        float w=clamp01((26.f-x)/32.f);
        if(w<=0)continue;
        ++changed;
        v.pos=sub(v.pos,mul(axis,26.f*w));
        if(w>=1.f)continue;
        // Inverse transpose for normals, direct transform for tangents.
        if(length2(v.normal)>.1f)v.normal=unit(sub(v.normal,mul(axis,dot(axis,v.normal)*(26.f/58.f))));
        if(length2(v.tangent)>.1f)v.tangent=unit(add(v.tangent,mul(axis,dot(axis,v.tangent)*(26.f/32.f))));
    }
    return changed;
}
} // namespace ki_motion
