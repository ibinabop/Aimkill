#pragma once
#include <Windows.h>
#include <vector>
#include <string>
#include <unordered_map>
#include <iostream>
#include <TlHelp32.h>
#include <tchar.h>
#define WIN32_LEAN_AND_MEAN
#include <winternl.h>
#include <sstream>
#include <windows.h>
#include <mmsystem.h>
#include <map>
#include <mutex>
#include <examples/example_win32_directx11/Auth/skStr.h>
#include <future>
#include <imgui_settings.h>
#include "AimMem.h"


#pragma comment(lib, "ntdll.lib")


extern NotificationSystem notificationSystem;

extern std::string MemoryLogs;



class AdvanceMemory
{

public:
    DWORD ProcessId = 0;
    HANDLE ProcessHandle;


    std::mutex mtx;



    typedef struct _MEMORY_REGION {
        DWORD_PTR dwBaseAddr;
        DWORD_PTR dwMemorySize;
    }MEMORY_REGION;

    int GetPid(const char* procname) {

        if (procname == NULL)
            return 0;
        DWORD pid = 0;
        DWORD threadCount = 0;

        HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        PROCESSENTRY32 pe;

        pe.dwSize = sizeof(PROCESSENTRY32);
        Process32First(hSnap, &pe);
        while (Process32Next(hSnap, &pe)) {
            if (_tcsicmp(pe.szExeFile, procname) == 0) {
                if ((int)pe.cntThreads > threadCount) {
                    threadCount = pe.cntThreads;

                    pid = pe.th32ProcessID;

                }
            }
        }
        return pid;
    }

    const char* GetEmulatorRunning() {
        if (GetPid("HD-Player.exe") != 0)
            return "HD-Player.exe";

        else if (GetPid("LdVBoxHeadless.exe") != 0)
            return "LdVBoxHeadless.exe";

        else if (GetPid("MEmuHeadless.exe") != 0)
            return "MEmuHeadless.exe";

        else if (GetPid("LdVBoxHeadless.exe") != 0)
            return "LdVBoxHeadless.exe";

        else if (GetPid("AndroidProcess.exe") != 0)
            return "AndroidProcess.exe";

        else if (GetPid("aow_exe.exe") != 0)
            return "aow_exe.exe";

        else if (GetPid("NoxVMHandle.exe") != 0)
            return "NoxVMHandle.exe";
    }


    struct EntityFPS144Here
    {
        DWORD_PTR addressFPS144;
        std::vector<BYTE> patternFPS144;
    };

    std::vector<EntityFPS144Here> OldFPS144;
    std::vector<DWORD_PTR> NewFPS144;

    struct EntityHereFPS144
    {
        std::vector<EntityFPS144Here> FPS144originalBytesMap;
        DWORD_PTR addressFPS144;
    };

    std::unordered_map<uintptr_t, std::vector<BYTE>> FPS144originalBytesMap;


    std::vector<BYTE> HighFPSSearch = { 0x30, 0x48, 0x2D, 0xE9, 0xA4, 0x40, 0x9F, 0xE5, 0x04, 0x40, 0x8F, 0xE0, 0x00, 0x00, 0xD4, 0xE5, 0x00, 0x00, 0x50, 0xE3, 0x04, 0x00, 0x00, 0x1A, 0x94, 0x00, 0x9F, 0xE5 };

    std::vector<BYTE> HighFPSReplace = { 0x01, 0x00, 0xA0, 0xE3, 0x1E, 0xFF, 0x2F, 0xE1 };


