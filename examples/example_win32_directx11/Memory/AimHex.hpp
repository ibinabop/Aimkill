#pragma once

#include <windows.h>
#include <cstdint>
#include <vector>
#include <unordered_map>
#include <thread>
#include <atomic>
#include <future>
#include <chrono>
#include <process.h> 
#include <cstdio>
#include <cstring>
#include <cmath>
#include <tlhelp32.h>
#include <winternl.h>

#pragma comment(lib, "ntdll.lib")

extern "C" {
    NTSTATUS NTAPI ZwReadVirtualMemory(
        HANDLE ProcessHandle,
        PVOID BaseAddress,
        PVOID Buffer,
        SIZE_T BufferSize,
        PSIZE_T NumberOfBytesRead
    );
}

static std::string selectedBoneMode;



namespace AimHexMemory
{

    __declspec(selectany) volatile int universaltime = 0;
    __declspec(selectany) volatile bool pauseaimbot = false;
    __declspec(selectany) volatile bool igbot = false;
    __declspec(selectany) volatile bool aimcollider = false;
    __declspec(selectany) volatile bool fastinject = true;
    __declspec(selectany) volatile bool smoothinject = false;
    __declspec(selectany) volatile bool isstreaming = false;
    __declspec(selectany) volatile bool dragmode = false;
    __declspec(selectany) std::atomic<long> rawAccumX{ 0 };
    __declspec(selectany) std::atomic<long> rawAccumY{ 0 };

    __declspec(selectany) std::string selectedBoneMode = "Neck"; // FIXED: Properly declared here


    __declspec(selectany) std::vector<uintptr_t> m_AoB_Results;
    __declspec(selectany) HANDLE m_hProcess = nullptr;
    __declspec(selectany) DWORD m_Pid = 0;


