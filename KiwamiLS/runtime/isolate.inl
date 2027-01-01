// Built only into the QA copy. Commands are consumed by the private desktop process.
static BYTE qaKeys[256];
static bool qaPadActive=true;
static XINPUT_STATE qaPad{};
static char qaDocs[MAX_PATH],qaDir[MAX_PATH];
static decltype(&SHGetSpecialFolderPathA) oldFolder;
static BOOL WINAPI qaFolder(HWND hwnd,LPSTR str,int id,BOOL create){
    if((id&0xff)==CSIDL_PERSONAL){strcpy_s(str,MAX_PATH,qaDocs);logLine("save profile %s",str);return TRUE;}
    return oldFolder(hwnd,str,id,create);
}
static decltype(&RegOpenKeyExW) oldOpen;
static decltype(&RegCreateKeyExW) oldCreate;
static decltype(&RegSetValueExW) oldSet;
static LSTATUS WINAPI qaRegOpen(HKEY key,LPCWSTR sub,DWORD opt,REGSAM r,PHKEY h){
    if(sub&&wcsstr(sub,L"Toukiden_Kiwami")){
        logLine("test open %ls",sub);
        auto r0=oldCreate(HKEY_CURRENT_USER,L"Software\\KlsQa-363130-20261231",0,nullptr,REG_OPTION_VOLATILE,KEY_READ|KEY_WRITE,nullptr,h,nullptr);
        if(!r0){
            DWORD res=3,wm=1,m=0;
            char capture[8]={};
            if(GetEnvironmentVariableA("KLS_CAPTURE_RES",capture,sizeof capture)>0){
                const int id=atoi(capture);
                if(id>=3&&id<=9)res=id;
            }
            RegSetValueExW(*h,L"Resolution",0,REG_DWORD,(BYTE*)&res,4);
            RegSetValueExW(*h,L"WindowMode",0,REG_DWORD,(BYTE*)&wm,4);
            RegSetValueExW(*h,L"MovieMode",0,REG_DWORD,(BYTE*)&m,4);
        }return r0;
    }
    return oldOpen(key,sub,opt,r,h);
}
static LSTATUS WINAPI qaRegCreate(HKEY key,LPCWSTR sub,DWORD v,LPWSTR cls,DWORD opt,REGSAM r,LPSECURITY_ATTRIBUTES sa,PHKEY h,LPDWORD d){
    if(sub&&wcsstr(sub,L"Toukiden_Kiwami")){logLine("test settings %ls",sub);return oldCreate(HKEY_CURRENT_USER,L"Software\\KlsQa-363130-20261231",v,cls,REG_OPTION_VOLATILE,r,sa,h,d);}
    return oldCreate(key,sub,v,cls,opt,r,sa,h,d);
}
static LONG CALLBACK qaErr(EXCEPTION_POINTERS *err){
    static int seen=0;
    auto e=err->ExceptionRecord;
    if((e->ExceptionCode==EXCEPTION_ACCESS_VIOLATION||e->ExceptionCode==0xc000001d)&&seen++<6){
        char mod[300]={};MEMORY_BASIC_INFORMATION m={};
        if(VirtualQuery(e->ExceptionAddress,&m,sizeof(m)))GetModuleFileNameA((HMODULE)m.AllocationBase,mod,299);
        auto c=err->ContextRecord;
        logLine("exception %lx %s+%llx address=%p op=%llu v=%llx",e->ExceptionCode,mod,(uintptr_t)e->ExceptionAddress-(uintptr_t)m.AllocationBase,e->ExceptionAddress,e->ExceptionInformation[0],e->ExceptionInformation[1]);
        logLine("rax=%llx rbx=%llx rcx=%llx rdx=%llx rsi=%llx rdi=%llx rbp=%llx r8=%llx r9=%llx",c->Rax,c->Rbx,c->Rcx,c->Rdx,c->Rsi,c->Rdi,c->Rbp,c->R8,c->R9);
        if(c->Rip-state.base==0x30e498){
            char flag[MAX_PATH];sprintf_s(flag,"%s\\tracing",qaDir);
            for(int j=0;j<1200&&GetFileAttributesA(flag)!=INVALID_FILE_ATTRIBUTES;j++)Sleep(100);
            for(uintptr_t a=0x309b30;a<0x309d30;a+=64){
                char tmp[140];for(int j=0;j<64;j++)sprintf_s(tmp+j*2,3,"%02x",*(BYTE*)(state.base+a+j));
                logLine("boot %llx %s",a,tmp);
            }
        }
        uintptr_t* stack=(uintptr_t*)c->Rsp;
        for(int i=0;i<72;++i){
            if(!VirtualQuery(stack+i,&m,sizeof(m))||m.State!=MEM_COMMIT||(m.Protect&(PAGE_NOACCESS|PAGE_GUARD)))break;
            auto off=stack[i]-state.base;if(off>=0x1000&&off<0x4ff200)logLine("return? %x -> %llx",i*8,off);
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
#include "probe9.inl"
static bool qaInit(){
    AddVectoredExceptionHandler(1,qaErr);
    // KiwamiHits intentionally stands down for an LS-only test. The combined
    // harness uses its own marker but retains the identical private saves,
    // registry hive, input device, process and desktop.
    DWORD length=GetEnvironmentVariableA("KLS_ISOLATED_QA",qaDir,MAX_PATH-32);
    if(!length)length=GetEnvironmentVariableA("KIWAMI_STACK_TEST",qaDir,MAX_PATH-32);
    if(!length||length>=MAX_PATH-32||!strstr(qaDir,"KiwamiLS-20261231"))return false;
    char actual[MAX_PATH]={};
    if(!GetModuleFileNameA(nullptr,actual,MAX_PATH))return false;
    auto* suffix=strrchr(actual,'\\');
    if(!suffix)return false;
    *suffix=0;
    char wanted[MAX_PATH]={},longGame[MAX_PATH]={},longDir[MAX_PATH]={};
    sprintf_s(wanted,"%s\\game",qaDir);
    if(!GetLongPathNameA(actual,longGame,MAX_PATH)||!GetLongPathNameA(wanted,longDir,MAX_PATH)||
        _stricmp(longGame,longDir))return false;
    state.qa=true;sprintf_s(qaDocs,"%s\\documents",qaDir);
    hookImport("Direct3DCreate9",qaD3d9,oldD9);
    hookImport("SHGetSpecialFolderPathA",qaFolder,oldFolder);
    hookImport("RegOpenKeyExW",qaRegOpen,oldOpen);hookImport("RegCreateKeyExW",qaRegCreate,oldCreate);
    logLine("QA folder hook %p",oldFolder);return oldFolder!=nullptr;
}
struct Cmd {unsigned duration;BYTE held[256];char picture[80];int padMode;XINPUT_GAMEPAD pad;};
static std::vector<Cmd> script;
static unsigned idx=0,remaining=0;
static char pic[80];
static void qaCommand(){
    static bool active=false;
    char path[MAX_PATH];sprintf_s(path,"%s\\commands.txt",qaDir);
    if(GetFileAttributesA(path)!=INVALID_FILE_ATTRIBUTES){
        FILE* f=nullptr;
        if(!fopen_s(&f,path,"rb")&&f){
            idx=remaining=0;script.clear();memset(qaKeys,0,256);
            char line[256];
            while(fgets(line,sizeof(line),f)){
                if(line[0]=='!'){
                    if(state.onStop)state.onStop();
                    state.onKey=nullptr;state.onStick=nullptr;state.onStop=nullptr;state.onPresent=nullptr;
                    // A stopped test generation stays mapped until process exit.
                    loadPlugin();
                    continue;
                }
                Cmd c={};char* ctx=nullptr;auto n=strtok_s(line," \t\r\n",&ctx);if(!n)continue;
                c.duration=std::max(1,atoi(n));
                while(auto t=strtok_s(nullptr," \t\r\n",&ctx)){
                    if(*t=='@'){if(strspn(t+1,"0123456789_-abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ")==strlen(t+1)&&strlen(t)<76)strcpy_s(c.picture,t+1);}
                    else if(*t=='~')c.padMode=(atoi(t+1)?1:-1);
                  else if(*t=='$'){
                      c.padMode=1;
                      int buttons=0,l=0,r=0,x=0,y=0,rx=0,ry=0;
                      if(sscanf_s(t+1,"%d,%d,%d,%d,%d,%d,%d",&buttons,&l,&r,&x,&y,&rx,&ry)==7)
                          c.pad={WORD(buttons),BYTE(l),BYTE(r),SHORT(x),SHORT(y),SHORT(rx),SHORT(ry)};
                  }
                  else if(*t>='0'&&*t<='9') c.held[atoi(t)&255]=128;
                }
                script.push_back(c);
            }
            fclose(f);DeleteFileA(path);active=true;
        }
    }
    if(!remaining){
        if(idx<script.size()){
            Cmd& c=script[idx++];remaining=c.duration;memcpy(qaKeys,c.held,256);
            if(c.padMode)qaPadActive=c.padMode>0;
            if(memcmp(&c.pad,&qaPad.Gamepad,sizeof c.pad))++qaPad.dwPacketNumber;
            qaPad.Gamepad=c.pad;
            if(c.picture[0])strcpy_s(pic,c.picture);
        }else if(active){
            memset(qaKeys,0,256);active=false;
            qaPad.Gamepad={};++qaPad.dwPacketNumber;
            sprintf_s(path,"%s\\done",qaDir);FILE* f=nullptr;
            if(!fopen_s(&f,path,"w")){fprintf(f,"%u",state.frame);fclose(f);}
        }
    }
    if(remaining)--remaining;
}
static char paired[96]{};
static unsigned pairFrame=0;
static void qaCapture(IDXGISwapChain* sc,bool extra=false){
    if(!extra){
        paired[0]=0;
        if(!strncmp(pic,"pair_",5)&&strlen(pic)<63){
            sprintf_s(paired,"%s_extra",pic);
            pairFrame=state.frame;
        }
    }
    if(!pic[0])return;
    ID3D11Texture2D *buf=nullptr,*cpu=nullptr;
    if(FAILED(sc->GetBuffer(0,IID_PPV_ARGS(&buf))))return;
    D3D11_TEXTURE2D_DESC desc;buf->GetDesc(&desc);
    ID3D11Device* d;buf->GetDevice(&d);ID3D11DeviceContext* c;d->GetImmediateContext(&c);
    desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=desc.MiscFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    if(SUCCEEDED(d->CreateTexture2D(&desc,nullptr,&cpu))){
        c->CopyResource(cpu,buf);D3D11_MAPPED_SUBRESOURCE m;
        if(SUCCEEDED(c->Map(cpu,0,D3D11_MAP_READ,0,&m))){
            char path[MAX_PATH];sprintf_s(path,"%s\\shots\\%s.raw",qaDir,pic);FILE* f=nullptr;
            if(!fopen_s(&f,path,"wb")){
                UINT header[]={desc.Width,desc.Height,UINT(desc.Format),state.frame};fwrite(header,sizeof(header),1,f);
                for(UINT j=0;j<desc.Height;++j)fwrite((BYTE*)m.pData+m.RowPitch*j,4,desc.Width,f);
                fclose(f);
            }
            c->Unmap(cpu,0);
        }
        cpu->Release();
    }
    c->Release();d->Release();buf->Release();pic[0]=0;
}
static void qaExtra(IDXGISwapChain* sc,unsigned submitted,unsigned seq){
    const bool capture=pairFrame==state.frame&&paired[0];
    static unsigned active=0;
    if(seq<=10||seq%120==0||capture||(submitted&&++active<=5))
        logLine("DISPLAY midpoint %u vertices %u pair %d",seq,submitted,capture);
    if(capture&&strlen(paired)<sizeof(pic)){
        strcpy_s(pic,paired);paired[0]=0;
        qaCapture(sc,true);
    }
}
