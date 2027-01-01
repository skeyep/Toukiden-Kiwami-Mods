#pragma once
#include "runtime/bridge.h"
namespace ki_lock {
bool start(KlsBridge& link);
void input(KlsBridge& link,XINPUT_STATE* output);
bool intermediate(IDXGISwapChain* chain);
void present(KlsBridge& link);
}
