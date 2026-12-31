#pragma once
#include "engine.h"
#include <xaudio2.h>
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
    void gate(bool on){
        if(!master||on==audible)return;
        audible=on;
        master->SetVolume((on&&!api->qa)?volume:0.f);
    }
    void close(){
        ready=audible=false;
        if(device)device->StopEngine();
        for(auto& v:channel)if(v){v->DestroyVoice();v=nullptr;}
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
        volume=std::clamp(percent,0,100)*.01f;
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
        if(FAILED(device->CreateMasteringVoice(&master)))return false;
        master->SetVolume(0.f);
        WAVEFORMATEX fmt{WAVE_FORMAT_PCM,1,48000,96000,2,16,0};
        for(auto& v:channel){
            if(FAILED(device->CreateSourceVoice(&v,&fmt,0,1.1f)))return false;
            if(FAILED(v->Start()))return false;
        }
        return ready=true;
    }
    int play(Voice key,float gain,float rate=1.f){
        const auto n=static_cast<unsigned>(key);
        if(!ready||n>=clipCount||gain<=0)return -1;
        XAUDIO2_VOICE_STATE info{};
        for(int i=0;i<int(std::size(channel));++i){
            auto v=channel[i];
            v->GetState(&info,XAUDIO2_VOICE_NOSAMPLESPLAYED);
            if(info.BuffersQueued)continue;
            XAUDIO2_BUFFER buf{};
            buf.AudioBytes=samples[n].size;buf.pAudioData=samples[n].data;
            buf.Flags=XAUDIO2_END_OF_STREAM;
            if(FAILED(v->SetVolume(gain))||FAILED(v->SetFrequencyRatio(rate))||
                FAILED(v->SubmitSourceBuffer(&buf)))break;
            ++submitted;
            return i;
        }
        ++missed;
        return -1;
    }
    void focus(bool inScene){
        DWORD pid=0;
        if(inScene)GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        gate(inScene&&pid==GetCurrentProcessId());
    }
};
} // ki_audio
