#pragma once
#include <Windows.h>
#include <winternl.h>
#include "Lazy.h"


#define DbgBreakPoint_FUNC_SIZE 0x2
#define DbgUiRemoteBreakin_FUNC_SIZE 0x54
#define NtContinue_FUNC_SIZE 0x18

struct FUNC {
    const char* name;
    FARPROC addr;
    SIZE_T size;
};

FUNC funcList[] = {
    { "DbgBreakPoint", 0, DbgBreakPoint_FUNC_SIZE },
    { "DbgUiRemoteBreakin", 0, DbgUiRemoteBreakin_FUNC_SIZE },
    { "NtContinue", 0, NtContinue_FUNC_SIZE }
};


void AntiAttach() {
    while (true)
    {
        DWORD pid = GetCurrentProcessId();

        WCHAR modName[MAX_PATH] = { 0 };
        HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, 0, pid);

        HMODULE hMod = LoadLibrary("ntdll.dll");
        for (int i = 0; i < _countof(funcList); ++i) {
            funcList[i].addr = GetProcAddress(hMod, funcList[i].name);
        }

        bool result = false;
        auto base_address = GetModuleHandleA(0);
        if (wcsstr((WCHAR*)base_address, L"ntdll") || wcsstr((WCHAR*)base_address, (L"NTDLL"))) {
            for (int i = 0; i < _countof(funcList); ++i) {
                DWORD dwOldProtect;

                VirtualProtectEx(hProcess, funcList[i].addr, funcList[i].size, PAGE_EXECUTE_READWRITE, &dwOldProtect);
                result = WriteProcessMemory(hProcess, funcList[i].addr, funcList[i].addr, funcList[i].size, NULL);
                VirtualProtectEx(hProcess, funcList[i].addr, funcList[i].size, dwOldProtect, NULL);

                if (!result) break;
            }
        }

        CloseHandle(hProcess);
    }
}

void anti_dump()
{
    const auto peb = (PPEB)__readgsqword(0x60);

    const auto in_load_order_module_list = (PLIST_ENTRY)peb->Ldr->Reserved2[1];
    const auto table_entry = CONTAINING_RECORD(in_load_order_module_list, LDR_DATA_TABLE_ENTRY, Reserved1[0]);
    const auto p_size_of_image = (PULONG)&table_entry->Reserved3[1];
    *p_size_of_image = (ULONG)((INT_PTR)table_entry->DllBase + 0x100000);
};
typedef NTSTATUS(__stdcall* _NtQueryInformationProcess)(_In_ HANDLE, _In_  unsigned int, _Out_ PVOID, _In_ ULONG, _Out_ PULONG);
typedef NTSTATUS(__stdcall* _SetInformationThread)(_In_ HANDLE, _In_ THREAD_INFORMATION_CLASS, _In_ PVOID, _In_ ULONG);
typedef NTSTATUS(__stdcall* _NtSetInformationThread)(_In_ HANDLE, _In_ THREAD_INFORMATION_CLASS, _In_ PVOID, _In_ ULONG);



int debugstring()
{
    LI_FN(SetLastError).safe()(0);
    LI_FN(OutputDebugStringA).safe()("ReFo Security");
    const auto last_error = LI_FN(GetLastError).safe()();

    return last_error != 0;
}

int hidethread()
{
    unsigned long thread_hide_from_debugger = 0x11;

    const auto ntdll = LI_FN(LoadLibraryA).safe()("ntdll.dll");

    if (ntdll == INVALID_HANDLE_VALUE || ntdll == NULL) { return false; }

    _NtQueryInformationProcess NtQueryInformationProcess = NULL;
    NtQueryInformationProcess = (_NtQueryInformationProcess)LI_FN(GetProcAddress).safe()(ntdll, "NtQueryInformationProcess");

    if (NtQueryInformationProcess == NULL) { return false; }

    (_NtSetInformationThread)(GetCurrentThread(), thread_hide_from_debugger, 0, 0, 0);

    return true;
}

int remotepresent()
{
    int debugger_present = false;

    LI_FN(CheckRemoteDebuggerPresent).safe()(LI_FN(GetCurrentProcess).safe()(), &debugger_present);

    return debugger_present;
}

int contextthread()
{
    int found = false;
    CONTEXT ctx = { 0 };
    void* h_thread = LI_FN(GetCurrentThread).safe()();

    ctx.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    if (LI_FN(GetThreadContext).safe()(h_thread, &ctx))
    {
        if ((ctx.Dr0 != 0x00) || (ctx.Dr1 != 0x00) || (ctx.Dr2 != 0x00) || (ctx.Dr3 != 0x00) || (ctx.Dr6 != 0x00) || (ctx.Dr7 != 0x00))
        {
            found = true;
        }
    }

    return found;
}

