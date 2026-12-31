#pragma once
// The sword is reconstructed at the swap-chain resolution. The first vector
// stores rank, inner gauge, rank timer and elapsed time. The next one holds
// the short Iai state, auto-refill, rank transition and charge progress.
namespace ink {
struct SpiritParams{float rank=0,amount=0,lifetime=0,clock=0,iai=0,recovery=0,blink=0,charge=0;};
#define KLS_SPIRIT_PS_BEGIN
inline constexpr char spiritShader[]=R"(
cbuffer KlsHud:register(b0){float4 blade;float4 effect;};
float lineWeight(float dist,float feather){
    return saturate(0.5-dist/feather);
}
float segment(float2 p,float2 a,float2 b){
    float2 b1=b-a, p1=p-a;
    return length(p1-b1*saturate(dot(p1,b1)/max(.00001,dot(b1,b1))));
}
float grain(float2 p){
    float3 k=frac(float3(p.x,p.y,p.x)*float3(.1031,.1030,.0973));
    k+=dot(k,k.yzx+33.33);
    return frac((k.x+k.y)*k.z);
}
float velvet(float2 p){
    float2 ij=floor(p),f=frac(p);
    f=f*f*(3-2*f);
    return lerp(lerp(grain(ij),grain(ij+float2(1,0)),f.x),
                lerp(grain(ij+float2(0,1)),grain(ij+1),f.x),f.y);
}
float edge(float2 p,float inset){
    // Blade back, the flat below it, and the curved edge to the kissaki.
    float dy=abs(p.y)-6+inset;
    float bend=length(max(float2(0,0),p-float2(158,-6)))-12+inset;
    return max(max(dy,bend),inset-p.x);
}
float4 sword(float2 local){
    float2 p=local*float2(207,36)-float2(26,18);
    float aa=clamp(fwidth(p.x),.38,1.35);
    float rk=blade.x,pc=blade.y,life=blade.z,t=blade.w;
    bool active=rk>.5;
    bool red=rk>2.5;
    float flash=effect.z;
    float2 q=float2(p.x,p.y);
    float3 steel=float3(.68,.625,.51);
    float3 light=red?float3(1,.21,.29):rk>1.5?float3(1,.87,.055):
                 active?float3(.98,.99,1):steel;
    float3 shadow=red?float3(.46,.02,.10):rk>1.5?float3(.56,.40,.03):
                 active?float3(.48,.47,.48):float3(.26,.24,.21);
    float3 dark=float3(.056,.034,.043);
    float outer=edge(p,-1.5);
    float rim=edge(p,0);
    float core=edge(p,1.45);
    float alpha=lineWeight(outer,aa);
    float3 col=dark;
    float pulse=.5+.5*sin(t*5.4);
    float noise=velvet(p*float2(.113,.2)+float2(-t*.83,t*.8));
    float speck=grain(floor(p*1.3));
    float range=active?(.49+.31*life+.1*pulse):.16;
    float glow=(active?1:0)*exp(-abs(rim)*.26)*(.54+.3*noise+.16*pulse);
    float3 outline=lerp(shadow,light,saturate(.41-p.y*.074+noise*.42));
    col=lerp(col,outline,lineWeight(rim-.4,aa));
    col=lerp(col,dark,lineWeight(rim+1.05,aa));
    float prog=(p.x-2)/166;
    float endcap=active?1-smoothstep(life-.003,life+.004,prog):0;
    float remain=active?lerp(.24,1.0,endcap):.72;
    float3 band=lerp(shadow,light,.8)*remain;
    col=lerp(col,band,lineWeight(rim-.32,aa)*lineWeight(-rim-1.12,aa));
    float3 bed=float3(.056,.049,.047)+.032*noise;
    float crest=velvet(float2(p.x*.28-t*.45,p.y*.4-t*.31));
    float shimmer=saturate(.19+noise*.66+crest*.46+speck*.09);
    float wave=sin(prog*12.566-t*5.1)*1.7+sin(prog*25.133-t*7.1)*.84;
    float energy=exp(-abs(wave-p.y)*.98);
    float3 liquid=lerp(shadow,light,saturate(shimmer-.07*p.y));
    if(!active)liquid=lerp(float3(.34,.36,.39),float3(.85,.84,.77),
            saturate(.12+shimmer*.66-.06*p.y+speck*.065));
    if(rk>.5&&rk<1.5)liquid=lerp(float3(.24,.25,.30),light,saturate(
        (crest+noise)*.78+.21*p.y+speck*.24-.2));
    if(red)liquid=lerp(float3(.59,.064,.18),float3(1,.34,.40),shimmer-.2)+
                 energy*float3(.50,.37,.01);
    if(effect.y>0)liquid+=float3(.22,.32,.49)*energy;
    float fill=pc<=0?0:pc>=.999?1:lineWeight(prog-pc,.0055*aa);
    col=lerp(col,lerp(bed,liquid,fill),lineWeight(core,aa));
    if(active)col+=light*(.17+.28*noise)*lineWeight(abs(rim)-.7,aa);
    // The timer runs on the lower edge, independent from the resource inside.
    if(active&&life>0&&life<.998){
        float hair=abs(p.x-(life*157+3));
        float gleam=lineWeight(hair-.63,aa)*saturate(1.3-abs(p.y)*.111);
        col=lerp(col,light+float3(.16,.17,.15),gleam);
        alpha=max(alpha,gleam);
    }
    float3 metal=lerp(float3(.43,.34,.21),float3(.97,.93,.79),.52+(.35*cos(p.y*.64))+.1*speck);
    // Original guard silhouette and two interlocked diamonds.
    float2 a=float2(-1.2,0);
    float guard=segment(p,float2(-1.1,-7.8),float2(-1.1,7.7))-.88;
    guard=min(guard,segment(p,float2(-4,-4.1),float2(-4,4.1))-.57);
    float wings=segment(float2(p.x,abs(p.y)),float2(-4,3.4),float2(2,9.3))-.74;
    guard=min(guard,wings);
    float jewel=abs(abs(p.x+9.05)+abs(p.y)-3.92)*.71-.65;
    float link=abs(abs(p.x+15.7)+abs(p.y)-2.6)*.71-.68;
    guard=min(guard,min(link,jewel));
    guard=min(guard,segment(p,float2(-10,0),float2(-8,0))-.66);
    col=lerp(col,dark,lineWeight(guard-1.18,aa));
    col=lerp(col,metal,lineWeight(guard,aa));
    alpha=max(alpha,lineWeight(guard-1.18,aa));
    float charge=effect.w;
    if(charge>.1){
        float spark=exp(-.23*length(p-float2(4+charge*152,0)));
        col+=float3(.89,.60,.19)*spark;
        alpha=max(alpha,spark);
    }
    float h=exp(-.13*length((p+float2(5,0))*float2(.68,1)));
    float iai=effect.x>0?(.78+.22*pulse)*h:0;
    float3 azure=float3(.09,.74,1);
    if(effect.x>0){
        float arc=abs(length(p+float2(5,0))-9.8);
        float u=(atan2(p.x+5,-p.y)+6.2831853)/6.2831853;
        iai+=lineWeight(arc-.73,aa)*step(frac(u),effect.x);
    }
    float surge=saturate(flash*1.33*exp(-.016*abs((1-flash)*212-p.x)));
    float borderOut=(1-smoothstep(11.0,17.7,abs(p.y)))*smoothstep(-25.8,-19.,p.x)*(1-smoothstep(172.,180.8,p.x));
    surge*=exp(-.18*max(0,outer));
    float halo=(1-alpha)*saturate(glow*range+surge*.47);
    col=lerp(col,light,halo>0?1-alpha:0);
    alpha+=halo;
    col+=surge*.46+light*glow*.078;
    col=lerp(col,azure,saturate(iai))+.25*iai;
    alpha=max(alpha,saturate(iai));
    return float4(pow(saturate(col),2.2),saturate(alpha)*borderOut);
}
)";
} // namespace ink
