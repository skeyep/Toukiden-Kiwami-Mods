// Independent D3D11 WARP smoke test. No interaction with the game or its window.
#include "atlas.hpp"
#include <d3dcompiler.h>
#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"d3dcompiler.lib")
using Microsoft::WRL::ComPtr;
using namespace ki_guide;
struct Vertex {float x,y;unsigned color;float u=0,v=0;};
static constexpr unsigned white=0xffffffffu,dark=0xff14213bu,gold=0xff53ccffu;
int wmain(int argc,wchar_t** argv){
    if(argc<2)return 2;
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx,commands;
    HRESULT hr=D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&dev,nullptr,&ctx);
    assert(SUCCEEDED(hr));assert(SUCCEEDED(dev->CreateDeferredContext(0,&commands)));
    auto dir=std::filesystem::current_path().parent_path().wstring();
    Atlas a;assert(!a.ready());assert(!a.load(dev.Get(),dir+L"\\absent"));
    assert(a.load(dev.Get(),dir));assert(a.ready());
    assert(a.advance(L'斩',19.f,false)==0.f&&a.advance(L'斩',18.f)==18.f);
    assert(a.advance(L'斬',18.f)==18.f&&a.advance(L'斬',18.f,false)==18.f);
    assert(a.advance(wchar_t(0xffff),19.f)==0.f);
    for(auto id:{Sprite::A,Sprite::B,Sprite::X,Sprite::Y})assert(Atlas::rect(id).w==40&&Atlas::rect(id).h==40);
    assert(Atlas::button(L"RT")==Sprite::RT&&Atlas::button(L"LT")==Sprite::LT);
    assert(Atlas::button(L"AA")==Sprite::None&&Atlas::button(L"")==Sprite::None);
    std::vector<Vertex> vs;
    assert(!a.quad(vs,1280,Sprite::None,0,0,16,16));
    assert(!a.quad(vs,1280,Sprite::Count,0,0,16,16));
    auto label=[&](float x,float y,const wchar_t* s,unsigned color,float h){
        for(;*s;s++){
            float adv=a.glyph(vs,1280,*s,x,y,h,color);assert(adv>0&&adv==a.advance(*s,h));
            x+=adv;
        }
        return x;
    };
    auto tile=[&](Sprite id,float x,float y,float w,float h,unsigned col=white){
        assert(a.quad(vs,1280,id,x,y,w,h,col));
    };
    assert(a.panel(vs,1280,Sprite::Paper,36,34,632,414,26));
    assert(vs.size()==54);
    tile(Sprite::Ink,58,50,312,49);
    label(78,59,L"太 刀",gold,26);
    label(181,62,L"基础刀法",white,21);
    tile(Sprite::GoldRule,70,99,559,20);
    const wchar_t* keys[]={L"Y",L"B",L"RT",L"LT",L"RB",L"LB",L"LS",L"RS"};
    const wchar_t* hints[]={L"踏步斩",L"突刺接上捞斩",L"气刃斩",L"集中模式",L"收刀冲刺",L"重置视角",L"鬼祓",L"切换指南页"};
    const wchar_t* other[]={L"L",L"P",L"'",L"V",L"空格",L"左 Shift",L"空格",L"F1"};
    for(int i=0;i<8;++i){
        auto id=Atlas::button(keys[i]);float y=124+37.f*i,h=i>=2&&i<6?19.f:24.f;
        tile(id,82,y,h*Atlas::aspect(id),h);
        label(167,y+1,other[i],dark,19);
        label(322,y+1,hints[i],dark,19);
        tile(Sprite::Rule,75,y+29,550,1,0x88001c4bu);
    }
    tile(Sprite::Brush,682,65,559,44);
    label(790,76,L"用",dark,21);tile(Sprite::Y,815,77,20,20);
    label(842,76,L"與",dark,21);tile(Sprite::B,866,77,20,20);
    label(895,76,L"施展多样化的连击",dark,21);
    tile(Sprite::Separator,704,142,490,34);
    label(790,148,L"太刀 气刃斩 逆袈裟斩",white,17);
    for(int j=0;j<4;++j){
        auto id=Sprite(unsigned(Sprite::InkX)+j);
        tile(id,710+j*68.f,210,54,54);
    }
    tile(Sprite::Ring,994,208,54,54);
    tile(Sprite::Blade,1064,208,54,54);
    tile(Sprite::BladeWhite,1134,208,54,54);
    tile(Sprite::Bar,720,301,364,35);tile(Sprite::Star,1116,290,62,62);
    tile(Sprite::Stroke,710,374,248,65);
    label(738,390,L"练气解放无双斩",dark,17);
    assert(a.panel(vs,1280,Sprite::Frame,1002,375,201,66,14));
    label(1047,397,L"特殊纳刀",gold,22);
    for(unsigned i=1;i<unsigned(Sprite::Count);i++){
        auto id=Sprite(i);float x=48+68.f*((i-1)%17),y=518+71.f*((i-1)/17);
        float aspect=Atlas::aspect(id),height=(std::min)(48.f,62.f/aspect);
        tile(id,x,y,aspect*height,height);
    }
    for(auto& v:vs)assert(v.u>=2.f&&v.u<=3.f&&v.v>=0.f&&v.v<=1.f&&std::isfinite(v.x)&&std::isfinite(v.y));
    constexpr char src[]=R"(
