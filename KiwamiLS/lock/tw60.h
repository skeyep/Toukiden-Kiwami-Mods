#pragma once
#include <windows.h>
#include <wincrypt.h>
#include <cwchar>
#include <cstring>

// TW60 R26 ships its own DirectInput loader. In a separate profile with
// KiwamiLock enabled the manager selects this loader instead. Accept only
// the reviewed R26 module, never enumerate plugins or load a path from the
// command line. No marker and no explicit launch flag means stock behavior.
namespace ki_lock {
inline bool r26hash(HANDLE file){
    constexpr unsigned char digest[]={
        0x2e,0x13,0x01,0x5d,0xd1,0x0e,0x70,0xcc,0xef,0x50,0xda,0x18,0x24,0xeb,0xf0,0xcb,
        0xc1,0xee,0x0e,0xfc,0x85,0x58,0x00,0x8d,0x64,0x35,0x63,0x6b,0x7e,0xda,0x77,0xb5
    };
    if(GetFileSize(file,nullptr)!=92672)return false;
    HCRYPTPROV provider=0;HCRYPTHASH hash=0;
    if(!CryptAcquireContextW(&provider,nullptr,nullptr,PROV_RSA_AES,CRYPT_VERIFYCONTEXT))return false;
    bool ok=CryptCreateHash(provider,CALG_SHA_256,0,0,&hash)!=FALSE;
    BYTE data[4096];DWORD n=0;
    while(ok){
        ok=ReadFile(file,data,sizeof(data),&n,nullptr)!=FALSE;
        if(!ok||!n)break;
        ok=CryptHashData(hash,data,n,0)!=FALSE;
    }
    n=sizeof(digest);
    ok=ok&&CryptGetHashParam(hash,HP_HASHVAL,data,&n,0)&&n==sizeof(digest)&&!memcmp(data,digest,n);
    if(hash)CryptDestroyHash(hash);
    CryptReleaseContext(provider,0);
    return ok;
}
inline uintptr_t verifiedR26(){
    wchar_t flag[4]{};
    if(GetEnvironmentVariableW(L"KIWAMI_TW60_R26",flag,4)!=1||flag[0]!=L'1')return 0;
    const auto mod=GetModuleHandleW(L"TW60.asi");
    if(!mod)return 0;
    wchar_t path[MAX_PATH]{};
    const auto n=GetModuleFileNameW(mod,path,MAX_PATH);
    if(!n||n>=MAX_PATH)return 0;
    const auto f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE)return 0;
    const bool ok=r26hash(f);
    CloseHandle(f);
    return ok?reinterpret_cast<uintptr_t>(mod):0;
}
inline void startR26(const wchar_t* folder,void (*log)(const char*,...)){
    wchar_t request[4]{};
    if(GetEnvironmentVariableW(L"KIWAMI_TW60_R26",request,4)!=1||request[0]!=L'1')return;
    wchar_t file[MAX_PATH]{};
    if(wcslen(folder)+32>=MAX_PATH)return;
    swprintf_s(file,L"%sTW60-private-test.marker",folder);
    if(GetFileAttributesW(file)&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)){
        log("KiwamiLock TW60 private profile missing");return;
    }
    swprintf_s(file,L"%sTW60.asi",folder);
    if(GetFileAttributesW(file)&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)){
        log("KiwamiLock TW60 file missing");return;
    }
    const auto f=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE){log("KiwamiLock TW60 read failed");return;}
    const bool valid=r26hash(f);
    const auto module=valid?LoadLibraryExW(file,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32|LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR):nullptr;
    const DWORD failure=valid?GetLastError():ERROR_INVALID_DATA;
    CloseHandle(f);
    using Init=void (WINAPI *)();
    const auto init=module?reinterpret_cast<Init>(GetProcAddress(module,"InitializeASI")):nullptr;
    if(init){init();log("KiwamiLock TW60 R26 initialized");}
    else log("KiwamiLock TW60 R26 rejected %lu",failure);
}
}
