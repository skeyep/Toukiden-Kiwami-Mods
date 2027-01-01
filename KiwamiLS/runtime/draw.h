#pragma once
#include "engine.h"
#include "hostcombat/geometry.hpp"
#include "type.h"
#include "spirit.h"
#include "aura_shader.h"
#include "guide/atlas.hpp"
#include <d3dcompiler.h>
#include <wrl/client.h>
#pragma comment(lib, "d3dcompiler.lib")

namespace ink {
using namespace engine;
using Microsoft::WRL::ComPtr;
using Color=unsigned;
inline Color rgba(unsigned rgb,int alpha=255){
    return (rgb>>16&255)|(rgb&0xff00)|((rgb&255)<<16)|(std::clamp(alpha,0,255)<<24);
}
struct Point {float x=0,y=0;};
inline Point operator+(Point a,Point b){return {a.x+b.x,a.y+b.y};}
inline Point operator-(Point a,Point b){return {a.x-b.x,a.y-b.y};}
inline Point operator*(Point a,float t){return {a.x*t,a.y*t};}
inline Point interp(Point a,Point b,float t){return a+(b-a)*t;}
inline Point polar(float a,float r){return {cosf(a)*r,sinf(a)*r};}
struct Vertex {float x,y;Color color;float u=0,v=0;};
using Sprite=ki_guide::Sprite;
class Draw {
    ki_guide::Atlas native;
    Font font;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context,commands;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11Buffer> vertex,constants;
    SpiritParams hud;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11BlendState> blend,screen;
    UINT lightBegin=0,lightEnd=0;
    ComPtr<ID3D11DepthStencilState> depth;
    std::vector<Vertex> data;
    static constexpr unsigned capacity=65536;
    bool unavailable=false;
    struct Submitted {
        IDXGISwapChain* target=nullptr; // identity only, never retain a back buffer
        UINT frame=0,width=0,height=0,count=0;
    } last;
    bool init(ID3D11Device* d){
        device=d;d->GetImmediateContext(&context);
        if(!font.init(d))return false;
        if(!native.load(d,dir,engine::simplified))api->log("guide atlas not ready");
        if(!context||FAILED(d->CreateDeferredContext(0,&commands)))return false;
        const std::string source=std::string(spiritShader)+auraShader+R"(
struct V { float4 pos:SV_POSITION;float4 color:COLOR; float2 uv:TEXCOORD0; };
Texture2D tex:register(t0);Texture2D nativeUI:register(t1);SamplerState samp:register(s0);
V v(float2 pos:POSITION,float4 color:COLOR,float2 uv:TEXCOORD0){V o;o.uv=uv;o.pos=float4(pos,0,1);o.color=color;return o;}
float4 ribbon(V x) {
    // u is the local strike age, v follows the temper line on the blade.
    // Colour and intensity are baked at sampling time, so raising the gauge
    // does not recolour an older stroke still fading in the world.
    float u=x.uv.x-6;
    float v=x.uv.y;
    float f=velvet(float2(2.5*u+v*2.5,v*36.0));
    float g=velvet(float2(7.0*u,v*79.0+0.4*sin(u*12)));
    float life=smoothstep(0,.042,u)*(1-smoothstep(.04,1,u));
    float flare=pow(saturate(v),3.8)*(.06+f*.17+g*.16);
    float thread=exp(-abs((v-.853)+(f-.5)*.018)*83);
    float hair=exp(-abs((v-.761)-(g-.5)*.015)*152);
    float light=exp(-abs((v-.855)+(f-.5)*.026)*21);
    float fall=smoothstep(.05,.7,v)*(1-smoothstep(.855,1,v));
    float peak=thread*.86+hair*.18+light*.57;
    float3 rgb=lerp(x.color.rgb,float3(1,1,.975),.68*saturate(peak-.22));
    float alpha=(flare+peak)*fall*life*x.color.a;
    return float4(pow(max(rgb,0.0001),2.2),saturate(alpha));
}
float4 p(V x):SV_TARGET{
    if (x.uv.x>=9.75) return bladeEmber(x.uv,x.color);
    if (x.uv.x>=7.75) return bladeMist(x.uv,x.color);
    if (x.uv.x>=5.8) return ribbon(x);
    if (x.uv.x>=4) return sword(x.uv-float2(4,0));
    float4 tint=float4(pow(max(x.color.rgb,0.000001),2.2),x.color.a);
    if (x.uv.x>=2.0) return nativeUI.SampleLevel(samp,float2(x.uv.x-2,x.uv.y),0)*tint;
    return tint*float4(1,1,1,tex.SampleLevel(samp,x.uv,0).r);
}
)";
        ComPtr<ID3DBlob> a,b,errors;
        auto compile=[&](const char* entry,const char* model,ID3DBlob** blob){
            auto hr=D3DCompile(source.data(),source.size(),nullptr,nullptr,nullptr,entry,model,
                               D3DCOMPILE_OPTIMIZATION_LEVEL3,0,blob,errors.ReleaseAndGetAddressOf());
            if(FAILED(hr)&&errors)api->log("shader %s: %s",entry,(char*)errors->GetBufferPointer());
            return SUCCEEDED(hr);
        };
        if(!compile("v","vs_4_0",&a)||!compile("p","ps_4_0",&b))return false;
        if(FAILED(d->CreateVertexShader(a->GetBufferPointer(),a->GetBufferSize(),nullptr,&vs))||
           FAILED(d->CreatePixelShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&ps)))return false;
        D3D11_INPUT_ELEMENT_DESC el[]={
            {"POSITION",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"COLOR",0,DXGI_FORMAT_R8G8B8A8_UNORM,0,8,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0}};
        if(FAILED(d->CreateInputLayout(el,3,a->GetBufferPointer(),a->GetBufferSize(),&layout)))return false;
        D3D11_BUFFER_DESC buf{};
        buf.ByteWidth=capacity*sizeof(Vertex);buf.Usage=D3D11_USAGE_DYNAMIC;
        buf.BindFlags=D3D11_BIND_VERTEX_BUFFER;buf.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
        if(FAILED(d->CreateBuffer(&buf,nullptr,&vertex)))return false;
        buf.BindFlags=D3D11_BIND_CONSTANT_BUFFER;buf.ByteWidth=sizeof(SpiritParams);
        if(FAILED(d->CreateBuffer(&buf,nullptr,&constants)))return false;
        D3D11_RASTERIZER_DESC rs{};
        rs.FillMode=D3D11_FILL_SOLID;rs.CullMode=D3D11_CULL_NONE;rs.DepthClipEnable=TRUE;
        if(FAILED(d->CreateRasterizerState(&rs,&raster)))return false;
        D3D11_BLEND_DESC bd{};auto& e=bd.RenderTarget[0];e.BlendEnable=TRUE;
        e.SrcBlend=D3D11_BLEND_SRC_ALPHA;e.DestBlend=D3D11_BLEND_INV_SRC_ALPHA;e.BlendOp=D3D11_BLEND_OP_ADD;
        e.SrcBlendAlpha=D3D11_BLEND_ONE;e.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;e.BlendOpAlpha=D3D11_BLEND_OP_ADD;
        e.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
        if(FAILED(d->CreateBlendState(&bd,&blend)))return false;
        // Screen in linear space. The steel and the target alpha survive the light.
        e.SrcBlend=D3D11_BLEND_ONE;e.DestBlend=D3D11_BLEND_INV_SRC_COLOR;
        e.SrcBlendAlpha=D3D11_BLEND_ZERO;e.DestBlendAlpha=D3D11_BLEND_ONE;
        if(FAILED(d->CreateBlendState(&bd,&screen)))return false;
        D3D11_DEPTH_STENCIL_DESC ds{};ds.DepthEnable=FALSE;ds.DepthFunc=D3D11_COMPARISON_ALWAYS;
        if(FAILED(d->CreateDepthStencilState(&ds,&depth)))return false;
        data.reserve(12000);return true;
    }
    void vtx(Point p,Color c){data.push_back({p.x*(2.f/width)-1.f,1.f-p.y*(2.f/720.f),c});}
