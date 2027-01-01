#pragma once
#include "engine.h"
#include <xaudio2.h>
#include <xaudio2fx.h>
namespace ki_audio {
using engine::api;
#include "audio/voices.inc"
constexpr unsigned clipCount=static_cast<unsigned>(Voice::count);
static_assert(clipCount==std::size(labels));
struct Pool {
    HMODULE library=nullptr;
    IXAudio2* device=nullptr;
    IXAudio2MasteringVoice* master=nullptr;
    IXAudio2SourceVoice* channel[36]{};
    struct Clip {const BYTE* data=nullptr;UINT32 size=0;};
    Clip samples[clipCount]{};
    std::vector<BYTE> memory;
    unsigned submitted=0,missed=0;
    bool ready=false,com=false,audible=false;
    float volume=.68f;
    IXAudio2SubmixVoice* bus=nullptr;
    struct Status:IXAudio2EngineCallback {
        volatile LONG error=0;
        void STDMETHODCALLTYPE OnProcessingPassStart() override {}
        void STDMETHODCALLTYPE OnProcessingPassEnd() override {}
        void STDMETHODCALLTYPE OnCriticalError(HRESULT result) override {InterlockedExchange(&error,LONG(result));}
    } status;
    bool registered=false,meter=false;
    unsigned activeUntil=0,retryAt=0,monitored=0,reports=0;
    int requested=0;
    float peak[2]{};
    void gate(bool on){
        if(!bus||on==audible)return;
        HRESULT hr=bus->SetVolume(on?volume:0.f);
        if(FAILED(hr)){status.OnCriticalError(hr);return;}
        audible=on;
    }
    void monitor(){
        if(!meter||!monitored||!bus)return;
        float levels[2]{};
        XAUDIO2FX_VOLUMEMETER_LEVELS readout{levels,nullptr,2};
        bus->GetEffectParameters(0,&readout,sizeof readout);
        for(int i=0;i<2;++i)peak[i]=std::max(peak[i],levels[i]);
        if(!--monitored){
            float actual=0.f;bus->GetVolume(&actual);
            api->log("audio meter L%.4f R%.4f master%.2f gates%d sent%u missed%u",
                peak[0],peak[1],actual,int(audible),submitted,missed);
        }
    }
    void close(){
        ready=audible=false;
        if(device&&registered)device->UnregisterForCallbacks(&status);
        registered=meter=false;monitored=0;
        if(device)device->StopEngine();
        for(auto& v:channel)if(v){v->DestroyVoice();v=nullptr;}
        if(bus){bus->DestroyVoice();bus=nullptr;}
        if(master){master->DestroyVoice();master=nullptr;}
        if(device){device->Release();device=nullptr;}
        if(library){FreeLibrary(library);library=nullptr;}
        if(com){CoUninitialize();com=false;}
        std::vector<BYTE>().swap(memory);
    }
    bool bank(const std::wstring& path){
        FILE* file=nullptr;
        if(_wfopen_s(&file,path.c_str(),L"rb"))return false;
        fseek(file,0,SEEK_END);long n=ftell(file);rewind(file);
        if(n<16||n>32*1024*1024){fclose(file);return false;}
        memory.resize(size_t(n));const auto done=fread(memory.data(),1,n,file);fclose(file);
        if(done!=memory.size())return false;
        auto num=[&](size_t at){unsigned x=0;memcpy(&x,memory.data()+at,4);return x;};
        if(memcmp(memory.data(),"KSA1",4)||num(4)!=48000||num(8)!=clipCount||num(12)!=dataCrc)return false;
        unsigned table[256]{};
        for(unsigned i=0;i<256;++i){
            unsigned r=i;
            for(int j=0;j<8;++j)r=(r>>1)^(0xedb88320u&(0u-(r&1u)));
            table[i]=r;
        }
        unsigned crc=~0u;
        for(size_t pos=16;pos<done;++pos)crc=(crc>>8)^table[(crc^memory[pos])&255u];
        if(~crc!=dataCrc)return false;
        size_t cursor=16;
        for(auto& s:samples){
            if(cursor+4>done)return false;
            unsigned frames=num(cursor);cursor+=4;
            if(!frames||frames>240000||cursor+2*frames>done)return false;
            s={memory.data()+cursor,2*frames};cursor+=2*frames;
        }
        return cursor==done;
    }
    bool start(int percent){
        requested=std::clamp(percent,0,100);volume=requested*.01f;
        InterlockedExchange(&status.error,0);
        retryAt=GetTickCount()+4000;
        if(!percent||!bank(engine::dir+L"audio\\katana.bin"))return false;
        // The game holds voice vtables from XAudio 2.7 on its own mixer
        // thread, including while the system COM cache is being trimmed.
        // Keep only an already loaded legacy engine resident for its caller.
        HMODULE legacy=nullptr;
        if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN,L"XAudio2_7.dll",&legacy))
            api->log("host mixer %p held until process exit",legacy);
        auto result=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        com=SUCCEEDED(result); // Existing STA belongs to the game, not to us.
        if(!com&&result!=RPC_E_CHANGED_MODE)return false;
        library=LoadLibraryExW(L"XAudio2_9.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!library)library=LoadLibraryExW(L"XAudio2_8.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!library)return false;
#ifdef KLS_QA
        api->log("SFX module=%p",library);
#endif
        using Create=HRESULT(WINAPI*)(IXAudio2**,UINT32,XAUDIO2_PROCESSOR);
        auto create=reinterpret_cast<Create>(GetProcAddress(library,"XAudio2Create"));
        if(!create||FAILED(create(&device,0,XAUDIO2_DEFAULT_PROCESSOR)))return false;
        registered=SUCCEEDED(device->RegisterForCallbacks(&status));
        // Route a centered mono cue to both front channels. Do not depend
        // on a default mono -> centre speaker map on virtual surround devices.
        if(FAILED(device->CreateMasteringVoice(&master,2,48000))&&
           FAILED(device->CreateMasteringVoice(&master)))return false;
        // The isolated game never reaches the desktop speakers. Its meter
        // observes the same post-gain stereo bus as the retail path.
        if(FAILED(master->SetVolume(api->qa?0.f:1.f)))return false;
        if(FAILED(device->CreateSubmixVoice(&bus,2,48000))||FAILED(bus->SetVolume(0.f)))return false;
        using Meter=HRESULT(WINAPI*)(IUnknown**);
        auto makeMeter=reinterpret_cast<Meter>(GetProcAddress(library,"CreateAudioVolumeMeter"));
        IUnknown* probe=nullptr;
        if(makeMeter&&SUCCEEDED(makeMeter(&probe))&&probe){
            XAUDIO2_EFFECT_DESCRIPTOR desc{probe,TRUE,2};
            XAUDIO2_EFFECT_CHAIN effects{1,&desc};
            meter=SUCCEEDED(bus->SetEffectChain(&effects));
            probe->Release();
        }
        XAUDIO2_SEND_DESCRIPTOR send{0,bus};
        XAUDIO2_VOICE_SENDS sends{1,&send};
        const float pair[]={1.f,1.f};
        WAVEFORMATEX fmt{WAVE_FORMAT_PCM,1,48000,96000,2,16,0};
        int available=0;
        for(auto& v:channel){
            if(FAILED(device->CreateSourceVoice(&v,&fmt,0,1.1f,nullptr,&sends)))break;
            if(FAILED(v->SetOutputMatrix(bus,1,2,pair))||FAILED(v->Start())){
                v->DestroyVoice();v=nullptr;break;
            }
            ++available;
        }
        if(available<6||FAILED(device->StartEngine()))return false;
        api->log("audio XAudio2 stereo voices%d volume%d meter%d",available,requested,int(meter));
        return ready=true;
    }
    int play(Voice key,float gain,float rate=1.f){
        const auto n=static_cast<unsigned>(key);
        if(!ready||n>=clipCount||gain<=0)return -1;
        XAUDIO2_VOICE_STATE info{};
        const bool priority=key==Voice::seeCounter||key==Voice::iaiCounter||key==Voice::foresightStart||
            key==Voice::draw||(key>=Voice::iai0&&key<=Voice::iai3);
        // Keep two slots free for draw/parry transients during a long
        // multi-hit effect. A priority cue may still use any free slot.
        for(int i=priority?0:2;i<int(std::size(channel));++i){
            auto v=channel[i];if(!v)break;
            v->GetState(&info,XAUDIO2_VOICE_NOSAMPLESPLAYED);
            if(info.BuffersQueued)continue;
            XAUDIO2_BUFFER buf{};
            buf.AudioBytes=samples[n].size;buf.pAudioData=samples[n].data;
            buf.Flags=XAUDIO2_END_OF_STREAM;
            if(FAILED(v->SetVolume(gain))||FAILED(v->SetFrequencyRatio(rate))||
                FAILED(v->SubmitSourceBuffer(&buf)))break;
            ++submitted;
            if(priority){
                const unsigned bit=key==Voice::seeCounter?1:key==Voice::iaiCounter?2:
                    key==Voice::foresightStart?4:key==Voice::draw?8:16;
                if(!(reports&bit)){
                    reports|=bit;
                    api->log("audio cue %s slot%d gate%d gain%.3f",labels[n],i,int(audible),gain);
                    monitored=15;peak[0]=peak[1]=0;
                }
            }
            return i;
        }
        ++missed;
        return -1;
    }
    void focus(bool inScene){
        const DWORD now=GetTickCount();
        if(inScene&&requested&&(status.error||(!ready&&LONG(now-retryAt)>=0))){
            const auto fault=status.error;
            close();
            if(!start(requested)){close();api->log("audio retry failed %08lx",fault);}
        }
        monitor();
        if(!inScene||!ready){activeUntil=0;gate(false);return;}
        DWORD pid=0;
        const auto foreground=GetForegroundWindow();
        if(foreground)GetWindowThreadProcessId(foreground,&pid);
        const auto& g=api->pad.Gamepad;
        if(api->connected&&(g.wButtons||g.bLeftTrigger>30||g.bRightTrigger>30))
            activeUntil=now+2400;
        bool live=pid==GetCurrentProcessId()||api->qa;
        if(!live&&api->chain&&activeUntil&&LONG(activeUntil-now)>0){
            DXGI_SWAP_CHAIN_DESC desc{};
            if(SUCCEEDED(api->chain->GetDesc(&desc))&&desc.OutputWindow)
                live=IsWindowVisible(desc.OutputWindow)&&!IsIconic(desc.OutputWindow);
        }
        gate(live);
    }
};
} // ki_audio
