#pragma once
#include <windows.h>
#include <dxgi.h>
#include <d3d11.h>
#include <xinput.h>
#include <cstdint>
struct KlsBridge {
    unsigned abi=1, frame=0;
    uintptr_t base=0;
    void (*log)(const char*,...)=nullptr;
    IDXGISwapChain* chain=nullptr;
    unsigned char keyboard[256]={};
    XINPUT_STATE pad={};
    bool connected=false, qa=false;
    void (*onPresent)(KlsBridge*)=nullptr;
    void (*onKey)(KlsBridge*,BYTE*)=nullptr;
    void (*onStick)(KlsBridge*,XINPUT_STATE*)=nullptr;
    void (*onStop)()=nullptr;
};
using Attach=bool(*)(KlsBridge*);