    bool FPS144()
    {
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        DWORD_PTR startAddress = reinterpret_cast<DWORD_PTR>(si.lpMinimumApplicationAddress);
        DWORD_PTR endAddress = reinterpret_cast<DWORD_PTR>(si.lpMaximumApplicationAddress);


        if (!AttackProcess("HD-Player.exe"))
        {
            MemoryLogs = "Emulator Not Found !";
            notificationSystem.AddNotification("Notification", "Emulator Not Found !", ImGui::GetColorU32(c::accent));
            return false;
        }

        notificationSystem.AddNotification("Notification", "Pattern: Scanning!", ImGui::GetColorU32(c::accent));
        MemoryLogs = "Pattern : Scanning!";

        NewFPS144.clear();
        OldFPS144.clear();

        if (!MidFindPattern(startAddress, endAddress, HighFPSSearch.data(), HighFPSSearch.size(), NewFPS144))
        {
            notificationSystem.AddNotification("Notification", "Pattern search failed.", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Pattern search failed.";
            return false;
        }

        if (NewFPS144.empty())
        {
            notificationSystem.AddNotification("Notification", "Address Not Found!", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Address Not Found!";
            return false;
        }

        notificationSystem.AddNotification("Notification", "Scan results found!", ImGui::GetColorU32(c::accent));
        MemoryLogs = "Scan results found!";
        return true;
    }
    bool OnFPS144()
    {

        if (NewFPS144.empty())
        {
            MemoryLogs = "No addresses found!";
            notificationSystem.AddNotification("Notification", "No addresses found!", ImGui::GetColorU32(c::accent));
            return false;
        }

        MemoryLogs = "Scan results found. Replacing values...";
        notificationSystem.AddNotification("Notification", "Scan results found!", ImGui::GetColorU32(c::accent));

        for (const auto& address : NewFPS144)
        {
            if (!WriteProcessMemory(ProcessHandle, reinterpret_cast<LPVOID>(address), HighFPSReplace.data(), HighFPSReplace.size(), nullptr))
            {
                MemoryLogs += "Failed to write memory at address";
                notificationSystem.AddNotification("Notification", "Failed to write memory!", ImGui::GetColorU32(c::accent));
                continue;
            }

            MemoryLogs = "Successfully applied";
            notificationSystem.AddNotification("Notification", "FPS144: Successfully applied !", ImGui::GetColorU32(c::accent));
        }

        return true;
    }

    bool OFFFPS144()
    {
        if (NewFPS144.empty())
        {
            MemoryLogs = "No addresses found!";
            notificationSystem.AddNotification("Notification", "No addresses found!", ImGui::GetColorU32(c::accent));
            return false;
        }

        MemoryLogs = "Scan results found. Replacing values...";
        notificationSystem.AddNotification("Notification", "Scan results found!", ImGui::GetColorU32(c::accent));

        for (const auto& address : NewFPS144)
        {
            if (!WriteProcessMemory(ProcessHandle, reinterpret_cast<LPVOID>(address), HighFPSSearch.data(), HighFPSSearch.size(), nullptr))
            {
                MemoryLogs += "Failed to write memory at address";
                notificationSystem.AddNotification("Notification", "Failed to write memory!", ImGui::GetColorU32(c::accent));
                continue;
            }

            MemoryLogs = "Successfully suspend";
            notificationSystem.AddNotification("Notification", "FPS144: Successfully suspend !", ImGui::GetColorU32(c::accent));
        }

        return true;
    }



    struct EntityCameraLeftHere
    {
        DWORD_PTR addressCameraLeft;
        std::vector<BYTE> patternCameraLeft;
    };

    std::vector<EntityCameraLeftHere> OldCameraLeft;
    std::vector<DWORD_PTR> NewCameraLeft;

    struct EntityHereCameraLeft
    {
        std::vector<EntityCameraLeftHere> CameraLeftoriginalBytesMap;
        DWORD_PTR addressCameraLeft;
    };

    std::unordered_map<uintptr_t, std::vector<BYTE>> CameraLeftoriginalBytesMap;


    std::vector<BYTE> CameraRightSearch = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xBF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xBF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xBF, 0x00, 0x00, 0x80, 0x7F, 0x00, 0x00, 0x80, 0x7F, 0x00, 0x00, 0x80, 0x7F, 0x00, 0x00, 0x80, 0xFF };

    std::vector<BYTE> CameraRightReplace = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xBF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xBF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xBF, 0x00, 0x00, 0x80, 0x7F, 0x00, 0x00, 0x80, 0x7F, 0x00, 0x00, 0x80, 0x7F, 0x00, 0x00, 0x80, 0xFF };