struct V { float4 pos:SV_POSITION;float4 color:COLOR;float2 uv:TEXCOORD0;};
Texture2D tex:register(t0);Texture2D nativeUI:register(t1);SamplerState samp:register(s0);
V v(float2 pos:POSITION,float4 color:COLOR,float2 uv:TEXCOORD0){V o;o.uv=uv;o.pos=float4(pos,0,1);o.color=color;return o;}
float4 p(V x):SV_TARGET{
    if(x.uv.x>=2)return nativeUI.Sample(samp,float2(x.uv.x-2,x.uv.y))*float4(pow(max(x.color.rgb,0.000001),2.2),x.color.a);
    return float4(pow(max(x.color.rgb,0.000001),2.2),x.color.a*tex.Sample(samp,x.uv).r);
})";
    ComPtr<ID3DBlob> vBlob,pBlob,log;
    assert(SUCCEEDED(D3DCompile(src,sizeof(src)-1,nullptr,nullptr,nullptr,"v","vs_4_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&vBlob,&log)));
    hr=D3DCompile(src,sizeof(src)-1,nullptr,nullptr,nullptr,"p","ps_4_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&pBlob,log.ReleaseAndGetAddressOf());
    if(log)std::cerr<<static_cast<char*>(log->GetBufferPointer());assert(SUCCEEDED(hr));
    ComPtr<ID3D11VertexShader> vShader;
    ComPtr<ID3D11PixelShader> pShader;
    assert(SUCCEEDED(dev->CreateVertexShader(vBlob->GetBufferPointer(),vBlob->GetBufferSize(),nullptr,&vShader)));
    assert(SUCCEEDED(dev->CreatePixelShader(pBlob->GetBufferPointer(),pBlob->GetBufferSize(),nullptr,&pShader)));
    D3D11_INPUT_ELEMENT_DESC fields[]={
        {"POSITION",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"COLOR",0,DXGI_FORMAT_R8G8B8A8_UNORM,0,8,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0}};
    ComPtr<ID3D11InputLayout> layout;
    assert(SUCCEEDED(dev->CreateInputLayout(fields,3,vBlob->GetBufferPointer(),vBlob->GetBufferSize(),&layout)));
    D3D11_BUFFER_DESC bd{};bd.ByteWidth=UINT(vs.size()*sizeof(Vertex));bd.BindFlags=D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA init{vs.data(),0,0};ComPtr<ID3D11Buffer> vb;
    assert(SUCCEEDED(dev->CreateBuffer(&bd,&init,&vb)));
    D3D11_TEXTURE2D_DESC td{};td.Width=1280;td.Height=720;td.MipLevels=td.ArraySize=td.SampleDesc.Count=1;
    td.Format=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;td.BindFlags=D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> rt,readback;ComPtr<ID3D11RenderTargetView> view;
    assert(SUCCEEDED(dev->CreateTexture2D(&td,nullptr,&rt)));
    assert(SUCCEEDED(dev->CreateRenderTargetView(rt.Get(),nullptr,&view)));
    td.Usage=D3D11_USAGE_STAGING;td.BindFlags=0;td.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    assert(SUCCEEDED(dev->CreateTexture2D(&td,nullptr,&readback)));
    D3D11_BLEND_DESC blend{};auto& e=blend.RenderTarget[0];e.BlendEnable=TRUE;
    e.SrcBlend=D3D11_BLEND_SRC_ALPHA;e.DestBlend=D3D11_BLEND_INV_SRC_ALPHA;e.BlendOp=D3D11_BLEND_OP_ADD;
    e.SrcBlendAlpha=D3D11_BLEND_ONE;e.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;e.BlendOpAlpha=D3D11_BLEND_OP_ADD;
    e.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
    ComPtr<ID3D11BlendState> bs;assert(SUCCEEDED(dev->CreateBlendState(&blend,&bs)));
    D3D11_SAMPLER_DESC sd{};sd.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;sd.MaxLOD=D3D11_FLOAT32_MAX;sd.ComparisonFunc=D3D11_COMPARISON_NEVER;
    ComPtr<ID3D11SamplerState> ss;assert(SUCCEEDED(dev->CreateSamplerState(&sd,&ss)));
    float bg[]={.029f,.043f,.059f,1.f};commands->ClearRenderTargetView(view.Get(),bg);
    D3D11_VIEWPORT area{0,0,1280,720,0,1};commands->RSSetViewports(1,&area);
    commands->OMSetRenderTargets(1,view.GetAddressOf(),nullptr);
    commands->OMSetBlendState(bs.Get(),nullptr,0xffffffff);
    commands->IASetInputLayout(layout.Get());UINT stride=sizeof(Vertex),offset=0;
    commands->IASetVertexBuffers(0,1,vb.GetAddressOf(),&stride,&offset);
    commands->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    commands->VSSetShader(vShader.Get(),nullptr,0);commands->PSSetShader(pShader.Get(),nullptr,0);
    commands->PSSetSamplers(0,1,ss.GetAddressOf());a.bind(commands.Get());
    commands->Draw(UINT(vs.size()),0);
    ComPtr<ID3D11CommandList> list;assert(SUCCEEDED(commands->FinishCommandList(FALSE,&list)));
    ctx->ExecuteCommandList(list.Get(),TRUE);
    ctx->CopyResource(readback.Get(),rt.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};assert(SUCCEEDED(ctx->Map(readback.Get(),0,D3D11_MAP_READ,0,&mapped)));
    std::ofstream file(std::filesystem::path(argv[1]),std::ios::binary);
    for(unsigned y=0;y<720;++y)file.write(static_cast<const char*>(mapped.pData)+y*mapped.RowPitch,1280*4);
    file.flush();assert(file.good());ctx->Unmap(readback.Get(),0);
    a.close();assert(!a.ready()&&a.advance(L'氣',20)==0);
    std::cout<<"WARP rendered "<<vs.size()/6<<" quads incl "<<unsigned(Sprite::Count)-1<<" sprites\n";
}
