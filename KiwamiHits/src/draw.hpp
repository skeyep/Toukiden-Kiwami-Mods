#pragma once
#include <d3d11.h>
#include <wrl/client.h>
#include "layout.hpp"
#include "kh_vs.h"
#include "kh_ps.h"

namespace kh::ui {
using Microsoft::WRL::ComPtr;
struct Renderer {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> immediate,pipe;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11ShaderResourceView> atlas;
    ComPtr<ID3D11SamplerState> sampler;
    ComPtr<ID3D11Buffer> stream;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11DepthStencilState> depth;
    ComPtr<ID3D11BlendState> blend;
    bool ready=false;

    HRESULT create(ID3D11Device* gpu,HMODULE owner) noexcept {
        #define KH_CHECK(expr) do{ HRESULT hr_=(expr); if(FAILED(hr_)){report("D3D line=%d hr=%08lx",__LINE__,(unsigned long)hr_);return hr_;} }while(0)
        device=gpu;
        gpu->GetImmediateContext(&immediate);
        if(!immediate)return E_FAIL;
        KH_CHECK(gpu->CreateDeferredContext(0,&pipe));
        KH_CHECK(gpu->CreateVertexShader(KHVertex,sizeof(KHVertex),nullptr,&vs));
        KH_CHECK(gpu->CreatePixelShader(KHPixel,sizeof(KHPixel),nullptr,&ps));
        constexpr D3D11_INPUT_ELEMENT_DESC decl[]{
            {"POSITION",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,8,D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",1,DXGI_FORMAT_R32G32B32A32_FLOAT,0,16,D3D11_INPUT_PER_VERTEX_DATA,0}
        };
        KH_CHECK(gpu->CreateInputLayout(decl,3,KHVertex,sizeof(KHVertex),&layout));
        HRSRC res=FindResourceW(owner,MAKEINTRESOURCEW(301),RT_RCDATA);
        if(!res || SizeofResource(owner,res)!=sheetWidth*sheetHeight) return E_FAIL;
        HGLOBAL blob=LoadResource(owner,res);
        const void* data=blob?LockResource(blob):nullptr;
        if(!data)return E_FAIL;
        D3D11_TEXTURE2D_DESC tex{};
        tex.Width=sheetWidth;tex.Height=sheetHeight;tex.MipLevels=tex.ArraySize=1;
        tex.Format=DXGI_FORMAT_R8_UNORM;tex.SampleDesc.Count=1;
        tex.BindFlags=D3D11_BIND_SHADER_RESOURCE;tex.Usage=D3D11_USAGE_IMMUTABLE;
        D3D11_SUBRESOURCE_DATA content{data,sheetWidth,0};
        ComPtr<ID3D11Texture2D> texture;
        KH_CHECK(gpu->CreateTexture2D(&tex,&content,&texture));
        KH_CHECK(gpu->CreateShaderResourceView(texture.Get(),nullptr,&atlas));
        D3D11_SAMPLER_DESC samp{};
        samp.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        samp.AddressU=samp.AddressV=samp.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
        samp.ComparisonFunc=D3D11_COMPARISON_NEVER;samp.MaxAnisotropy=1;
        KH_CHECK(gpu->CreateSamplerState(&samp,&sampler));
        D3D11_BUFFER_DESC buffer{};
        buffer.ByteWidth=sizeof(Vertex)*maxQuads*6;buffer.Usage=D3D11_USAGE_DYNAMIC;
        buffer.BindFlags=D3D11_BIND_VERTEX_BUFFER;buffer.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
        KH_CHECK(gpu->CreateBuffer(&buffer,nullptr,&stream));
        D3D11_RASTERIZER_DESC rs{};
        rs.FillMode=D3D11_FILL_SOLID;rs.CullMode=D3D11_CULL_NONE;rs.DepthClipEnable=TRUE;
        KH_CHECK(gpu->CreateRasterizerState(&rs,&raster));
        D3D11_DEPTH_STENCIL_DESC ds{};
        ds.DepthFunc=D3D11_COMPARISON_ALWAYS;
        KH_CHECK(gpu->CreateDepthStencilState(&ds,&depth));
        D3D11_BLEND_DESC b{};
        auto& t=b.RenderTarget[0];
        t.BlendEnable=TRUE;
        t.SrcBlend=t.SrcBlendAlpha=D3D11_BLEND_ONE;
        t.DestBlend=t.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;
        t.BlendOp=t.BlendOpAlpha=D3D11_BLEND_OP_ADD;
        t.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_RED|D3D11_COLOR_WRITE_ENABLE_GREEN|D3D11_COLOR_WRITE_ENABLE_BLUE;
        KH_CHECK(gpu->CreateBlendState(&b,&blend));
        ready=true;
        return S_OK;
        #undef KH_CHECK
    }
    bool draw(HMODULE owner,ID3D11Texture2D* target,const D3D11_TEXTURE2D_DESC& desc,const Quads& q) noexcept {
        if(!target || !q.count) return false;
        ComPtr<ID3D11Device> gpu;
        target->GetDevice(&gpu);
        if(!gpu)return false;
        if(device.Get()!=gpu.Get()){
            *this=Renderer{};
            HRESULT hr=create(gpu.Get(),owner);
            report("D3D11 %ux%u format=%u flags=%x glyphs=%u hr=%08lx",desc.Width,desc.Height,unsigned(desc.Format),
                   gpu->GetCreationFlags(),unsigned(std::size(glyphs)),(unsigned long)hr);
        }
        if(!ready)return false;
        // Never retain the backbuffer across frames, ResizeBuffers or Alt-Enter.
        ComPtr<ID3D11RenderTargetView> view;
        if(FAILED(gpu->CreateRenderTargetView(target,nullptr,&view))) return false;
        D3D11_MAPPED_SUBRESOURCE map{};
        if(FAILED(pipe->Map(stream.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&map)))return false;
        std::memcpy(map.pData,q.verts,sizeof(Vertex)*q.count);
        pipe->Unmap(stream.Get(),0);
        unsigned stride=sizeof(Vertex),offset=0;
        D3D11_VIEWPORT vp{0,0,float(desc.Width),float(desc.Height),0,1};
        pipe->OMSetRenderTargets(1,view.GetAddressOf(),nullptr);
        pipe->OMSetBlendState(blend.Get(),nullptr,~0u);
        pipe->OMSetDepthStencilState(depth.Get(),0);
        pipe->RSSetState(raster.Get());
        pipe->RSSetViewports(1,&vp);
        pipe->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        pipe->IASetInputLayout(layout.Get());
        pipe->IASetVertexBuffers(0,1,stream.GetAddressOf(),&stride,&offset);
        pipe->VSSetShader(vs.Get(),nullptr,0);
        pipe->PSSetShader(ps.Get(),nullptr,0);
        pipe->PSSetShaderResources(0,1,atlas.GetAddressOf());
        pipe->PSSetSamplers(0,1,sampler.GetAddressOf());
        pipe->Draw(q.count,0);
        ComPtr<ID3D11CommandList> list;
        if(FAILED(pipe->FinishCommandList(FALSE,&list)))return false;
        immediate->ExecuteCommandList(list.Get(),TRUE);
        return true;
    }
};
} // namespace kh::ui
