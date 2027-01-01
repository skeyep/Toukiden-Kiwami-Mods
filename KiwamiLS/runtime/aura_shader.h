#pragma once
namespace ink {
// The bevel is at |v|=.22, independent of perspective and actual blade width.
// The pass emits linear light (screen blend). The centre transmits the scene.
inline constexpr char auraShader[]=R"(
float4 bladeMist(float2 coord, float4 tone) {
    float u=coord.x-8;
    float y=coord.y;
    float v=abs(y);
    float t=blade.w;
    float side=sign(y);
    float breath=.90+.10*sin(3.14159265*(t*.80-u*.48));
    float base=smoothstep(.002,.12,u)*(1-smoothstep(.962,1,u));
    float flow=7.2*u-1.55*t;
    float n=velvet(float2(flow+.77*y,2.8*y-.62*t));
    float n2=velvet(float2(1.97*flow-1.3*y+n,4.1*y+.25*t));
    float n3=velvet(float2(26*u-4.6*t+1.4*n2,y*6.5-.9*t));
    float glow=(.63*n+.37*n2);
    // Keep a dark steel spine between two thin, uneven specular lines.
    float metal=smoothstep(.0,.222,v);
    float edge=v-.22+.012*(n3-.5);
    float rectifier=max(.023, min(.16,fwidth(y))*.67);
    float lip=exp2(-1.48*abs(edge)/rectifier);
    float light=exp2(-12.5*abs(edge))*(.55+.60*glow);
    float lobe=saturate((v-.22)*1.28);
    float wisp=.17+.62*glow*glow+.095*(n3-.38);
    float fog=exp2(-5.3*lobe/(.45+glow*1.08))*(.46+.83*glow)*metal;
    float silk=exp2(-30*abs(lobe-wisp*.53))*(.28+.72*n2);
    float curl=exp2(-18*abs(lobe-wisp))*(.2+.8*n3)*smoothstep(.32,.83,n);
    float veil=(silk*.100+curl*.083)*metal+fog*.216;
    float glint=smoothstep(.69,.992,sin(13.0*u-5.6*t+1.4*n+side*1.3));
    float ember=glint*(.35+.65*n3)*lip;
    float intensity=(.065+.075*n)*(.28+.72*metal)+light*.22+lip*.28;
    float fall=(1-smoothstep(.30,1.,v));
    float3 hue=pow(max(tone.rgb,float3(.001,.001,.001)),2.2);
    float pearl=step(.65,tone.b)*step(.65,tone.r);
    float3 edgeLight=lerp(hue,float3(1,.91,.82),.055+.17*glint);
    float3 lit=hue*(veil+fall*intensity)+edgeLight*(.13*lip+.30*ember);
    lit*=base*breath*fall*tone.a*lerp(1.42,.81,pearl);
    return float4(saturate(lit),0);
}
// A detached, tapered pinprick. The outer quarter fades completely before
// the quad stops. Only the blade pass uses these texture coordinates.
float4 bladeEmber(float2 coord,float4 tone){
    float2 q=coord-float2(11,0);
    float d=dot(q,q);
    float3 rgb=pow(max(tone.rgb,.001),2.2);
    return float4(tone.a*(rgb*(.28*exp2(-6.0*d)+.52*exp2(-23*d))
           +float3(.9,.78,.56)*.52*exp2(-67*d))*(1-smoothstep(.46,1,d)),0);
}
)";
} // ink
