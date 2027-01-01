#include "bridge.h"
#include "lock/api.h"
#include "lock/tw60.h"
#include "keyboard.h"
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <shlobj.h>
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <algorithm>
#include <intrin.h>
#include <vector>
#include <string>
#include <cwchar>
static KlsBridge state;
static wchar_t root[MAX_PATH];
static bool isGame=false;
static void logLine(const char* fmt,...) {
#ifndef KLS_QA
    if(!strstr(fmt,"KiwamiLock")&&!strstr(fmt,"KiwamiLS")&&!strstr(fmt,"training pages")&&!strstr(fmt,"plugin ")&&
       !strstr(fmt,"disabled")&&!strstr(fmt,"invalid")&&!strstr(fmt,"incomplete")&&
       !strstr(fmt,"sword mode")&&!strstr(fmt,"audio "))return;
#endif
    char line[1300];
    int n=sprintf_s(line,"%08u t%u f%u ",GetTickCount(),GetCurrentThreadId(),state.frame);
    va_list ap;va_start(ap,fmt);vsnprintf_s(line+n,sizeof(line)-n,_TRUNCATE,fmt,ap);va_end(ap);
    strcat_s(line,"\r\n"); wchar_t path[MAX_PATH];
#ifdef KLS_QA
    swprintf_s(path,L"%sKiwamiLS.log",root);
#else
    if(wcslen(root)+26>=MAX_PATH)return;
    swprintf_s(path,L"%sKiwamiLock\\session.log",root);
    if(strstr(fmt,"KiwamiLock base=")){
        auto out=CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(out!=INVALID_HANDLE_VALUE)CloseHandle(out);
    }
#endif
    auto f=CreateFileW(path,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f!=INVALID_HANDLE_VALUE){DWORD nout;WriteFile(f,line,(DWORD)strlen(line),&nout,nullptr);CloseHandle(f);}
}
template<class F> static bool setSlot(void** slot,F replacement,F& orig) {
    if(!slot||!*slot)return false;
    if (*slot==(void*)replacement) return true;
    DWORD old;
    if(!VirtualProtect(slot,sizeof(void*),PAGE_READWRITE,&old))return false;
    orig=(F)*slot;*slot=(void*)replacement;
    VirtualProtect(slot,sizeof(void*),old,&old);
    return true;
}
template<class F> static void hookImport(const char* name,F replacement,F& orig) {
    auto base=state.base;auto nt=(IMAGE_NT_HEADERS*)(base+((IMAGE_DOS_HEADER*)base)->e_lfanew);
    auto dir=(IMAGE_IMPORT_DESCRIPTOR*)(base+nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    for(;dir->Name;++dir){
        if(!dir->OriginalFirstThunk)continue;
        auto names=(IMAGE_THUNK_DATA*)(base+dir->OriginalFirstThunk);
        void** slot=(void**)(base+dir->FirstThunk);
        for(;names->u1.AddressOfData;++names,++slot){
            if(IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal))continue;
            if(!strcmp((const char*)((IMAGE_IMPORT_BY_NAME*)(base+names->u1.AddressOfData))->Name,name)){
                setSlot(slot,replacement,orig);return;
            }
        }
    }
}
static void** table(void* p){return *(void***)p;}
static HMODULE plugin=nullptr;
using Redraw=unsigned(*)(KlsBridge*);
static Redraw redraw=nullptr;
static void loadPlugin(){
    redraw=nullptr;
    if(!state.lockReady)return;
    state.swordFocus=state.swordPad=false;state.temporary=0;
    wchar_t path[MAX_PATH];swprintf_s(path,L"%sKiwamiLS.dll",root);
    if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES)return;
#ifdef KLS_QA
    static unsigned generation=0;
    if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES)return;
    wchar_t local[MAX_PATH];swprintf_s(local,L"%sKlsTest-%u-%u.dll",root,GetCurrentProcessId(),++generation);
    if(!CopyFileW(path,local,FALSE))return;
    wcscpy_s(path,local);
