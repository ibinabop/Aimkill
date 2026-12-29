#include <Windows.h>
#include <Psapi.h>
#include <TlHelp32.h>
#include <string>
#include <fstream>
#include <ctime>
#include <wintrust.h>
#include <algorithm>
#include "SmartySafety.h"
#include <iostream>
#include <wbemidl.h>   // For WMI
#include <comdef.h>    // For COM utilities like ConvertBSTRToString

#pragma comment(lib, "wintrust.lib")  // For WinTrust
#pragma comment(lib, "wbemuuid.lib")  // For WMI functions (e.g., CLSID_WbemLocator)
#pragma comment(lib, "comsupp.lib")   // For COM utilities (e.g., ConvertBSTRToString)

void SmartyLog(const std::string& message)
{
    std::ofstream logFile("smarty_security_log.txt", std::ios::app);
    if (logFile.is_open()) {
        std::time_t now = std::time(nullptr);
        logFile << "[" << std::ctime(&now) << "] " << message << std::endl;
        logFile.close();
    }
}

void SmartyEnableDebugPrivileges() {
    HANDLE hToken;
    TOKEN_PRIVILEGES tokenPrivileges;

    if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken)) {
        LookupPrivilegeValue(NULL, SE_DEBUG_NAME, &tokenPrivileges.Privileges[0].Luid);
        tokenPrivileges.PrivilegeCount = 1;
        tokenPrivileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

        AdjustTokenPrivileges(hToken, FALSE, &tokenPrivileges, sizeof(TOKEN_PRIVILEGES), NULL, NULL);
        CloseHandle(hToken);
    }
}

void SmartyBlockNonMicrosoftDLLs() {
    PROCESS_MITIGATION_BINARY_SIGNATURE_POLICY policy = {};
    policy.MicrosoftSignedOnly = 1;

    if (!SetProcessMitigationPolicy(ProcessSignaturePolicy, &policy, sizeof(policy))) {
        SmartyLog("Failed to enforce Microsoft-signed binaries only.");
        ExitProcess(1);
    }
    else {
        SmartyLog("Microsoft-signed binaries enforcement policy applied.");
    }
}

bool SmartyVerifyModuleSignature(HMODULE module) {
    WCHAR modulePath[MAX_PATH];
    if (GetModuleFileNameW(module, modulePath, MAX_PATH) == 0) {
        return false;
    }

    std::wstring filePath(modulePath);
    if (filePath.substr(filePath.find_last_of(L".") + 1) == L"exe") {
        return true;
    }

    WINTRUST_FILE_INFO fileInfo = { 0 };
    fileInfo.cbStruct = sizeof(WINTRUST_FILE_INFO);
    fileInfo.pcwszFilePath = modulePath;

    WINTRUST_DATA trustData = { 0 };
    trustData.cbStruct = sizeof(WINTRUST_DATA);
    trustData.dwUIChoice = WTD_UI_NONE;
    trustData.fdwRevocationChecks = WTD_REVOKE_WHOLECHAIN;
    trustData.dwUnionChoice = WTD_CHOICE_FILE;
    trustData.pFile = &fileInfo;

    GUID WINTRUST_ACTION_GENERIC_VERIFY_V2 = { 0xaac56b, 0xcd44, 0x11d0, { 0x8c, 0xc2, 0x00, 0xc0, 0x4f, 0xc2, 0x95, 0xee } };
    LONG status = WinVerifyTrust(NULL, &WINTRUST_ACTION_GENERIC_VERIFY_V2, &trustData);

    return (status == ERROR_SUCCESS);
}

bool SmartyDetectThreadHijacking() {
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (hSnapshot == INVALID_HANDLE_VALUE) return false;

    THREADENTRY32 te = { sizeof(THREADENTRY32) };
    if (Thread32First(hSnapshot, &te)) {
        do {
            if (te.th32OwnerProcessID == GetCurrentProcessId()) {
                HANDLE hThread = OpenThread(THREAD_QUERY_INFORMATION | THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID);
                if (hThread) {
                    CONTEXT ctx = {};
                    ctx.ContextFlags = CONTEXT_CONTROL;

                    if (SuspendThread(hThread) != -1) {
                        if (GetThreadContext(hThread, &ctx)) {
                            void* rip = (void*)ctx.Rip;
                            if (!SmartyVerifyModuleSignature((HMODULE)rip)) {
                                SmartyLog("Thread hijacking detected at address: " + std::to_string((uintptr_t)rip));
                                CloseHandle(hThread);
                                return true;
                            }
                        }
                        ResumeThread(hThread);
                    }
                    CloseHandle(hThread);
                }
            }
        } while (Thread32Next(hSnapshot, &te));
    }
    CloseHandle(hSnapshot);
    return false;
}
bool SmartyDetectManualMapping() {
    SYSTEM_INFO si;
    GetSystemInfo(&si);

    MEMORY_BASIC_INFORMATION memInfo = {};
    for (BYTE* addr = (BYTE*)si.lpMinimumApplicationAddress; addr < (BYTE*)si.lpMaximumApplicationAddress; addr += memInfo.RegionSize) {
        if (VirtualQuery(addr, &memInfo, sizeof(memInfo))) {
            if ((memInfo.Protect & (PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_READ)) &&
                (memInfo.Type == MEM_PRIVATE || memInfo.Type == MEM_MAPPED)) {

                BYTE* baseAddr = (BYTE*)memInfo.BaseAddress;
                IMAGE_DOS_HEADER* dosHeader = reinterpret_cast<IMAGE_DOS_HEADER*>(baseAddr);
                if (dosHeader->e_magic == IMAGE_DOS_SIGNATURE) {
                    IMAGE_NT_HEADERS* ntHeaders = reinterpret_cast<IMAGE_NT_HEADERS*>(baseAddr + dosHeader->e_lfanew);
                    if (ntHeaders->Signature == IMAGE_NT_SIGNATURE) {
                        continue;
                    }
                }

                SmartyLog("Suspicious executable memory region detected: " + std::to_string((uintptr_t)memInfo.BaseAddress));
                return true;
            }
        }
    }
    return false;
}

