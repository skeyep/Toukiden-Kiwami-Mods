// Smoke test with the local compiler API and a WARP device. No game process required.
#include "src/draw.hpp"
#include <d3dcompiler.h>
#include <cassert>
#include <cstdio>

using namespace kh;
using namespace kh::ui;
static Quads stream;
template<class T>
T entry(HMODULE lib, const char* name) {
    auto addr=GetProcAddress(lib,name);
    T result{};
    static_assert(sizeof(result)==sizeof(addr));
    assert(addr);std::memcpy(&result,&addr,sizeof(result));
    return result;
}

static void loader(HMODULE payload) {
    wchar_t system[MAX_PATH]{};
    assert(GetSystemDirectoryW(system,MAX_PATH));
    wcscat_s(system,L"\\D3DCompiler_43.dll");
    auto ref=LoadLibraryW(system);
    assert(ref && ref!=payload);
    const char* names[]={"D3DAssemble","DebugSetMute","D3DCompile","D3DCompressShaders","D3DCreateBlob",
        "D3DDecompressShaders","D3DDisassemble","D3DDisassemble10Effect","D3DGetBlobPart","D3DGetDebugInfo",
        "D3DGetInputAndOutputSignatureBlob","D3DGetInputSignatureBlob","D3DGetOutputSignatureBlob",
        "D3DPreprocess","D3DReflect","D3DReturnFailure1","D3DStripShader"};
    for(unsigned i=0;i<std::size(names);++i)for(auto mod:{ref,payload}){
        auto proc=GetProcAddress(mod,names[i]);
        assert(proc && proc==GetProcAddress(mod,MAKEINTRESOURCEA(i+1)));
    }
    auto exercise=[](HMODULE mod){
        auto compile=entry<decltype(&D3DCompile)>(mod,"D3DCompile");
        auto reflect=entry<decltype(&D3DReflect)>(mod,"D3DReflect");
        auto make=entry<decltype(&D3DCreateBlob)>(mod,"D3DCreateBlob");
        const char source[]="float4 main(float4 pos:POSITION) : SV_Position {return pos;}";
        ComPtr<ID3DBlob> obj,errors,blob;
        assert(SUCCEEDED(make(1234,&blob)) && blob->GetBufferSize()==1234);
        assert(SUCCEEDED(compile(source,sizeof(source)-1,nullptr,nullptr,nullptr,"main","vs_4_0",0,0,&obj,&errors)));
        assert(obj && obj->GetBufferSize()>10);
        // Request the D3DCompiler_43 ID3D11ShaderReflection ABI.
        const GUID iid={0x0a233719,0x3960,0x4578,{0x9d,0x7c,0x20,0x3b,0x8b,0x1d,0x9c,0xc1}};
        ComPtr<IUnknown> shader;
        HRESULT hr=reflect(obj->GetBufferPointer(),obj->GetBufferSize(),iid,
            reinterpret_cast<void**>(shader.GetAddressOf()));
        assert(SUCCEEDED(hr) && shader);
        return obj;
    };
    auto a=exercise(payload),b=exercise(ref),c=exercise(payload);
    assert(a->GetBufferSize()==b->GetBufferSize() && b->GetBufferSize()==c->GetBufferSize());
    assert(!std::memcmp(a->GetBufferPointer(),b->GetBufferPointer(),a->GetBufferSize()));
    assert(!std::memcmp(a->GetBufferPointer(),c->GetBufferPointer(),a->GetBufferSize()));
    std::puts("17 compiler exports, blob, compile and reflect passed.");
}

static void render(HMODULE module,Renderer& renderer,ID3D11Device* device,ID3D11DeviceContext* context,
                   unsigned w,unsigned h,DXGI_FORMAT fmt) {
    D3D11_TEXTURE2D_DESC d{}; d.Width=w;d.Height=h;d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
    d.Format=fmt;d.BindFlags=D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> tex,copy;
    assert(SUCCEEDED(device->CreateTexture2D(&d,nullptr,&tex)));
    ComPtr<ID3D11RenderTargetView> view;
    assert(SUCCEEDED(device->CreateRenderTargetView(tex.Get(),nullptr,&view)));
    float clear[4]={0,0,0,1};
    context->ClearRenderTargetView(view.Get(),clear);
    D3D11_VIEWPORT initial{15,20,100,100,0,1};
    context->RSSetViewports(1,&initial);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
    Layer l{};
    l.push(Hit{{0,0,.5f},L"速攻击❷",31,false,false,100});
    l.push(Hit{{0,0,.5f},L"真空斩·追击",89,true,false,100});
    auto cfg=Settings{};
    const khcam::Frame camera={{{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}}};
    l.arrange(camera,float(w),float(h),165,cfg);
    stream.start(float(w),float(h),fmt==DXGI_FORMAT_B8G8R8A8_UNORM_SRGB);l.paint(stream,cfg);
    assert(l.visible==2 && stream.count>0 && renderer.draw(module,tex.Get(),d,stream));
    D3D11_PRIMITIVE_TOPOLOGY saved{};
    context->IAGetPrimitiveTopology(&saved);
    D3D11_VIEWPORT after{};unsigned count=1;
    context->RSGetViewports(&count,&after);
    ComPtr<ID3D11RenderTargetView> prior;context->OMGetRenderTargets(1,&prior,nullptr);
    assert(!prior && saved==D3D11_PRIMITIVE_TOPOLOGY_LINELIST && count==1 && !std::memcmp(&initial,&after,sizeof(after)));
    d.BindFlags=0;d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    assert(SUCCEEDED(device->CreateTexture2D(&d,nullptr,&copy)));
    context->CopyResource(copy.Get(),tex.Get());
    D3D11_MAPPED_SUBRESOURCE map{};
    assert(SUCCEEDED(context->Map(copy.Get(),0,D3D11_MAP_READ,0,&map)));
    unsigned lit=0;
    for(unsigned y=0;y<h;++y){
        auto line=static_cast<const BYTE*>(map.pData)+y*map.RowPitch;
        for(unsigned x=0;x<w;++x){
            auto px=line+x*4;
            assert(px[3]==255);
            if(px[0]>32 || px[1]>32 || px[2]>32){
                assert(x>w/4&&x<3*w/4 && y>h/6 && y<3*h/4);
                ++lit;
            }
        }
    }
    context->Unmap(copy.Get(),0);
    assert(lit>w*h/400);
    std::printf("D3D11 %ux%u format=%d, modified RGB pixels=%u, alpha & state preserved.\n",w,h,int(fmt),lit);
}

int wmain() {
    wchar_t file[MAX_PATH]{};
    assert(GetFullPathNameW(L".\\D3DCompiler_43.dll",MAX_PATH,file,nullptr));
    auto module=LoadLibraryW(file); assert(module);
    loader(module);
    Renderer renderer;
    for(int i=0;i<2;++i){
        ComPtr<ID3D11Device> gpu;
        ComPtr<ID3D11DeviceContext> context;
        assert(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&gpu,nullptr,&context)));
        render(module,renderer,gpu.Get(),context.Get(),1280,720,DXGI_FORMAT_B8G8R8A8_UNORM_SRGB);
        if(!i) {
            render(module,renderer,gpu.Get(),context.Get(),1920,1080,DXGI_FORMAT_R8G8B8A8_UNORM);
            render(module,renderer,gpu.Get(),context.Get(),3840,2160,DXGI_FORMAT_B8G8R8A8_UNORM_SRGB);
        }
    }
    std::puts("D3D device recreation passed.");
}
