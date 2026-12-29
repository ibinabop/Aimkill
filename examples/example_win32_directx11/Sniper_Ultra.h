#pragma once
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
#include "imgui_settings.h"
#pragma comment(lib, "ntdll.lib")


class ShadowSniper
{

public:
    DWORD ProcessId = 0;
    HANDLE ProcessHandle;

    std::unordered_map<DWORD_PTR, int> originalValuesWrite;
    std::unordered_map<DWORD_PTR, int> originalValuesWrite2;
    std::unordered_map<DWORD_PTR, int> modifiedValuesWrite;
    std::unordered_map<DWORD_PTR, int> modifiedValuesWrite2;
    std::unordered_map<DWORD_PTR, int> modifiedAoBs;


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

    void Restore() {
        if (!AttackProcess(GetEmulatorRunning())) {
            return;
        }
        for (const auto& entry : originalValuesWrite) {
            DWORD_PTR address = entry.first;
            int originalValue = entry.second;
            WriteProcessMemory(ProcessHandle, (LPVOID)address, &originalValue, sizeof(originalValue), NULL);
        }
        for (const auto& entry : originalValuesWrite2) {
            DWORD_PTR address = entry.first;
            int originalValue = entry.second;
            WriteProcessMemory(ProcessHandle, (LPVOID)address, &originalValue, sizeof(originalValue), NULL);
        }
        CloseHandle(ProcessHandle);
    }