public:
    void invalidate(){last={};}
    void close(){
        invalidate();
        native.close();font.close();context.Reset();commands.Reset();vertex.Reset();constants.Reset();vs.Reset();ps.Reset();
        layout.Reset();raster.Reset();depth.Reset();blend.Reset();screen.Reset();device.Reset();data.clear();
    }
    float width=1280.f;
    Matrix vp{};
    bool start(IDXGISwapChain* chain,Address p){
        invalidate();
        if(!chain||unavailable||!p)return false;
        DXGI_SWAP_CHAIN_DESC desc{};if(FAILED(chain->GetDesc(&desc))||!desc.BufferDesc.Height)return false;
        if(!device){
            ComPtr<ID3D11Device> d;
            if(FAILED(chain->GetDevice(IID_PPV_ARGS(&d)))||!init(d.Get())){
                api->log("graphics unavailable");unavailable=true;return false;
            }
        }
        width=720.f*desc.BufferDesc.Width/desc.BufferDesc.Height;
        vp=read<Matrix>(ref(p,0x588)+0x100);
        lightBegin=lightEnd=0;
        hud.clock=float(api->frame%24000)/30.f; // Also animate with Gauge=0.
        data.clear();return true;
    }
    unsigned finish(IDXGISwapChain* swap,unsigned frame){
        invalidate();
        return submit(swap,frame,false);
    }
    unsigned replay(IDXGISwapChain* swap,unsigned frame){
        if(last.target!=swap||last.frame!=frame||!last.count||last.count!=data.size())return 0;
        return submit(swap,frame,true);
    }
