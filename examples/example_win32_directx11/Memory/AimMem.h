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
#include "Smarty.h"


#pragma comment(lib, "ntdll.lib")


extern NotificationSystem notificationSystem;

extern std::string MemoryLogs;
static bool botIgnoreOnly = false;
extern "C" NTSTATUS ZwReadVirtualMemory(HANDLE hProcess, LPVOID lpBaseAddress, void* lpBuffer, SIZE_T nSize, SIZE_T* lpNumberOfBytesRead = NULL);
extern "C" NTSTATUS ZwWriteVirtualMemory(HANDLE hProcess, LPVOID lpBaseAddress, void* lpBuffer, SIZE_T nSize, SIZE_T* lpNumberOfBytesRead = NULL);
extern "C" NTSTATUS ZwProtectVirtualMemory(HANDLE hProcess, LPVOID BaseAddress, size_t  NumberOfBytesToProtect, ULONG NewAccessProtection, PULONG OldAccessProtection);


class AimMemory
{

public:
    DWORD ProcessId = 0;
    HANDLE ProcessHandle;


    std::unordered_map<DWORD_PTR, int> originalValuesWrite;
    std::unordered_map<DWORD_PTR, int> originalValuesWrite2;
    std::unordered_map<DWORD_PTR, int> modifiedValuesWrite;
    std::unordered_map<DWORD_PTR, int> modifiedValuesWrite2;

    std::vector<DWORD_PTR> BlockedAddresses;


    std::unordered_map<DWORD_PTR, std::vector<BYTE>> originalAoBs;
    std::unordered_map<DWORD_PTR, bool> modifiedAoBs2;
    //std::unordered_map<DWORD_PTR, int> modifiedAoBs;              // duplicated above?
    std::mutex mtx;

    std::map<DWORD_PTR, std::vector<BYTE>> someDataStructure;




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


    struct EntityAimbotHere
    {
        DWORD_PTR addressAimbot;
        std::vector<BYTE> patternAimbot;
    };

    std::vector<EntityAimbotHere> OldAim;
    std::vector<DWORD_PTR> NewAim;

    struct EntityHere
    {
        std::vector<EntityHere> originalBytes;
        DWORD_PTR addressAimbot;

    };




    std::unordered_map<uintptr_t, std::vector<BYTE>> originalBytesMap;



    bool isAimbotpro = false;

    struct PlayerEntityNeck
    {
        DWORD_PTR addressneck;
        BYTE* patternneck;
    };

    std::vector<PlayerEntityNeck> aimbotoldd;
    std::vector<DWORD_PTR> aimbot_new;


    bool SaveOriginalBytes(uintptr_t address)
    {
        std::vector<BYTE> bytes(4);
        if (ReadProcessMemory(ProcessHandle, reinterpret_cast<LPCVOID>(address), bytes.data(), bytes.size(), NULL))
        {
            originalBytesMap[address] = bytes;
            return true;
        }
        return false;
    }

    std::vector<DWORD_PTR> AddressScanAim;
    std::vector<DWORD_PTR> AddressScan;
    std::vector<DWORD_PTR> AddressScan2;