    void Reapply() {
        if (!AttackProcess(GetEmulatorRunning())) {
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
        CloseHandle(ProcessHandle);
    }

    void ReWrite(std::string type, DWORD_PTR dwStartRange, DWORD_PTR dwEndRange, BYTE* Search, BYTE* Replace)
    {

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
        FindPattern(dwStartRange, dwEndRange, SearchAob, foundedAddress);
        if (foundedAddress.empty())
            return false;

        DWORD OldProtect;
        for (int i = 0; i < foundedAddress.size(); i++)
        {
            VirtualProtectEx(ProcessHandle, (LPVOID)foundedAddress[i], RepByteSize, PAGE_EXECUTE_READWRITE, &OldProtect);
            WriteProcessMemory(ProcessHandle, (LPVOID)foundedAddress[i], ReplaceAob, RepByteSize, nullptr);
            VirtualProtectEx(ProcessHandle, (LPVOID)foundedAddress[i], RepByteSize, PAGE_EXECUTE_READ, &OldProtect);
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

    bool HookPattern(DWORD_PTR dwStartRange, DWORD_PTR dwEndRange, BYTE* SearchAob, std::vector<DWORD_PTR>& AddressRet, int offset, BYTE* newValue, SIZE_T valueSize) {
        // Check if the emulator is running
        if (!AttackProcess(GetEmulatorRunning())) return false;

        // If AddressRet is empty, find the pattern addresses
        if (AddressRet.empty()) {
            FindPattern(dwStartRange, dwEndRange, SearchAob, AddressRet);
            if (AddressRet.empty()) return false;

            // Replace the values at the found addresses using the offset
            for (int i = 0; i < AddressRet.size(); i++) {
                DWORD_PTR targetAddress = AddressRet[i] + offset;  // Apply the offset to the address

                // Write the new value at the target address
                WriteProcessMemory(ProcessHandle, (LPVOID)targetAddress, newValue, valueSize, 0);
            }
            return true;
        }
        else {
            // If AddressRet already contains addresses, directly replace them using the offset
            for (int i = 0; i < AddressRet.size(); i++) {
                DWORD_PTR targetAddress = AddressRet[i] + offset;  // Apply the offset to the address

                // Write the new value at the target address
                WriteProcessMemory(ProcessHandle, (LPVOID)targetAddress, newValue, valueSize, 0);
            }
            return true;
        }

        CloseHandle(ProcessHandle);  // Close handle to the process
    }

    bool FindPattern(DWORD_PTR StartRange, DWORD_PTR EndRange, BYTE* SearchBytes, std::vector<DWORD_PTR>& AddressRet) {

        BYTE* pCurrMemoryData = NULL;
        MEMORY_BASIC_INFORMATION mbi;
        std::vector<MEMORY_REGION> m_vMemoryRegion;
        mbi.RegionSize = 0x1000;

        DWORD_PTR dwAddress = StartRange;
        DWORD_PTR nSearchSize = _msize(SearchBytes);

        // Scan Memory123k regions
        while (VirtualQueryEx(ProcessHandle, (LPCVOID)dwAddress, &mbi, sizeof(mbi)) && (dwAddress < EndRange) && ((dwAddress + mbi.RegionSize) > dwAddress)) {
            if ((mbi.State == MEM_COMMIT) && ((mbi.Protect & PAGE_GUARD) == 0) && (mbi.Protect != PAGE_NOACCESS) && ((mbi.AllocationProtect & PAGE_NOCACHE) != PAGE_NOCACHE)) {
                MEMORY_REGION mData = { 0 };
                mData.dwBaseAddr = (DWORD_PTR)mbi.BaseAddress;
                mData.dwMemorySize = mbi.RegionSize;
                m_vMemoryRegion.push_back(mData);
            }
            dwAddress = (DWORD_PTR)mbi.BaseAddress + mbi.RegionSize;
        }

        // Iterate through Memory123k regions   
        std::vector<MEMORY_REGION>::iterator it;
        for (it = m_vMemoryRegion.begin(); it != m_vMemoryRegion.end(); it++) {
            MEMORY_REGION mData = *it;

            DWORD_PTR dwNumberOfBytesRead = 0;
            pCurrMemoryData = new BYTE[mData.dwMemorySize];
            ZeroMemory(pCurrMemoryData, mData.dwMemorySize);
            ReadProcessMemory(ProcessHandle, (LPCVOID)mData.dwBaseAddr, pCurrMemoryData, mData.dwMemorySize, &dwNumberOfBytesRead);
            if ((int)dwNumberOfBytesRead <= 0) {
                delete[] pCurrMemoryData;
                continue;
            }

            DWORD_PTR dwOffset = 0;
            int iOffset = Memfind(pCurrMemoryData, dwNumberOfBytesRead, SearchBytes, nSearchSize);
            while (iOffset != -1) {
                dwOffset += iOffset;
                DWORD_PTR firstByteAddress = dwOffset + mData.dwBaseAddr;

                // Check if the address has already been modified    
                if (modifiedAoBs.find(firstByteAddress) == modifiedAoBs.end()) {
                    // Address has not been modified, add it to the list and the map
                    AddressRet.push_back(firstByteAddress);
                    modifiedAoBs[firstByteAddress] = 1;  // Mark it as modified
                }
                else {
                    // Address already modified, skip it    

                }

                // Move the offset to continue searching for more matches
                dwOffset += nSearchSize;
                iOffset = Memfind(pCurrMemoryData + dwOffset, dwNumberOfBytesRead - dwOffset - nSearchSize, SearchBytes, nSearchSize);
            }

            if (pCurrMemoryData != NULL) {
                delete[] pCurrMemoryData;
                pCurrMemoryData = NULL;
            }
        }

        return TRUE;
    }

    int Memfind(BYTE* buffer, DWORD_PTR dwBufferSize, BYTE* bstr, DWORD_PTR dwStrLen) {
        if (dwBufferSize < 0) {
            return -1;
        }
        DWORD_PTR i, j;
        for (i = 0; i < dwBufferSize; i++) {
            for (j = 0; j < dwStrLen; j++) {
                // Treat 0xCC as a wildcard (matches any byte)
                if (bstr[j] == 0x0C) {
                    continue; // Treat as wildcard, move to the next byte
                }
                // Treat 0xFC as a wildcard but ignore 00
                else if (bstr[j] == 0x0F) {
                    if (buffer[i + j] == 0x00) {
                        break; // Ignore 00, move to the next position in the buffer
                    }
                    continue; // Treat as wildcard for any other byte
                }
                // Normal comparison for other bytes   
                else if (buffer[i + j] != bstr[j]) {
                    break; // Mismatch found
                }
            }
            // If all bytes matched, return the starting index
            if (j == dwStrLen) {
                return i; // Match found
            }
        }
        return -1; // No match found
    }

    static int findMyProc(const char* procname) {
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
};