private:
    unsigned submit(IDXGISwapChain* swap,unsigned frame,bool reuse){
        if(data.empty()||!device||!swap||data.size()>capacity)return 0;
        ComPtr<ID3D11Texture2D> back;ComPtr<ID3D11RenderTargetView> view;
        if(FAILED(swap->GetBuffer(0,IID_PPV_ARGS(&back)))||FAILED(device->CreateRenderTargetView(back.Get(),nullptr,&view)))return 0;
        D3D11_TEXTURE2D_DESC tex{};back->GetDesc(&tex);
        // R26 renders a fresh back buffer. Reuse only our private vertex
        // and constant buffers. Rebind a fresh RTV, leave the host state intact.
        if(reuse){
            if(tex.Width!=last.width||tex.Height!=last.height)return 0;
        }else{
            D3D11_MAPPED_SUBRESOURCE mapped{};
            if(FAILED(commands->Map(vertex.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped)))return 0;
            memcpy(mapped.pData,data.data(),data.size()*sizeof(Vertex));commands->Unmap(vertex.Get(),0);
            if(FAILED(commands->Map(constants.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped)))return 0;
            memcpy(mapped.pData,&hud,sizeof(hud));commands->Unmap(constants.Get(),0);
        }
        commands->PSSetConstantBuffers(0,1,constants.GetAddressOf());
        UINT stride=sizeof(Vertex),offset=0;
        D3D11_VIEWPORT viewport{0,0,float(tex.Width),float(tex.Height),0,1};
        commands->RSSetViewports(1,&viewport);commands->RSSetState(raster.Get());
        commands->OMSetRenderTargets(1,view.GetAddressOf(),nullptr);
        commands->OMSetBlendState(blend.Get(),nullptr,0xffffffff);
        commands->OMSetDepthStencilState(depth.Get(),0);
        commands->IASetInputLayout(layout.Get());
        commands->IASetVertexBuffers(0,1,vertex.GetAddressOf(),&stride,&offset);
        commands->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        commands->VSSetShader(vs.Get(),nullptr,0);commands->PSSetShader(ps.Get(),nullptr,0);
        font.bind(context.Get(),commands.Get());native.bind(commands.Get());
        if(lightEnd>lightBegin){
            if(lightBegin)commands->Draw(lightBegin,0);
            commands->OMSetBlendState(screen.Get(),nullptr,0xffffffff);
            commands->Draw(lightEnd-lightBegin,lightBegin);
            commands->OMSetBlendState(blend.Get(),nullptr,0xffffffff);
            if(data.size()>lightEnd)commands->Draw(UINT(data.size())-lightEnd,lightEnd);
        }else commands->Draw(UINT(data.size()),0);
        ComPtr<ID3D11CommandList> list;
        if(FAILED(commands->FinishCommandList(FALSE,&list)))return 0;
        context->ExecuteCommandList(list.Get(),TRUE);
        if(!reuse)last={swap,frame,tex.Width,tex.Height,UINT(data.size())};
        return last.count;
    }
