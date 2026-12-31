#include "combat.hpp"
#include "draw.hpp"
#include <MinHook.h>
#include <intrin.h>

namespace kh {
static HMODULE module;
static Settings config{};
static ui::Layer layer{};
static ui::Quads batch{};
static ui::Renderer renderer{};
static bool installed=false;
static std::atomic<bool> warned{false};
static void reload() noexcept {
    config=readSettings();
    enabled.store(config.enabled,std::memory_order_relaxed);
    parts.store(config.showParts,std::memory_order_relaxed);
    tracing.store(config.logHits,std::memory_order_relaxed);
    if(!config.enabled)layer.clear();
}
static void paint(IDXGISwapChain* chain) noexcept {
    auto now=GetTickCount64();
    if(settingsChanged(now)) reload();
    Hit inbound[64];
    unsigned received=mailbox.drain(inbound);
    if(!config.enabled)return;
    layer.expire(now,config.lifetime);
    for(unsigned i=0;i<received;++i)layer.push(inbound[i]);
    if(!layer.size || !chain) return;
    khcam::Frame camera{};
    if(!khcam::capture(base,camera)){
        if(received&&config.logHits) report("no camera");
        return;
    }
    ui::ComPtr<ID3D11Texture2D> target;
    if(FAILED(chain->GetBuffer(0,IID_PPV_ARGS(&target)))) return;
    D3D11_TEXTURE2D_DESC desc{};
    target->GetDesc(&desc);
    if(desc.Width<128 || desc.Height<128)return;
    auto w=float(desc.Width),h=float(desc.Height);
    auto fmt=desc.Format;
    const bool srgb=(fmt==DXGI_FORMAT_B8G8R8A8_UNORM_SRGB || fmt==DXGI_FORMAT_R8G8B8A8_UNORM_SRGB ||
                     fmt==DXGI_FORMAT_B8G8R8X8_UNORM_SRGB);
    layer.arrange(camera,w,h,now,config);
    if(!layer.visible)return;
    batch.start(w,h,srgb);
    layer.paint(batch,config);
    bool ok=renderer.draw(module,target.Get(),desc,batch);
    if(!ok && !warned.exchange(true)) report("draw failed");
    if(received&&config.logHits){
        auto& first=layer.shown[0];
        report("draw %ux%u visible=%u origin=%.1f,%.1f center=%.1f,%.1f ok=%d",desc.Width,desc.Height,
            layer.visible,first.contact.x,first.contact.y,first.box.x,first.box.y,int(ok));
    }
}
static void flush(Addr engine) {
    const auto site=Addr(_ReturnAddress())-base;
    realFlush(engine);
    // Only the game's end-of-frame pass. No Present, input, factory or KiwamiLS hook.
    if(site!=version->frameEnd+0xa2) return;
    paint(get<IDXGISwapChain*>(engine,0x2ba8));
}
static bool matches(Addr p, const unsigned char* sig, size_t len) noexcept {
    return std::memcmp((const void*)p,sig,len)==0;
}
static const Version* identify() noexcept {
    if(!base || get<uint16_t>(base)!=IMAGE_DOS_SIGNATURE) return nullptr;
    auto off=get<unsigned>(base,0x3c);
    if(off<64||off>0x1000)return nullptr;
    Addr nt=base+off;
    if(get<unsigned>(nt)!=IMAGE_NT_SIGNATURE || get<uint16_t>(nt,4)!=IMAGE_FILE_MACHINE_AMD64 ||
       get<uint16_t>(nt,24)!=IMAGE_NT_OPTIONAL_HDR64_MAGIC) return nullptr;
    wchar_t file[MAX_PATH+1]{};
    if(!GetModuleFileNameW(nullptr,file,MAX_PATH))return nullptr;
    auto name=wcsrchr(file,L'\\');
    if(!name)return nullptr;
    ++name;
    for(const auto& v:versions) {
        if(get<unsigned>(nt,8)!=v.timestamp || get<unsigned>(nt,0x50)!=v.size)continue;
        wchar_t expected[64]{},labName[64]{};
        swprintf_s(expected,L"ToukidenKiwami_%s.exe",v.lang);
        swprintf_s(labName,L"KiwamiHitsQA_%s.exe",v.lang);
        if(_wcsicmp(name,expected) && (_wcsicmp(name,labName) || !GetEnvironmentVariableW(L"KH_ISOLATED_QA",nullptr,0)))continue;
        return &v;
    }
    return nullptr;
}
static bool compatible() noexcept {
    static constexpr unsigned char pre[]={0x48,0x89,0x5c,0x24,0x20,0x57,0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x30};
    static constexpr unsigned char post[]={0x40,0x53,0x48,0x83,0xec,0x20,0xf3,0x0f,0x10,0x49,0x64,0x0f,0x57,0xc0};
    static constexpr unsigned char context[]={0x48,0x8d,0x8f,0x88,0,0,0};
    static constexpr unsigned char flushProlog[]={0x40,0x57,0x48,0x83,0xec,0x20,0x48,0x8b,0xf9,0x48,0x8b,0x89,0x48,0x2c,0,0};
    static constexpr unsigned char swap[]={0x48,0x8b,0x8f,0xa8,0x2b,0,0,0x48,0x8b,0x01};
    static constexpr unsigned char crit[]={0x88,0x87,0x0d,0x01,0,0};
    auto calls=[](unsigned site,unsigned dest) {
        return get<BYTE>(base,site)==0xe8 && site+5u+get<unsigned>(base,site+1)==dest;
    };
    auto paired=[&](unsigned site) {
        return calls(site,0xc1f0) && matches(base+site+5,context,sizeof(context)) &&
            calls(site+12,0xb450) && matches(base+site+17,context,sizeof(context)) &&
            calls(site+24,0xc620);
    };
    return matches(base+0xc1f0,pre,sizeof(pre)) &&
        matches(base+0xc620,post,sizeof(post)) &&
        matches(base+version->flush,flushProlog,sizeof(flushProlog)) &&
        matches(base+version->frameEnd+0xc5,swap,sizeof(swap)) &&
        matches(base+0x11f94,crit,sizeof(crit)) &&
        paired(0x13933) && paired(0x119e2) && calls(version->frameEnd+0x9d,version->flush);
}
void initialize(HMODULE owner) noexcept {
    if(installed || GetEnvironmentVariableW(L"KLS_ISOLATED_QA",nullptr,0)) return;
    base=Addr(GetModuleHandleW(nullptr));
    version=identify();
    if(!version)return;
    module=owner;
    paths(owner);
    if(!compatible()){report("host code mismatch, skipped");return;}
    reload();
    unsigned count=ls::load(owner);
    auto pre=reinterpret_cast<void*>(base+0xc1f0);
    auto post=reinterpret_cast<void*>(base+0xc620);
    auto render=reinterpret_cast<void*>(base+version->flush);
    MH_STATUS result=MH_Initialize();
    if(result!=MH_OK){report("hook init %d",int(result));return;}
    if((result=MH_CreateHook(pre,(void*)&prepare,(void**)&realPrepare))!=MH_OK ||
       (result=MH_CreateHook(post,(void*)&finalize,(void**)&realFinalize))!=MH_OK ||
       (result=MH_CreateHook(render,(void*)&flush,(void**)&realFlush))!=MH_OK ||
       (result=MH_QueueEnableHook(pre))!=MH_OK ||
       (result=MH_QueueEnableHook(post))!=MH_OK ||
       (result=MH_QueueEnableHook(render))!=MH_OK ||
       (result=MH_ApplyQueued())!=MH_OK) {
        MH_Uninitialize();
        report("hook install %d",int(result));return;
    }
    installed=true;
    report("KiwamiHits 1.0.2 build=%08x motionRefs=%u enabled=%d",version->timestamp,count,int(config.enabled));
}
} // namespace kh
