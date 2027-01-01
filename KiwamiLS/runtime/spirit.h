#pragma once
// The sword is reconstructed at the swap-chain resolution. The first vector
// stores rank, inner gauge, rank timer and elapsed time. The next one holds
// the short Iai state, auto-refill, rank transition and charge progress.
namespace ink {
struct SpiritParams{float rank=0,amount=0,lifetime=0,clock=0,iai=0,recovery=0,blink=0,charge=0;
    float art=0,scars=0,spark=0,reserved=0;};
#define KLS_SPIRIT_PS_BEGIN
inline constexpr char spiritShader[]=R"(
cbuffer KlsHud:register(b0){float4 blade;float4 effect;float4 zanshin;};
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
    float3 steel=float3(.66,.60,.49);
    float3 light=red?float3(1.,.29,.37):rk>1.5?float3(1.,.91,.13):
                 active?float3(.995,.99,.96):steel;
    float3 shadow=red?float3(.56,.036,.12):rk>1.5?float3(.59,.37,.025):
                 active?float3(.52,.51,.47):float3(.26,.24,.21);
    float3 dark=float3(.061,.041,.039);
    float rim=edge(p,0);
    float outer=rim-1.0;
    float core=edge(p,1.35);
    float alpha=lineWeight(outer,aa);
    float3 col=dark;
    float pulse=.5+.5*sin(t*5.4);
    float noise=velvet(p*float2(.116,.196)+float2(-t*.83,t*.8));
    float speck=grain(floor(p*1.3));
    float prog=(p.x-1.4)/167.2;
    // Steel surrounds the inner resource even when the last rank expires.
    float3 edgeMetal=lerp(float3(.28,.24,.20),steel,saturate(.47-p.y*.047+speck*.18));
    col=lerp(col,edgeMetal,lineWeight(rim,aa));
    col=lerp(col,dark,lineWeight(rim+1.02,aa));
    float3 bed=float3(.047,.039,.037)+.036*noise;
    float crest=velvet(float2(p.x*.24-t*.45,p.y*.4-t*.31));
    float shimmer=saturate(.12+noise*.57+crest*.28+speck*.12);
    float head=saturate(prog/max(.015,pc));
    float3 liquid=lerp(float3(.28,.21,.095),float3(.99,.845,.18),
                       saturate(.09+.62*head+shimmer*.52+.046*p.y));
    // In red the resource is full. A warm current moves through the lacquer,
    // independent of how much time is left in the outer blade.
    float wave=sin(prog*14.6-t*4.5)*2.27+sin(prog*7.9-t*2.8)*.94;
    float energy=exp(-abs(wave-p.y)*.89);
    if(red){
        liquid=lerp(float3(.425,.05,.09),float3(1,.355,.385),
                 saturate(.18+.57*prog+shimmer*.35+.055*p.y));
        liquid+=float3(.55,.45,.047)*energy*(1.-smoothstep(.67,1.,prog));
    }
    if(effect.y>0)liquid+=float3(.13,.16,.20)*energy;
    float fill=pc<=0?0:pc>=.999?1:lineWeight((prog-pc)*167.2,aa);
    col=lerp(col,lerp(bed,liquid,fill),lineWeight(core,aa));
    // The level is read on both outside edges. The lit part retreats from
    // the point towards the guard. The dark channel keeps a full red gauge
    // legible even when the red level is about to expire.
    float endX=2.5+167.5*life-.25*p.y;
    float cap=life>=.999?1:1-smoothstep(endX-1.25*aa,endX+1.25*aa,p.x);
    float along=active?cap*smoothstep(-1.6,1.0,p.x):0;
    float urgent=red?1-smoothstep(.016,.127,life):0;
    float beat=.5+.5*sin(8.5*t);
    float weight=along*(.85+.15*noise);
    float3 lit=lerp(shadow,light,.70+.235*noise+.06*pulse);
    float band=lineWeight(abs(rim-1.66)-1.27,aa);
    float edgeHot=lineWeight(abs(rim-1.07)-.44,aa);
    float spine=lineWeight(abs(rim-3.27)-.34,aa);
    float outline=band+.50*spine;
    float3 whiteHot=red?float3(1,.78,.69):float3(1,.972,.805);
    float peak=active?exp(-abs(p.x-endX)*.67)*smoothstep(-.8,.98,rim)*lineWeight(rim-5,aa):0;
    float3 litRim=lit+edgeHot*float3(.09,.15,.12)+urgent*beat*float3(.14,.14,.095);
    float body=weight*outline;
    float trail=active?smoothstep(-2.,3.,p.x)*(life>=.999?1:1-smoothstep(endX-4.,endX+4.,p.x)):0;
    float glow=trail*exp(-abs(rim-2.)*.47)*(.42+.32*noise+.16*pulse+.29*urgent*beat);
    float seep=glow*lineWeight(-rim-.24,aa);
    float inkMask=saturate(max(body,seep));
    col=lerp(col,litRim,saturate(body));
    col+=seep*lit*.105;
    col=lerp(col,whiteHot,peak*.80);
    alpha=max(alpha,max(inkMask,peak*.9));
    // A slender glint follows the inner gauge only, never the rank timer.
    if(!red&&pc>.006&&pc<.997){
        float cut=abs(p.x-(1.4+pc*167.2));
        float needle=lineWeight(cut-.7,aa)*saturate((12.-abs(p.y))*.19);
        float shine=exp(-cut*.81-abs(p.y)*.094);
        col=lerp(col,float3(1,.914,.496),saturate(needle+.37*shine));
        alpha=max(alpha,needle);
    }
    // The two native arts share the guard. The colour of their inlay never
    // replaces the two outer strips used for the lifetime of the blade.
    bool art=zanshin.x>.5,shadowArt=zanshin.x>1.5;
    float3 accent=shadowArt?float3(.73,.57,1):float3(1,.68,.21);
    float3 glint=shadowArt?float3(.91,.86,1):float3(1,.935,.64);
    if(art){
        float u=saturate(prog);
        float beat=sin(u*17.-t*4.7)*.6;
        float slip=smoothstep(.0,.19,u)*(1-smoothstep(.72,1.,u));
        float rib=2.95+beat-.99*slip;
        float threads=exp(-abs(p.y-rib)*1.93);
        if(shadowArt)threads+=exp(-abs(p.y+rib-.46*cos(u*16.+t*4.9))*1.93);
        float sheen=pow(saturate(.5+.5*cos(6.28*u-3.18*t)),4.);
        float spark=exp(-abs(u-(1.-zanshin.z)) * 13.)*zanshin.z;
        float bright=threads*(.48+.25*sheen+.2*noise)+.45*spark;
        float worn=exp(-u*6.5)*(.46+(shadowArt?.18:0.));
        float inner=lineWeight(edge(p,1.48),aa);
        col=lerp(col,accent,saturate((worn+bright)*inner)*.70);
        col+=glint*threads*(.20+.30*sheen+spark*.61)*inner;
    }
    float3 metal=lerp(float3(.43,.34,.21),float3(.97,.93,.79),.52+(.35*cos(p.y*.64))+.1*speck);
    // Original guard silhouette and two interlocked diamonds.
    float guard=segment(p,float2(-1.1,-7.8),float2(-1.1,7.7))-.88;
    guard=min(guard,segment(p,float2(-4,-4.1),float2(-4,4.1))-.57);
    float wings=segment(float2(p.x,abs(p.y)),float2(-4,3.4),float2(2,9.3))-.74;
    guard=min(guard,wings);
    float jewel=abs(abs(p.x+9.05)+abs(p.y)-3.92)*.71-.65;
    float link=abs(abs(p.x+15.7)+abs(p.y)-2.6)*.71-.68;
    guard=min(guard,min(link,jewel));
    guard=min(guard,segment(p,float2(-10,0),float2(-8,0))-.66);
    col=lerp(col,dark,lineWeight(guard-1.18,aa));
    float3 handle=art?lerp(metal,glint,.40):metal;
    col=lerp(col,handle,lineWeight(guard,aa));
    if(art){
        // Inset thread. The profile never changes with count or rank.
        float inlay=exp(-1.06*(abs(p.x+9.05)+abs(p.y)));
        col+=accent*inlay*(1.0+.48*zanshin.z);
        alpha=max(alpha,saturate(inlay*3.1));
    }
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
    float halo=(1-alpha)*saturate(glow*.82+surge*.47);
    col=lerp(col,light,halo>0?(1-alpha)*(1.-peak):0);
    alpha+=halo;
    col+=surge*.46+light*glow*.078;
    col=lerp(col,azure,saturate(iai))+.25*iai;
    alpha=max(alpha,saturate(iai));
    return float4(pow(saturate(col),2.2),saturate(alpha)*borderOut);
}
)";
} // namespace ink