public:
    bool project(Vec3 p,Point& out)const{
        auto m=vp.m;
        float w=p.x*m[3]+p.y*m[7]+p.z*m[11]+m[15];
        if(w<=45)return false;
        out.x=width*.5f*(1+(p.x*m[0]+p.y*m[4]+p.z*m[8]+m[12])/w);
        out.y=360.f*(1-(p.x*m[1]+p.y*m[5]+p.z*m[9]+m[13])/w);
        return out.x>-width&&out.y>-720&&out.x<width*2&&out.y<1440;
    }
    static wchar_t promptLetter(wchar_t c){
        return engine::simplified?c:ki_guide::Atlas::traditionalLetter(c);
    }
    float measure(const wchar_t* s,float height){
        float w=0;for(;s&&*s;++s)w+=font.get(promptLetter(*s)).w;return w*height/32;
    }
    float label(float x,float y,const wchar_t* s,Color c,float height=15.f,bool shadow=true){
        if(shadow)label(x+1,y+1,s,rgba(0x00020b,int(c>>24)*9/10),height,false);
        float k=height/32.f;
        for(;s&&*s;++s){
            auto g=font.get(promptLetter(*s));
            if(*s!=L' '){
                auto pt=[&](float dx,float dy){
                    float px=x+(dx-2)*k,py=y+(dy-5)*k;
                    data.push_back({px*(2.f/width)-1.f,1.f-py*(2.f/720.f),c,(g.x+dx)/Font::n,(g.y+dy)/Font::n});
                };
                float w=float(g.w+4),h=46;
                pt(0,0);pt(w,0);pt(w,h);pt(0,0);pt(w,h);pt(0,h);
            }
            x+=g.w*k;
        }
        return x;
    }
    void spirit(float x,float y,const SpiritParams& k){
        hud=k;
        auto point=[&](float s,float t){
            data.push_back({(x+s*207.f-26.f)*(2.f/width)-1.f,1.f-(y+t*36.f-18.f)*(2.f/720.f),0xffffffffu,4.f+s,t});
        };
        point(0,0);point(1,0);point(1,1);point(0,0);point(1,1);point(0,1);
    }
    bool sprite(Sprite id,float x,float y,float w,float h,Color tint=0xffffffffu){
        return native.quad(data,width,id,x,y,w,h,tint);
    }
    bool panel(Sprite id,float x,float y,float w,float h,float border,Color tint=0xffffffffu){
        return native.panel(data,width,id,x,y,w,h,border,tint);
    }
    float textWidth(const wchar_t* s,float size){
        float r=0;
        for(;s&&*s;++s){
            const float w=native.advance(*s,size);
            r+=w?w:font.get(*s).w*size/32.f;
        }
        return r;
    }
    float brush(float x,float y,const wchar_t* s,Color c,float size,bool shade=true){
        if(shade)brush(x+1.f,y+1.1f,s,rgba(0x100c09,int(c>>24)*3/4),size,false);
        for(;s&&*s;++s){
            float step=native.glyph(data,width,*s,x,y,size,c);
            if(step)x+=step;
            else {wchar_t unit[]={*s,0}; x=label(x,y,unit,c,size,false);}
        }
        return x;
    }
    void tri(Point a,Point b,Point c,Color x,Color y,Color z){vtx(a,x);vtx(b,y);vtx(c,z);}
    void tri(Point a,Point b,Point c,Color col){tri(a,b,c,col,col,col);}
    void quad(Point a,Point b,Point c,Point d,Color i,Color j,Color k,Color l){
        tri(a,b,c,i,j,k);tri(a,c,d,i,k,l);
    }
    void ribbon(Point a,Point b,Point c,Point d,Color i,Color j,float u,float v){
        auto add=[&](Point p,Color col,float x,float y){
            data.push_back({p.x*(2.f/width)-1.f,1.f-p.y*(2.f/720.f),col,6+x,y});
        };
        add(a,i,u,0);add(b,i,u,1);add(c,j,v,1);
        add(a,i,u,0);add(c,j,v,1);add(d,j,v,0);
    }
    void beginLight(){lightBegin=UINT(data.size());}
    void endLight(){lightEnd=UINT(data.size());}
    void lightPatch(Point a,Point b,Point c,Point d,Color ca,Color cb,float u0,float u1,float v0,float v1){
        auto push=[&](Point xy,Color col,float u,float v){
            data.push_back({xy.x*(2.f/width)-1.f,1.f-xy.y*(2.f/720.f),col,u,v});
        };
        push(a,ca,u0,v0);push(b,ca,u0,v1);push(c,cb,u1,v1);
        push(a,ca,u0,v0);push(c,cb,u1,v1);push(d,cb,u1,v0);
    }
    void rect(float x,float y,float r,float b,Color c,float slant=0.f){
        quad({x+slant,y},{r+slant,y},{r,b},{x,b},c,c,c,c);
    }
    void line(Point a,Point b,float thickness,Color c){
        auto d=b-a;float l=sqrtf(d.x*d.x+d.y*d.y);if(l<.0001f)return;
        Point n=Point{-d.y,d.x}*(.5f*thickness/l);
        quad(a+n,a-n,b-n,b+n,c,c,c,c);
    }
    void circle(Point p,float r,Color a,Color b,int n=36){
        auto prev=p+Point{r,0};for(int i=1;i<=n;i++){
            auto now=p+polar(i*6.2831853f/n,r);tri(p,prev,now,a,b,b);prev=now;
        }
    }
    void ring(Point p,float r,float t,Color c,float ratio=1.f,int n=48){
        auto prev=Point{1,0};for(int i=1;i<=n;i++){
            auto now=polar(i*6.2831853f*ratio/n,1);
            quad(p+prev*r,p+prev*(r-t),p+now*(r-t),p+now*r,c,c,c,c);prev=now;
        }
    }
};
} // namespace ink