#endif
    plugin=LoadLibraryExW(path,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!plugin){logLine("plugin load error %lu",GetLastError());return;}
    auto f=(Attach)GetProcAddress(plugin,"KlsAttach");
    if(!f||!f(&state))logLine("plugin inactive");
    else if(state.onPresent)redraw=reinterpret_cast<Redraw>(GetProcAddress(plugin,"KlsRedraw"));
}
#ifdef KLS_QA
#include "isolate.inl"
#endif
static HRESULT (STDMETHODCALLTYPE *oldPresent)(IDXGISwapChain*,UINT,UINT);
static HRESULT STDMETHODCALLTYPE present(IDXGISwapChain* p,UINT sync,UINT flags){
    if(!(flags&DXGI_PRESENT_TEST)){
        state.chain=p;
        if(!state.frame){logLine("present %p",p);state.lockReady=ki_lock::start(state);loadPlugin();}
        if(ki_lock::intermediate(p)){
            // A display sample, never a game tick. Do not consume input,
            // clock the camera, re-evaluate a hit or replay any audio.
            const unsigned submitted=redraw?redraw(&state):0;
            static unsigned samples=0;
            if(++samples==1)logLine("KiwamiLock R26 extra presentation (HUD bridge %d)",!!redraw);
#ifdef KLS_QA
            qaExtra(p,submitted,samples);
#else
            (void)submitted;
#endif
            return oldPresent(p,sync,flags);
        }
        ++state.frame;
#ifdef KLS_QA
        qaCommand();
#endif
        ki_lock::present(state);
        if(state.onPresent)state.onPresent(&state);
#ifdef KLS_QA
        qaCapture(p);
#endif
    }
    return oldPresent(p,sync,flags);
}
static HRESULT (STDMETHODCALLTYPE *oldSwap)(IDXGIFactory*,IUnknown*,DXGI_SWAP_CHAIN_DESC*,IDXGISwapChain**);
static HRESULT STDMETHODCALLTYPE newSwap(IDXGIFactory* f,IUnknown* d,DXGI_SWAP_CHAIN_DESC* desc,IDXGISwapChain** swap){
#ifdef KLS_QA
    desc->Windowed=TRUE;desc->BufferDesc.RefreshRate={0,1};
    wchar_t upper[3]={};
    if(GetEnvironmentVariableW(L"KLS_TEST_UPPER",upper,3)==1&&upper[0]==L'1'){
        RECT box{};HWND win=desc->OutputWindow;
        const auto m=MonitorFromPoint(POINT{1280,-480},MONITOR_DEFAULTTONULL);
        MONITORINFO info{};info.cbSize=sizeof(info);
        DWORD id=0;GetWindowThreadProcessId(win,&id);
        if(id!=GetCurrentProcessId()||!m||!GetMonitorInfoW(m,&info)||
           info.rcMonitor.bottom>0||!GetWindowRect(win,&box))return E_FAIL;
        auto r=info.rcMonitor;
        const LONG padX=(r.right-r.left-box.right+box.left)/2,padY=(r.bottom-r.top-box.bottom+box.top)/2;
        if(padX<0||padY<0||!SetWindowPos(win,nullptr,r.left+padX,r.top+padY,0,0,
            SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER))return E_FAIL;
    }
#endif
    HRESULT hr=oldSwap(f,d,desc,swap);
    logLine("swap %dx%d window=%d fmt=%u hr=%08lx",desc->BufferDesc.Width,desc->BufferDesc.Height,desc->Windowed,desc->BufferDesc.Format,hr);
    if(SUCCEEDED(hr))setSlot(table(*swap)+8,present,oldPresent);
    return hr;
}
static decltype(&CreateDXGIFactory) oldFactory=nullptr;
static HRESULT WINAPI newFactory(REFIID iid,void** f){
    HRESULT hr=oldFactory(iid,f);
    if(SUCCEEDED(hr))setSlot(table(*f)+10,newSwap,oldSwap);
    logLine("factory %lx",hr);
    return hr;
}
static void* keyboardDevice=nullptr;
static kls::Keyboard keyboard;
using ReadBuf=HRESULT (STDMETHODCALLTYPE *)(void*,DWORD,DIDEVICEOBJECTDATA*,DWORD*,DWORD);
static ReadBuf oldBuffer;
static HRESULT STDMETHODCALLTYPE readBuffer(void* dev,DWORD size,DIDEVICEOBJECTDATA* data,DWORD* count,DWORD flags){
    if(dev!=keyboardDevice||!count||!data||flags||size!=sizeof(DIDEVICEOBJECTDATA)||*count>256)
        return oldBuffer(dev,size,data,count,flags);
    const DWORD cap=*count;
#ifndef KLS_QA
    HRESULT hr=oldBuffer(dev,size,data,count,flags);
    if(FAILED(hr)){keyboard.reset(state.keyboard);return hr;}
    if(*count>cap)return hr;
#else
    // Drive the production input translator through a virtual test keyboard.
    HRESULT hr=S_OK;
    *count=0;
    for(DWORD key=0;key<256&&*count<cap;++key)if(qaKeys[key]!=keyboard.held[key])
        data[(*count)++]={key,DWORD(qaKeys[key]),GetTickCount(),++keyboard.seq,0};
#endif
    *count=keyboard.update(state.frame,state.keyboard,data,*count,cap,GetTickCount(),
        [](BYTE* b){if(state.onKey)state.onKey(&state,b);});
    return hr;
}
using PadRead=DWORD (WINAPI *)(DWORD,XINPUT_STATE*);
static PadRead padRead;
static DWORD WINAPI processPad(DWORD i,XINPUT_STATE* p){
#ifdef KLS_QA
    DWORD result=ERROR_DEVICE_NOT_CONNECTED;
    if(!i&&p&&qaPadActive){*p=qaPad;result=ERROR_SUCCESS;}
#else
    DWORD result=padRead(i,p);
#endif
    if(i==0&&p){
        state.connected=result==ERROR_SUCCESS;
        state.pad=state.connected?*p:XINPUT_STATE{};
        if(state.lockReady)ki_lock::input(state,p);
#ifdef KLS_QA
        static unsigned prevButtons=0,prevHost=0;
        if(state.connected){
            auto digital=[](const XINPUT_GAMEPAD& g){return unsigned(g.wButtons)|(g.bLeftTrigger?0x10000:0)|(g.bRightTrigger?0x20000:0);};
            unsigned buttons=digital(state.pad.Gamepad),host=digital(p->Gamepad);
            if(prevButtons!=buttons||prevHost!=host)logLine("PAD %05x delivered %05x",buttons,host);
            prevButtons=buttons;prevHost=host;
        }
#endif
    }
    return result;
}
static HRESULT (STDMETHODCALLTYPE *oldDev)(void*,REFGUID,void**,IUnknown*);
static HRESULT STDMETHODCALLTYPE newDev(void* me,REFGUID guid,void** dev,IUnknown* outer){
    auto hr=oldDev(me,guid,dev,outer);
    logLine("DI device %08lx %08lx",guid.Data1,hr);
    if(SUCCEEDED(hr)&&guid==GUID_SysKeyboard){
        keyboardDevice=*dev;
        keyboard.reset(state.keyboard);
        setSlot(table(*dev)+10,readBuffer,oldBuffer);
        logLine("buffered keyboard=%p",oldBuffer);
    }
    return hr;
}
static decltype(&DirectInput8Create) realDI=nullptr;
#pragma comment(linker,"/export:DirectInput8Create=KlsDI8")
extern "C" HRESULT WINAPI KlsDI8(HINSTANCE h,DWORD v,REFIID id,LPVOID* d,LPUNKNOWN outer){
    if(!realDI){
        if(isGame)ki_lock::startR26(root,logLine);
        wchar_t path[MAX_PATH];GetSystemDirectoryW(path,MAX_PATH);wcscat_s(path,L"\\dinput8.dll");
        auto sys=LoadLibraryW(path);if(!sys)return DIERR_NOTFOUND;
        realDI=(decltype(realDI))GetProcAddress(sys,"DirectInput8Create");
        if(!realDI)return DIERR_NOTFOUND;
    }
    auto hr=realDI(h,v,id,d,outer);
    if(isGame&&SUCCEEDED(hr)){setSlot(table(*d)+3,newDev,oldDev);logLine("DirectInput ready");}
    return hr;
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,void*){
    if(reason==DLL_PROCESS_ATTACH){
        state.base=(uintptr_t)GetModuleHandleW(nullptr);
        wchar_t file[MAX_PATH];if(!GetModuleFileNameW(nullptr,file,MAX_PATH))return TRUE;
        auto name=wcsrchr(file,L'\\'); if(!name||_wcsicmp(name+1,L"ToukidenKiwami_tw.exe"))return TRUE;
        auto nt=(IMAGE_NT_HEADERS*)(state.base+((IMAGE_DOS_HEADER*)state.base)->e_lfanew);
        if(nt->FileHeader.TimeDateStamp!=0x5608987e||nt->OptionalHeader.SizeOfImage!=0x922000)return TRUE;
        GetModuleFileNameW(h,root,MAX_PATH);auto last=wcsrchr(root,L'\\');if(!last)return TRUE;last[1]=0;
        if(wcslen(root)+70>=MAX_PATH)return TRUE;
        state.log=logLine;
        isGame=true;
#ifdef KLS_QA
        if(!qaInit())return FALSE;
#endif
        hookImport("CreateDXGIFactory",newFactory,oldFactory);
        setSlot((void**)(state.base+0x500660),processPad,padRead);
        logLine("KiwamiLock base=%p dxgi=%p qa=%d",(void*)state.base,oldFactory,state.qa);
    }
    return TRUE;
}
