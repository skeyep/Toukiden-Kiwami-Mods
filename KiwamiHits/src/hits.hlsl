// Glyph distance field and original critical-hit streaks. Premultiplied RGBA.
Texture2D<float> atlas:register(t0);
SamplerState bilinear:register(s0);
struct V { float2 xy : POSITION; float2 uv : TEXCOORD0; float4 style : TEXCOORD1; };
struct P { float4 xy : SV_Position; float2 uv : TEXCOORD0; float4 style : TEXCOORD1; };
P vs(V v) { P o; o.xy=float4(v.xy,0,1);o.uv=v.uv;o.style=v.style;return o; }
float4 over(float4 front,float4 back) { return front + back*(1-front.a); }
float4 layer(float3 color,float alpha) { return float4(color*alpha,alpha); }
float4 ps(P v) : SV_Target {
    float k=v.style.x, fade=v.style.y, span=abs(v.style.z), t=v.style.w;
    float4 o=0;
    float2 uv=v.uv;
    if(k<3.5) {
        bool number=k==1||k==3;
        bool crit=k>1.5;
        float sd=(atlas.SampleLevel(bilinear,uv,0)-.5)*24;
        float y=frac(uv.y*ROWS);
        float face=(sd+(number?.22:.07))*span;
        float edge=sd+(number?5.0:6.0);
        float outer=smoothstep(-.78,.72,edge*span);
        float fill=smoothstep(-.58,.58,face);
        float shadow=(atlas.SampleLevel(bilinear,uv-float2(1.5/SHEETW,4.0/SHEETH),0)-.5)*24;
        float body=smoothstep(-2.1,1.6,(shadow+(number?5.1:6.1))*span);
        float3 edgeColor=crit?float3(.21,.037,.026):float3(.077,.049,.040);
        float3 paper=lerp(float3(1,.999,.955),float3(.945,.885,.746),smoothstep(.44,.9,y));
        float3 gold=lerp(float3(1,.997,.82),float3(1,.75,.235),smoothstep(.29,.62,y));
        gold=lerp(gold,float3(1,.52,.075),smoothstep(.62,.87,y));
        float3 amber=lerp(float3(1,1,.90),float3(1,.91,.37),smoothstep(.27,.47,y));
        amber=lerp(amber,float3(1,.365,.075),smoothstep(.51,.83,y));
        float3 faceColor=number?(crit?amber:gold):(crit?lerp(paper,float3(1,.80,.48),.31):paper);
        float spec=saturate(1-abs(y-.36)*34)*.16;
        faceColor=lerp(faceColor,1,saturate(t*.27+spec));
        o=layer(float3(.021,.012,.016),body*.86);
        if(crit) o=over(layer(float3(1,.245,.037),smoothstep(-2.25,.45,edge*span)*.86),o);
        o=over(layer(edgeColor,outer),o);
        o=over(layer(faceColor,fill),o);
    } else {
        // Local coordinates in [-1,1]^2. Sharply tapered brush cuts and ember glints.
        float2 q=abs(uv);
        if(k<4.5) {
            float taper=saturate(1-q.x);
            float a=q.y/(.012+pow(taper,.68));
            float glow=exp2(-a*a*5)*smoothstep(0,.26,taper);
            float stripe=1-smoothstep(.13,.24,a);
            float glint=1-smoothstep(.03,.095,a);
            o=layer(float3(1,.025,.045),glow*.86);
            o=over(layer(float3(1,.32,.04),stripe),o);
            o=over(layer(float3(1,.994,.85),glint),o);
        } else if(k<5.5) {
            float d=dot(uv,uv);
            float bloom=exp2(-8*d);
            float star=pow(saturate(1-q.x),3)*exp2(-abs(q.y)*24)+
                       pow(saturate(1-q.y),3)*exp2(-abs(q.x)*24);
            o=layer(float3(1,.21,.024),bloom*.69);
            o=over(layer(float3(1,.815,.24),saturate(star*3)),o);
            o=over(layer(float3(1,1,.935),saturate(star*1.75)),o);
        } else {
            float a=saturate((1-q.x-q.y)*3.5);
            o=layer(lerp(float3(1,.31,.052),float3(1,.97,.63),t),a);
        }
    }
    if(v.style.z<0 && o.a>.0001) {
        // Backbuffer is sRGB, but palette and typographic antialias are specified in display space.
        float3 rgb=saturate(o.rgb/o.a);
        o.rgb=pow(rgb,2.2)*o.a;
    }
    return o*fade;
}