    bool CameraLeft()
    {
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        DWORD_PTR startAddress = reinterpret_cast<DWORD_PTR>(si.lpMinimumApplicationAddress);
        DWORD_PTR endAddress = reinterpret_cast<DWORD_PTR>(si.lpMaximumApplicationAddress);


        if (!AttackProcess("HD-Player.exe"))
        {
            MemoryLogs = "Emulator Not Found !";
            notificationSystem.AddNotification("Notification", "Emulator Not Found !", ImGui::GetColorU32(c::accent));
            return false;
        }

        notificationSystem.AddNotification("Notification", "Pattern: Scanning!", ImGui::GetColorU32(c::accent));
        MemoryLogs = "Pattern : Scanning!";

        NewCameraLeft.clear();
        OldCameraLeft.clear();

        if (!MidFindPattern(startAddress, endAddress, CameraRightSearch.data(), CameraRightSearch.size(), NewCameraLeft))
        {
            notificationSystem.AddNotification("Notification", "Pattern search failed.", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Pattern search failed.";
            return false;
        }

        if (NewCameraLeft.empty())
        {
            notificationSystem.AddNotification("Notification", "Address Not Found!", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Address Not Found!";
            return false;
        }

        notificationSystem.AddNotification("Notification", "Scan results found!", ImGui::GetColorU32(c::accent));
        MemoryLogs = "Scan results found!";
        return true;
    }
    bool OnCameraLeft()
    {

        if (NewCameraLeft.empty())
        {
            MemoryLogs = "No addresses found!";
            notificationSystem.AddNotification("Notification", "No addresses found!", ImGui::GetColorU32(c::accent));
            return false;
        }

        MemoryLogs = "Scan results found. Replacing values...";
        notificationSystem.AddNotification("Notification", "Scan results found!", ImGui::GetColorU32(c::accent));

        for (const auto& address : NewCameraLeft)
        {
            if (!WriteProcessMemory(ProcessHandle, reinterpret_cast<LPVOID>(address), CameraRightReplace.data(), CameraRightReplace.size(), nullptr))
            {
                MemoryLogs += "Failed to write memory at address";
                notificationSystem.AddNotification("Notification", "Failed to write memory!", ImGui::GetColorU32(c::accent));
                continue;
            }

            MemoryLogs = "Successfully applied";
            notificationSystem.AddNotification("Notification", "CameraLeft: Successfully applied !", ImGui::GetColorU32(c::accent));
        }

        return true;
    }

    bool OFFCameraLeft()
    {
        if (NewCameraLeft.empty())
        {
            MemoryLogs = "No addresses found!";
            notificationSystem.AddNotification("Notification", "No addresses found!", ImGui::GetColorU32(c::accent));
            return false;
        }

        MemoryLogs = "Scan results found. Replacing values...";
        notificationSystem.AddNotification("Notification", "Scan results found!", ImGui::GetColorU32(c::accent));

        for (const auto& address : NewCameraLeft)
        {
            if (!WriteProcessMemory(ProcessHandle, reinterpret_cast<LPVOID>(address), CameraRightSearch.data(), CameraRightSearch.size(), nullptr))
            {
                MemoryLogs += "Failed to write memory at address";
                notificationSystem.AddNotification("Notification", "Failed to write memory!", ImGui::GetColorU32(c::accent));
                continue;
            }

            MemoryLogs = "Successfully suspend";
            notificationSystem.AddNotification("Notification", "CameraLeft: Successfully suspend !", ImGui::GetColorU32(c::accent));
        }

        return true;
    }


    struct EntityFastLandingHere
    {
        DWORD_PTR addressFastLanding;
        std::vector<BYTE> patternFastLanding;
    };

    std::vector<EntityFastLandingHere> OldFastLanding;
    std::vector<DWORD_PTR> NewFastLanding;

    struct EntityHereFastLanding
    {
        std::vector<EntityFastLandingHere> FastLandingoriginalBytesMap;
        DWORD_PTR addressFastLanding;
    };

    std::unordered_map<uintptr_t, std::vector<BYTE>> FastLandingoriginalBytesMap;


    std::vector<BYTE> FastLandingSearch = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xBF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xBF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xBF, 0x00, 0x00, 0x80, 0x7F, 0x00, 0x00, 0x80, 0x7F, 0x00, 0x00, 0x80, 0x7F, 0x00, 0x00, 0x80, 0xFF };

    std::vector<BYTE> FastLandingReplace = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x42, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xBF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xBF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xBF, 0x00, 0x00, 0x80, 0x7F, 0x00, 0x00, 0x80, 0x7F, 0x00, 0x00, 0x80, 0x7F, 0x00, 0x00, 0x80, 0xFF };


