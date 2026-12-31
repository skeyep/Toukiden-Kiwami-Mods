#pragma once
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cwchar>
#include <algorithm>

namespace kh {
struct Settings {
    bool enabled = true, criticalEffects = true, logHits = false, showParts = true;
    float scale = 1.f, lifetime = 1.05f, lift = 32.f;
};
inline wchar_t configFile[MAX_PATH+48]{};
inline wchar_t logFile[MAX_PATH+48]{};
inline void paths(HMODULE self) noexcept {
    wchar_t file[MAX_PATH+1]{};
    if (!GetModuleFileNameW(self, file, MAX_PATH)) return;
    auto* sep = wcsrchr(file, L'\\');
    if (!sep) return;
    *sep = 0;
    swprintf_s(configFile, L"%s\\KiwamiHits\\settings.ini", file);
    swprintf_s(logFile, L"%s\\KiwamiHits\\KiwamiHits.log", file);
}
inline void report(const char* format, ...) noexcept {
    if (!*logFile) return;
    char buf[1100];
    int off = sprintf_s(buf, "%llu/%lu ", GetTickCount64(), GetCurrentThreadId());
    va_list v;
    va_start(v, format);
    vsnprintf_s(buf+off, sizeof(buf)-off-3, _TRUNCATE, format, v);
    va_end(v);
    strcat_s(buf, "\r\n");
    auto out = CreateFileW(logFile, FILE_APPEND_DATA, FILE_SHARE_READ|FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out != INVALID_HANDLE_VALUE) {
        DWORD written{};
        WriteFile(out, buf, (DWORD)strlen(buf), &written, nullptr);
        CloseHandle(out);
    }
}
inline int option(const wchar_t* name, int fallback, int low, int high) noexcept {
    wchar_t value[48]{};
    if (!GetPrivateProfileStringW(L"Hits",name,L"",value,48,configFile)) return fallback;
    wchar_t* end{};
    long n = wcstol(value,&end,10);
    if (end == value || *end) return fallback;
    return std::clamp(int(n),low,high);
}
inline Settings readSettings() noexcept {
    Settings s;
    s.enabled = option(L"Enabled",1,0,1) != 0;
    s.criticalEffects = option(L"CriticalEffects",1,0,1) != 0;
    s.logHits = option(L"LogHits",0,0,1) != 0;
    s.showParts = option(L"ShowPartOnly",1,0,1) != 0;
    s.scale = option(L"Scale",100,60,180) / 100.f;
    s.lifetime = option(L"DurationMs",1050,450,2500) / 1000.f;
    s.lift = float(option(L"Lift",32,-120,160));
    return s;
}
inline bool settingsChanged(ULONGLONG now) noexcept {
    static ULONGLONG next = 0;
    static FILETIME stamp{};
    if (now < next) return false;
    next=now+900;
    WIN32_FILE_ATTRIBUTE_DATA info{};
    GetFileAttributesExW(configFile, GetFileExInfoStandard, &info);
    if (!CompareFileTime(&stamp, &info.ftLastWriteTime)) return false;
    stamp=info.ftLastWriteTime;
    return true;
}
}
