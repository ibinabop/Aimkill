#include "scope.h"
#include <vector>
#include <tlhelp32.h>
#include <thread>
#include <iostream>
extern std::string MemoryLogs;

namespace Engine
{

    HANDLE hProc = nullptr;
    DWORD_PTR cachedAddr = 0;
    bool isSearching = false;
    bool Enabled = false;

    bool scanFailed = false;
    bool appliedOnce = false;

    static bool Attach() {
        DWORD pid = 0;
        HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        PROCESSENTRY32W pe = { sizeof(pe) };

        if (Process32FirstW(hSnap, &pe)) {
            do {
                if (_wcsicmp(pe.szExeFile, L"HD-Player.exe") == 0) {
                    pid = pe.th32ProcessID;
                    break;
                }
            } while (Process32NextW(hSnap, &pe));
        }
        CloseHandle(hSnap);

        if (pid) {
            hProc = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
            MemoryLogs = "[+] Attached to process\n";
        }
        else {
            MemoryLogs = "[-] Process not found\n";
        }

        return hProc != nullptr;
    }

    static void Scan() {
        if (cachedAddr != 0 || isSearching || !hProc) return;

        isSearching = true;
        scanFailed = false;

        MemoryLogs = "[*] Scanning started...\n";

        std::vector<BYTE> p = { 0x03, 0x00, 0x01, 0x00, 0x00, 0x00, 0x9A, 0x99, 0x99, 0x3E, 0xFF, 0xFF, 0xFF, 0xFF, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x60, 0x40, 0xCD, 0xCC, 0x8C, 0x3F, 0x8F, 0xC2, 0xF5, 0x3C, 0xCD, 0xCC, 0xCC, 0x3D, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, 0x33, 0x33, 0x13, 0x40, 0x00, 0x00, 0xB0, 0x3F, 0x00, 0x00, 0x80, 0x3F, 0x01 };


        SYSTEM_INFO si;
        GetSystemInfo(&si);

        MEMORY_BASIC_INFORMATION mbi;
        DWORD_PTR start = (DWORD_PTR)si.lpMinimumApplicationAddress;

        while (start < (DWORD_PTR)si.lpMaximumApplicationAddress &&
            VirtualQueryEx(hProc, (LPCVOID)start, &mbi, sizeof(mbi))) {

            if (mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE &&
                (mbi.Protect & PAGE_READWRITE)) {

                std::vector<BYTE> buffer(mbi.RegionSize);

                if (ReadProcessMemory(hProc, mbi.BaseAddress, buffer.data(), mbi.RegionSize, nullptr)) {

                    for (size_t i = 0; i < buffer.size() - p.size(); i++) {
                        if (memcmp(buffer.data() + i, p.data(), p.size()) == 0) {

                            cachedAddr = (DWORD_PTR)mbi.BaseAddress + i;

                            MemoryLogs = "[+] Pattern FOUND at: 0x" + std::to_string(cachedAddr) + "\n";

                            Beep(800, 200);

                            isSearching = false;
                            return;
                        }
                    }
                }
            }

            start += mbi.RegionSize;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        // ❌ NOT FOUND
        MemoryLogs = "[-] Pattern NOT found!\n";

        scanFailed = true;
        isSearching = false;
    }


    static bool SafeWrite(HANDLE hProc, uintptr_t address, BYTE* data, SIZE_T size)
    {
        DWORD oldProtect;

        if (!VirtualProtectEx(hProc, (LPVOID)address, size, PAGE_EXECUTE_READWRITE, &oldProtect))
            return false;

        SIZE_T written = 0;
        bool result = WriteProcessMemory(hProc, (LPVOID)address, data, size, &written);

        VirtualProtectEx(hProc, (LPVOID)address, size, oldProtect, &oldProtect);

        // 🔥 Improve stability on Win11
        FlushInstructionCache(hProc, (LPCVOID)address, size);

        return result && (written == size);
    }

    static void SniperWorker() {
        bool isDown = false;

        while (true) {
            if (Enabled) {

                if (!hProc) Attach();

                if (hProc && cachedAddr == 0 && !scanFailed)
                    Scan();

                if (scanFailed) {
                    MemoryLogs = "[!] Scan failed. Waiting before retry...\n";
                    std::this_thread::sleep_for(std::chrono::seconds(2));
                    scanFailed = false; // retry again later
                }

                if (cachedAddr != 0) {

                    if (!appliedOnce) {
                        MemoryLogs = "[+] Ready (Address locked)\n";
                        appliedOnce = true;
                    }

                    bool isPressed =
                        (GetAsyncKeyState(VK_LBUTTON) & 0x8000) ||
                        (GetAsyncKeyState(VK_XBUTTON1) & 0x8000) ||
                        (GetAsyncKeyState(VK_XBUTTON2) & 0x8000);

                    if (isPressed) {
                        if (!isDown) {
                            isDown = true;

                            BYTE on = 0xFF, off = 0x00;

                            WriteProcessMemory(hProc, (LPVOID)(cachedAddr + 40), &on, 1, nullptr);
                            WriteProcessMemory(hProc, (LPVOID)(cachedAddr + 41), &on, 1, nullptr);

                            MemoryLogs = "[+] Applied\n";

                            std::this_thread::sleep_for(std::chrono::milliseconds(45));

                            WriteProcessMemory(hProc, (LPVOID)(cachedAddr + 40), &off, 1, nullptr);
                            WriteProcessMemory(hProc, (LPVOID)(cachedAddr + 41), &off, 1, nullptr);
                        }
                    }
                    else {
                        isDown = false;
                    }
                }
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }

    void Init() {
        std::thread(SniperWorker).detach();
    }
}