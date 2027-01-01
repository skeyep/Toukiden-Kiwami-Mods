#pragma once
#include <windows.h>
#include <dxgi.h>
#include <d3d11.h>
#include <xinput.h>
#include <cstdint>
#include "lock/pad.h"
struct KlsBridge {
    unsigned abi=2, frame=0;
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
    ki_lock::Pad route{};
    bool lockReady=false,swordPad=false,swordFocus=false;
    uintptr_t selected=0,temporary=0;
};
using Attach=bool(*)(KlsBridge*);
