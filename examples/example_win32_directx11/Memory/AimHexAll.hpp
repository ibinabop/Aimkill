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
#include <string>
#include <mutex>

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

struct VersionConfig {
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

//inline constexpr VersionConfig CFG_V7A = {
//    0x3fc, 0xBC, 0xE8, 0x20, 0x3A0, 0x390, 0x12A, 0x344,
//    0x78, 0x74, 4, false
//};



inline constexpr VersionConfig CFG_V7A = {
    0x3D8,  // coll_write
    0xBC,   // coll_head
    0xE8,   // coll_chest
    0x1C,   // coll_bot
    0x3DC,  // coll_dead
    0x390,  // coll_sight
    0x12E,  // coll_secure1
    0x354,  // coll_secure2
    0x78,   // readOff
    0x74,   // writeOff
    4,      // rwSize
    false   // use64Pattern
};

//inline constexpr VersionConfig CFG_V7A = {
//    0x400, 0xFC, 0x128, 0x64, 0x3E0, 0x3C0, 0x16A, 0x384,
//    0xB8, 0xB4, 0x48, false
//};

inline constexpr VersionConfig CFG_V8A = {
    0x510, 0x140, 0x120, 0x1C, 0x514, 0x558, 0x1F6, 0x4F4,
    0xB8, 0xB0, 6, true
};

inline constexpr VersionConfig CFG_MAX_V7A = {
    0x398, 0xB8, 0xE4, 0x1C, 0x39C, 0x37C, 0x126, 0x340,
    0x74, 0x70, 4, false
};

inline constexpr VersionConfig CFG_MAX_V8A = {
    0x518, 0x140, 0x120, 0x1C, 0x51C, 0x558, 0x1F6, 0x4F4,
    0xB8, 0xB0, 6, true
};

inline constexpr VersionConfig CFG_MAX_X86 = {
    0x370, 0xD4, 0xC4, 0x34, 0x374, 0x388, 0x142, 0x34C,
    0x74, 0x70, 4, false
};

namespace MemoryHex {

    inline volatile bool universaltime = false;
    inline volatile bool pauseaimbot = false;
    inline volatile bool igbot = false;
    inline volatile bool aimcollider = false;
    inline volatile bool fastinject = true;
    inline volatile bool smoothinject = false;
    inline volatile bool isstreaming = false;
    inline volatile bool dragmode = false;

    // ADDED: Drag mode configuration
    inline volatile int dragSmoothness = 7;      // Number of write steps (default 7)
    inline volatile int dragWriteDelay = 100;    // Delay between writes in ms (default 100)

    inline std::vector<uintptr_t> m_AoB_Results;
    inline std::unordered_map<uintptr_t, int> modifiedAoBs;
    inline HANDLE m_hProcess = nullptr;
    inline DWORD  m_Pid = 0;

    inline std::atomic<long> rawAccumX{ 0 };
    inline std::atomic<long> rawAccumY{ 0 };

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
            wc.lpszClassName = "MemoryHexRawWnd";
            wc.hInstance = GetModuleHandleA(nullptr);
            wc.lpfnWndProc = RawWndProc;
            RegisterClassA(&wc);

