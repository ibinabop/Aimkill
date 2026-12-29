#pragma once
#include <thread>
#include <iostream>
#include <atomic>
#include <string>
#include <vector>
#include <TlHelp32.h>
#include <src/adb/adb32.hpp>
#include <src/adb/adb.hpp>
#include "src/Overlay/Overlay.hpp"
#include <src/Globals.hpp>
#include <EspLines/Data/Data.hpp>
#include <EspLines/Memory/Memory.hpp>
#include <EspLines/Offsets.hpp>
#include <EspLines/Visuals/Visual.hpp>
#include <src/adb/obfusheader.h>
#include <winhttp.h>
#include <ShObjIdl_core.h>
#include <tchar.h>
#include <dwmapi.h>
#include <string>
#include <windows.h>
#include <tlhelp32.h>
#include <algorithm>  // for std::transform (optional)


using namespace adb;
std::wstring StringToWString(const std::string& s) {
    if (s.empty()) return std::wstring();
    int size_needed = MultiByteToWideChar(CP_UTF8, 0, &s[0], (int)s.size(), NULL, 0);
    std::wstring wstrTo(size_needed, 0);
    MultiByteToWideChar(CP_UTF8, 0, &s[0], (int)s.size(), &wstrTo[0], size_needed);
    return wstrTo;
}

std::string WStringToString(const std::wstring& s) {
    if (s.empty()) return std::string();
    int size_needed = WideCharToMultiByte(CP_UTF8, 0, &s[0], (int)s.size(), NULL, 0, NULL, NULL);
    std::string strTo(size_needed, 0);
    WideCharToMultiByte(CP_UTF8, 0, &s[0], (int)s.size(), &strTo[0], size_needed, NULL, NULL);
    return strTo;
}


// Helper: narrow → wide (simple version, assumes ASCII / your locale)
std::wstring to_wstring(const std::string& str) {
    return std::wstring(str.begin(), str.end());
    // Better (but more code): use MultiByteToWideChar → see below
}

DWORD GetProcessIdByName(const std::string& processName) {
    const std::wstring wName = to_wstring(processName);

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return 0;

    if (Process32FirstW(snapshot, &entry)) {
        do {
            // Now both sides are wchar_t*
            if (_wcsicmp(entry.szExeFile, wName.c_str()) == 0) {  // case-insensitive
                CloseHandle(snapshot);
                return entry.th32ProcessID;
            }
        } while (Process32NextW(snapshot, &entry));
    }

    CloseHandle(snapshot);
    return 0;
}

bool IsDllLoaded(DWORD pid, const std::string& dllName) {
    const std::wstring wDll = to_wstring(dllName);

    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (hSnap == INVALID_HANDLE_VALUE) return false;

    MODULEENTRY32W modEntry{};
    modEntry.dwSize = sizeof(modEntry);

    if (Module32FirstW(hSnap, &modEntry)) {
        do {
            if (_wcsicmp(modEntry.szModule, wDll.c_str()) == 0) {
                CloseHandle(hSnap);
                return true;
            }
        } while (Module32NextW(hSnap, &modEntry));
    }

    CloseHandle(hSnap);
    return false;
}
bool InjectDLL(DWORD pid, const std::string& dllPath) {
    HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
    if (!hProcess) return false;

    void* pRemotePath = VirtualAllocEx(hProcess, NULL, dllPath.size() + 1, MEM_COMMIT, PAGE_READWRITE);
    WriteProcessMemory(hProcess, pRemotePath, dllPath.c_str(), dllPath.size() + 1, NULL);

    HANDLE hThread = CreateRemoteThread(hProcess, NULL, 0, (LPTHREAD_START_ROUTINE)GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryA"), pRemotePath, 0, NULL);
    WaitForSingleObject(hThread, INFINITE);

    VirtualFreeEx(hProcess, pRemotePath, 0, MEM_RELEASE);
    CloseHandle(hThread);
    CloseHandle(hProcess);
    return true;
}

void adb_init() {
    if (Offsets::Il2Cpp != 0) return;

    std::string bs = adb_module::utils::get_bluestacks_path();
    std::string adb_long = bs + OBF("\\HD-Adb.exe");
    std::string adb = adb_module::utils::get_short_path(adb_long);
    adb_module::initialize(adb);
    std::string pid = adb_module::get_game_pid(adb);

    auto maps = adb_module::get_libil2cpp_maps(adb, pid);
    Offsets::Il2Cpp = adb_module::get_first_mapping_base(maps);

    if (Offsets::Il2Cpp) {
        std::cout << OBF("[adb] libil2cpp base: 0x")
            << std::hex << Offsets::Il2Cpp
            << std::dec << std::endl;
    }
    else {
        std::cout << OBF("[adb] Failed to find libil2cpp base address.") << std::endl;
    }
}


void adbInit() 
{
    TerminateAdbProcesses();
    ExecuteADBCommand("kill-server");
    ExecuteADBCommand("devices");

    if (!ChangeDirectory(GetExecutableDirectory())) {
        MessageBox(NULL, "Error getting emulator directory", "Error", NULL);
    }

    std::string il2cppStr = ExecuteShellCommandNoSu("cat /proc/$(pidof com.dts.freefiremax)/maps | grep libil2cpp.so");
    if (il2cppStr.empty()) {
        MessageBox(NULL, "Error Get Il2cpp Emulator", "Error", NULL);
    }

    Offsets::Il2Cpp = ConvertToUintPtr(il2cppStr);
    if (Offsets::Il2Cpp == 0) {
        MessageBox(NULL, "Error Get Il2cpp Panel", "Error", NULL);
    }
}