    bool FastLanding()
    {
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        DWORD_PTR startAddress = reinterpret_cast<DWORD_PTR>(si.lpMinimumApplicationAddress);
        DWORD_PTR endAddress = reinterpret_cast<DWORD_PTR>(si.lpMaximumApplicationAddress);


        if (!AttackProcess("HD-Player.exe"))
        {
            MemoryLogs = "Emulator Not Found !";
            notificationSystem.AddNotification("Notification", "Emulator Not Found !", ImGui::GetColorU32(c::accent));
            return false;
        }

        notificationSystem.AddNotification("Notification", "Pattern: Scanning!", ImGui::GetColorU32(c::accent));
        MemoryLogs = "Pattern : Scanning!";

        NewFastLanding.clear();
        OldFastLanding.clear();

        if (!MidFindPattern(startAddress, endAddress, FastLandingSearch.data(), FastLandingSearch.size(), NewFastLanding))
        {
            notificationSystem.AddNotification("Notification", "Pattern search failed.", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Pattern search failed.";
            return false;
        }

        if (NewFastLanding.empty())
        {
            notificationSystem.AddNotification("Notification", "Address Not Found!", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Address Not Found!";
            return false;
        }

        notificationSystem.AddNotification("Notification", "Scan results found!", ImGui::GetColorU32(c::accent));
        MemoryLogs = "Scan results found!";
        return true;
    }
    bool OnFastLanding()
    {

        if (NewFastLanding.empty())
        {
            MemoryLogs = "No addresses found!";
            notificationSystem.AddNotification("Notification", "No addresses found!", ImGui::GetColorU32(c::accent));
            return false;
        }

        MemoryLogs = "Scan results found. Replacing values...";
        notificationSystem.AddNotification("Notification", "Scan results found!", ImGui::GetColorU32(c::accent));

        for (const auto& address : NewFastLanding)
        {
            if (!WriteProcessMemory(ProcessHandle, reinterpret_cast<LPVOID>(address), FastLandingReplace.data(), FastLandingReplace.size(), nullptr))
            {
                MemoryLogs += "Failed to write memory at address";
                notificationSystem.AddNotification("Notification", "Failed to write memory!", ImGui::GetColorU32(c::accent));
                continue;
            }

            MemoryLogs = "Successfully applied";
            notificationSystem.AddNotification("Notification", "FastLanding: Successfully applied !", ImGui::GetColorU32(c::accent));
        }

        return true;
    }

    bool OFFFastLanding()
    {
        if (NewFastLanding.empty())
        {
            MemoryLogs = "No addresses found!";
            notificationSystem.AddNotification("Notification", "No addresses found!", ImGui::GetColorU32(c::accent));
            return false;
        }

        MemoryLogs = "Scan results found. Replacing values...";
        notificationSystem.AddNotification("Notification", "Scan results found!", ImGui::GetColorU32(c::accent));

        for (const auto& address : NewFastLanding)
        {
            if (!WriteProcessMemory(ProcessHandle, reinterpret_cast<LPVOID>(address), FastLandingSearch.data(), FastLandingSearch.size(), nullptr))
            {
                MemoryLogs += "Failed to write memory at address";
                notificationSystem.AddNotification("Notification", "Failed to write memory!", ImGui::GetColorU32(c::accent));
                continue;
            }

            MemoryLogs = "Successfully suspend";
            notificationSystem.AddNotification("Notification", "FastLanding: Successfully suspend !", ImGui::GetColorU32(c::accent));
        }

        return true;
    }





    bool SafeReadProcessMemory(DWORD_PTR address, int& buffer) {
        if (ReadProcessMemory(ProcessHandle, (LPVOID)address, &buffer, sizeof(buffer), NULL)) {
            return true;
        }
        return false; // Return false if read fails
    }

    // Safe memory write function with error handling
    bool SafeWriteProcessMemory(DWORD_PTR address, int& buffer) {
        if (WriteProcessMemory(ProcessHandle, (LPVOID)address, &buffer, sizeof(buffer), 0)) {
            return true;
        }
        return false; // Return false if write fails
    }

    BOOL BestReadMemory(HANDLE hProcess, LPCVOID lpBaseAddress, LPVOID lpBuffer, SIZE_T nSize, SIZE_T* lpNumberOfBytesRead) {
        static auto pReadRenderedMemory = reinterpret_cast<decltype(&ReadProcessMemory)>(
            GetProcAddress(GetModuleHandleW(skCrypt(L"kernel32.dll")), skCrypt("ReadProcessMemory"))
            );

        if (!pReadRenderedMemory) {
            return FALSE;
        }

        return pReadRenderedMemory(hProcess, lpBaseAddress, lpBuffer, nSize, lpNumberOfBytesRead);
    }


    BOOL BestWriteMemory(HANDLE hProcess, LPVOID lpBaseAddress, LPVOID lpBuffer, SIZE_T nSize, SIZE_T* lpNumberOfBytesWritten) {
        static auto pWriteProcessMemory = reinterpret_cast<decltype(&WriteProcessMemory)>(
            GetProcAddress(GetModuleHandleW(skCrypt(L"kernel32.dll")), skCrypt("WriteProcessMemory"))
            );

        if (!pWriteProcessMemory) {
            return FALSE;
        }

        return pWriteProcessMemory(hProcess, lpBaseAddress, lpBuffer, nSize, lpNumberOfBytesWritten);
    }


    bool MonitorMemory(HANDLE ProcessHandle, DWORD_PTR monitorAddress, int& lastValue, int& currentValue)
    {

        if (ReadProcessMemory(ProcessHandle, reinterpret_cast<LPCVOID>(monitorAddress), &currentValue, sizeof(currentValue), NULL))
        {

            if (currentValue != lastValue)
            {
                lastValue = currentValue;
                return true;
            }
        }
        else
        {
            std::cerr << "Failed to read memory at address: " << std::hex << monitorAddress << std::dec << std::endl;
        }
        return false;
    }









    BYTE* ReadBytes(DWORD_PTR address, int size)
    {
        BYTE* buffer = new BYTE[size];
        SIZE_T bytesRead = 0;

        BOOL readSuccess = ReadProcessMemory(ProcessHandle, (LPCVOID)address, buffer, size, &bytesRead);

        if (readSuccess && bytesRead == size)
        {
            return buffer;
        }
        else
        {
            delete[] buffer;
            return nullptr;
        }
    }

    bool Replace(DWORD_PTR address, BYTE* replacePattern)
    {
        return WriteProcessMemory(ProcessHandle, reinterpret_cast<LPVOID>(address), replacePattern, _msize(replacePattern), nullptr);
    }



    void ReWrite(std::string type, DWORD_PTR dwStartRange, DWORD_PTR dwEndRange, BYTE* Search, BYTE* Replace)
    {
        if (!AttackProcess(GetEmulatorRunning()))
            MemoryLogs = type + ": An unexpected error occurred";

        MemoryLogs = "Applying - " + type;
        bool Status = ReplacePattern(dwStartRange, dwEndRange, Search, Replace);
        if (Status)
            MemoryLogs = type + " - Enabled!";
        else
            MemoryLogs = type + " : Failed to Enable!";

        CloseHandle(ProcessHandle);
    }
    void deWrite(std::string type, DWORD_PTR dwStartRange, DWORD_PTR dwEndRange, BYTE* Search, BYTE* Replace)
    {
        if (!AttackProcess(GetEmulatorRunning()))
            MemoryLogs = type + ": An unexpected error occurred";;

        bool Status = ReplacePattern(dwStartRange, dwEndRange, Search, Replace);
        if (Status)
            MemoryLogs = type + " - Disabled!";
        else
            MemoryLogs = type + " : Failed to Disable!";

        CloseHandle(ProcessHandle);
    }

    BOOL AttackProcess(const char* procname) {
        DWORD ProcId = GetPid(GetEmulatorRunning());
        if (ProcId == 0)
            return false;

        ProcessId = ProcId;
        ProcessHandle = OpenProcess(PROCESS_ALL_ACCESS, 0, ProcessId);
        return ProcessHandle != nullptr;
    }

    bool ReplacePattern(DWORD_PTR dwStartRange, DWORD_PTR dwEndRange, BYTE* SearchAob, BYTE* ReplaceAob)
    {
        int RepByteSize = _msize(ReplaceAob);
        if (RepByteSize <= 0) return false;
        std::vector<DWORD_PTR> foundedAddress;
        if (fastinject) {

            FastFindPattern(dwStartRange, dwEndRange, SearchAob, foundedAddress);
        }
        else {

            SlowFindPattern(dwStartRange, dwEndRange, SearchAob, foundedAddress);
        }

        if (foundedAddress.empty())
            return false;

        DWORD OldProtect;
        for (int i = 0; i < foundedAddress.size(); i++)
        {
            ZwProtectVirtualMemory(ProcessHandle, (LPVOID)foundedAddress[i], RepByteSize, PAGE_EXECUTE_READWRITE, &OldProtect);
            ZwWriteVirtualMemory(ProcessHandle, (LPVOID)foundedAddress[i], ReplaceAob, RepByteSize, 0);
            ZwProtectVirtualMemory(ProcessHandle, (LPVOID)foundedAddress[i], RepByteSize, PAGE_EXECUTE_READ, &OldProtect);
        }

        return true;
    }


    bool ChangePattern(DWORD_PTR dwStartRange, DWORD_PTR dwEndRange, BYTE* Search, BYTE* Replace)
    {
        if (!AttackProcess(GetEmulatorRunning())) return false;

        bool Status = ReplacePattern(dwStartRange, dwEndRange, Search, Replace);
        if (Status) return true;
        else return false;

        CloseHandle(ProcessHandle);
    }

    bool HookPattern(DWORD_PTR dwStartRange, DWORD_PTR dwEndRange, BYTE* SearchAob, BYTE* ReplaceAob, std::vector<DWORD_PTR>& AddressRet) {
        if (!AttackProcess(GetEmulatorRunning())) return false;
        int RepByteSize = _msize(ReplaceAob);
        if (RepByteSize <= 0) return false;

        if (AddressRet.empty()) {

            if (fastinject == true) {

                FastFindPattern(dwStartRange, dwEndRange, SearchAob, AddressRet);
            }
            else {

                SlowFindPattern(dwStartRange, dwEndRange, SearchAob, AddressRet);
            }

            if (AddressRet.empty()) return false;

            DWORD OldProtect;
            for (int i = 0; i < AddressRet.size(); i++)
            {
                WriteProcessMemory(ProcessHandle, (LPVOID)AddressRet[i], ReplaceAob, RepByteSize, 0);
            }

            return true;
        }
        else {
            DWORD OldProtect;
            for (int i = 0; i < AddressRet.size(); i++)
            {
                WriteProcessMemory(ProcessHandle, (LPVOID)AddressRet[i], ReplaceAob, RepByteSize, 0);
            }
            return true;
        }
        CloseHandle(ProcessHandle);
    }

    bool SlowFindPattern(DWORD_PTR StartRange, DWORD_PTR EndRange, BYTE* SearchBytes, std::vector<DWORD_PTR>& AddressRet)
    {

        BYTE* pCurrMemoryData = NULL;
        MEMORY_BASIC_INFORMATION	mbi;
        std::vector<MEMORY_REGION> m_vMemoryRegion;
        mbi.RegionSize = 0x1000;



        DWORD_PTR dwAddress = StartRange;
        DWORD_PTR nSearchSize = _msize(SearchBytes);


        while (VirtualQueryEx(ProcessHandle, (LPCVOID)dwAddress, &mbi, sizeof(mbi)) && (dwAddress < EndRange) && ((dwAddress + mbi.RegionSize) > dwAddress))
        {

            if ((mbi.State == MEM_COMMIT) && ((mbi.Protect & PAGE_GUARD) == 0) && (mbi.Protect != PAGE_NOACCESS) && ((mbi.AllocationProtect & PAGE_NOCACHE) != PAGE_NOCACHE))
            {

                MEMORY_REGION mData = { 0 };
                mData.dwBaseAddr = (DWORD_PTR)mbi.BaseAddress;
                mData.dwMemorySize = mbi.RegionSize;
                m_vMemoryRegion.push_back(mData);

            }
            dwAddress = (DWORD_PTR)mbi.BaseAddress + mbi.RegionSize;

        }

        std::vector<MEMORY_REGION>::iterator it;
        for (it = m_vMemoryRegion.begin(); it != m_vMemoryRegion.end(); it++)
        {
            MEMORY_REGION mData = *it;


            DWORD_PTR dwNumberOfBytesRead = 0;
            pCurrMemoryData = new BYTE[mData.dwMemorySize];
            ZeroMemory(pCurrMemoryData, mData.dwMemorySize);
            ZwReadVirtualMemory(ProcessHandle, (LPVOID)mData.dwBaseAddr, pCurrMemoryData, mData.dwMemorySize, &dwNumberOfBytesRead);
            if ((int)dwNumberOfBytesRead <= 0)
            {
                delete[] pCurrMemoryData;
                continue;
            }
            DWORD_PTR dwOffset = 0;
            int iOffset = Memfind(pCurrMemoryData, dwNumberOfBytesRead, SearchBytes, nSearchSize);
            while (iOffset != -1)
            {
                dwOffset += iOffset;
                AddressRet.push_back(dwOffset + mData.dwBaseAddr);
                dwOffset += nSearchSize;
                iOffset = Memfind(pCurrMemoryData + dwOffset, dwNumberOfBytesRead - dwOffset - nSearchSize, SearchBytes, nSearchSize);
            }

            if (pCurrMemoryData != NULL)
            {
                delete[] pCurrMemoryData;
                pCurrMemoryData = NULL;
            }

        }
        return TRUE;
    }

    bool MidFindPattern(DWORD_PTR StartRange, DWORD_PTR EndRange, BYTE* SearchBytes, SIZE_T SearchSize, std::vector<DWORD_PTR>& AddressRet) {
        if (!SearchBytes || SearchSize == 0) return false;

        MEMORY_BASIC_INFORMATION mbi;
        DWORD_PTR dwAddress = StartRange;
        std::vector<MEMORY_REGION> memoryRegions;

        // collect memory regions
        while (dwAddress < EndRange && VirtualQueryEx(ProcessHandle, (LPCVOID)dwAddress, &mbi, sizeof(mbi))) {
            if (mbi.State == MEM_COMMIT && !(mbi.Protect & PAGE_GUARD) && mbi.Protect != PAGE_NOACCESS) {
                memoryRegions.push_back({ (DWORD_PTR)mbi.BaseAddress, (SIZE_T)mbi.RegionSize });
            }
            DWORD_PTR next = (DWORD_PTR)mbi.BaseAddress + (SIZE_T)mbi.RegionSize;
            if (next <= dwAddress) break; // safety
            dwAddress = next;
        }

        if (memoryRegions.empty()) return false;

        // cap threads so we don't spawn tons of threads for many small regions
        const size_t MAX_THREADS = 8; // tweakable
        size_t workerCount = std::min<size_t>(memoryRegions.size(), MAX_THREADS);

        // partition regions across workers (round-robin)
        std::vector<std::vector<MEMORY_REGION>> workerRegions(workerCount);
        for (size_t i = 0; i < memoryRegions.size(); ++i) {
            workerRegions[i % workerCount].push_back(memoryRegions[i]);
        }

        // per-worker result vectors (no locks)
        std::vector<std::vector<DWORD_PTR>> workerResults(workerCount);
        std::vector<std::thread> workers;
        workers.reserve(workerCount);

        // worker lambda does NOT touch AddressRet directly
        auto workerProc = [&](size_t workerIdx) {
            auto& regs = workerRegions[workerIdx];
            auto& out = workerResults[workerIdx];

            for (const auto& r : regs) {
                if (r.dwMemorySize == 0) continue;
                // allocate read buffer
                std::vector<BYTE> buf(r.dwMemorySize);
                SIZE_T bytesRead = 0;
                if (!ReadProcessMemory(ProcessHandle, (LPCVOID)r.dwBaseAddr, buf.data(), r.dwMemorySize, &bytesRead) || bytesRead == 0)
                    continue;

                SIZE_T offset = 0;
                while (offset + SearchSize <= bytesRead) {
                    int match = Memfind(buf.data() + offset, (int)(bytesRead - offset), SearchBytes, (int)SearchSize);
                    if (match == -1) break;
                    DWORD_PTR foundAddr = r.dwBaseAddr + offset + (DWORD_PTR)match;
                    out.push_back(foundAddr);
                    offset += (SIZE_T)match + SearchSize;
                }
            }
            };

        // spawn workers
        for (size_t i = 0; i < workerCount; ++i) {
            // if a worker has no regions, skip creating a thread (shouldn't usually happen)
            if (workerRegions[i].empty()) continue;
            workers.emplace_back(workerProc, i);
        }

        // join
        for (auto& t : workers) if (t.joinable()) t.join();

        // merge results into AddressRet
        for (auto& v : workerResults) {
            if (!v.empty()) AddressRet.insert(AddressRet.end(), v.begin(), v.end());
        }

        return !AddressRet.empty();
    }

    bool FastFindPattern(DWORD_PTR StartRange, DWORD_PTR EndRange, BYTE* SearchBytes, std::vector<DWORD_PTR>& AddressRet) {
        MEMORY_BASIC_INFORMATION mbi;
        DWORD_PTR dwAddress = StartRange;
        DWORD_PTR nSearchSize = _msize(SearchBytes);


        std::vector<MEMORY_REGION> memoryRegions;

        // Collect memory regions
        while (VirtualQueryEx(ProcessHandle, (LPCVOID)dwAddress, &mbi, sizeof(mbi)) && dwAddress < EndRange) {
            if ((mbi.State == MEM_COMMIT) && !(mbi.Protect & PAGE_GUARD) && mbi.Protect != PAGE_NOACCESS) {
                memoryRegions.push_back({ (DWORD_PTR)mbi.BaseAddress, mbi.RegionSize });
            }
            dwAddress = (DWORD_PTR)mbi.BaseAddress + mbi.RegionSize;
        }

        std::mutex mtx;
        auto processRegion = [&](MEMORY_REGION region) {
            std::unique_ptr<BYTE[]> memoryData(new BYTE[region.dwMemorySize]);
            SIZE_T bytesRead = 0;

            if (ReadProcessMemory(ProcessHandle, (LPCVOID)region.dwBaseAddr, memoryData.get(), region.dwMemorySize, &bytesRead) && bytesRead > 0) {
                DWORD_PTR offset = 0;
                int matchOffset;
                while ((matchOffset = Memfind(memoryData.get() + offset, bytesRead - offset, SearchBytes, nSearchSize)) != -1) {
                    std::lock_guard<std::mutex> lock(mtx);
                    AddressRet.push_back(region.dwBaseAddr + offset + matchOffset);
                    offset += matchOffset + nSearchSize;
                }
            }
            };

        // Launch threads for each memory region
        std::vector<std::future<void>> futures;
        for (const auto& region : memoryRegions) {
            futures.push_back(std::async(std::launch::async, processRegion, region));
        }

        // Wait for all threads to finish
        for (auto& fut : futures) {
            fut.get();
        }

        return true;
    }




    int Memfind(BYTE* buffer, DWORD_PTR dwBufferSize, BYTE* bstr, DWORD_PTR dwStrLen) {
        if (dwBufferSize < 0) {
            return -1;
        }
        DWORD_PTR  i, j;
        for (i = 0; i < dwBufferSize; i++) {
            for (j = 0; j < dwStrLen; j++) {
                if (buffer[i + j] != bstr[j] && bstr[j] != '?')
                    break;

            }
            if (j == dwStrLen)
                return i;
        }
        return -1;
    }

};