bool SmartyDetectSuspiciousThreads() {
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (hSnapshot == INVALID_HANDLE_VALUE) return false;

    THREADENTRY32 te = { sizeof(THREADENTRY32) };
    if (Thread32First(hSnapshot, &te)) {
        do {
            if (te.th32OwnerProcessID == GetCurrentProcessId()) {
                HANDLE hThread = OpenThread(THREAD_QUERY_INFORMATION, FALSE, te.th32ThreadID);
                if (hThread) {
                    CONTEXT ctx = {};
                    ctx.ContextFlags = CONTEXT_CONTROL;

                    if (GetThreadContext(hThread, &ctx)) {
                        BYTE* threadStart = (BYTE*)ctx.Rip;

                        HMODULE modules[1024];
                        DWORD cbNeeded;
                        if (EnumProcessModules(GetCurrentProcess(), modules, sizeof(modules), &cbNeeded)) {
                            bool isKnown = false;
                            for (unsigned int i = 0; i < (cbNeeded / sizeof(HMODULE)); i++) {
                                MODULEINFO modInfo = {};
                                if (GetModuleInformation(GetCurrentProcess(), modules[i], &modInfo, sizeof(modInfo))) {
                                    BYTE* modBase = (BYTE*)modInfo.lpBaseOfDll;
                                    if (threadStart >= modBase && threadStart < modBase + modInfo.SizeOfImage) {
                                        isKnown = true;
                                        break;
                                    }
                                }
                            }
                            if (!isKnown) {
                                SmartyLog("Suspicious thread detected at address: " + std::to_string((uintptr_t)threadStart));
                                CloseHandle(hThread);
                                return true;
                            }
                        }
                    }
                    CloseHandle(hThread);
                }
            }
        } while (Thread32Next(hSnapshot, &te));
    }
    CloseHandle(hSnapshot);
    return false;
}
void SmartyProtectProcessMemory() {
    SYSTEM_INFO si;
    GetSystemInfo(&si);

    MEMORY_BASIC_INFORMATION mbi;
    for (BYTE* addr = (BYTE*)si.lpMinimumApplicationAddress; addr < (BYTE*)si.lpMaximumApplicationAddress; addr += mbi.RegionSize) {
        if (VirtualQuery(addr, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
            if (mbi.Protect == PAGE_EXECUTE_READWRITE || mbi.Protect == PAGE_READWRITE) {
                DWORD oldProtect;
                VirtualProtect(addr, mbi.RegionSize, PAGE_READONLY, &oldProtect);
                SmartyLog("Memory protection enforced on address: " + std::to_string((uintptr_t)addr));
            }
        }
    }
}
bool SmartyDetectAPIHooks() {
    const FARPROC originalCreateFile = GetProcAddress(GetModuleHandle("kernel32.dll"), "CreateFileW");
    if (originalCreateFile != GetProcAddress(GetModuleHandle("kernel32.dll"), "CreateFileW")) {
        SmartyLog("API Hooking detected on CreateFileW.");
        return true;
    }

    return false;
}
bool SmartyDetectRemoteThreadInjection() {
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (hSnapshot == INVALID_HANDLE_VALUE) return false;

    THREADENTRY32 te = { sizeof(THREADENTRY32) };
    if (Thread32First(hSnapshot, &te)) {
        do {
            if (te.th32OwnerProcessID != GetCurrentProcessId()) {
                HANDLE hThread = OpenThread(THREAD_QUERY_INFORMATION, FALSE, te.th32ThreadID);
                if (hThread) {
                    CONTEXT ctx = {};
                    ctx.ContextFlags = CONTEXT_CONTROL;
                    if (GetThreadContext(hThread, &ctx)) {
                        SmartyLog("Remote thread detected from process ID: " + std::to_string(te.th32OwnerProcessID));
                    }
                    CloseHandle(hThread);
                }
            }
        } while (Thread32Next(hSnapshot, &te));
    }
    CloseHandle(hSnapshot);
    return false;
}
void SaveDetailsToHiddenFile() {
    // Disabled hidden block file creation
}

void SmartyStartSecurityMonitoringNew()
{
    // Safe no-op
}

