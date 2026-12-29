#pragma once
#include <windows.h>
#include <string>

namespace Engine {
    extern HANDLE hProc;
    extern DWORD_PTR cachedAddr;
    extern bool isSearching;
    extern bool Enabled;

    void Init();
}