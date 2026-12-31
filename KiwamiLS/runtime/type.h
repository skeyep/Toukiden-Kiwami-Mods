#pragma once
#include "engine.h"
#include <wrl/client.h>
#include <unordered_map>
namespace ink {
using Microsoft::WRL::ComPtr;
struct Font {
    static constexpr int n=2048,tile=48,line=42;
    struct Cell{int x=0,y=0,w=0;};
    HDC dc=nullptr;HFONT font=nullptr;HBITMAP dib=nullptr;
    void* raw=nullptr;
    HGDIOBJ priorBitmap=nullptr,priorFont=nullptr;
    ComPtr<ID3D11Texture2D> atlas;
    ComPtr<ID3D11ShaderResourceView> view;
    ComPtr<ID3D11SamplerState> sampler;
    std::unordered_map<wchar_t,Cell> cells;
    std::vector<BYTE> bytes;
    bool dirty=false;
    void close(){
        if(dc){SelectObject(dc,priorFont);SelectObject(dc,priorBitmap);DeleteDC(dc);dc=nullptr;}
        if(dib){DeleteObject(dib);dib=nullptr;}
        if(font){DeleteObject(font);font=nullptr;}
        atlas.Reset();view.Reset();sampler.Reset();
    }
    ~Font(){close();}
    bool init(ID3D11Device* d){
        bytes.resize(n*n);
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width=desc.Height=n;desc.MipLevels=desc.ArraySize=1;desc.Format=DXGI_FORMAT_R8_UNORM;
        desc.SampleDesc.Count=1;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        if(FAILED(d->CreateTexture2D(&desc,nullptr,&atlas))||
           FAILED(d->CreateShaderResourceView(atlas.Get(),nullptr,&view)))return false;
        D3D11_SAMPLER_DESC opt{};opt.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        opt.AddressU=opt.AddressV=opt.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
        opt.MaxLOD=D3D11_FLOAT32_MAX;opt.ComparisonFunc=D3D11_COMPARISON_NEVER;
        if(FAILED(d->CreateSamplerState(&opt,&sampler)))return false;
        BITMAPINFO bi{};auto& b=bi.bmiHeader;
        b.biSize=sizeof(b);b.biWidth=tile;b.biHeight=-tile;b.biPlanes=1;b.biBitCount=32;
        dc=CreateCompatibleDC(nullptr);
        dib=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&raw,nullptr,0);
        font=CreateFontW(-32,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
        if(!dc||!font||!dib||!raw)return false;
        priorBitmap=SelectObject(dc,dib);priorFont=SelectObject(dc,font);
        SetBkMode(dc,TRANSPARENT);SetTextColor(dc,0xffffff);
        for(int y=0;y<8;++y)for(int x=0;x<8;++x)bytes[y*n+x]=255;
        dirty=true;return true;
    }
    Cell get(wchar_t ch){
        if(auto i=cells.find(ch);i!=cells.end())return i->second;
        if(!dc||cells.size()>1650)return {};
        const int index=int(cells.size())+1;
        Cell c{(index%(n/tile))*tile,(index/(n/tile))*tile,0};
        SIZE s{};GetTextExtentPoint32W(dc,&ch,1,&s);c.w=std::min<int>(tile-6,s.cx);
        PatBlt(dc,0,0,tile,tile,BLACKNESS);
        TextOutW(dc,2,0,&ch,1);GdiFlush();
        for(int y=0;y<tile;++y)for(int x=0;x<tile;++x)
            bytes[(c.y+y)*n+c.x+x]=reinterpret_cast<BYTE*>(raw)[4*(y*tile+x)+1];
        cells.emplace(ch,c);dirty=true;
        return c;
    }
    void bind(ID3D11DeviceContext* imm,ID3D11DeviceContext* commands){
        if(dirty){imm->UpdateSubresource(atlas.Get(),0,nullptr,bytes.data(),n,0);dirty=false;}
        commands->PSSetShaderResources(0,1,view.GetAddressOf());
        commands->PSSetSamplers(0,1,sampler.GetAddressOf());
    }
};
} // namespace ink