    __declspec(selectany) uint8_t aimbotaob[] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0xFF, 0xFF, 0xFF, 0xFF, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x00, 0x00, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x00, 0x00, 0xA5, 0x43
    };
    /*__declspec(selectany) uint8_t aimbotaob[] = {
0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xA5, 0x43
    };*/



     //__declspec(selectany) uint8_t aimbotaob[] = { 0xFF, 0xFF, 0xFF, 0xFF, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0xA5, 0x43, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x80, 0xBF };

    __declspec(selectany) uintptr_t aimbotaob_end = reinterpret_cast<uintptr_t>(aimbotaob) + sizeof(aimbotaob);


    struct VersionConfig2 {
        uintptr_t coll_write;
        uintptr_t coll_head;
        uintptr_t coll_chest;
        uintptr_t coll_bot;
        uintptr_t coll_dead;
        uintptr_t coll_sight;
        uintptr_t coll_secure1;
        uintptr_t coll_secure2;
        uintptr_t readOff;
        uintptr_t writeOff;
        size_t    rwSize;
        bool      use64Pattern;
    };


    inline constexpr VersionConfig2 CFG_V7A = {
    0x3DC, 0xFC, 0x128, 0x60, 0x3E0, 0x3C0, 0x16A, 0x384,
    0xB8, 0xB4, 0x48, false
    }; 



    inline DWORD GetPid(const char* procname)
    {
        if (procname == nullptr)
            return 0;
        DWORD pid = 0;
        DWORD threadCount = 0;

        HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (hSnap == INVALID_HANDLE_VALUE)
            return 0;

        PROCESSENTRY32 pe;
        pe.dwSize = sizeof(PROCESSENTRY32);

        if (Process32First(hSnap, &pe)) {
            do {
                char exeName[MAX_PATH] = { 0 };
                for (int i = 0; i < MAX_PATH - 1 && pe.szExeFile[i] != 0; ++i) {
                    exeName[i] = (char)pe.szExeFile[i];
                }

                if (_stricmp(exeName, procname) == 0) {
                    if ((int)pe.cntThreads > threadCount) {
                        threadCount = pe.cntThreads;
                        pid = pe.th32ProcessID;
                    }
                }
            } while (Process32Next(hSnap, &pe));
        }
        CloseHandle(hSnap);
        return pid;
    }

    inline const char* GetEmulatorRunning()
    {
        if (GetPid("HD-Player.exe") != 0)
            return "HD-Player.exe";
        else if (GetPid("LdVBoxHeadless.exe") != 0)
            return "LdVBoxHeadless.exe";
        else if (GetPid("MEmuHeadless.exe") != 0)
            return "MEmuHeadless.exe";
        else if (GetPid("aow_exe.exe") != 0)
            return "aow_exe.exe";

        return nullptr;
    }

    struct _MEMORY_REGION {
        uintptr_t BaseAddress;
        size_t    RegionSize;
    };

    inline bool AoBMatch(const uint8_t* haystack, const uint8_t* needle, size_t needleLen) {
        for (size_t i = 0; i < needleLen; ++i) {
            uint8_t p = needle[i];
            uint8_t h = haystack[i];
            if (p == 0x0C) continue;
            if (p == 0x0F) {
                if (h != 0x00 && h != 0x80 && h != 0xBF) return false;
                continue;
            }
            if (h != p) return false;
        }
        return true;
    }

    inline bool FindVector(
        HANDLE          hProcess,
        uintptr_t       minAddr,
        uintptr_t       maxAddr,
        const uint8_t* pattern,
        size_t          patternLen,
        std::vector<uintptr_t>& outAddrs,
        std::unordered_map<uintptr_t, int>& dedup)
    {
        std::vector<_MEMORY_REGION> regions;
        MEMORY_BASIC_INFORMATION mbi{};
        mbi.RegionSize = 0x1000;
        auto addr = reinterpret_cast<char*>(minAddr);

        while (VirtualQueryEx(hProcess, addr, &mbi, sizeof(mbi))) {
            if (reinterpret_cast<uintptr_t>(addr) >= maxAddr) break;
            if (reinterpret_cast<char*>(mbi.BaseAddress) + mbi.RegionSize <= addr) break;

            if (mbi.State == MEM_COMMIT &&
                !(mbi.Protect & PAGE_GUARD) &&
                mbi.Protect != PAGE_NOACCESS &&
                !(mbi.AllocationProtect & 0x200))
            {
                regions.push_back({ reinterpret_cast<uintptr_t>(mbi.BaseAddress), mbi.RegionSize });
            }
            addr = reinterpret_cast<char*>(mbi.BaseAddress) + mbi.RegionSize;
        }

        for (auto& region : regions) {
            auto* buf = new(std::nothrow) uint8_t[region.RegionSize];
            if (!buf) continue;

            SIZE_T bytesRead = 0;
            ReadProcessMemory(hProcess, reinterpret_cast<LPCVOID>(region.BaseAddress), buf, region.RegionSize, &bytesRead);

            if (bytesRead >= patternLen) {
                for (size_t off = 0; off + patternLen <= bytesRead; ++off) {
                    if (AoBMatch(buf + off, pattern, patternLen)) {
                        uintptr_t hitAddr = region.BaseAddress + off;
                        if (dedup.find(hitAddr) == dedup.end()) {
                            outAddrs.push_back(hitAddr);
                            dedup[hitAddr] = 1;
                        }
                        off += patternLen - 1;
                    }
                }
            }
            delete[] buf;
        }
        return true;
    }

    inline bool FindVector2(
        HANDLE          hProcess,
        uintptr_t       minAddr,
        uintptr_t       maxAddr,
        const uint8_t* pattern,
        size_t          patternLen,
        std::vector<uintptr_t>& outAddrs,
        std::unordered_map<uintptr_t, int>& dedup)
    {
        std::vector<_MEMORY_REGION> regions;
        MEMORY_BASIC_INFORMATION mbi{};
        mbi.RegionSize = 0x1000;
        auto addr = reinterpret_cast<char*>(minAddr);

        while (VirtualQueryEx(hProcess, addr, &mbi, sizeof(mbi))) {
            if (reinterpret_cast<uintptr_t>(addr) >= maxAddr) break;
            if (reinterpret_cast<char*>(mbi.BaseAddress) + mbi.RegionSize <= addr) break;

            if (mbi.State == MEM_COMMIT &&
                !(mbi.Protect & PAGE_GUARD) &&
                mbi.Protect != PAGE_NOACCESS &&
                !(mbi.AllocationProtect & 0x200))
            {
                regions.push_back({ reinterpret_cast<uintptr_t>(mbi.BaseAddress), mbi.RegionSize });
            }
            addr = reinterpret_cast<char*>(mbi.BaseAddress) + mbi.RegionSize;
        }

        std::mutex resultMtx;
        unsigned int maxThreads = std::thread::hardware_concurrency();
        if (maxThreads == 0) maxThreads = 4;

        std::vector<std::thread> workers;
        std::atomic<size_t> regionIdx{ 0 };

        for (unsigned int i = 0; i < maxThreads; ++i) {
            workers.emplace_back([&]() {
                while (true) {
                    size_t idx = regionIdx.fetch_add(1);
                    if (idx >= regions.size()) break;

                    const auto& region = regions[idx];
                    auto* buf = new(std::nothrow) uint8_t[region.RegionSize];
                    if (!buf) continue;

                    SIZE_T bytesRead = 0;
                    ReadProcessMemory(hProcess, reinterpret_cast<LPCVOID>(region.BaseAddress), buf, region.RegionSize, &bytesRead);

                    if (bytesRead >= patternLen) {
                        for (size_t off = 0; off + patternLen <= bytesRead; ++off) {
                            if (AoBMatch(buf + off, pattern, patternLen)) {
                                uintptr_t hitAddr = region.BaseAddress + off;
                                std::lock_guard<std::mutex> lock(resultMtx);
                                if (dedup.find(hitAddr) == dedup.end()) {
                                    outAddrs.push_back(hitAddr);
                                    dedup[hitAddr] = 1;
                                }
                                off += patternLen - 1;
                            }
                        }
                    }
                    delete[] buf;
                }
                });
        }

        for (auto& w : workers) {
            if (w.joinable()) w.join();
        }
        return true;
    }


    inline LRESULT CALLBACK RawWndProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_INPUT) {
            UINT sz = 0;
            GetRawInputData((HRAWINPUT)lp, RID_INPUT, nullptr, &sz, sizeof(RAWINPUTHEADER));
            if (sz) {
                BYTE* buf = new(std::nothrow) BYTE[sz];
                if (buf) {
                    if (GetRawInputData((HRAWINPUT)lp, RID_INPUT, buf, &sz, sizeof(RAWINPUTHEADER)) == sz) {
                        RAWINPUT* raw = reinterpret_cast<RAWINPUT*>(buf);
                        if (raw->header.dwType == RIM_TYPEMOUSE &&
                            !(raw->data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
                            rawAccumX.fetch_add((long)raw->data.mouse.lLastX, std::memory_order_relaxed);
                            rawAccumY.fetch_add((long)raw->data.mouse.lLastY, std::memory_order_relaxed);
                        }
                    }
                    delete[] buf;
                }
            }
        }
        return DefWindowProcA(hw, msg, wp, lp);
    }

    inline void StartRawInputThread() {
        static bool started = false;
        if (started) return;
        started = true;

        unsigned tid = 0;
        _beginthreadex(nullptr, 0, [](void*) -> unsigned {
            WNDCLASSA wc{};
            wc.lpszClassName = "ARMORARawWnd";
            wc.hInstance = GetModuleHandleA(nullptr);
            wc.lpfnWndProc = RawWndProc;
            RegisterClassA(&wc);

            HWND hw = CreateWindowExA(0, "ARMORARawWnd", nullptr, 0, 0, 0, 0, 0,
                HWND_MESSAGE, nullptr, GetModuleHandleA(nullptr), nullptr);
            RAWINPUTDEVICE rid{};
            rid.usUsagePage = 0x01;
            rid.usUsage = 0x02;
            rid.dwFlags = RIDEV_INPUTSINK;
            rid.hwndTarget = hw;
            RegisterRawInputDevices(&rid, 1, sizeof(rid));

            MSG m;
            while (GetMessageA(&m, hw, 0, 0) > 0) {
                TranslateMessage(&m);
                DispatchMessageA(&m);
            }
            return 0u;
            }, nullptr, 0, &tid);
    }


    inline void __fastcall selectivecollidermain2(HANDLE hProcess, uint8_t* entityBase)
    {
        uint8_t* bloodNode_ptr = entityBase + 0xb8;
        uint8_t* targetNode_ptr = entityBase + 0xBC;
        uint8_t* lockedAimingCollider_ptr = entityBase - 0x394;
        uint8_t* headCollider_ptr = entityBase + 0x100;
        uint8_t* charController_ptr = entityBase - 0xA4;
        uint8_t* botRotation_ptr = entityBase + 0x58;
        uint8_t* visibility_ptr = entityBase + 0x3C4;

        uint8_t bloodNode_orig[4], targetNode_orig[4], resetData[4];

        ReadProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
        ReadProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
        ReadProcessMemory(hProcess, charController_ptr, resetData, 4, nullptr);

        // Initial reset of locked aiming collider from char controller
        WriteProcessMemory(hProcess, lockedAimingCollider_ptr, resetData, 4, nullptr);

        bool aimActive = false;

        while (AimHexMemory::universaltime) {
            uintptr_t entityVal = 0;
            SIZE_T bytesRead = 0;

            if (!ReadProcessMemory(hProcess, entityBase, &entityVal, 8, &bytesRead) || bytesRead != 8) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                continue;
            }

            bool allFF = true;
            for (int i = 0; i < 4; ++i) {
                if (((uint8_t*)&entityVal)[i] != 0xFF) { allFF = false; break; }
            }
            if (!allFF) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                continue;
            }

            if (AimHexMemory::pauseaimbot) {
                if (aimActive) {
                    aimActive = false;
                    WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                    WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                continue;
            }

            // Bot detection: skip entity if it's a bot
            if (AimHexMemory::igbot) {
                uint32_t botBytes = 0;
                ReadProcessMemory(hProcess, botRotation_ptr, &botBytes, 4, nullptr);
                uint8_t b0 = (botBytes & 0xFF);
                uint8_t b1 = (botBytes >> 8) & 0xFF;
                uint8_t b2 = (botBytes >> 16) & 0xFF;
                uint8_t b3 = (botBytes >> 24) & 0xFF;
                bool isBot = (!b0 && (b1 == b2) && !b3);
                if (isBot) {
                    if (aimActive) {
                        aimActive = false;
                        WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                    continue;
                }
            }

            // Read visibility flag
            uint8_t visibleFlag = 0;
            ReadProcessMemory(hProcess, visibility_ptr, &visibleFlag, 1, nullptr);
            bool targetVisible = (visibleFlag == 1);

            // Check if cursor is hidden
            CURSORINFO pci{};
            pci.cbSize = sizeof(pci);
            GetCursorInfo(&pci);
            bool cursorHidden = (pci.flags == 0);

            bool lmbDown = GetAsyncKeyState(VK_LBUTTON) < 0;

            if (AimHexMemory::aimcollider) {
                // AimCollider mode: force head collider into locked aiming collider on LMB
                if (aimActive) {
                    aimActive = false;
                    WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                    WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                }

                if (lmbDown && cursorHidden && targetVisible) {
                    uint8_t headData[4], currentLocked[4];
                    ReadProcessMemory(hProcess, headCollider_ptr, headData, 4, nullptr);
                    ReadProcessMemory(hProcess, lockedAimingCollider_ptr, currentLocked, 4, nullptr);

                    if (!currentLocked[0] && !currentLocked[1] && !currentLocked[2] && !currentLocked[3]) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(100));
                        for (int i = 7; i > 0; --i) {
                            WriteProcessMemory(hProcess, lockedAimingCollider_ptr, headData, 4, nullptr);
                            std::this_thread::sleep_for(std::chrono::milliseconds(100));
                        }
                    }
                }
            }
            else {
                // Normal Blood/Target swap on LMB
                if (lmbDown && cursorHidden && targetVisible) {
                    if (!aimActive) {
                        aimActive = true;
                        WriteProcessMemory(hProcess, bloodNode_ptr, targetNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, bloodNode_orig, 4, nullptr);
                    }
                }
                else {
                    if (aimActive) {
                        aimActive = false;
                        WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                    }
                }
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }

    inline void __fastcall selectivecollidermain22(HANDLE hProcess, uint8_t* entityBase) 
    {


        //uint8_t* bloodNode_ptr = entityBase + 0xB8;
        //uint8_t* targetNode_ptr = entityBase + 0xB4;
        //uint8_t* lockedAimingCollider_ptr = entityBase - 0x394;
        //uint8_t* headCollider_ptr = entityBase + 0x100;
        //uint8_t* visibility_ptr = entityBase + 0x430; //uint8_t* visibility_ptr = entityBase + 0x3C0;
        //uint8_t* pendingRevive_ptr = entityBase + 0x354;

        //uint8_t* charController_ptr = entityBase - 0xA4;
        //uint8_t* botRotation_ptr = entityBase + 0x5C;






        /*uint8_t* bloodNode_ptr = entityBase + 0xB8;
        uint8_t* targetNode_ptr = entityBase + 0xBC;
        uint8_t* lockedAimingCollider_ptr = entityBase - 0x394;
        uint8_t* headCollider_ptr = entityBase + 0x100;
        uint8_t* visibility_ptr = entityBase + 0x400;
        uint8_t* pendingRevive_ptr = entityBase + 0x350;
        uint8_t* charController_ptr = entityBase - 0xE0;
        uint8_t* botRotation_ptr = entityBase + 0x94;*/

        /*uint8_t* bloodNode_ptr = entityBase + 0x78;
        uint8_t* targetNode_ptr = entityBase + 0x74;
        uint8_t* lockedAimingCollider_ptr = entityBase - 0x39C;
        uint8_t* headCollider_ptr = entityBase + 0xF8;
        uint8_t* visibility_ptr = entityBase + 0x380;
        uint8_t* pendingRevive_ptr = entityBase + 0x2D0;
        uint8_t* charController_ptr = entityBase - 0x60;
        uint8_t* botRotation_ptr = entityBase + 0x14;*/

        uint8_t* bloodNode_ptr = entityBase + 0x78;
        uint8_t* targetNode_ptr = entityBase + 0x74;
        uint8_t* lockedAimingCollider_ptr = entityBase - 0x3DC;
        uint8_t* headCollider_ptr = entityBase + 0xFC;
        uint8_t* visibility_ptr = entityBase + 0x3F0;
        uint8_t* pendingRevive_ptr = entityBase + 0x4A4;
        uint8_t* charController_ptr = entityBase - 0x64;
        uint8_t* botRotation_ptr = entityBase + 0x18;



        uint8_t bloodNode_orig[4], targetNode_orig[4], resetData[4];
        ReadProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
        ReadProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
        ReadProcessMemory(hProcess, charController_ptr, resetData, 4, nullptr);

        WriteProcessMemory(hProcess, lockedAimingCollider_ptr, resetData, 4, nullptr);
        bool aimActive = false;

        bool  lmbWasDown = false;
        bool  dragConfirmed = false;
        long  prevRawX = 0;
        long  prevRawY = 0;
        float totalMove = 0.0f;
        float upwardMove = 0.0f;
        float netDx = 0.0f;
        const float MIN_TOTAL = 200.0f;
        const float UPWARD_RATIO = 0.80f;
        const float MAX_ANGLE_DEG = 45.0f;

        while (AimHexMemory::universaltime) {
            uintptr_t entityVal = 0;
            SIZE_T bytesRead = 0;

            if (!ReadProcessMemory(hProcess, entityBase, &entityVal, 8, &bytesRead) || bytesRead != 8) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                continue;
            }

            bool allFF = true;
            for (int i = 0; i < 4; ++i) {
                if (((uint8_t*)&entityVal)[i] != 0xFF) { allFF = false; break; }
            }
            if (!allFF) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                continue;
            }

            uint8_t reviveFlag = 0;
            ReadProcessMemory(hProcess, pendingRevive_ptr, &reviveFlag, 1, nullptr);

            if (reviveFlag == 1) {
                if (aimActive) {
                    aimActive = false;
                    WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                    WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }

            if (AimHexMemory::pauseaimbot) {
                if (aimActive) {
                    aimActive = false;
                    WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                    WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                continue;
            }

            if (AimHexMemory::igbot) {
                uint32_t botBytes = 0;
                ReadProcessMemory(hProcess, botRotation_ptr, &botBytes, 4, nullptr);
                uint8_t b0 = (botBytes & 0xFF);
                uint8_t b1 = (botBytes >> 8) & 0xFF;
                uint8_t b2 = (botBytes >> 16) & 0xFF;
                uint8_t b3 = (botBytes >> 24) & 0xFF;
                bool isBot = (!b0 && (b1 == b2) && !b3);
                if (isBot) {
                    if (aimActive) {
                        aimActive = false;
                        WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                    continue;
                }
            }

            uint8_t visibleFlag = 0;
            ReadProcessMemory(hProcess, visibility_ptr, &visibleFlag, 1, nullptr);
            bool targetVisible = (visibleFlag == 1);

            CURSORINFO pci{};
            pci.cbSize = sizeof(pci);
            GetCursorInfo(&pci);
            bool cursorHidden = (pci.flags == 0);

            // Check if left mouse button is down
            bool lmbDown = GetAsyncKeyState(VK_LBUTTON) < 0;

            // --- DRAG DETECTION LOGIC (runs only when dragmode is ON) ---
            if (AimHexMemory::dragmode) {
                bool lmbPressed = GetAsyncKeyState(VK_LBUTTON) < 0;

                if (lmbPressed) {
                    if (!lmbWasDown) {
                        lmbWasDown = true;
                        dragConfirmed = false;
                        totalMove = 0.0f;
                        upwardMove = 0.0f;
                        netDx = 0.0f;
                        prevRawX = AimHexMemory::rawAccumX.load(std::memory_order_relaxed);
                        prevRawY = AimHexMemory::rawAccumY.load(std::memory_order_relaxed);
                    }
                    if (!dragConfirmed) {
                        long curX = AimHexMemory::rawAccumX.load(std::memory_order_relaxed);
                        long curY = AimHexMemory::rawAccumY.load(std::memory_order_relaxed);
                        long tickDx = curX - prevRawX;
                        long tickDy = curY - prevRawY;
                        prevRawX = curX;
                        prevRawY = curY;

                        float mag = sqrtf((float)(tickDx * tickDx + tickDy * tickDy));
                        totalMove += mag;
                        if (tickDy < 0) upwardMove += (float)(-tickDy);
                        netDx += (float)tickDx;

                        if (totalMove > MIN_TOTAL && (upwardMove / totalMove) > UPWARD_RATIO) {
                            float angle = atan2f(fabsf(netDx), upwardMove) * 180.0f / 3.14159265f;
                            if (angle < MAX_ANGLE_DEG)
                                dragConfirmed = true;
                        }
                    }
                }
                else {
                    lmbWasDown = false;
                    dragConfirmed = false;
                    totalMove = 0.0f;
                    upwardMove = 0.0f;
                    netDx = 0.0f;
                }
            }

            // Determine if drag is active
            bool isDragActive = AimHexMemory::dragmode && dragConfirmed && cursorHidden && targetVisible;

            // --- MAIN AIM LOGIC ---
            if (AimHexMemory::dragmode && AimHexMemory::aimcollider) {
                // CASE: DragMode ON + AimCollider ON
                // AimCollider works ONLY after drag is confirmed
                if (isDragActive) {
                    // Reset blood/target nodes if active
                    if (aimActive) {
                        aimActive = false;
                        WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                    }

                    // AimCollider logic
                    uint8_t headData[4], currentLocked[4];
                    ReadProcessMemory(hProcess, headCollider_ptr, headData, 4, nullptr);
                    ReadProcessMemory(hProcess, lockedAimingCollider_ptr, currentLocked, 4, nullptr);

                    if (!currentLocked[0] && !currentLocked[1] && !currentLocked[2] && !currentLocked[3]) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(100));
                        for (int i = 7; i > 0; --i) {
                            WriteProcessMemory(hProcess, lockedAimingCollider_ptr, headData, 4, nullptr);
                            std::this_thread::sleep_for(std::chrono::milliseconds(100));
                        }
                    }
                }
                else {
                    // Drag not active - reset everything
                    if (aimActive) {
                        aimActive = false;
                        WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                    }
                }
            }
            else if (AimHexMemory::dragmode && !AimHexMemory::aimcollider) {
                // CASE: DragMode ON + AimCollider OFF
                // Normal Blood/Target swap works ONLY after drag
                if (isDragActive) {
                    if (!aimActive) {
                        aimActive = true;
                        WriteProcessMemory(hProcess, bloodNode_ptr, targetNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, bloodNode_orig, 4, nullptr);
                    }
                }
                else {
                    if (aimActive) {
                        aimActive = false;
                        WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                    }
                }
            }
            else if (!AimHexMemory::dragmode && AimHexMemory::aimcollider) {
                // CASE: DragMode OFF + AimCollider ON
                // Normal AimCollider works with LMB click
                if (aimActive) {
                    aimActive = false;
                    WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                    WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                }

                if (lmbDown && cursorHidden && targetVisible) {
                    uint8_t headData[4], currentLocked[4];
                    ReadProcessMemory(hProcess, headCollider_ptr, headData, 4, nullptr);
                    ReadProcessMemory(hProcess, lockedAimingCollider_ptr, currentLocked, 4, nullptr);

                    if (!currentLocked[0] && !currentLocked[1] && !currentLocked[2] && !currentLocked[3]) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(100));
                        for (int i = 7; i > 0; --i) {
                            WriteProcessMemory(hProcess, lockedAimingCollider_ptr, headData, 4, nullptr);
                            std::this_thread::sleep_for(std::chrono::milliseconds(100));
                        }
                    }
                }
            }
            else {
                // CASE: DragMode OFF + AimCollider OFF
                // Normal Blood/Target Aim with LMB click
                if (lmbDown && cursorHidden && targetVisible) {
                    if (!aimActive) {
                        aimActive = true;
                        WriteProcessMemory(hProcess, bloodNode_ptr, targetNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, bloodNode_orig, 4, nullptr);
                    }
                }
                else {
                    if (aimActive) {
                        aimActive = false;
                        WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                    }
                }
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }

    inline void __fastcall selectivecollidermain4(HANDLE hProcess, uint8_t* entityBase) {
        uint8_t* bloodNode_ptr = entityBase + 0xB8;
        uint8_t* targetNode_ptr = entityBase + 0xB4;
        uint8_t* lockedAimingCollider_ptr = entityBase - 0x354;
        uint8_t* headCollider_ptr = entityBase + 0xFC;
        uint8_t* visibility_ptr = entityBase + 0x3C0;
        uint8_t* pendingRevive_ptr = entityBase + 0x310;

        uint8_t* charController_ptr = entityBase - 0xA0;
        uint8_t* botRotation_ptr = entityBase + 0x54;


        uint8_t bloodNode_orig[4], targetNode_orig[4], resetData[4];
        ReadProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
        ReadProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
        ReadProcessMemory(hProcess, charController_ptr, resetData, 4, nullptr);

        WriteProcessMemory(hProcess, lockedAimingCollider_ptr, resetData, 4, nullptr);
        bool aimActive = false;

        bool  lmbWasDown = false;
        bool  dragConfirmed = false;
        long  prevRawX = 0;
        long  prevRawY = 0;
        float totalMove = 0.0f;
        float upwardMove = 0.0f;
        float netDx = 0.0f;
        const float MIN_TOTAL = 200.0f;
        const float UPWARD_RATIO = 0.80f;
        const float MAX_ANGLE_DEG = 45.0f;

        while (AimHexMemory::universaltime) {
            uintptr_t entityVal = 0;
            SIZE_T bytesRead = 0;

            if (!ReadProcessMemory(hProcess, entityBase, &entityVal, 8, &bytesRead) || bytesRead != 8) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                continue;
            }

            bool allFF = true;
            for (int i = 0; i < 4; ++i) {
                if (((uint8_t*)&entityVal)[i] != 0xFF) { allFF = false; break; }
            }
            if (!allFF) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                continue;
            }

            uint8_t reviveFlag = 0;
            ReadProcessMemory(hProcess, pendingRevive_ptr, &reviveFlag, 1, nullptr);

            if (reviveFlag == 1) {
                if (aimActive) {
                    aimActive = false;
                    WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                    WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }

            if (AimHexMemory::pauseaimbot)
            {
                if (aimActive)
                {
                    aimActive = false;
                    WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                    WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                continue;
            }

            if (AimHexMemory::igbot) {
                uint32_t botBytes = 0;
                ReadProcessMemory(hProcess, botRotation_ptr, &botBytes, 4, nullptr);
                uint8_t b0 = (botBytes & 0xFF);
                uint8_t b1 = (botBytes >> 8) & 0xFF;
                uint8_t b2 = (botBytes >> 16) & 0xFF;
                uint8_t b3 = (botBytes >> 24) & 0xFF;
                bool isBot = (!b0 && (b1 == b2) && !b3);
                if (isBot) {
                    if (aimActive) {
                        aimActive = false;
                        WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                    continue;
                }
            }

            uint8_t visibleFlag = 0;
            ReadProcessMemory(hProcess, visibility_ptr, &visibleFlag, 1, nullptr);
            bool targetVisible = (visibleFlag == 1);

            bool lmbDown = (targetVisible && GetAsyncKeyState(VK_LBUTTON) < 0);

            CURSORINFO pci{};
            pci.cbSize = sizeof(pci);
            GetCursorInfo(&pci);
            bool cursorHidden = (pci.flags == 0);

            if (AimHexMemory::dragmode) {
                bool lmbPressed = GetAsyncKeyState(VK_LBUTTON) < 0;

                if (lmbPressed) {
                    if (!lmbWasDown) {
                        lmbWasDown = true;
                        dragConfirmed = false;
                        totalMove = 0.0f;
                        upwardMove = 0.0f;
                        netDx = 0.0f;
                        prevRawX = AimHexMemory::rawAccumX.load(std::memory_order_relaxed);
                        prevRawY = AimHexMemory::rawAccumY.load(std::memory_order_relaxed);
                    }
                    if (!dragConfirmed) {
                        long curX = AimHexMemory::rawAccumX.load(std::memory_order_relaxed);
                        long curY = AimHexMemory::rawAccumY.load(std::memory_order_relaxed);
                        long tickDx = curX - prevRawX;
                        long tickDy = curY - prevRawY;
                        prevRawX = curX;
                        prevRawY = curY;

                        float mag = sqrtf((float)(tickDx * tickDx + tickDy * tickDy));
                        totalMove += mag;
                        if (tickDy < 0) upwardMove += (float)(-tickDy);
                        netDx += (float)tickDx;

                        if (totalMove > MIN_TOTAL && (upwardMove / totalMove) > UPWARD_RATIO) {
                            float angle = atan2f(fabsf(netDx), upwardMove) * 180.0f / 3.14159265f;
                            if (angle < MAX_ANGLE_DEG)
                                dragConfirmed = true;
                        }
                    }
                }
                else {
                    lmbWasDown = false;
                    dragConfirmed = false;
                    totalMove = 0.0f;
                    upwardMove = 0.0f;
                    netDx = 0.0f;
                }

                bool dragActive = dragConfirmed && cursorHidden && targetVisible;

                if (dragActive) {
                    if (!aimActive) {
                        aimActive = true;
                        WriteProcessMemory(hProcess, bloodNode_ptr, targetNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, bloodNode_orig, 4, nullptr);
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                    continue;
                }
                else {
                    if (aimActive) {
                        aimActive = false;
                        WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                    }
                }
            }
            else if (AimHexMemory::aimcollider) {
                if (aimActive) {
                    aimActive = false;
                    WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                    WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                }

                if (lmbDown && cursorHidden) {
                    uint8_t headData[4], currentLocked[4];
                    ReadProcessMemory(hProcess, headCollider_ptr, headData, 4, nullptr);
                    ReadProcessMemory(hProcess, lockedAimingCollider_ptr, currentLocked, 4, nullptr);

                    if (!currentLocked[0] && !currentLocked[1] && !currentLocked[2] && !currentLocked[3]) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(100));
                        for (int i = 7; i > 0; --i) {
                            WriteProcessMemory(hProcess, lockedAimingCollider_ptr, headData, 4, nullptr);
                            std::this_thread::sleep_for(std::chrono::milliseconds(100));
                        }
                    }
                }
            }
            else {
                if (lmbDown && cursorHidden) {
                    if (!aimActive) {
                        aimActive = true;
                        WriteProcessMemory(hProcess, bloodNode_ptr, targetNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, bloodNode_orig, 4, nullptr);
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                    continue;
                }
                else {
                    if (aimActive) {
                        aimActive = false;
                        WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                    }
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }


    inline void ActivateNextGenNewAimbot2() {
        const char* emulatorName = GetEmulatorRunning();
        if (!emulatorName || strlen(emulatorName) == 0) {
            //notificationSystem.AddNotification("Error", "No Emulator Detected", IM_COL32(255, 50, 50, 255)); // Red
            return;
        }

        DWORD pid = GetPid(emulatorName);
        if (!pid) {
            char notificationMsg[256];
            snprintf(notificationMsg, sizeof(notificationMsg), "Emulator '%s' Not Found", emulatorName);
            notificationSystem.AddNotification("Error", notificationMsg, IM_COL32(255, 50, 50, 255)); // Red
            return;
        }

        m_Pid = pid;
        m_hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
        if (!m_hProcess) {
            notificationSystem.AddNotification("Error", "Failed to Open Process", IM_COL32(255, 50, 50, 255)); // Red
            return;
        }

        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        uintptr_t minAddr = reinterpret_cast<uintptr_t>(si.lpMinimumApplicationAddress);
        uintptr_t maxAddr = reinterpret_cast<uintptr_t>(si.lpMaximumApplicationAddress);

        size_t patLen = static_cast<size_t>(aimbotaob_end - reinterpret_cast<uintptr_t>(aimbotaob));
        const uint8_t* pattern = patLen > 0 ? aimbotaob : nullptr;

        std::vector<uintptr_t>& hitAddrs = m_AoB_Results;
        hitAddrs.clear();

        std::unordered_map<uintptr_t, int> dedup;

        // Notification: Applying
        notificationSystem.AddNotification("Status", "Applying Aimbot Neck...", IM_COL32(255, 200, 50, 255)); // Yellow/Amber

        if (fastinject)
            FindVector2(m_hProcess, minAddr, maxAddr, pattern, patLen, hitAddrs, dedup);
        else if (smoothinject)
            FindVector(m_hProcess, minAddr, maxAddr, pattern, patLen, hitAddrs, dedup);

        if (hitAddrs.empty()) {
            notificationSystem.AddNotification("Error", "Entity Pattern Not Found - Aimbot Injection Failed", IM_COL32(255, 50, 50, 255)); // Red
            return;
        }

        if (!isstreaming) {
            //Beep(600, 100);
        }

        universaltime = 1;

        // Notification for successful injection
        char successMsg[256];
        snprintf(successMsg, sizeof(successMsg), "Aimbot Neck : Applied", hitAddrs.size());
        notificationSystem.AddNotification("Success", successMsg, IM_COL32(50, 255, 50, 255)); // Green

        for (uintptr_t hitAddr : hitAddrs) {
            struct ThreadArgs {
                uintptr_t addr;
                HANDLE    hProc;
            };

            auto* args = new ThreadArgs{ hitAddr, m_hProcess };

            unsigned tid = 0;
            uintptr_t hThread = _beginthreadex(
                nullptr, 0,
                [](void* p) -> unsigned {
                    auto* a = reinterpret_cast<ThreadArgs*>(p);
                    selectivecollidermain2(a->hProc, reinterpret_cast<uint8_t*>(a->addr));
                    delete a;
                    return 0;
                },
                args, 0, &tid);

            if (hThread) {
                CloseHandle(reinterpret_cast<HANDLE>(hThread));
            }
            else {
                delete args;
            }
        }
    }

    inline void __fastcall selectivecollidermain3(HANDLE hProcess, uint8_t* entityBase, const std::string& mode = "Neck") {
        // Select the appropriate bone offset based on mode
        uint8_t* selectedBone_ptr;
        uint8_t* targetNode_ptr = entityBase + 0xB8; // Chest (always stays the same)

        if (mode == "LeftNeck")
        {
            selectedBone_ptr = entityBase + 0xE8; // Neck Left
        }
        else if (mode == "RightNeck")
        {
            selectedBone_ptr = entityBase + 0xE4; // Neck Right
        }
        else if (mode == "LeftShoulder")
        {
            selectedBone_ptr = entityBase + 0xF4; // Left Shoulder
        }
        else if (mode == "RightShoulder")
        {
            selectedBone_ptr = entityBase + 0xF8; // Right Shoulder
        }
        else if (mode == "Neck")
        {
            selectedBone_ptr = entityBase + 0xec; // Neck (center)
        }
        else // Default fallback
        {
            selectedBone_ptr = entityBase + 0xec; // Default Neck
        }

        // Now bloodNode_ptr uses the selected bone
        uint8_t* bloodNode_ptr = selectedBone_ptr;  // KEY CHANGE: Uses selected bone
        uint8_t* lockedAimingCollider_ptr = entityBase - 0x394;
        uint8_t* headCollider_ptr = entityBase + 0x100;
        uint8_t* visibility_ptr = entityBase + 0x400;
        uint8_t* pendingRevive_ptr = entityBase + 0x350;
        uint8_t* charController_ptr = entityBase - 0xE0;
        uint8_t* botRotation_ptr = entityBase + 0x94;

        uint8_t bloodNode_orig[4], targetNode_orig[4], resetData[4];
        ReadProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
        ReadProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
        ReadProcessMemory(hProcess, charController_ptr, resetData, 4, nullptr);

        WriteProcessMemory(hProcess, lockedAimingCollider_ptr, resetData, 4, nullptr);
        bool aimActive = false;

        bool  lmbWasDown = false;
        bool  dragConfirmed = false;
        long  prevRawX = 0;
        long  prevRawY = 0;
        float totalMove = 0.0f;
        float upwardMove = 0.0f;
        float netDx = 0.0f;
        const float MIN_TOTAL = 200.0f;
        const float UPWARD_RATIO = 0.80f;
        const float MAX_ANGLE_DEG = 45.0f;

        while (AimHexMemory::universaltime) {
            uintptr_t entityVal = 0;
            SIZE_T bytesRead = 0;

            if (!ReadProcessMemory(hProcess, entityBase, &entityVal, 8, &bytesRead) || bytesRead != 8) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                continue;
            }

            bool allFF = true;
            for (int i = 0; i < 4; ++i) {
                if (((uint8_t*)&entityVal)[i] != 0xFF) { allFF = false; break; }
            }
            if (!allFF) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                continue;
            }

            uint8_t reviveFlag = 0;
            ReadProcessMemory(hProcess, pendingRevive_ptr, &reviveFlag, 1, nullptr);

            if (reviveFlag == 1) {
                if (aimActive) {
                    aimActive = false;
                    WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                    WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }

            if (AimHexMemory::pauseaimbot)
            {
                if (aimActive)
                {
                    aimActive = false;
                    WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                    WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                continue;
            }

            if (AimHexMemory::igbot) {
                uint32_t botBytes = 0;
                ReadProcessMemory(hProcess, botRotation_ptr, &botBytes, 4, nullptr);
                uint8_t b0 = (botBytes & 0xFF);
                uint8_t b1 = (botBytes >> 8) & 0xFF;
                uint8_t b2 = (botBytes >> 16) & 0xFF;
                uint8_t b3 = (botBytes >> 24) & 0xFF;
                bool isBot = (!b0 && (b1 == b2) && !b3);
                if (isBot) {
                    if (aimActive) {
                        aimActive = false;
                        WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                    continue;
                }
            }

            uint8_t visibleFlag = 0;
            ReadProcessMemory(hProcess, visibility_ptr, &visibleFlag, 1, nullptr);
            bool targetVisible = (visibleFlag == 1);

            bool lmbDown = (targetVisible && GetAsyncKeyState(VK_LBUTTON) < 0);

            CURSORINFO pci{};
            pci.cbSize = sizeof(pci);
            GetCursorInfo(&pci);
            bool cursorHidden = (pci.flags == 0);

            if (AimHexMemory::dragmode) {
                bool lmbPressed = GetAsyncKeyState(VK_LBUTTON) < 0;

                if (lmbPressed) {
                    if (!lmbWasDown) {
                        lmbWasDown = true;
                        dragConfirmed = false;
                        totalMove = 0.0f;
                        upwardMove = 0.0f;
                        netDx = 0.0f;
                        prevRawX = AimHexMemory::rawAccumX.load(std::memory_order_relaxed);
                        prevRawY = AimHexMemory::rawAccumY.load(std::memory_order_relaxed);
                    }
                    if (!dragConfirmed) {
                        long curX = AimHexMemory::rawAccumX.load(std::memory_order_relaxed);
                        long curY = AimHexMemory::rawAccumY.load(std::memory_order_relaxed);
                        long tickDx = curX - prevRawX;
                        long tickDy = curY - prevRawY;
                        prevRawX = curX;
                        prevRawY = curY;

                        float mag = sqrtf((float)(tickDx * tickDx + tickDy * tickDy));
                        totalMove += mag;
                        if (tickDy < 0) upwardMove += (float)(-tickDy);
                        netDx += (float)tickDx;

                        if (totalMove > MIN_TOTAL && (upwardMove / totalMove) > UPWARD_RATIO) {
                            float angle = atan2f(fabsf(netDx), upwardMove) * 180.0f / 3.14159265f;
                            if (angle < MAX_ANGLE_DEG)
                                dragConfirmed = true;
                        }
                    }
                }
                else {
                    lmbWasDown = false;
                    dragConfirmed = false;
                    totalMove = 0.0f;
                    upwardMove = 0.0f;
                    netDx = 0.0f;
                }

                bool dragActive = dragConfirmed && cursorHidden && targetVisible;

                if (dragActive) {
                    if (!aimActive) {
                        aimActive = true;
                        WriteProcessMemory(hProcess, bloodNode_ptr, targetNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, bloodNode_orig, 4, nullptr);
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                    continue;
                }
                else {
                    if (aimActive) {
                        aimActive = false;
                        WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                    }
                }
            }
            else if (AimHexMemory::aimcollider) {
                if (aimActive) {
                    aimActive = false;
                    WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                    WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                }

                if (lmbDown && cursorHidden) {
                    uint8_t headData[4], currentLocked[4];
                    ReadProcessMemory(hProcess, headCollider_ptr, headData, 4, nullptr);
                    ReadProcessMemory(hProcess, lockedAimingCollider_ptr, currentLocked, 4, nullptr);

                    if (!currentLocked[0] && !currentLocked[1] && !currentLocked[2] && !currentLocked[3]) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(100));
                        for (int i = 7; i > 0; --i) {
                            WriteProcessMemory(hProcess, lockedAimingCollider_ptr, headData, 4, nullptr);
                            std::this_thread::sleep_for(std::chrono::milliseconds(100));
                        }
                    }
                }
            }
            else {
                if (lmbDown && cursorHidden) {
                    if (!aimActive) {
                        aimActive = true;
                        WriteProcessMemory(hProcess, bloodNode_ptr, targetNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, bloodNode_orig, 4, nullptr);
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                    continue;
                }
                else {
                    if (aimActive) {
                        aimActive = false;
                        WriteProcessMemory(hProcess, bloodNode_ptr, bloodNode_orig, 4, nullptr);
                        WriteProcessMemory(hProcess, targetNode_ptr, targetNode_orig, 4, nullptr);
                    }
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }

    // FIXED: ActivateNextGenNewAimbot3 uses selectivecollidermain3 with mode
    inline void ActivateNextGenNewAimbot3() {
        const char* emulatorName = GetEmulatorRunning();
        if (!emulatorName || strlen(emulatorName) == 0) {
            notificationSystem.AddNotification("Error", "No Emulator Detected", IM_COL32(255, 50, 50, 255)); // Red
            return;
        }

        DWORD pid = GetPid(emulatorName);
        if (!pid) {
            char notificationMsg[256];
            snprintf(notificationMsg, sizeof(notificationMsg), "Emulator '%s' Not Found", emulatorName);
            notificationSystem.AddNotification("Error", notificationMsg, IM_COL32(255, 50, 50, 255)); // Red
            return;
        }

        m_Pid = pid;
        m_hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
        if (!m_hProcess) {
            notificationSystem.AddNotification("Error", "Failed to Open Process", IM_COL32(255, 50, 50, 255)); // Red
            return;
        }

        // Notification: Starting scan
        notificationSystem.AddNotification("Status", "Scanning for entity pattern...", IM_COL32(255, 200, 50, 255)); // Yellow/Amber

        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        uintptr_t minAddr = reinterpret_cast<uintptr_t>(si.lpMinimumApplicationAddress);
        uintptr_t maxAddr = reinterpret_cast<uintptr_t>(si.lpMaximumApplicationAddress);

        size_t patLen = static_cast<size_t>(aimbotaob_end - reinterpret_cast<uintptr_t>(aimbotaob));
        const uint8_t* pattern = patLen > 0 ? aimbotaob : nullptr;

        std::vector<uintptr_t>& hitAddrs = m_AoB_Results;
        hitAddrs.clear();

        std::unordered_map<uintptr_t, int> dedup;

        if (fastinject)
            FindVector2(m_hProcess, minAddr, maxAddr, pattern, patLen, hitAddrs, dedup);
        else if (smoothinject)
            FindVector(m_hProcess, minAddr, maxAddr, pattern, patLen, hitAddrs, dedup);

        if (hitAddrs.empty()) {
            notificationSystem.AddNotification("Error", "Entity Pattern Not Found - Aimbot Injection Failed", IM_COL32(255, 50, 50, 255)); // Red
            return;
        }

        universaltime = 1;

        // Notification for successful injection with bone info
        char successMsg[256];
        const char* boneDisplayName = selectedBoneMode.c_str();

        // Convert internal bone names to display names
        if (selectedBoneMode == "LeftNeck")
            boneDisplayName = "Left Neck";
        else if (selectedBoneMode == "RightNeck")
            boneDisplayName = "Right Neck";
        else if (selectedBoneMode == "LeftShoulder")
            boneDisplayName = "Left Shoulder";
        else if (selectedBoneMode == "RightShoulder")
            boneDisplayName = "Right Shoulder";
        else if (selectedBoneMode == "Neck")
            boneDisplayName = "Neck (Center)";

        snprintf(successMsg, sizeof(successMsg), "Aimbot Applied - Bone: %s (Found %zu addresses)", boneDisplayName, hitAddrs.size());
        notificationSystem.AddNotification("Success", successMsg, IM_COL32(50, 255, 50, 255)); // Green

        // Beep for confirmation (optional)
        // Beep(800, 150);

        for (uintptr_t hitAddr : hitAddrs) {
            struct ThreadArgs {
                uintptr_t addr;
                HANDLE    hProc;
                std::string mode;
            };

            auto* args = new ThreadArgs{ hitAddr, m_hProcess, selectedBoneMode };

            unsigned tid = 0;
            uintptr_t hThread = _beginthreadex(
                nullptr, 0,
                [](void* p) -> unsigned {
                    auto* a = reinterpret_cast<ThreadArgs*>(p);
                    selectivecollidermain3(a->hProc, reinterpret_cast<uint8_t*>(a->addr), a->mode);
                    delete a;
                    return 0;
                },
                args, 0, &tid);

            if (hThread) {
                CloseHandle(reinterpret_cast<HANDLE>(hThread));
            }
            else {
                delete args;
                notificationSystem.AddNotification("Warning", "Failed to create thread for aimbot", IM_COL32(255, 200, 50, 255)); // Yellow
            }
        }
    }

    // Function to set the bone mode with notification
    inline void SetAimbotBoneMode(const std::string& mode) {
        selectedBoneMode = mode;

        // Optional: Show notification when bone mode changes
        const char* boneDisplayName = mode.c_str();
        if (mode == "LeftNeck")
            boneDisplayName = "Left Neck";
        else if (mode == "RightNeck")
            boneDisplayName = "Right Neck";
        else if (mode == "LeftShoulder")
            boneDisplayName = "Left Shoulder";
        else if (mode == "RightShoulder")
            boneDisplayName = "Right Shoulder";
        else if (mode == "Neck")
            boneDisplayName = "Neck";
    }

}


#ifdef __cplusplus
extern "C" {
#endif

    inline void ARMORA_SetAimbotBone(const char* mode) {
        if (mode) {
            AimHexMemory::SetAimbotBoneMode(std::string(mode));
        }
    }

    inline void ARMORA_AIMBOT2()
    {
        AimHexMemory::universaltime = 0;
        std::this_thread::sleep_for(std::chrono::milliseconds(500));

        AimHexMemory::StartRawInputThread();
        std::thread t([]() { AimHexMemory::ActivateNextGenNewAimbot2(); });
        t.detach();
    }




    inline void ARMORA_AIMBOT()
    {
        AimHexMemory::universaltime = 0;
        std::this_thread::sleep_for(std::chrono::milliseconds(500));

        AimHexMemory::StartRawInputThread();
        std::thread t([]() { AimHexMemory::ActivateNextGenNewAimbot3(); });
        t.detach();
    }

    inline void ARMORA_Enable_Ignore_Bot() 
    {
        printf("[ARMORA] [+] Feature enabled: Ignore Bots\n");
        AimHexMemory::igbot = true;
        notificationSystem.AddNotification("Info", "Ignore Bots: ENABLED", IM_COL32(50, 255, 50, 255));
        Sleep(500);
    }

    inline void ARMORA_Disable_Ignore_Bot() {
        printf("[ARMORA] [-] Feature disabled: Ignore Bots\n");
        AimHexMemory::igbot = false;
        notificationSystem.AddNotification("Info", "Ignore Bots: DISABLED", IM_COL32(255, 50, 50, 255));
    }

    inline void ARMORA_Pause_Aimbot() {
        printf("[ARMORA] [*] Aimbot Paused\n");
        AimHexMemory::pauseaimbot = true;
        notificationSystem.AddNotification("Warning", "Aimbot PAUSED", IM_COL32(255, 200, 50, 255));
        Sleep(500);
    }

    inline void ARMORA_Resume_Aimbot() {
        printf("[ARMORA] [*] Aimbot Resumed\n");
        AimHexMemory::pauseaimbot = false;
        notificationSystem.AddNotification("Info", "Aimbot RESUMED", IM_COL32(50, 255, 50, 255));
    }

    inline void ARMORA_Enable_aim_Collieder() {
        printf("[ARMORA] [+] Feature enabled: Aim Collider\n");
        AimHexMemory::aimcollider = true;
        notificationSystem.AddNotification("Info", "Aim Collider: ENABLED", IM_COL32(50, 255, 50, 255));
        Sleep(500);
    }

    inline void ARMORA_Disable_aim_Collieder() {
        printf("[ARMORA] [-] Feature disabled: Aim Collider\n");
        AimHexMemory::aimcollider = false;
        notificationSystem.AddNotification("Info", "Aim Collider: DISABLED", IM_COL32(255, 50, 50, 255));
    }

    inline void ARMORA_Enable_Drag_Mode() {
        printf("[ARMORA] [+] Feature enabled: Drag Mode\n");
        AimHexMemory::dragmode = true;
        notificationSystem.AddNotification("Info", "Drag Mode: ENABLED", IM_COL32(50, 255, 50, 255));
        Sleep(500);
    }

    inline void ARMORA_Disable_Drag_Mode() {
        printf("[ARMORA] [-] Feature disabled: Drag Mode\n");
        AimHexMemory::dragmode = false;
        notificationSystem.AddNotification("Info", "Drag Mode: DISABLED", IM_COL32(255, 50, 50, 255));
    }

    inline void ARMORA_CHANGE_SPEED() {
        if (AimHexMemory::smoothinject) {
            AimHexMemory::fastinject = false;
            AimHexMemory::smoothinject = true;

        }
        else {
            AimHexMemory::fastinject = true;
            AimHexMemory::smoothinject = false;

        }
    }

#ifdef __cplusplus
}
#endif