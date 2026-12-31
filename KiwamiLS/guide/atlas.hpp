#pragma once
#include "uv.hpp"
#include "zh_crc.hpp"
#include <d3d11.h>
#include <wrl/client.h>
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace ki_guide {
// Keep existing font in t0. The caller's sampler s0 must clamp with linear filtering.
// Atlas pixels are straight-alpha sRGB. Existing untextured vertices use UV=(0,0).
class Atlas {
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> texture;
    static std::uint32_t check(const std::vector<unsigned char>& bytes){
        std::uint32_t table[256]{};
        for(unsigned i=0;i<256;++i){
            std::uint32_t n=i;
            for(unsigned b=0;b<8;++b)n=(n>>1)^((n&1)?0xedb88320u:0u);
            table[i]=n;
        }
        std::uint32_t c=~0u;
        for(unsigned char b:bytes)c=table[(c^b)&255]^(c>>8);
        return ~c;
    }
    static const ui_uv::Letter* find(wchar_t code,bool map){
        const auto* start=ui_uv::letters;
        const auto* end=start+sizeof(ui_uv::letters)/sizeof(ui_uv::Letter);
        auto* it=std::lower_bound(start,end,code,[](const ui_uv::Letter& item,wchar_t ch){return item.code<ch;});
        if(it==end||it->code!=code||(!map&&it->native!=code))return nullptr;
        return it;
    }
    template<class V>
    static void emit(std::vector<V>& data,float width,const ui_uv::Rect& src,
                     float x,float y,float w,float h,unsigned color){
        float u0=2.f+float(src.x)/ui_uv::width,v0=float(src.y)/ui_uv::height;
        float u1=2.f+float(src.x+src.w)/ui_uv::width,v1=float(src.y+src.h)/ui_uv::height;
        float x0=x*(2.f/width)-1.f,x1=(x+w)*(2.f/width)-1.f;
        float y0=1.f-y*(2.f/720.f),y1=1.f-(y+h)*(2.f/720.f);
        data.push_back({x0,y0,color,u0,v0});data.push_back({x1,y0,color,u1,v0});
        data.push_back({x1,y1,color,u1,v1});data.push_back({x0,y0,color,u0,v0});
        data.push_back({x1,y1,color,u1,v1});data.push_back({x0,y1,color,u0,v1});
    }
public:
    // dir is KiwamiLS itself. The trailing slash is optional.
    bool load(ID3D11Device* device,const std::wstring& dir,bool simplified=false){
        close();
        if(!device||dir.empty())return false;
        auto path=dir;
        if(path.back()!=L'\\'&&path.back()!=L'/')path+=L'\\';
        path+=simplified?L"guide\\zh\\local\\atlas.rgba":L"guide\\local\\atlas.rgba";
        std::vector<unsigned char> bytes(ui_uv::width*ui_uv::height*4);
        std::FILE* f=nullptr;
        if(_wfopen_s(&f,path.c_str(),L"rb")||!f)return false;
        bool ok=std::fread(bytes.data(),1,bytes.size(),f)==bytes.size()&&std::fgetc(f)==EOF&&!std::ferror(f);
        std::fclose(f);
        if(!ok||check(bytes)!=(simplified?simplifiedCRC:ui_uv::crc))return false;
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width=ui_uv::width;desc.Height=ui_uv::height;
        desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        desc.SampleDesc.Count=1;desc.ArraySize=desc.MipLevels=1;
        desc.Usage=D3D11_USAGE_IMMUTABLE;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA src{bytes.data(),ui_uv::width*4,0};
        Microsoft::WRL::ComPtr<ID3D11Texture2D> resource;
        return SUCCEEDED(device->CreateTexture2D(&desc,&src,&resource))&&
               SUCCEEDED(device->CreateShaderResourceView(resource.Get(),nullptr,&texture));
    }
    bool ready()const{return texture.Get()!=nullptr;}
    static wchar_t traditionalLetter(wchar_t c){
        if(c<128)return c;
        auto* entry=find(c,true);
        return entry?entry->native:c;
    }
    void bind(ID3D11DeviceContext* commands)const{
        if(commands&&ready())commands->PSSetShaderResources(1,1,texture.GetAddressOf());
    }
    void close(){texture.Reset();}
    static Sprite button(std::wstring_view key){
        static constexpr std::wstring_view names[]={L"A",L"B",L"X",L"Y",L"LB",L"RB",L"LS",L"RS",L"Menu",L"View",L"RT",L"LT"};
        static constexpr Sprite ids[]={Sprite::A,Sprite::B,Sprite::X,Sprite::Y,Sprite::LB,Sprite::RB,
            Sprite::LS,Sprite::RS,Sprite::Menu,Sprite::View,Sprite::RT,Sprite::LT};
        for(unsigned i=0;i<sizeof(ids)/sizeof(Sprite);++i)if(key==names[i])return ids[i];
        return Sprite::None;
    }
    static constexpr ui_uv::Rect rect(Sprite id){
        return ui_uv::sprites[unsigned(id)<unsigned(Sprite::Count)?unsigned(id):0u];
    }
    static constexpr float aspect(Sprite id){
        auto q=rect(id);return q.h?float(q.w)/float(q.h):0.f;
    }
    template<class V>
    bool quad(std::vector<V>& data,float width,Sprite id,float x,float y,float w,float h,unsigned color=0xffffffffu)const{
        auto src=rect(id);
        if(!ready()||width<=0||!src.w||w==0||h==0)return false;
        emit(data,width,src,x,y,w,h,color);
        return true;
    }
    float advance(wchar_t c,float height,bool traditional=true)const{
        auto* letter=ready()?find(c,traditional):nullptr;
        return letter?height*float(letter->step)/32.f:0.f;
    }
    template<class V>
    float glyph(std::vector<V>& data,float width,wchar_t c,float x,float y,float height,unsigned color,bool traditional=true)const{
        if(!ready()||width<=0||height<=0.f)return 0.f;
        auto* letter=find(c,traditional);
        if(!letter)return 0.f;
        if(c!=L' ')emit(data,width,letter->rc,x,y,height*letter->rc.w/32.f,height,color);
        return height*float(letter->step)/32.f;
    }
    // Nine-slice the panel to preserve the native paper tear / corner radii.
    template<class V>
    bool panel(std::vector<V>& data,float width,Sprite id,float x,float y,float w,float h,float border,
               unsigned color=0xffffffffu)const{
        auto src=rect(id);
        if(!ready()||width<=0||w<=0||h<=0||!src.w)return false;
        const unsigned cut=id==Sprite::Paper?30u:id==Sprite::Frame?26u:id==Sprite::Key?23u:0u;
        if(!cut||border<=0)return quad(data,width,id,x,y,w,h,color);
        border=(std::min)(border,.5f*(std::min)(w,h));
        float dx[]={x,x+border,x+w-border,x+w};
        float dy[]={y,y+border,y+h-border,y+h};
        unsigned u[]={0u,cut,src.w-cut,src.w},v[]={0u,cut,src.h-cut,src.h};
        for(unsigned j=0;j<3;++j)for(unsigned i=0;i<3;++i){
            if(dx[i+1]<=dx[i]||dy[j+1]<=dy[j])continue;
            ui_uv::Rect q{std::uint16_t(src.x+u[i]),std::uint16_t(src.y+v[j]),
                          std::uint16_t(u[i+1]-u[i]),std::uint16_t(v[j+1]-v[j])};
            emit(data,width,q,dx[i],dy[j],dx[i+1]-dx[i],dy[j+1]-dy[j],color);
        }
        return true;
    }
};
} // namespace ki_guide