    std::vector<BYTE> ScanAimbot = { 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', 0x00, 0x00, 0x00, 0x00, 0xA5, 0x43 };

    std::vector<BYTE> ScanAimbot1 = { 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', 0x00, 0x00, '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', 0x00, 0x00, '?', '?', '?', '?', 0x00, 0x00, '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', 0x01, 0x00, 0x00, 0x00, '?', 0x00, 0x00, 0x00, '?', '?', '?', '?', 0x00, 0x00, 0x00, 0x00, '?', '?', '?', '?', 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, '?', 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00 };


    std::vector<BYTE> ScanAimbot2 = { 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', 0x00, 0x00, '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', 0x00, 0x00, '?', '?', '?', '?', 0x00, 0x00, '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', 0x01, 0x00, 0x00, 0x00, '?', 0x00, 0x00, 0x00, '?', '?', '?', '?', 0x00, 0x00, 0x00, 0x00, '?', '?', '?', '?', 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00 };


    void EnableAim(const std::string& mode)
    {
        originalValuesWrite.clear();
        originalValuesWrite2.clear();
        modifiedValuesWrite.clear();
        modifiedValuesWrite2.clear();
        AddressScanAim.clear();

        SYSTEM_INFO si;
        GetSystemInfo(&si);
        DWORD_PTR SAddress = (DWORD_PTR)si.lpMinimumApplicationAddress;
        DWORD_PTR EAddress = (DWORD_PTR)si.lpMaximumApplicationAddress;

        if (!AttackProcess(GetEmulatorRunning()))
        {
            notificationSystem.AddNotification("Notification", "Emulator Not Found", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Emulator Not Found";
            return;
        }



        MemoryLogs = "Aimbot " + mode + " : Applying!";
        notificationSystem.AddNotification("Notification", "Aimbot " + mode + " : Applying!", ImGui::GetColorU32(c::accent));

        if (midinject)
        {
            MidFindPattern(SAddress, EAddress, ScanAimbot.data(), ScanAimbot.size(), AddressScanAim);
        }
        else
        {
            if (fastinject)
                FastFindPattern(SAddress, EAddress, ScanAimbot.data(), AddressScanAim);
            else
                SlowFindPattern(SAddress, EAddress, ScanAimbot.data(), AddressScanAim);
        }

        if (AddressScanAim.empty())
        {
            notificationSystem.AddNotification("Notification", "Address Not Found!", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Address Not Found!";
            return;
        }

        int changedCount = 0;

        for (size_t i = 0; i < AddressScanAim.size(); i++)
        {

            DWORD_PTR addressscan, addressrep;
            if (mode == "LeftNeck")
            {
                addressscan = AddressScanAim[i] + 0xE6; // Neck Left
                addressrep = AddressScanAim[i] + 0xB2; // Chest
            }
            else if (mode == "RightNeck")
            {
                addressscan = AddressScanAim[i] + 0xE2; // Neck Right
                addressrep = AddressScanAim[i] + 0xB2; // Chest
            }
            else if (mode == "LeftShoulder")
            {
                addressscan = AddressScanAim[i] + 0xF2; // Left Shoulder
                addressrep = AddressScanAim[i] + 0xB2; // Chest
            }
            else if (mode == "RightShoulder")
            {
                addressscan = AddressScanAim[i] + 0xF6; // Right Shoulder
                addressrep = AddressScanAim[i] + 0xB2; // Chest
            }
            else if (mode == "Neck")
            {
                addressscan = AddressScanAim[i] + 0xB6; // Neck (center)
                addressrep = AddressScanAim[i] + 0xB2; // Chest
            }
            else // Default fallback
            {
                addressscan = AddressScanAim[i] + 0xB6; // Default Neck
                addressrep = AddressScanAim[i] + 0xB2; // Chest
            }

            int bufferRead, bufferWrite;

            if (!SafeReadProcessMemory(addressrep, bufferWrite))
            {
                MemoryLogs = "Failed to read memory at addressrep";
                return;
            }
            originalValuesWrite[addressrep] = bufferWrite;

            if (!SafeReadProcessMemory(addressscan, bufferRead))
            {
                MemoryLogs = "Failed to read memory at addressscan";
                return;
            }
            originalValuesWrite2[addressscan] = bufferRead;

            if (bufferRead != bufferWrite)
                changedCount++;

            if (!SafeWriteProcessMemory(addressrep, bufferRead))
            {
                MemoryLogs = "Failed to write memory at addressrep";
                return;
            }
            modifiedValuesWrite[addressrep] = bufferRead;

            if (!SafeWriteProcessMemory(addressscan, bufferWrite))
            {
                MemoryLogs = "Failed to write memory at addressscan";
                return;
            }
            modifiedValuesWrite2[addressscan] = bufferWrite;
        }
        notificationSystem.AddNotification("Notification", "Aimbot " + mode + " : Applied To " + std::to_string(changedCount) + " Entity", ImGui::GetColorU32(c::accent));
        MemoryLogs = "Aimbot " + mode + " : Applied To " + std::to_string(changedCount) + " Entity";
    }

    std::vector<DWORD_PTR>* ActiveScan = nullptr;
    std::vector<BYTE>* ActivePattern = nullptr;

    void EnableAimAdvance(const std::string& mode)
    {
        originalValuesWrite.clear();
        originalValuesWrite2.clear();
        modifiedValuesWrite.clear();
        modifiedValuesWrite2.clear();

        AddressScan.clear();
        AddressScan2.clear();

        SYSTEM_INFO si;
        GetSystemInfo(&si);
        DWORD_PTR SAddress = (DWORD_PTR)si.lpMinimumApplicationAddress;
        DWORD_PTR EAddress = (DWORD_PTR)si.lpMaximumApplicationAddress;

        if (!AttackProcess(GetEmulatorRunning()))
        {
            notificationSystem.AddNotification("Notification", "Emulator Not Found", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Emulator Not Found";
            return;
        }


        extern int ScanType;



        if (ScanType == 0)
        {
            ActiveScan = &AddressScan;
            ActivePattern = &ScanAimbot1;
            notificationSystem.AddNotification("Notification", "Aimbot " + mode + "Applying", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Aimbot " + mode;
        }
        else
        {
            ActiveScan = &AddressScan2;
            ActivePattern = &ScanAimbot2;
            notificationSystem.AddNotification("Notification", "Aimbot Bot Ignore " + mode + "Applying", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Aimbot Bot Ignore " + mode;
        }


        if (midinject)
            MidFindPattern(SAddress, EAddress, ActivePattern->data(), ActivePattern->size(), *ActiveScan);
        else
        {
            if (fastinject)
                FastFindPattern(SAddress, EAddress, ActivePattern->data(), *ActiveScan);
            else
                SlowFindPattern(SAddress, EAddress, ActivePattern->data(), *ActiveScan);
        }

        if (ActiveScan->empty())
        {
            notificationSystem.AddNotification("Notification", "Address Not Found!", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Address Not Found!";
            return;
        }

        int changedCount = 0;


        for (size_t i = 0; i < ActiveScan->size(); i++)
        {
            DWORD_PTR base = (*ActiveScan)[i];

            DWORD_PTR addressscan, addressrep;

            if (mode == "LeftNeck")
            {
                addressscan = base + 0x248;
                addressrep = base + 0x214;
            }
            else if (mode == "RightNeck")
            {
                addressscan = base + 0x244;
                addressrep = base + 0x214;
            }
            else if (mode == "LeftShoulder")
            {
                addressscan = base + 0x254;
                addressrep = base + 0x214;
            }
            else if (mode == "RightShoulder")
            {
                addressscan = base + 0x258;
                addressrep = base + 0x214;
            }
            else if (mode == "Neck")
            {
                addressscan = base + 0x218;
                addressrep = base + 0x214;
            }
            else
            {
                addressscan = base + 0x218;
                addressrep = base + 0x214;
            }


            int bufferRead, bufferWrite;

            if (!SafeReadProcessMemory(addressrep, bufferWrite))
            {
                MemoryLogs = "Failed to read memory at addressrep";
                return;
            }
            originalValuesWrite[addressrep] = bufferWrite;

            if (!SafeReadProcessMemory(addressscan, bufferRead))
            {
                MemoryLogs = "Failed to read memory at addressscan";
                return;
            }
            originalValuesWrite2[addressscan] = bufferRead;

            if (bufferRead != bufferWrite)
                changedCount++;

            if (!SafeWriteProcessMemory(addressrep, bufferRead))
            {
                MemoryLogs = "Failed to write memory at addressrep";
                return;
            }
            modifiedValuesWrite[addressrep] = bufferRead;

            if (!SafeWriteProcessMemory(addressscan, bufferWrite))
            {
                MemoryLogs = "Failed to write memory at addressscan";
                return;
            }
            modifiedValuesWrite2[addressscan] = bufferWrite;
        }

        std::string scanName = (ScanType == 0) ? "Normal" : "BotIgnore";
        MemoryLogs = "Aimbot " + mode +
            " [" + scanName + "] Applied To " +
            std::to_string(changedCount) + " Entity";

        notificationSystem.AddNotification("Notification", "Aimbot " + mode +" [" + scanName + "] Applied To " + std::to_string(changedCount) + " Entity", ImGui::GetColorU32(c::accent));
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







    void Restore() {
        if (!AttackProcess(GetEmulatorRunning()))
        {

            std::cout << "Failed to attach to process for restoration!";
            return;

        }


        for (const auto& entry : originalValuesWrite)
        {
            DWORD_PTR address = entry.first;
            int originalValue = entry.second;


            WriteProcessMemory(ProcessHandle, (LPVOID)address, &originalValue, sizeof(originalValue), NULL);
        }


        for (const auto& entry : originalValuesWrite2)
        {
            DWORD_PTR address = entry.first;
            int originalValue = entry.second;


            WriteProcessMemory(ProcessHandle, (LPVOID)address, &originalValue, sizeof(originalValue), NULL);
        }

        MemoryLogs = "Aimbot Has Been OFF";
        //MemoryLogs = "Memory restored to original values.";
        CloseHandle(ProcessHandle);
    }


    void Reapply() {
        if (!AttackProcess(GetEmulatorRunning())) {

            std::cout << "Failed to attach to process for reapplying changes!";
            return;
        }

        for (const auto& entry : modifiedValuesWrite) {
            DWORD_PTR address = entry.first;
            int valueToReapply = entry.second;


            WriteProcessMemory(ProcessHandle, (LPVOID)address, &valueToReapply, sizeof(valueToReapply), NULL);
        }

        for (const auto& entry : modifiedValuesWrite2) {
            DWORD_PTR address = entry.first;
            int valueToReapply = entry.second;


            WriteProcessMemory(ProcessHandle, (LPVOID)address, &valueToReapply, sizeof(valueToReapply), NULL);
        }

        MemoryLogs = "Aimbot Has Been Reactivate";
        CloseHandle(ProcessHandle);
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
