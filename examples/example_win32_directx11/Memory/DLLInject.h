#include <windows.h>
#include <wininet.h>
#include <iostream>
#include <string>
#include <sstream>
#include <TlHelp32.h>
#include <codecvt>
#include <locale>
#include <shlwapi.h> // For checking file existence
#include <Urlmon.h>
#include <examples/example_win32_directx11/auth/skStr.h>




#pragma comment(lib, "wininet.lib")
#pragma comment(lib, "shlwapi.lib") // For PathFileExists function

extern PipeClient client;
extern std::string MemoryLogs;

DWORD ProcessId = 0;
HANDLE ProcessHandle;

DWORD GetProcessId(const char* processName)
{
    DWORD processId = 0;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot != INVALID_HANDLE_VALUE)
    {
        PROCESSENTRY32 processEntry = { sizeof(PROCESSENTRY32) };
        if (Process32First(snapshot, &processEntry))
        {
            do
            {
                if (strcmp(processEntry.szExeFile, processName) == 0)
                {
                    processId = processEntry.th32ProcessID;
                    break;
                }
            } while (Process32Next(snapshot, &processEntry));
        }
        CloseHandle(snapshot);
    }
    return processId;
}

bool DownloadFile(const char* url, const char* filePath)
{
    return false;
}

bool InjectDLL(DWORD processId, const char* dllPath)
{
    HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, processId);
    if (hProcess == NULL)
        return false;

    LPVOID pDllPath = VirtualAllocEx(hProcess, NULL, (strlen(dllPath) + 1) * sizeof(char), MEM_COMMIT, PAGE_READWRITE);
    if (pDllPath == NULL)
    {
        CloseHandle(hProcess);
        return false;
    }

    if (!WriteProcessMemory(hProcess, pDllPath, (LPVOID)dllPath, (strlen(dllPath) + 1) * sizeof(char), NULL))
    {
        VirtualFreeEx(hProcess, pDllPath, 0, MEM_RELEASE);
        CloseHandle(hProcess);
        return false;
    }

    HANDLE hThread = CreateRemoteThread(hProcess, NULL, 0, (LPTHREAD_START_ROUTINE)LoadLibraryA, pDllPath, 0, NULL);
    if (hThread == NULL)
    {
        VirtualFreeEx(hProcess, pDllPath, 0, MEM_RELEASE);
        CloseHandle(hProcess);
        return false;
    }

    WaitForSingleObject(hThread, INFINITE);

    VirtualFreeEx(hProcess, pDllPath, 0, MEM_RELEASE);
    CloseHandle(hThread);
    CloseHandle(hProcess);

    return true;
}

std::string wstring_to_string(const std::wstring& wstr)
{
    std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
    return converter.to_bytes(wstr);
}

bool FileExists(const char* filePath)
{
    return PathFileExistsA(filePath);
}


bool InjectDLL2(const std::wstring& fileName, const std::wstring& targetProcessName) {

    PROCESSENTRY32W processEntry;
    processEntry.dwSize = sizeof(PROCESSENTRY32W);
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnapshot == INVALID_HANDLE_VALUE) {
        return false;
    }

    if (Process32FirstW(hSnapshot, &processEntry)) {
        do {
            if (std::wstring_view(processEntry.szExeFile) == targetProcessName) {
                HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, processEntry.th32ProcessID);
                if (!hProcess) {
                    CloseHandle(hSnapshot);
                    return false;
                }

                LPVOID allocMemAddress = VirtualAllocEx(hProcess, NULL, (fileName.length() + 1) * sizeof(wchar_t), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
                if (!allocMemAddress) {
                    CloseHandle(hProcess);
                    CloseHandle(hSnapshot);
                    return false;
                }

                if (!WriteProcessMemory(hProcess, allocMemAddress, fileName.c_str(), (fileName.length() + 1) * sizeof(wchar_t), NULL)) {
                    VirtualFreeEx(hProcess, allocMemAddress, 0, MEM_RELEASE);
                    CloseHandle(hProcess);
                    CloseHandle(hSnapshot);
                    return false;
                }

                HMODULE hModule = GetModuleHandleW(L"kernel32.dll");
                FARPROC loadLibraryAddr = GetProcAddress(hModule, "LoadLibraryW");
                if (!loadLibraryAddr) {
                    VirtualFreeEx(hProcess, allocMemAddress, 0, MEM_RELEASE);
                    CloseHandle(hProcess);
                    CloseHandle(hSnapshot);
                    return false;
                }

                HANDLE hThread = CreateRemoteThread(hProcess, NULL, 0, (LPTHREAD_START_ROUTINE)loadLibraryAddr, allocMemAddress, 0, NULL);
                if (!hThread) {
                    VirtualFreeEx(hProcess, allocMemAddress, 0, MEM_RELEASE);
                    CloseHandle(hProcess);
                    CloseHandle(hSnapshot);
                    return false;
                }

                CloseHandle(hThread);
                CloseHandle(hProcess);
                CloseHandle(hSnapshot);
                return true;
            }
        } while (Process32NextW(hSnapshot, &processEntry));
    }

    CloseHandle(hSnapshot);
    return false;
}



void ChamsMenu()
{
    MemoryLogs = "Chams Menu is disabled.";
}

void ChamsController(bool state)
{
    if (state) // CONNECT
    {
        const char* dllPath = "C:\\Windows\\SysWOW64\\ChamsController.dll";

        const char* emulators[] =
        {
            "HD-Player.exe",
            "MEmuHeadless.exe"
        };

        DWORD procId = 0;

        for (const char* proc : emulators)
        {
            procId = GetProcessId(proc);
            if (procId != 0)
                break;
        }

        if (procId == 0)
        {
            MemoryLogs = "Emulator Not Found!";

            notificationSystem.AddNotification(
                "Notification",
                "Emulator not Found!",
                ImGui::GetColorU32(c::accent)
            );
            return;
        }

        if (!FileExists(dllPath))
        {
            MemoryLogs = "DLL Not Found!";

            notificationSystem.AddNotification(
                "Notification",
                "DLL Not Found!",
                ImGui::GetColorU32(c::accent)
            );
            return;
        }

        if (InjectDLL(procId, dllPath))
        {
            MemoryLogs = "Chams Connected : Activated!";

            notificationSystem.AddNotification(
                "Notification",
                "Successfully Connected",
                ImGui::GetColorU32(c::accent)
            );

            client.Connect();
        }
        else
        {
            MemoryLogs = "Chams Connected : Failed!";

            notificationSystem.AddNotification(
                "Notification",
                "Failed Connect!",
                ImGui::GetColorU32(c::accent)
            );

            client.Disconnect();
        }
    }
    else // DISCONNECT
    {
        client.Disconnect();

        MemoryLogs = "Chams Disconnected!";

        notificationSystem.AddNotification(
            "Notification",
            "Disconnected",
            ImGui::GetColorU32(c::accent)
        );
    }
}


#pragma once