            HWND hw = CreateWindowExA(0, "MemoryHexRawWnd", nullptr, 0, 0, 0, 0, 0,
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

    inline std::vector<uint8_t> BuildAoB(size_t wild1, size_t wild2) {
        std::vector<uint8_t> p;
        p.reserve(4 + wild1 + 2 + wild2 + 2);
        p.insert(p.end(), { 0xFF, 0xFF, 0xFF, 0xFF });
        p.insert(p.end(), wild1, 0x0C);
        p.insert(p.end(), { 0xA5, 0x43 });
        p.insert(p.end(), wild2, 0x0C);
        p.insert(p.end(), { 0x80, 0xBF });
        return p;
    }

    inline std::vector<uint8_t>& GetAoB32() {
        static auto v = BuildAoB(66, 242);
        return v;
    }

    inline std::vector<uint8_t>& GetAoB64() {
        static auto v = BuildAoB(82, 430);
        return v;
    }

    inline DWORD GetPid(const char* procname) {
        if (!procname) return 0;
        DWORD pid = 0, threadCount = 0;
        HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (hSnap == INVALID_HANDLE_VALUE) return 0;

        PROCESSENTRY32 pe;
        pe.dwSize = sizeof(pe);
        if (Process32First(hSnap, &pe)) {
            do {
                char name[MAX_PATH] = {};
                for (int i = 0; i < MAX_PATH - 1 && pe.szExeFile[i]; ++i)
                    name[i] = (char)pe.szExeFile[i];
                if (_stricmp(name, procname) == 0 && (int)pe.cntThreads > (int)threadCount) {
                    threadCount = pe.cntThreads;
                    pid = pe.th32ProcessID;
                }
            } while (Process32Next(hSnap, &pe));
        }
        CloseHandle(hSnap);
        return pid;
    }

    inline const char* GetEmulatorRunning() {
        if (GetPid("HD-Player.exe"))       return "HD-Player.exe";
        if (GetPid("LdVBoxHeadless.exe"))  return "LdVBoxHeadless.exe";
        if (GetPid("MEmuHeadless.exe"))    return "MEmuHeadless.exe";
        if (GetPid("aow_exe.exe"))         return "aow_exe.exe";
        return nullptr;
    }

    inline bool AttackProcess(const char* emulatorName) {
        DWORD pid = GetPid(emulatorName);
        if (!pid) return false;
        m_Pid = pid;
        m_hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
        return m_hProcess != nullptr;
    }

    struct _MEMORY_REGION {
        uintptr_t BaseAddress;
        size_t    RegionSize;
    };

    inline int Memfind(const uint8_t* hay, size_t hayLen,
        const uint8_t* needle, size_t needleLen) {
        for (size_t i = 0; i < hayLen; ++i) {
            size_t j = 0;
            for (; j < needleLen && (needle[j] == 0x0C || hay[i + j] == needle[j]); ++j);
            if (j == needleLen) return (int)i;
        }
        return -1;
    }

    inline std::vector<_MEMORY_REGION> CollectRegions(HANDLE hProc, uintptr_t lo, uintptr_t hi) {
        std::vector<_MEMORY_REGION> regions;
        MEMORY_BASIC_INFORMATION mbi{};
        mbi.RegionSize = 0x1000;
        auto addr = reinterpret_cast<char*>(lo);

        while (VirtualQueryEx(hProc, addr, &mbi, sizeof(mbi))) {
            if ((uintptr_t)addr >= hi) break;
            if ((char*)mbi.BaseAddress + mbi.RegionSize <= addr) break;
            if (mbi.State == MEM_COMMIT &&
                !(mbi.Protect & PAGE_GUARD) &&
                mbi.Protect != PAGE_NOACCESS &&
                !(mbi.AllocationProtect & 0x200))
            {
                regions.push_back({ (uintptr_t)mbi.BaseAddress, mbi.RegionSize });
            }
            addr = (char*)mbi.BaseAddress + mbi.RegionSize;
        }
        return regions;
    }

    inline bool FindVector(uintptr_t lo, uintptr_t hi,
        const uint8_t* pat, size_t patLen,
        std::vector<uintptr_t>& out) {
        auto regions = CollectRegions(m_hProcess, lo, hi);

        for (auto& r : regions) {
            auto* buf = new(std::nothrow) uint8_t[r.RegionSize];
            if (!buf) continue;
            SIZE_T br = 0;
            ZwReadVirtualMemory(m_hProcess, (PVOID)r.BaseAddress, buf, r.RegionSize, &br);

            if ((size_t)br > 0) {
                size_t off = 0;
                for (int pos = Memfind(buf + off, br - off - patLen, pat, patLen);
                    pos != -1;
                    pos = Memfind(buf + off, br - off - patLen, pat, patLen))
                {
                    off += pos;
                    uintptr_t hit = r.BaseAddress + off;
                    if (modifiedAoBs.find(hit) == modifiedAoBs.end()) {
                        out.push_back(hit);
                        modifiedAoBs[hit] = 1;
                    }
                    off += patLen;
                }
            }
            delete[] buf;
        }
        return true;
    }

    inline bool FindVector2(uintptr_t lo, uintptr_t hi,
        const uint8_t* pat, size_t patLen,
        std::vector<uintptr_t>& out) {
        auto regions = CollectRegions(m_hProcess, lo, hi);
        std::mutex mtx;
        std::vector<std::future<void>> futures;

        for (auto& r : regions) {
            futures.push_back(std::async(std::launch::async,
                [&, r]() {
                    auto* buf = new(std::nothrow) uint8_t[r.RegionSize];
                    if (!buf) return;
                    SIZE_T br = 0;
                    ZwReadVirtualMemory(m_hProcess, (PVOID)r.BaseAddress,
                        buf, r.RegionSize, &br);
                    if ((size_t)br > 0) {
                        size_t off = 0;
                        for (int pos = Memfind(buf + off, br - off - patLen, pat, patLen);
                            pos != -1;
                            pos = Memfind(buf + off, br - off - patLen, pat, patLen))
                        {
                            off += pos;
                            uintptr_t hit = r.BaseAddress + off;
                            std::lock_guard<std::mutex> lk(mtx);
                            if (modifiedAoBs.find(hit) == modifiedAoBs.end()) {
                                out.push_back(hit);
                                modifiedAoBs[hit] = 1;
                            }
                            off += patLen;
                        }
                    }
                    delete[] buf;
                }));
        }
        for (auto& f : futures) f.get();
        return true;
    }


    inline void __fastcall WorkerThread(HANDLE hProc, uint8_t* base,
        const VersionConfig& cfg) {

        uint8_t* pWrite = base - cfg.coll_write;
        uint8_t* pHead = base + cfg.coll_head;
        uint8_t* pChest = base - cfg.coll_chest;
        uint8_t* pRead = base + cfg.readOff;
        uint8_t* pWriteBase = base + cfg.writeOff;

        const size_t S = cfg.rwSize;

        uint8_t writeOrig[8] = {}, readOrig[8] = {}, chestData[8] = {};
        ReadProcessMemory(hProc, pWriteBase, writeOrig, S, nullptr);
        ReadProcessMemory(hProc, pRead, readOrig, S, nullptr);
        ReadProcessMemory(hProc, pChest, chestData, S, nullptr);

        WriteProcessMemory(hProc, pWrite, chestData, S, nullptr);

        bool aimActive = false;

        // Drag detection variables
        bool lmbWasDown = false;
        bool dragConfirmed = false;
        long prevRawX = 0;
        long prevRawY = 0;
        float totalMove = 0.0f;
        float upwardMove = 0.0f;
        float netDx = 0.0f;
        const float MIN_TOTAL = 200.0f;
        const float UPWARD_RATIO = 0.80f;
        const float MAX_ANGLE_DEG = 45.0f;

        while (MemoryHex::universaltime) {
            uint8_t entityCheck[8] = {};
            SIZE_T bytesRead = 0;
            if (!ReadProcessMemory(hProc, base, entityCheck, 8, &bytesRead) ||
                bytesRead != 8)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                continue;
            }

            bool allFF = true;
            for (int i = 0; i < 4; ++i) {
                if (entityCheck[i] != 0xFF) { allFF = false; break; }
            }
            if (!allFF) return;

            if (MemoryHex::pauseaimbot) {
                if (aimActive) {
                    WriteProcessMemory(hProc, pWriteBase, writeOrig, S, nullptr);
                    WriteProcessMemory(hProc, pRead, readOrig, S, nullptr);
                    aimActive = false;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }

            CURSORINFO ci{};
            ci.cbSize = sizeof(ci);
            GetCursorInfo(&ci);
            bool cursorHidden = (ci.flags == 0);
            bool lmbDown = GetAsyncKeyState(VK_LBUTTON) < 0;

            // DRAG DETECTION LOGIC
            if (MemoryHex::dragmode) {
                if (lmbDown) {
                    if (!lmbWasDown) {
                        lmbWasDown = true;
                        dragConfirmed = false;
                        totalMove = 0.0f;
                        upwardMove = 0.0f;
                        netDx = 0.0f;
                        prevRawX = MemoryHex::rawAccumX.load(std::memory_order_relaxed);
                        prevRawY = MemoryHex::rawAccumY.load(std::memory_order_relaxed);
                    }
                    if (!dragConfirmed) {
                        long curX = MemoryHex::rawAccumX.load(std::memory_order_relaxed);
                        long curY = MemoryHex::rawAccumY.load(std::memory_order_relaxed);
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

            bool isDragActive = MemoryHex::dragmode && dragConfirmed && cursorHidden;

            // MAIN AIM LOGIC WITH DRAG MODE SUPPORT
            if (MemoryHex::dragmode && MemoryHex::aimcollider) {
                // DragMode ON + AimCollider ON
                if (isDragActive) {
                    if (aimActive) {
                        aimActive = false;
                        WriteProcessMemory(hProc, pWriteBase, writeOrig, S, nullptr);
                        WriteProcessMemory(hProc, pRead, readOrig, S, nullptr);
                    }

                    uint8_t headData[8] = {}, lockData[8] = {};
                    ReadProcessMemory(hProc, pChest, chestData, S, nullptr);
                    ReadProcessMemory(hProc, pHead, headData, S, nullptr);
                    ReadProcessMemory(hProc, pWrite, lockData, S, nullptr);

                    bool allZero = true;
                    for (size_t k = 0; k < S; ++k) {
                        if (lockData[k]) { allZero = false; break; }
                    }

                    if (allZero) {
                        int smoothSteps = MemoryHex::dragSmoothness;
                        int writeDelay = MemoryHex::dragWriteDelay;

                        std::this_thread::sleep_for(std::chrono::milliseconds(writeDelay));
                        for (int rep = smoothSteps; rep > 0; --rep) {
                            WriteProcessMemory(hProc, pWrite, headData, S, nullptr);
                            std::this_thread::sleep_for(std::chrono::milliseconds(writeDelay));
                        }
                    }
                }
                else {
                    if (aimActive) {
                        aimActive = false;
                        WriteProcessMemory(hProc, pWriteBase, writeOrig, S, nullptr);
                        WriteProcessMemory(hProc, pRead, readOrig, S, nullptr);
                    }
                }
            }
            else if (MemoryHex::dragmode && !MemoryHex::aimcollider) {
                // DragMode ON + AimCollider OFF
                if (isDragActive) {
                    if (!aimActive) {
                        WriteProcessMemory(hProc, pWriteBase, readOrig, S, nullptr);
                        WriteProcessMemory(hProc, pRead, writeOrig, S, nullptr);
                        aimActive = true;
                    }
                }
                else {
                    if (aimActive) {
                        WriteProcessMemory(hProc, pWriteBase, writeOrig, S, nullptr);
                        WriteProcessMemory(hProc, pRead, readOrig, S, nullptr);
                        aimActive = false;
                    }
                }
            }
            else if (!MemoryHex::dragmode && MemoryHex::aimcollider) {
                // Original: DragMode OFF + AimCollider ON
                if (aimActive) {
                    WriteProcessMemory(hProc, pWriteBase, writeOrig, S, nullptr);
                    WriteProcessMemory(hProc, pRead, readOrig, S, nullptr);
                    aimActive = false;
                }

                if (lmbDown && cursorHidden) {
                    uint8_t headData[8] = {}, lockData[8] = {};
                    ReadProcessMemory(hProc, pChest, chestData, S, nullptr);
                    ReadProcessMemory(hProc, pHead, headData, S, nullptr);
                    ReadProcessMemory(hProc, pWrite, lockData, S, nullptr);

                    bool allZero = true;
                    for (size_t k = 0; k < S; ++k) {
                        if (lockData[k]) { allZero = false; break; }
                    }

                    if (allZero) {
                        int smoothSteps = MemoryHex::dragSmoothness;
                        int writeDelay = MemoryHex::dragWriteDelay;

                        std::this_thread::sleep_for(std::chrono::milliseconds(writeDelay));
                        for (int rep = smoothSteps; rep > 0; --rep) {
                            WriteProcessMemory(hProc, pWrite, headData, S, nullptr);
                            std::this_thread::sleep_for(std::chrono::milliseconds(writeDelay));
                        }
                    }
                }
            }
            else {
                // Original: DragMode OFF + AimCollider OFF
                if (lmbDown && cursorHidden) {
                    if (!aimActive) {
                        WriteProcessMemory(hProc, pWriteBase, readOrig, S, nullptr);
                        WriteProcessMemory(hProc, pRead, writeOrig, S, nullptr);
                        aimActive = true;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                    continue;
                }

                if (aimActive) {
                    WriteProcessMemory(hProc, pWriteBase, writeOrig, S, nullptr);
                    WriteProcessMemory(hProc, pRead, readOrig, S, nullptr);
                    aimActive = false;
                }
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }

    inline void __fastcall WorkerThread2(HANDLE hProc, uint8_t* base,
        const VersionConfig& cfg) {
        uint8_t* pWrite = base - cfg.coll_write;
        uint8_t* pHead = base + cfg.coll_head;
        uint8_t* pChest = base - cfg.coll_chest;
        uint8_t* pRead = base + cfg.readOff;
        uint8_t* pWriteBase = base + cfg.writeOff;
        uint8_t* pBot = base + cfg.coll_bot;
        uint8_t* pDead = base - cfg.coll_dead;
        uint8_t* pSight = base + cfg.coll_sight;
        uint8_t* pSecure1 = base + cfg.coll_secure1;
        uint8_t* pSecure2 = base + cfg.coll_secure2;

        const size_t S = cfg.rwSize;

        uint8_t writeOrig[8] = {}, readOrig[8] = {}, chestData[8] = {};
        uint8_t botData[4] = {};
        ReadProcessMemory(hProc, pWriteBase, writeOrig, S, nullptr);
        ReadProcessMemory(hProc, pRead, readOrig, S, nullptr);
        ReadProcessMemory(hProc, pChest, chestData, S, nullptr);

        WriteProcessMemory(hProc, pWrite, chestData, S, nullptr);

        bool aimActive = false;

        // Drag detection variables
        bool lmbWasDown = false;
        bool dragConfirmed = false;
        long prevRawX = 0;
        long prevRawY = 0;
        float totalMove = 0.0f;
        float upwardMove = 0.0f;
        float netDx = 0.0f;
        const float MIN_TOTAL = 200.0f;
        const float UPWARD_RATIO = 0.80f;
        const float MAX_ANGLE_DEG = 45.0f;

        while (MemoryHex::universaltime) {
            uint8_t sec1[2] = {}, sec2[8] = {};
            ReadProcessMemory(hProc, pSecure1, sec1, 2, nullptr);
            ReadProcessMemory(hProc, pSecure2, sec2, 8, nullptr);

            if (sec1[0] != 0x80 || sec1[1] != 0xBF ||
                sec2[0] != 0x66 || sec2[1] != 0x66 ||
                sec2[2] != 0x66 || sec2[3] != 0x3F ||
                sec2[6] != 0x80 || sec2[7] != 0x3F)
            {
                break;
            }

            uint8_t entityCheck[8] = {};
            SIZE_T bytesRead = 0;
            if (!ReadProcessMemory(hProc, base, entityCheck, 8, &bytesRead) ||
                bytesRead != 8)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                continue;
            }

            bool allFF = true;
            for (int i = 0; i < 4; ++i) {
                if (entityCheck[i] != 0xFF) { allFF = false; break; }
            }
            if (!allFF) return;

            uint8_t deadFlag = 0;
            ReadProcessMemory(hProc, pDead, &deadFlag, 1, nullptr);
            if (deadFlag == 1) {
                if (aimActive) {
                    WriteProcessMemory(hProc, pWriteBase, writeOrig, S, nullptr);
                    WriteProcessMemory(hProc, pRead, readOrig, S, nullptr);
                    aimActive = false;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }

            if (MemoryHex::pauseaimbot) {
                if (aimActive) {
                    WriteProcessMemory(hProc, pWriteBase, writeOrig, S, nullptr);
                    WriteProcessMemory(hProc, pRead, readOrig, S, nullptr);
                    aimActive = false;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }

            if (MemoryHex::igbot) {
                ReadProcessMemory(hProc, pBot, botData, 4, nullptr);
                if (!botData[0] && !botData[1] && !botData[2] && !botData[3]) {
                    if (aimActive) {
                        WriteProcessMemory(hProc, pWriteBase, writeOrig, S, nullptr);
                        WriteProcessMemory(hProc, pRead, readOrig, S, nullptr);
                        aimActive = false;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                    continue;
                }
            }

            uint8_t sightFlag = 0;
            ReadProcessMemory(hProc, pSight, &sightFlag, 1, nullptr);

            CURSORINFO ci{};
            ci.cbSize = sizeof(ci);
            GetCursorInfo(&ci);
            bool cursorHidden = (ci.flags == 0);
            bool lmbDown = GetAsyncKeyState(VK_LBUTTON) < 0;

            // DRAG DETECTION LOGIC
            if (MemoryHex::dragmode) {
                if (lmbDown) {
                    if (!lmbWasDown) {
                        lmbWasDown = true;
                        dragConfirmed = false;
                        totalMove = 0.0f;
                        upwardMove = 0.0f;
                        netDx = 0.0f;
                        prevRawX = MemoryHex::rawAccumX.load(std::memory_order_relaxed);
                        prevRawY = MemoryHex::rawAccumY.load(std::memory_order_relaxed);
                    }
                    if (!dragConfirmed) {
                        long curX = MemoryHex::rawAccumX.load(std::memory_order_relaxed);
                        long curY = MemoryHex::rawAccumY.load(std::memory_order_relaxed);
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

            bool isDragActive = MemoryHex::dragmode && dragConfirmed && cursorHidden && (sightFlag == 1);

            // MAIN AIM LOGIC WITH DRAG MODE SUPPORT
            if (MemoryHex::dragmode && MemoryHex::aimcollider) {
                // DragMode ON + AimCollider ON
                if (isDragActive) {
                    if (aimActive) {
                        aimActive = false;
                        WriteProcessMemory(hProc, pWriteBase, writeOrig, S, nullptr);
                        WriteProcessMemory(hProc, pRead, readOrig, S, nullptr);
                    }

                    uint8_t headData[8] = {}, lockData[8] = {};
                    ReadProcessMemory(hProc, pChest, chestData, S, nullptr);
                    ReadProcessMemory(hProc, pHead, headData, S, nullptr);
                    ReadProcessMemory(hProc, pWrite, lockData, S, nullptr);

                    bool allZero = true;
                    for (size_t k = 0; k < S; ++k) {
                        if (lockData[k]) { allZero = false; break; }
                    }

                    if (allZero) {
                        // MODIFIED: Use configurable smoothness and delay
                        int smoothSteps = MemoryHex::dragSmoothness;
                        int writeDelay = MemoryHex::dragWriteDelay;

                        std::this_thread::sleep_for(std::chrono::milliseconds(writeDelay));
                        for (int rep = smoothSteps; rep > 0; --rep) {
                            WriteProcessMemory(hProc, pWrite, headData, S, nullptr);
                            std::this_thread::sleep_for(std::chrono::milliseconds(writeDelay));
                        }
                    }
                }
                else {
                    if (aimActive) {
                        aimActive = false;
                        WriteProcessMemory(hProc, pWriteBase, writeOrig, S, nullptr);
                        WriteProcessMemory(hProc, pRead, readOrig, S, nullptr);
                    }
                }
            }
            else if (MemoryHex::dragmode && !MemoryHex::aimcollider) {
                // DragMode ON + AimCollider OFF
                if (isDragActive) {
                    if (!aimActive) {
                        WriteProcessMemory(hProc, pWriteBase, readOrig, S, nullptr);
                        WriteProcessMemory(hProc, pRead, writeOrig, S, nullptr);
                        aimActive = true;
                    }
                }
                else {
                    if (aimActive) {
                        WriteProcessMemory(hProc, pWriteBase, writeOrig, S, nullptr);
                        WriteProcessMemory(hProc, pRead, readOrig, S, nullptr);
                        aimActive = false;
                    }
                }
            }
            else if (!MemoryHex::dragmode && MemoryHex::aimcollider) {
                // Original: DragMode OFF + AimCollider ON
                if (aimActive) {
                    WriteProcessMemory(hProc, pWriteBase, writeOrig, S, nullptr);
                    WriteProcessMemory(hProc, pRead, readOrig, S, nullptr);
                    aimActive = false;
                }

                if (sightFlag == 1 && lmbDown && cursorHidden) {
                    uint8_t headData[8] = {}, lockData[8] = {};
                    ReadProcessMemory(hProc, pChest, chestData, S, nullptr);
                    ReadProcessMemory(hProc, pHead, headData, S, nullptr);
                    ReadProcessMemory(hProc, pWrite, lockData, S, nullptr);

                    bool allZero = true;
                    for (size_t k = 0; k < S; ++k) {
                        if (lockData[k]) { allZero = false; break; }
                    }

                    if (allZero) {
                        // MODIFIED: Use configurable smoothness and delay for original mode too
                        int smoothSteps = MemoryHex::dragSmoothness;
                        int writeDelay = MemoryHex::dragWriteDelay;

                        std::this_thread::sleep_for(std::chrono::milliseconds(writeDelay));
                        for (int rep = smoothSteps; rep > 0; --rep) {
                            WriteProcessMemory(hProc, pWrite, headData, S, nullptr);
                            std::this_thread::sleep_for(std::chrono::milliseconds(writeDelay));
                        }
                    }
                }
            }
            else {
                // Original: DragMode OFF + AimCollider OFF
                if (sightFlag == 1 && lmbDown && cursorHidden) {
                    if (!aimActive) {
                        WriteProcessMemory(hProc, pWriteBase, readOrig, S, nullptr);
                        WriteProcessMemory(hProc, pRead, writeOrig, S, nullptr);
                        aimActive = true;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                    continue;
                }

                if (aimActive) {
                    WriteProcessMemory(hProc, pWriteBase, writeOrig, S, nullptr);
                    WriteProcessMemory(hProc, pRead, readOrig, S, nullptr);
                    aimActive = false;
                }
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }

    inline void ActivateVersion(const VersionConfig& cfg) {
        // Notification: Starting version activation
        notificationSystem.AddNotification("Status", "Activating Aimbot...", IM_COL32(255, 200, 50, 255)); // Yellow/Amber

        StartRawInputThread();

        const char* emu = GetEmulatorRunning();
        if (!emu || strlen(emu) == 0) {
            notificationSystem.AddNotification("Error", "No Emulator Detected", IM_COL32(255, 50, 50, 255)); // Red
            return;
        }

        DWORD pid = GetPid(emu);
        if (!pid) {
            char notificationMsg[256];
            snprintf(notificationMsg, sizeof(notificationMsg), "Emulator '%s' Not Found", emu);
            notificationSystem.AddNotification("Error", notificationMsg, IM_COL32(255, 50, 50, 255)); // Red
            return;
        }

        m_Pid = pid;
        m_hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
        if (!m_hProcess) {
            notificationSystem.AddNotification("Error", "Failed to Open Process", IM_COL32(255, 50, 50, 255)); // Red
            return;
        }

        if (!AttackProcess(emu)) {
            notificationSystem.AddNotification("Error", "Failed to Attack Process", IM_COL32(255, 50, 50, 255)); // Red
            return;
        }

        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        uintptr_t lo = (uintptr_t)si.lpMinimumApplicationAddress;
        uintptr_t hi = (uintptr_t)si.lpMaximumApplicationAddress;

        auto& aob = cfg.use64Pattern ? GetAoB64() : GetAoB32();
        m_AoB_Results.clear();

        // Notification: Scanning for pattern
        char scanMsg[256];
        snprintf(scanMsg, sizeof(scanMsg), "Scanning for %s-bit pattern...", cfg.use64Pattern ? "64" : "32");
        notificationSystem.AddNotification("Status", scanMsg, IM_COL32(255, 200, 50, 255)); // Yellow/Amber

        if (fastinject)
            FindVector2(lo, hi, aob.data(), aob.size(), m_AoB_Results);
        else if (smoothinject)
            FindVector(lo, hi, aob.data(), aob.size(), m_AoB_Results);

        if (m_AoB_Results.empty()) {
            notificationSystem.AddNotification("Error", "Pattern Not Found - Version Activation Failed", IM_COL32(255, 50, 50, 255)); // Red
            return;
        }

        universaltime = true;

        // Notification: Success with address count
        char successMsg[256];
        snprintf(successMsg, sizeof(successMsg), "Aimbot Applied - Found %zu addresses", m_AoB_Results.size());
        notificationSystem.AddNotification("Success", successMsg, IM_COL32(50, 255, 50, 255)); // Green

        for (uintptr_t addr : m_AoB_Results) {
            std::thread([=, &cfg]() {
                WorkerThread2(m_hProcess, reinterpret_cast<uint8_t*>(addr), cfg);
                }).detach();
        }
    }

    inline void Activate_Free_fire_V7a() { ActivateVersion(CFG_V7A); }
    inline void Activate_Free_fire_V8a() { ActivateVersion(CFG_V8A); }
    inline void Activate_Free_fire_Max_V7a() { ActivateVersion(CFG_MAX_V7A); }
    inline void Activate_Free_fire_Max_V8a() { ActivateVersion(CFG_MAX_V8A); }
    inline void Activate_Free_fire_Max_x86() { ActivateVersion(CFG_MAX_X86); }

}

#ifdef __cplusplus
extern "C" {
#endif

    inline void Load_Aimbot(const std::string& version) {
        MemoryHex::universaltime = false;
        std::this_thread::sleep_for(std::chrono::seconds(1));

        void(*activator)() = nullptr;

        if (version == "ffv7a")  activator = MemoryHex::Activate_Free_fire_V7a;
        else if (version == "ffv8a")  activator = MemoryHex::Activate_Free_fire_V8a;
        else if (version == "ffmv7a") activator = MemoryHex::Activate_Free_fire_Max_V7a;
        else if (version == "ffmv8a") activator = MemoryHex::Activate_Free_fire_Max_V8a;
        else if (version == "ffmx86") activator = MemoryHex::Activate_Free_fire_Max_x86;
        else                          activator = MemoryHex::Activate_Free_fire_V7a;

        std::thread(activator).detach();
    }

    inline void Smarty_AIMBOT() {
        MemoryHex::universaltime = false;
        std::this_thread::sleep_for(std::chrono::milliseconds(500));

        MemoryHex::StartRawInputThread();
        std::thread t([]() { MemoryHex::Activate_Free_fire_V7a(); });
        t.detach();
    }

    inline void Smarty_AIMBOT64() {
        MemoryHex::universaltime = false;
        std::this_thread::sleep_for(std::chrono::milliseconds(500));

        MemoryHex::StartRawInputThread();
        std::thread t([]() { MemoryHex::Activate_Free_fire_V8a(); });
        t.detach();
    }

    inline void Smarty_AIMBOT_VERSION(const std::string& version) {
        MemoryHex::universaltime = false;
        std::this_thread::sleep_for(std::chrono::milliseconds(500));

        MemoryHex::StartRawInputThread();

        void(*activator)() = nullptr;
        if (version == "ffv7a")  activator = MemoryHex::Activate_Free_fire_V7a;
        else if (version == "ffv8a")  activator = MemoryHex::Activate_Free_fire_V8a;
        else if (version == "ffmv7a") activator = MemoryHex::Activate_Free_fire_Max_V7a;
        else if (version == "ffmv8a") activator = MemoryHex::Activate_Free_fire_Max_V8a;
        else if (version == "ffmx86") activator = MemoryHex::Activate_Free_fire_Max_x86;
        else activator = MemoryHex::Activate_Free_fire_V7a;

        std::thread t(activator);
        t.detach();
    }

    // ADDED: Drag mode configuration functions
    inline void Smarty_SetDragSmoothness(int steps) {
        if (steps < 1) steps = 1;
        if (steps > 20) steps = 20;
        MemoryHex::dragSmoothness = steps;
        printf("[Smarty] [~] Drag Smoothness set to: %d steps\n", steps);
    }

    inline void Smarty_SetDragWriteDelay(int delayMs) {
        if (delayMs < 10) delayMs = 10;
        if (delayMs > 500) delayMs = 500;
        MemoryHex::dragWriteDelay = delayMs;
        printf("[Smarty] [~] Drag Write Delay set to: %d ms\n", delayMs);
    }

    inline void Smarty_Enable_Drag_Mode() {
        printf("[Smarty] [+] Feature enabled: Drag Mode\n");
        MemoryHex::dragmode = true;
        Sleep(500);
    }

    inline void Smarty_Disable_Drag_Mode() {
        printf("[Smarty] [-] Feature disabled: Drag Mode\n");
        MemoryHex::dragmode = false;
    }

    inline void Smarty_Stop_Aimbot() {
        printf("[Smarty] [*] Stopping Aimbot...\n");
        MemoryHex::universaltime = false;
        Sleep(500);
    }

    inline void Smarty_Enable_Ignore_Bot() {
        printf("[Smarty] [+] Feature enabled: Ignore Bots\n");
        MemoryHex::igbot = true;
        Sleep(500);
    }

    inline void Smarty_Disable_Ignore_Bot() {
        printf("[Smarty] [-] Feature disabled: Ignore Bots\n");
        MemoryHex::igbot = false;
    }

    inline void Smarty_Pause_Aimbot() {
        printf("[Smarty] [*] Aimbot Paused\n");
        MemoryHex::pauseaimbot = true;
        Sleep(500);
    }

    inline void Smarty_Resume_Aimbot() {
        printf("[Smarty] [*] Aimbot Resumed\n");
        MemoryHex::pauseaimbot = false;
    }

    inline void Smarty_Enable_aim_Collieder() {
        printf("[Smarty] [+] Feature enabled: Aim Collider\n");
        MemoryHex::aimcollider = true;
        Sleep(500);
    }

    inline void Smarty_Disable_aim_Collieder() {
        printf("[Smarty] [-] Feature disabled: Aim Collider\n");
        MemoryHex::aimcollider = false;
    }

    inline void Smarty_CHANGE_SPEED() {
        if (MemoryHex::smoothinject) {
            MemoryHex::fastinject = true;
            MemoryHex::smoothinject = false;
            printf("[Smarty] [~] Scan Mode: FAST (Parallel)\n");
        }
        else {
            MemoryHex::fastinject = false;
            MemoryHex::smoothinject = true;
            printf("[Smarty] [~] Scan Mode: SMOOTH (Serial)\n");
        }
    }

#ifdef __cplusplus
}
#endif

struct MemoryModification {
    std::vector<unsigned char> searchPattern;
    std::vector<unsigned char> replacePattern;
    std::vector<std::pair<uintptr_t, std::vector<unsigned char>>> originalBytes;
};

inline std::unordered_map<std::string, MemoryModification> g_Modifications;
inline std::mutex g_ModificationsMutex;

inline void SearchAndReplace(const std::string& name,
    const std::vector<unsigned char>& search,
    const std::vector<unsigned char>& replace)
{
    if (!MemoryHex::m_hProcess) {
        const char* emu = MemoryHex::GetEmulatorRunning();
        if (emu) {
            MemoryHex::AttackProcess(emu);
        }
    }
    if (!MemoryHex::m_hProcess) return;

    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    uintptr_t lo = (uintptr_t)si.lpMinimumApplicationAddress;
    uintptr_t hi = (uintptr_t)si.lpMaximumApplicationAddress;

    std::vector<uintptr_t> hits;
    auto regions = MemoryHex::CollectRegions(MemoryHex::m_hProcess, lo, hi);
    std::mutex mtx;
    std::vector<std::future<void>> futures;

    for (auto& r : regions) {
        futures.push_back(std::async(std::launch::async, [&, r]() {
            auto* buf = new(std::nothrow) uint8_t[r.RegionSize];
            if (!buf) return;
            SIZE_T br = 0;
            ZwReadVirtualMemory(MemoryHex::m_hProcess, (PVOID)r.BaseAddress, buf, r.RegionSize, &br);
            if ((size_t)br > 0) {
                size_t off = 0;
                for (int pos = MemoryHex::Memfind(buf + off, br - off - search.size(), search.data(), search.size());
                    pos != -1;
                    pos = MemoryHex::Memfind(buf + off, br - off - search.size(), search.data(), search.size()))
                {
                    off += pos;
                    uintptr_t hit = r.BaseAddress + off;
                    {
                        std::lock_guard<std::mutex> lk(mtx);
                        hits.push_back(hit);
                    }
                    off += search.size();
                }
            }
            delete[] buf;
            }));
    }
    for (auto& f : futures) f.get();

    if (hits.empty()) return;

    MemoryModification mod;
    mod.searchPattern = search;
    mod.replacePattern = replace;

    for (uintptr_t addr : hits) {
        std::vector<unsigned char> orig(replace.size());
        SIZE_T bytesRead = 0;
        if (ReadProcessMemory(MemoryHex::m_hProcess, (LPCVOID)addr, orig.data(), orig.size(), &bytesRead) && bytesRead == orig.size()) {
            mod.originalBytes.push_back({ addr, orig });
            WriteProcessMemory(MemoryHex::m_hProcess, (LPVOID)addr, replace.data(), replace.size(), nullptr);
        }
    }

    {
        std::lock_guard<std::mutex> lk(g_ModificationsMutex);
        g_Modifications[name] = std::move(mod);
    }
}


inline void sniperScope(const std::string& name,
    const std::vector<unsigned char>& search,
    const std::vector<unsigned char>& replace)
{
    // Scanning notification
    char scanMsg[256];
    snprintf(scanMsg, sizeof(scanMsg), "Scanning for pattern in '%s'...", name.c_str());
    notificationSystem.AddNotification("SniperScope", scanMsg, IM_COL32(100, 200, 255, 255));

    if (!MemoryHex::m_hProcess) {
        const char* emu = MemoryHex::GetEmulatorRunning();
        if (emu) {
            MemoryHex::AttackProcess(emu);
        }
        else {
            notificationSystem.AddNotification("SniperScope Failed", "No emulator process found", IM_COL32(255, 50, 50, 255));
            return;
        }
    }
    if (!MemoryHex::m_hProcess) {
        notificationSystem.AddNotification("SniperScope Failed", "Failed to open process", IM_COL32(255, 50, 50, 255));
        return;
    }

    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    uintptr_t lo = (uintptr_t)si.lpMinimumApplicationAddress;
    uintptr_t hi = (uintptr_t)si.lpMaximumApplicationAddress;

    std::vector<uintptr_t> hits;
    auto regions = MemoryHex::CollectRegions(MemoryHex::m_hProcess, lo, hi);

    if (regions.empty()) {
        notificationSystem.AddNotification("SniperScope Failed", "No memory regions found", IM_COL32(255, 50, 50, 255));
        return;
    }

    std::mutex mtx;
    std::vector<std::future<void>> futures;

    for (auto& r : regions) {
        futures.push_back(std::async(std::launch::async, [&, r]() {
            auto* buf = new(std::nothrow) uint8_t[r.RegionSize];
            if (!buf) return;
            SIZE_T br = 0;
            ZwReadVirtualMemory(MemoryHex::m_hProcess, (PVOID)r.BaseAddress, buf, r.RegionSize, &br);
            if ((size_t)br > 0) {
                size_t off = 0;
                for (int pos = MemoryHex::Memfind(buf + off, br - off - search.size(), search.data(), search.size());
                    pos != -1;
                    pos = MemoryHex::Memfind(buf + off, br - off - search.size(), search.data(), search.size()))
                {
                    off += pos;
                    uintptr_t hit = r.BaseAddress + off;
                    {
                        std::lock_guard<std::mutex> lk(mtx);
                        hits.push_back(hit);
                    }
                    off += search.size();
                }
            }
            delete[] buf;
            }));
    }
    for (auto& f : futures) f.get();

    if (hits.empty()) {
        char noMatchMsg[256];
        snprintf(noMatchMsg, sizeof(noMatchMsg), "No matches found for '%s'", name.c_str());
        notificationSystem.AddNotification("SniperScope Failed", noMatchMsg, IM_COL32(255, 50, 50, 255));
        return;
    }

    // Found matches notification
    char foundMsg[256];
    snprintf(foundMsg, sizeof(foundMsg), "Found %zu matches for '%s', applying...", hits.size(), name.c_str());
    notificationSystem.AddNotification("SniperScope", foundMsg, IM_COL32(100, 200, 255, 255));

    MemoryModification mod;
    mod.searchPattern = search;
    mod.replacePattern = replace;

    int successCount = 0;
    for (uintptr_t addr : hits) {
        std::vector<unsigned char> orig(replace.size());
        SIZE_T bytesRead = 0;
        if (ReadProcessMemory(MemoryHex::m_hProcess, (LPCVOID)addr, orig.data(), orig.size(), &bytesRead) && bytesRead == orig.size()) {
            mod.originalBytes.push_back({ addr, orig });
            if (WriteProcessMemory(MemoryHex::m_hProcess, (LPVOID)addr, replace.data(), replace.size(), nullptr)) {
                successCount++;
            }
        }
    }

    if (successCount > 0) {
        {
            std::lock_guard<std::mutex> lk(g_ModificationsMutex);
            g_Modifications[name] = std::move(mod);
        }

        char successMsg[256];
        snprintf(successMsg, sizeof(successMsg), "Applied %d modifications for '%s'", successCount, name.c_str());
        notificationSystem.AddNotification("SniperScope Applied", successMsg, IM_COL32(50, 255, 50, 255));
    }
    else {
        char failMsg[256];
        snprintf(failMsg, sizeof(failMsg), "Failed to apply modifications for '%s'", name.c_str());
        notificationSystem.AddNotification("SniperScope Failed", failMsg, IM_COL32(255, 50, 50, 255));
    }
}

inline void RestoreModification(const std::string& name) {
    if (!MemoryHex::m_hProcess) return;

    std::lock_guard<std::mutex> lk(g_ModificationsMutex);
    auto it = g_Modifications.find(name);
    if (it != g_Modifications.end()) {
        for (const auto& pair : it->second.originalBytes) {
            WriteProcessMemory(MemoryHex::m_hProcess, (LPVOID)pair.first, pair.second.data(), pair.second.size(), nullptr);
        }
    }
}

inline void ReapplyModification(const std::string& name) {
    if (!MemoryHex::m_hProcess) return;

    std::lock_guard<std::mutex> lk(g_ModificationsMutex);
    auto it = g_Modifications.find(name);
    if (it != g_Modifications.end()) {
        for (const auto& pair : it->second.originalBytes) {
            WriteProcessMemory(MemoryHex::m_hProcess, (LPVOID)pair.first, it->second.replacePattern.data(), it->second.replacePattern.size(), nullptr);
        }
    }
}