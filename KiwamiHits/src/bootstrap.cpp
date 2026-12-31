#include <windows.h>
#include <cwchar>
#include <cstdint>

namespace kh {
void initialize(HMODULE owner) noexcept;
static HMODULE self;
static HMODULE compiler;
static INIT_ONCE systemReady = INIT_ONCE_STATIC_INIT;
static INIT_ONCE start = INIT_ONCE_STATIC_INIT;
static BOOL CALLBACK systemLibrary(PINIT_ONCE, PVOID, PVOID*) noexcept {
    wchar_t path[MAX_PATH+32];
    auto n = GetSystemDirectoryW(path, MAX_PATH);
    if (!n || n >= MAX_PATH) return FALSE;
    wcscat_s(path, L"\\D3DCompiler_43.dll");
    compiler = LoadLibraryExW(path, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!compiler || compiler == self) {compiler = nullptr; return FALSE;}
    return TRUE;
}
static BOOL CALLBACK startPlugin(PINIT_ONCE, PVOID, PVOID*) noexcept {
    initialize(self);
    return TRUE;
}
static HRESULT WINAPI missing() noexcept {return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);}
}
extern "C" {
FARPROC KHExports[18]{};
FARPROC KHResolve(unsigned ordinal) noexcept {
    using namespace kh;
    if (!ordinal || ordinal >= 18 || !InitOnceExecuteOnce(&systemReady, systemLibrary, nullptr, nullptr))
        return reinterpret_cast<FARPROC>(missing);
    auto fn = GetProcAddress(compiler, MAKEINTRESOURCEA(ordinal));
    if (!fn) return reinterpret_cast<FARPROC>(missing);
    if (ordinal == 15)
        InitOnceExecuteOnce(&start, startPlugin, nullptr, nullptr);
    InterlockedExchangePointer(reinterpret_cast<void* volatile*>(&KHExports[ordinal]), reinterpret_cast<void*>(fn));
    return fn;
}
}
BOOL WINAPI DllMain(HMODULE owner, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH) kh::self = owner;
    return TRUE;
}
