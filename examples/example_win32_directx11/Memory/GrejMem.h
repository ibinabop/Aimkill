// Forward declarations and macros needed before
#ifndef NOMINMAX
#define NOMINMAX 1
#endif
#include <windows.h>
#include <winternl.h>

extern std::string MemoryLogs;

// Undefine Windows macros before including STL headers
#undef min
#undef max

#include <cstddef>
#include <limits>
#include <cctype>
#include <cstdlib>
#include <algorithm>
#include <string>
#include <cstring>
#include <iostream>
#include <chrono>
#include <unordered_map>
#include <vector>
#include <sstream>

extern "C" void* getProcessHandlebyProcessName(const wchar_t* processName);
extern "C" void freeHandle(void* h);
extern "C" size_t findReplaceArrayOfBytes(void* processHandle,
    const char* findPatternHex,
    bool isHexString,
    int fastScanFlags,
    const char* fastScanValue,
    int fastScanValueLen,
    const char* replacePatternHex,
    bool doReplace);
extern size_t findReplaceArrayOfBytesEx(
    void* processHandle,
    const char* findPatternHex,
    bool isHexString,
    int fastScanFlags,
    const char* fastScanValue,
    unsigned long long startAddr,
    unsigned long long stopAddr,
    bool filterWritable,
    bool filterExecutable,
    bool includeCopyOnWrite,
    const char* replacePatternHex,
    bool doReplace);


class GrejfeatureMem
{
public:
    // Passthrough decryptor (kept trivial so existing literals still work)
    static const char* x(const char* s)
    {
        return s;
    }

    // Convenience wrappers to existing global functions
    static void* getHandle(const wchar_t* processName) { return ::getProcessHandlebyProcessName(processName); }
    static void freeHandle(void* h) { ::freeHandle(h); }
    static size_t findReplaceAOB(void* ph, const char* findPat, bool isHex, int flags, const char* fastVal, int fastLen, const char* replPat, bool doRepl)
    {
        return ::findReplaceArrayOfBytes(ph, findPat, isHex, flags, fastVal, fastLen, replPat, doRepl);
    }
    static size_t findReplaceAOBEx(void* ph, const char* findPat, bool isHex, int flags, const char* fastVal,
        unsigned long long startAddr, unsigned long long stopAddr, bool w, bool xec, bool cow, const char* replPat, bool doRepl)
    {
        return ::findReplaceArrayOfBytesEx(ph, findPat, isHex, flags, fastVal, startAddr, stopAddr, w, xec, cow, replPat, doRepl);
    }

    // System info and thread priority utilities
    static SYSTEM_INFO& getSystemInfo()
    {
        static SYSTEM_INFO si;
        static bool initialized = false;
        if (!initialized) {
            GetSystemInfo(&si);
            initialized = true;
        }
        return si;
    }

    static void setHighestThreadPriority()
    {
        // Elevate process and thread scheduling to maximize CPU time for scanning/replacing
        HANDLE processHandle = GetCurrentProcess();
        SetPriorityClass(processHandle, HIGH_PRIORITY_CLASS);

        HANDLE threadHandle = GetCurrentThread();
        SetThreadPriority(threadHandle, THREAD_PRIORITY_TIME_CRITICAL);

        // Ensure the scanning thread can run on all available CPUs
        DWORD_PTR processMask = 0, systemMask = 0;
        if (GetProcessAffinityMask(processHandle, &processMask, &systemMask) && processMask)
        {
            SetThreadAffinityMask(threadHandle, processMask);
        }
    }


    static DWORD_PTR getStartAddress() { return 0x00000000; }
    static DWORD_PTR getEndAddress() { return 0x00001feeeeeeeeee; }
};


// Internal flag constants
static const int FS_LastDigits = 1 << 0;
static const int FS_Alignment = 1 << 1;
static const int FS_UltraFast = 1 << 2;

// Public aliases so existing calls compile
#ifndef LastDigitsFlag
#define LastDigitsFlag FS_LastDigits
#endif
#ifndef AlignmentFlag
#define AlignmentFlag FS_Alignment
#endif
#ifndef UltraFast
#define UltraFast FS_UltraFast
#endif
#ifndef LastDigits
#define LastDigits FS_LastDigits
#endif

extern "C" void* getProcessHandlebyProcessName(const wchar_t* processName);
extern "C" void freeHandle(void* h);
extern "C" size_t findReplaceArrayOfBytes(void* processHandle,
    const char* findPatternHex,
    bool /*isHexString*/,
    int fastScanFlags,
    const char* fastScanValue,
    int /*fastScanValueLen*/,
    const char* replacePatternHex,
    bool doReplace);

// -----------------------------
// Memory scan helpers (Cheat Engine-like Fast Scan)
// -----------------------------

#include <TlHelp32.h>
#include <sstream>
#include "../imgui_settings.h"

// xorstr_ removed

enum FastScanFlags
{
    FastScanNone = 0,
    FastScan_LastDigits = FS_LastDigits,
    FastScan_Alignment = FS_Alignment,
    FastScan_UltraFast = FS_UltraFast
};

static bool isReadableProtect(DWORD protect)
{
    if (protect & (PAGE_GUARD | PAGE_NOACCESS)) return false;
    switch (protect & 0xFF)
    {
    case PAGE_READONLY:
    case PAGE_READWRITE:
    case PAGE_WRITECOPY:
    case PAGE_EXECUTE_READ:
    case PAGE_EXECUTE_READWRITE:
    case PAGE_EXECUTE_WRITECOPY:
        return true;
    default:
        return false;
    }
}

// Detect executable pages (.text/code) to avoid writing there
static inline bool isExecutablePage(HANDLE process, uintptr_t address)
{
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQueryEx(process, (LPCVOID)address, &mbi, sizeof(mbi)) != sizeof(mbi))
        return false;
    DWORD prot = (mbi.Protect & 0xFF);
    return (prot == PAGE_EXECUTE || prot == PAGE_EXECUTE_READ ||
        prot == PAGE_EXECUTE_READWRITE || prot == PAGE_EXECUTE_WRITECOPY);
}

static std::vector<int> parseAobPattern(const char* pattern)
{
    std::vector<int> bytes;
    std::istringstream iss(pattern);
    std::string token;
    bytes.reserve(64);
    while (iss >> token)
    {
        if (token == "??" || token == "**")
        {
            bytes.push_back(-1);
            continue;
        }
        // Support single '?' nibbles like "A?"
        if (token.size() == 2 && (token[0] == '?' || token[1] == '?'))
        {
            bytes.push_back(-1);
            continue;
        }
        int value = 0;
        std::istringstream hs(token);
        hs >> std::hex >> value;
        bytes.push_back(value & 0xFF);
    }
    return bytes;
}

static bool aobMatchAt(const uint8_t* data, size_t dataLen, size_t pos, const std::vector<int>& pattern)
{
    if (pos + pattern.size() > dataLen) return false;
    for (size_t i = 0; i < pattern.size(); ++i)
    {
        int b = pattern[i];
        if (b != -1 && data[pos + i] != (uint8_t)b) return false;
    }
    return true;
}

static bool writeProcessBytesSafely(HANDLE process, uintptr_t address, const uint8_t* data, SIZE_T size)
{
    typedef NTSTATUS(NTAPI* NtWriteVirtualMemory_t)(HANDLE ProcessHandle, PVOID BaseAddress, CONST VOID* Buffer, SIZE_T BufferSize, PSIZE_T NumberOfBytesWritten);
    static NtWriteVirtualMemory_t pNtWriteVirtualMemory = []() -> NtWriteVirtualMemory_t {
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        if (!ntdll) ntdll = LoadLibraryW(L"ntdll.dll");
        return ntdll ? (NtWriteVirtualMemory_t)GetProcAddress(ntdll, "NtWriteVirtualMemory") : nullptr;
        }();
    // OPTIMIZED: Single VirtualQueryEx call instead of multiple
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQueryEx(process, (LPCVOID)address, &mbi, sizeof(mbi)) != sizeof(mbi))
        return false;

    // Enhanced protection: prevent writing into executable regions and DLL code modification
    DWORD prot = mbi.Protect & 0xFF;
    if (mbi.Type == MEM_IMAGE)
        return false;

    // Fast path: Try NtWriteVirtualMemory first
    SIZE_T written = 0; NTSTATUS st = -1;
    if (pNtWriteVirtualMemory)
        st = pNtWriteVirtualMemory(process, (PVOID)address, (CONST VOID*)data, size, &written);
    if (st == 0 && written == size)
    {
        // Flush only if the page is executable (avoid expensive flush otherwise)
        if (prot == PAGE_EXECUTE || prot == PAGE_EXECUTE_READ || prot == PAGE_EXECUTE_READWRITE || prot == PAGE_EXECUTE_WRITECOPY)
        {
            FlushInstructionCache(process, (LPCVOID)address, size);
        }
        return true;
    }

    // Slow path: temporarily set RWX if needed
    DWORD oldProtect = 0;
    DWORD desired = PAGE_EXECUTE_READWRITE;
    if (!VirtualProtectEx(process, (LPVOID)address, size, desired, &oldProtect))
        return false;

    written = 0; st = -1;
    if (pNtWriteVirtualMemory)
        st = pNtWriteVirtualMemory(process, (PVOID)address, (CONST VOID*)data, size, &written);
    BOOL ok = (st == 0 && written == size);
    DWORD tmp;
    VirtualProtectEx(process, (LPVOID)address, size, oldProtect, &tmp);

    if (ok && written == size)
    {
        DWORD oldProt = oldProtect & 0xFF;
        if (oldProt == PAGE_EXECUTE || oldProt == PAGE_EXECUTE_READ || oldProt == PAGE_EXECUTE_READWRITE || oldProt == PAGE_EXECUTE_WRITECOPY)
        {
            FlushInstructionCache(process, (LPCVOID)address, size);
        }
        return true;
    }
    return false;
}

static uint64_t parseHexDigits(const char* s)
{
    uint64_t v = 0;
    std::string str(s ? s : "");
    // Trim spaces
    str.erase(std::remove_if(str.begin(), str.end(), ::isspace), str.end());
    std::istringstream ss(str);
    ss >> std::hex >> v;
    return v;
}

extern "C" void* getProcessHandlebyProcessName(const wchar_t* processName)
{
    // Try to enable SeDebugPrivilege for wider memory access
    HANDLE hToken = nullptr;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken))
    {
        LUID luid;
        if (LookupPrivilegeValue(nullptr, SE_DEBUG_NAME, &luid))
        {
            TOKEN_PRIVILEGES tp{};
            tp.PrivilegeCount = 1;
            tp.Privileges[0].Luid = luid;
            tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
            AdjustTokenPrivileges(hToken, FALSE, &tp, sizeof(tp), nullptr, nullptr);
        }
        CloseHandle(hToken);
    }

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return nullptr;

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snapshot, &pe))
    {
        do
        {
            if (_wcsicmp(pe.szExeFile, processName) == 0)
            {
                HANDLE h = OpenProcess(
                    PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION,
                    FALSE,
                    pe.th32ProcessID);
                CloseHandle(snapshot);
                return h;
            }
        } while (Process32NextW(snapshot, &pe));
    }
    CloseHandle(snapshot);
    return nullptr;
}

extern "C" void freeHandle(void* h)
{
    if (h) CloseHandle((HANDLE)h);
}

// Core scanner: returns number of matches replaced (or found if doReplace==false)
extern "C" size_t findReplaceArrayOfBytes(
    void* processHandle,
    const char* findPatternHex,
    bool /*isHexString*/,
    int fastScanFlags,
    const char* fastScanValue,
    int /*fastScanValueLen*/,
    const char* replacePatternHex,
    bool doReplace)
{
    if (!processHandle || !findPatternHex || !*findPatternHex) return 0;

    HANDLE hProc = (HANDLE)processHandle;
    const std::vector<int> findPattern = parseAobPattern(findPatternHex);
    const std::vector<int> replacePattern = replacePatternHex ? parseAobPattern(replacePatternHex) : std::vector<int>();

    // Set thread priority for better performance
    GrejfeatureMem::setHighestThreadPriority();

    // Larger buffers for faster throughput (bigger for UltraFast)
    SIZE_T bufferSize = (fastScanFlags & FS_UltraFast) ? (SIZE_T)1 << 26 /*64 MB*/ : (SIZE_T)1 << 21 /*2 MB*/;
    std::vector<uint8_t> buffer;
    buffer.resize(bufferSize);

    SYSTEM_INFO& sys = GrejfeatureMem::getSystemInfo();
    uintptr_t minAddr = GrejfeatureMem::getStartAddress();
    uintptr_t maxAddr = GrejfeatureMem::getEndAddress();

    // Fast Scan parameters - Cheat Engine style last digits filtering (OPTIMIZED)
    uint64_t lastDigitsMask = 0;
    uint64_t lastDigitsValue = 0;
    uint64_t alignment = 1;
    uint64_t lastDigitsStep = 1; // Optimized step size for LastDigits

    // Optimized range calculation for LastDigits (3+ digits = very fast!)
    uintptr_t optimizedMinAddr = minAddr;
    uintptr_t optimizedMaxAddr = maxAddr;
    bool useOptimizedRange = false;

    if (fastScanFlags & FS_LastDigits)
    {
        // Parse last digits value (e.g., "B68B1566" or "550")
        uint64_t val = parseHexDigits(fastScanValue);

        // Count hex nibbles in the input
        size_t nibbles = 0;
        for (const char* p = fastScanValue; p && *p; ++p)
        {
            if (isxdigit((unsigned char)*p)) ++nibbles;
        }

        // Calculate mask based on number of nibbles (e.g., "B68B1566" = 8 nibbles = 32 bits)
        size_t bits = nibbles * 4;
        lastDigitsMask = (bits >= 64) ? ~0ull : ((1ull << bits) - 1ull);
        lastDigitsValue = val & lastDigitsMask;

        // Optimize: Calculate step size - if mask covers last N bits, we can step by (mask + 1)
        // This ensures we only check addresses that could match
        lastDigitsStep = lastDigitsMask + 1;
        if (lastDigitsStep == 0) lastDigitsStep = 1; // Safety check

        // ULTRA FAST: For 3+ digits, optimize the entire scan range!
        // Only scan addresses that could possibly match the LastDigits pattern
        if (nibbles >= 3 && lastDigitsMask > 0)
        {
            useOptimizedRange = true;
            // For 3+ digits, we can dramatically reduce scan range
            // Calculate first possible matching address from minAddr
            uintptr_t firstPossible = (minAddr & ~lastDigitsMask) | lastDigitsValue;
            if (firstPossible < minAddr)
            {
                firstPossible += lastDigitsStep;
                if (firstPossible < minAddr)
                {
                    uintptr_t stepsNeeded = (minAddr - firstPossible + lastDigitsStep - 1) / lastDigitsStep;
                    firstPossible += stepsNeeded * lastDigitsStep;
                }
            }
            optimizedMinAddr = std::max(minAddr, firstPossible);

            // Calculate last possible matching address before maxAddr
            uintptr_t lastPossible = ((maxAddr - 1) & ~lastDigitsMask) | lastDigitsValue;
            if (lastPossible >= maxAddr)
            {
                uintptr_t stepsBack = (lastPossible - maxAddr + lastDigitsStep) / lastDigitsStep;
                lastPossible -= stepsBack * lastDigitsStep;
            }
            optimizedMaxAddr = std::min(maxAddr, lastPossible + lastDigitsStep);

            // Ensure valid range
            if (optimizedMinAddr >= optimizedMaxAddr)
            {
                // No possible matches in entire range!
                return 0;
            }
        }
    }
    bool allowAlignment = (fastScanFlags & FS_Alignment) && !(fastScanFlags & FS_UltraFast);
    if (allowAlignment)
    {
        // Allow hex or decimal
        std::string v = fastScanValue ? fastScanValue : "";
        bool isHex = v.rfind("0x", 0) == 0 || v.rfind("0X", 0) == 0;
        alignment = isHex ? parseHexDigits(v.c_str()) : std::strtoull(v.c_str(), nullptr, 10);
        if (alignment == 0) alignment = 1;
    }

    MEMORY_BASIC_INFORMATION mbi{};
    size_t totalReplacements = 0;

    // Use optimized range if available (for 8+ digit LastDigits)
    uintptr_t scanStart = useOptimizedRange ? optimizedMinAddr : minAddr;
    uintptr_t scanEnd = useOptimizedRange ? optimizedMaxAddr : maxAddr;

    for (uintptr_t addr = scanStart; addr < scanEnd; )
    {
        if (VirtualQueryEx(hProc, (LPCVOID)addr, &mbi, sizeof(mbi)) != sizeof(mbi))
        {
            addr += sys.dwPageSize;
            continue;
        }

        uintptr_t regionBase = (uintptr_t)mbi.BaseAddress;
        uintptr_t regionEnd = regionBase + mbi.RegionSize;
        addr = regionEnd;

        if (mbi.State != MEM_COMMIT || !isReadableProtect(mbi.Protect)) continue;

        // FAST PRE-FILTER: Skip entire region if LastDigits filter can't match any address in it
        if (fastScanFlags & FS_LastDigits && lastDigitsMask > 0)
        {
            // Check if region can possibly contain matching addresses
            uintptr_t regionStart = regionBase;
            uintptr_t regionEnd2 = regionBase + mbi.RegionSize;

            // Find first address in region that could match
            uintptr_t firstMatch = (regionStart & ~lastDigitsMask) | lastDigitsValue;

            // If the first possible match is before region start, calculate next valid match
            if (firstMatch < regionStart)
            {
                firstMatch += lastDigitsStep;
                if (firstMatch < regionStart)
                {
                    // Calculate how many steps needed to get into region
                    uintptr_t stepsNeeded = (regionStart - firstMatch + lastDigitsStep - 1) / lastDigitsStep;
                    firstMatch += stepsNeeded * lastDigitsStep;
                }
            }

            // Skip region if no matching address possible
            if (firstMatch >= regionEnd2)
            {
                continue; // Skip this entire region - no matches possible
            }
        }

        // For UltraFast + LastDigits, jump directly to the first address in region that could match
        uintptr_t readPtr = regionBase;
        if ((fastScanFlags & FS_UltraFast) && (fastScanFlags & FS_LastDigits) && lastDigitsMask > 0)
        {
            uintptr_t firstMatch = (regionBase & ~lastDigitsMask) | lastDigitsValue;
            if (firstMatch < regionBase) firstMatch += lastDigitsStep;
            if (firstMatch < regionEnd) {
                // page-align the start to reduce partial first read
                uintptr_t pageMask = (uintptr_t)GrejfeatureMem::getSystemInfo().dwPageSize - 1;
                readPtr = firstMatch & ~pageMask;
                if (readPtr < regionBase) readPtr = regionBase;
            }
            else {
                continue;
            }
        }
        // Determine an anchor byte (first non-wildcard) for faster search
        size_t anchorIndex = SIZE_MAX; int anchorByte = -1;
        for (size_t pi = 0; pi < findPattern.size(); ++pi) { if (findPattern[pi] != -1) { anchorIndex = pi; anchorByte = findPattern[pi]; break; } }
        if (anchorIndex == SIZE_MAX) anchorIndex = 0; // all wildcards ? degenerate case

        size_t overlap = findPattern.size() > 0 ? findPattern.size() - 1 : 0;
        std::vector<uint8_t> out(findPattern.size()); // reuse single buffer for replacements

        // OPTIMIZED: Pre-build replacement template if replacing (avoids loop overhead)
        bool hasWildcards = false;
        if (doReplace && !replacePattern.empty() && replacePattern.size() == findPattern.size())
        {
            for (size_t k = 0; k < replacePattern.size(); ++k)
            {
                if (replacePattern[k] != -1)
                    out[k] = (uint8_t)replacePattern[k];
                else
                    hasWildcards = true;
            }
        }

        SIZE_T carry = 0;
        while (readPtr < regionEnd)
        {
            SIZE_T toRead = (SIZE_T)std::min<uintptr_t>(regionEnd - readPtr, buffer.size() - carry);
            SIZE_T bytesRead = 0;
            if (!ReadProcessMemory(hProc, (LPCVOID)readPtr, buffer.data() + carry, toRead, &bytesRead) || bytesRead == 0)
            {
                readPtr += sys.dwPageSize;
                carry = 0;
                continue;
            }

            SIZE_T window = carry + bytesRead;
            const uint8_t* data = buffer.data();

            // memchr jump on anchor when possible (ultra fast path)
            if (anchorByte >= 0)
            {
                const uint8_t* p = data + (anchorIndex < window ? anchorIndex : window);
                uintptr_t baseAddr = readPtr - carry;

                while (p && (size_t)(p - data) < window)
                {
                    const void* found = memchr(p, (unsigned char)anchorByte, window - (p - data));
                    if (!found) break;
                    size_t pos = (size_t)((const uint8_t*)found - data);
                    if (pos < anchorIndex) { p = (const uint8_t*)found + 1; continue; }
                    size_t i = pos - anchorIndex;
                    if (i + findPattern.size() <= window)
                    {
                        uintptr_t currentAddress = baseAddr + i;

                        // Filter by alignment first (fast check)
                        if (allowAlignment && (alignment > 1) && ((currentAddress % alignment) != 0))
                        {
                            p = (const uint8_t*)found + 1;
                            continue;
                        }

                        // OPTIMIZED: Fast LastDigits check using bitwise AND (single instruction)
                        if (fastScanFlags & FS_LastDigits)
                        {
                            // Fast path: single bitwise operation
                            if ((currentAddress & lastDigitsMask) != lastDigitsValue)
                            {
                                // Calculate next potential match address and adjust search pointer
                                uintptr_t nextCandidate = ((currentAddress & ~lastDigitsMask) | lastDigitsValue);
                                if (nextCandidate <= currentAddress) nextCandidate += lastDigitsStep;
                                if (nextCandidate >= baseAddr + window)
                                {
                                    break; // No more matches possible in this window
                                }
                                // Jump to next potential match position
                                size_t nextOffset = nextCandidate - baseAddr;
                                if (nextOffset >= window) break;
                                p = data + nextOffset + anchorIndex;
                                continue;
                            }
                        }

                        if (aobMatchAt(data, window, i, findPattern))
                        {
                            ++totalReplacements;
                            if (doReplace && !replacePattern.empty() && replacePattern.size() == findPattern.size())
                            {
                                // OPTIMIZED: Fast replacement - only copy wildcards if needed
                                if (hasWildcards)
                                {
                                    for (size_t k = 0; k < replacePattern.size(); ++k)
                                    {
                                        if (replacePattern[k] == -1)
                                            out[k] = data[i + k];
                                    }
                                }
                                writeProcessBytesSafely(hProc, currentAddress, out.data(), (SIZE_T)out.size());
                            }
                        }
                    }
                    p = (const uint8_t*)found + 1;
                }
            }
            else
            {
                // OPTIMIZED Fallback sequential scan with LastDigits step optimization
                size_t step = 1;
                if (allowAlignment) step = (size_t)std::max<uint64_t>(alignment, 1);
                if (fastScanFlags & FS_LastDigits && lastDigitsStep > 1)
                {
                    // Use larger step when LastDigits is active - ensures we only check valid addresses
                    step = (size_t)std::max<uint64_t>(step, lastDigitsStep);
                }

                // Align start to first possible match
                uintptr_t baseAddr = readPtr - carry;
                size_t startOffset = 0;
                if (fastScanFlags & FS_LastDigits)
                {
                    uintptr_t firstMatch = (baseAddr & ~lastDigitsMask) | lastDigitsValue;
                    if (firstMatch < baseAddr) firstMatch += lastDigitsStep;
                    if (firstMatch >= baseAddr && firstMatch < baseAddr + window)
                    {
                        startOffset = firstMatch - baseAddr;
                    }
                }

                for (size_t i = startOffset; i + findPattern.size() <= window; i += step)
                {
                    uintptr_t currentAddress = baseAddr + i;

                    // OPTIMIZED: Fast LastDigits check (should already match due to step alignment, but verify)
                    if (fastScanFlags & FS_LastDigits)
                    {
                        if ((currentAddress & lastDigitsMask) != lastDigitsValue) continue;
                    }

                    if (!aobMatchAt(data, window, i, findPattern)) continue;
                    ++totalReplacements;
                    if (doReplace && !replacePattern.empty() && replacePattern.size() == findPattern.size())
                    {
                        // OPTIMIZED: Fast replacement - only copy wildcards if needed
                        if (hasWildcards)
                        {
                            for (size_t k = 0; k < replacePattern.size(); ++k)
                            {
                                if (replacePattern[k] == -1)
                                    out[k] = data[i + k];
                            }
                        }
                        writeProcessBytesSafely(hProc, currentAddress, out.data(), (SIZE_T)out.size());
                    }
                }
            }

            // Prepare small overlap carry for next chunk
            carry = (SIZE_T)std::min<size_t>(overlap, (size_t)window);
            if (carry) memmove(buffer.data(), data + window - carry, carry);
            readPtr += bytesRead;
        }
    }

    return totalReplacements;
}

// Extended CE-like search with region filtering and start/stop bounds
size_t findReplaceArrayOfBytesEx(
    void* processHandle,
    const char* findPatternHex,
    bool /*isHexString*/,
    int fastScanFlags,
    const char* fastScanValue,
    unsigned long long startAddr,
    unsigned long long stopAddr,
    bool filterWritable,
    bool filterExecutable,
    bool includeCopyOnWrite,
    const char* replacePatternHex,
    bool doReplace)
{
    if (!processHandle || !findPatternHex || !*findPatternHex) return 0;

    HANDLE hProc = (HANDLE)processHandle;
    const std::vector<int> findPattern = parseAobPattern(findPatternHex);
    const std::vector<int> replacePattern = replacePatternHex ? parseAobPattern(replacePatternHex) : std::vector<int>();

    // Set thread priority for better performance
    GrejfeatureMem::setHighestThreadPriority();

    SIZE_T bufferSize = (fastScanFlags & FS_UltraFast) ? (SIZE_T)1 << 24 /*16 MB*/ : (SIZE_T)1 << 20 /*1 MB*/;
    std::vector<uint8_t> buffer(bufferSize);

    SYSTEM_INFO& sys = GrejfeatureMem::getSystemInfo();
    uintptr_t minAddr = GrejfeatureMem::getStartAddress();
    uintptr_t maxAddr = GrejfeatureMem::getEndAddress();

    uintptr_t begin = (uintptr_t)std::max<unsigned long long>((unsigned long long)minAddr, startAddr);
    uintptr_t end = (uintptr_t)std::min<unsigned long long>((unsigned long long)maxAddr, stopAddr);
    if (begin >= end) return 0;

    // Fast Scan parameters - LastDigits filtering (OPTIMIZED)
    uint64_t lastDigitsMask = 0;
    uint64_t lastDigitsValue = 0;
    uint64_t alignment = 1;
    uint64_t lastDigitsStep = 1; // Optimized step size for LastDigits

    // Optimized range for 8+ digit LastDigits
    uintptr_t optimizedBegin = begin;
    uintptr_t optimizedEnd = end;
    bool useOptimizedRange = false;

    if (fastScanFlags & FS_LastDigits)
    {
        // Parse last digits value (e.g., "550" means last digits 550)
        uint64_t val = parseHexDigits(fastScanValue);

        // Count hex nibbles in the input
        size_t nibbles = 0;
        if (fastScanValue)
        {
            for (const char* p = fastScanValue; *p; ++p)
            {
                if (isxdigit((unsigned char)*p)) ++nibbles;
            }
        }

        // Calculate mask based on number of nibbles (e.g., "B68B1566" = 8 nibbles = 32 bits)
        size_t bits = nibbles * 4;
        lastDigitsMask = (bits >= 64) ? ~0ull : ((1ull << bits) - 1ull);
        lastDigitsValue = val & lastDigitsMask;
        lastDigitsStep = lastDigitsMask + 1;
        if (lastDigitsStep == 0) lastDigitsStep = 1;

        // ULTRA FAST: For 3+ digits, optimize scan range
        if (nibbles >= 3 && lastDigitsMask > 0)
        {
            useOptimizedRange = true;
            uintptr_t firstPossible = (begin & ~lastDigitsMask) | lastDigitsValue;
            if (firstPossible < begin)
            {
                firstPossible += lastDigitsStep;
                if (firstPossible < begin)
                {
                    uintptr_t stepsNeeded = (begin - firstPossible + lastDigitsStep - 1) / lastDigitsStep;
                    firstPossible += stepsNeeded * lastDigitsStep;
                }
            }
            optimizedBegin = std::max(begin, firstPossible);

            uintptr_t lastPossible = ((end - 1) & ~lastDigitsMask) | lastDigitsValue;
            if (lastPossible >= end)
            {
                uintptr_t stepsBack = (lastPossible - end + lastDigitsStep) / lastDigitsStep;
                lastPossible -= stepsBack * lastDigitsStep;
            }
            optimizedEnd = std::min(end, lastPossible + lastDigitsStep);

            if (optimizedBegin >= optimizedEnd) return 0; // No matches possible
        }
    }
    bool allowAlignmentEx = (fastScanFlags & FS_Alignment) && !(fastScanFlags & FS_UltraFast);
    if (allowAlignmentEx)
    {
        std::string v = fastScanValue ? fastScanValue : "";
        bool isHex = v.rfind("0x", 0) == 0 || v.rfind("0X", 0) == 0;
        alignment = isHex ? parseHexDigits(v.c_str()) : std::strtoull(v.c_str(), nullptr, 10);
        if (alignment == 0) alignment = 1;
    }

    MEMORY_BASIC_INFORMATION mbi{};
    size_t total = 0;

    // OPTIMIZED: Pre-build replacement template if replacing
    std::vector<uint8_t> replaceTemplate;
    bool hasWildcardsEx = false;
    if (doReplace && !replacePattern.empty() && replacePattern.size() == findPattern.size())
    {
        replaceTemplate.resize(findPattern.size());
        for (size_t k = 0; k < replacePattern.size(); ++k)
        {
            if (replacePattern[k] != -1)
                replaceTemplate[k] = (uint8_t)replacePattern[k];
            else
                hasWildcardsEx = true;
        }
    }

    // Use optimized range if available
    uintptr_t scanBegin = useOptimizedRange ? optimizedBegin : begin;
    uintptr_t scanEnd2 = useOptimizedRange ? optimizedEnd : end;

    for (uintptr_t addr = scanBegin; addr < scanEnd2; )
    {
        if (VirtualQueryEx(hProc, (LPCVOID)addr, &mbi, sizeof(mbi)) != sizeof(mbi))
        {
            addr += sys.dwPageSize; continue;
        }
        uintptr_t regionBase = (uintptr_t)mbi.BaseAddress;
        uintptr_t regionEnd = regionBase + mbi.RegionSize;
        addr = regionEnd;

        if (regionEnd <= scanBegin || regionBase >= scanEnd2) continue;
        if (mbi.State != MEM_COMMIT) continue;
        if (!isReadableProtect(mbi.Protect)) continue;

        // FAST PRE-FILTER: Skip entire region if LastDigits filter can't match
        if (fastScanFlags & FS_LastDigits && lastDigitsMask > 0)
        {
            uintptr_t regionStart = std::max(regionBase, scanBegin);
            uintptr_t regionEnd2 = std::min(regionEnd, scanEnd2);
            uintptr_t firstMatch = (regionStart & ~lastDigitsMask) | lastDigitsValue;
            if (firstMatch < regionStart) firstMatch += lastDigitsStep;
            if (firstMatch < regionStart) firstMatch = regionStart + ((regionStart - firstMatch + lastDigitsStep - 1) / lastDigitsStep) * lastDigitsStep;
            if (firstMatch >= regionEnd2) continue; // Skip region
        }

        // Filter by protection flags similar to CE
        DWORD prot = mbi.Protect;
        bool isWritable = (prot & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
        bool isExecutable = (prot & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
        bool isCOW = (prot & (PAGE_WRITECOPY | PAGE_EXECUTE_WRITECOPY)) != 0;

        // Accept logic: if no filters are selected, accept all.
        // If any filter is selected, accept if the region matches ANY selected property.
        bool anyFilter = filterWritable || filterExecutable || includeCopyOnWrite;
        if (anyFilter)
        {
            bool match = false;
            if (filterWritable && isWritable) match = true;
            if (filterExecutable && isExecutable) match = true;
            if (includeCopyOnWrite && isCOW) match = true;
            if (!match) continue;
        }

        uintptr_t readStart = std::max(regionBase, scanBegin);
        uintptr_t readStop = std::min(regionEnd, scanEnd2);
        if ((fastScanFlags & FS_UltraFast) && (fastScanFlags & FS_LastDigits) && lastDigitsMask > 0)
        {
            uintptr_t firstMatch = (readStart & ~lastDigitsMask) | lastDigitsValue;
            if (firstMatch < readStart) firstMatch += lastDigitsStep;
            if (firstMatch < regionEnd && firstMatch < readStop) {
                uintptr_t pageMask = (uintptr_t)GrejfeatureMem::getSystemInfo().dwPageSize - 1;
                uintptr_t aligned = firstMatch & ~pageMask;
                if (aligned > readStart) readStart = aligned;
            }
            else {
                continue;
            }
        }


        for (uintptr_t readPtr = readStart; readPtr < readStop; )
        {
            SIZE_T toRead = (SIZE_T)std::min<uintptr_t>(readStop - readPtr, buffer.size());
            SIZE_T bytesRead = 0;
            if (!ReadProcessMemory(hProc, (LPCVOID)readPtr, buffer.data(), toRead, &bytesRead) || bytesRead == 0)
            {
                readPtr += sys.dwPageSize; continue;
            }

            // OPTIMIZED step calculation
            size_t step = 1;
            if (allowAlignmentEx) step = (size_t)std::max<uint64_t>(alignment, 1);
            if (fastScanFlags & FS_LastDigits && lastDigitsStep > 1)
            {
                step = (size_t)std::max<uint64_t>(step, lastDigitsStep);
            }

            // Align to first possible match
            size_t startOffset = 0;
            if (fastScanFlags & FS_LastDigits)
            {
                uintptr_t firstMatch = (readPtr & ~lastDigitsMask) | lastDigitsValue;
                if (firstMatch < readPtr) firstMatch += lastDigitsStep;
                if (firstMatch >= readPtr && firstMatch < readPtr + bytesRead)
                {
                    startOffset = firstMatch - readPtr;
                }
            }

            for (size_t i = startOffset; i + findPattern.size() <= bytesRead; i += step)
            {
                uintptr_t currentAddress = readPtr + i;

                // OPTIMIZED: Fast LastDigits check
                if (fastScanFlags & FS_LastDigits)
                {
                    if ((currentAddress & lastDigitsMask) != lastDigitsValue) continue;
                }

                if (!aobMatchAt(buffer.data(), bytesRead, i, findPattern)) continue;

                ++total;
                if (doReplace && !replacePattern.empty() && replacePattern.size() == findPattern.size())
                {
                    // OPTIMIZED: Fast replacement using pre-built template
                    if (hasWildcardsEx)
                    {
                        // Copy template and fill wildcards
                        std::vector<uint8_t> out = replaceTemplate;
                        for (size_t k = 0; k < replacePattern.size(); ++k)
                        {
                            if (replacePattern[k] == -1)
                                out[k] = buffer[i + k];
                        }
                        writeProcessBytesSafely(hProc, currentAddress, out.data(), (SIZE_T)out.size());
                    }
                    else
                    {
                        // No wildcards - use template directly
                        writeProcessBytesSafely(hProc, currentAddress, replaceTemplate.data(), (SIZE_T)replaceTemplate.size());
                    }
                }
            }
            readPtr += bytesRead;
        }
    }
    return total;
}

// -----------------------------
// Simple Scanner API (compatible with provided snippet)
// -----------------------------

enum RegionPref
{
    DontCare = 0,
    Include = 1,
    Exclude = -1
};

struct Scanner
{
    HANDLE process;
    std::string pattern;
    bool isHex;
    int fastFlags;
    std::string fastValue;
    RegionPref wantWritable;
    RegionPref wantExecutable;
    RegionPref wantCopyOnWrite;
    std::vector<uint64_t> found;
};

static bool regionMatchesPrefs(DWORD prot, RegionPref w, RegionPref x, RegionPref cow)
{
    bool isWritable = (prot & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
    bool isExecutable = (prot & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
    bool isCOW = (prot & (PAGE_WRITECOPY | PAGE_EXECUTE_WRITECOPY)) != 0;

    auto check = [](bool prop, RegionPref pref) -> bool
        {
            if (pref == DontCare) return true;
            if (pref == Include) return prop;
            if (pref == Exclude) return !prop;
            return true;
        };

    return check(isWritable, w) && check(isExecutable, x) && check(isCOW, cow);
}

static void scanCollectAddresses(HANDLE hProc, const char* findPatternHex, int fastScanFlags, const char* fastScanValue,
    RegionPref wantWritable, RegionPref wantExecutable, RegionPref wantCopyOnWrite, std::vector<uint64_t>& out)
{
    // Validate process handle
    if (!hProc || hProc == INVALID_HANDLE_VALUE)
    {
        return;
    }

    // Validate pattern
    if (!findPatternHex || !*findPatternHex)
    {
        return;
    }

    // Always exclude executable regions to prevent DLL extraction
    wantExecutable = Exclude;
    const std::vector<int> findPattern = parseAobPattern(findPatternHex);

    // Validate parsed pattern
    if (findPattern.empty())
    {
        return;
    }

    // Set thread priority for better performance
    GrejfeatureMem::setHighestThreadPriority();

    SIZE_T bufferSize = (fastScanFlags & FS_UltraFast) ? (SIZE_T)1 << 26 /*64 MB*/ : (SIZE_T)1 << 21 /*2 MB*/;
    std::vector<uint8_t> buffer(bufferSize);

    SYSTEM_INFO& sys = GrejfeatureMem::getSystemInfo();

    uintptr_t minAddr = GrejfeatureMem::getStartAddress();
    uintptr_t maxAddr = GrejfeatureMem::getEndAddress();

    uint64_t lastDigitsMask = 0;
    uint64_t lastDigitsValue = 0;
    uint64_t alignment = 1;
    uint64_t lastDigitsStep = 1;

    // Optimized range for 8+ digit LastDigits
    uintptr_t optimizedMinAddr = minAddr;
    uintptr_t optimizedMaxAddr = maxAddr;
    bool useOptimizedRange = false;

    if (fastScanFlags & FS_LastDigits)
    {
        // Parse last digits value (e.g., "550" means last digits 550)
        uint64_t val = parseHexDigits(fastScanValue);

        // Count hex nibbles in the input
        size_t nibbles = 0;
        if (fastScanValue)
        {
            for (const char* p = fastScanValue; *p; ++p)
            {
                if (isxdigit((unsigned char)*p)) ++nibbles;
            }
        }

        // Calculate mask based on number of nibbles (e.g., "B68B1566" = 8 nibbles = 32 bits)
        size_t bits = nibbles * 4;
        lastDigitsMask = (bits >= 64) ? ~0ull : ((1ull << bits) - 1ull);
        lastDigitsValue = val & lastDigitsMask;
        lastDigitsStep = lastDigitsMask + 1;
        if (lastDigitsStep == 0) lastDigitsStep = 1;

        // ULTRA FAST: For 3+ digits, optimize scan range
        if (nibbles >= 3 && lastDigitsMask > 0)
        {
            useOptimizedRange = true;
            uintptr_t firstPossible = (minAddr & ~lastDigitsMask) | lastDigitsValue;
            if (firstPossible < minAddr)
            {
                firstPossible += lastDigitsStep;
                if (firstPossible < minAddr)
                {
                    uintptr_t stepsNeeded = (minAddr - firstPossible + lastDigitsStep - 1) / lastDigitsStep;
                    firstPossible += stepsNeeded * lastDigitsStep;
                }
            }
            optimizedMinAddr = std::max(minAddr, firstPossible);

            uintptr_t lastPossible = ((maxAddr - 1) & ~lastDigitsMask) | lastDigitsValue;
            if (lastPossible >= maxAddr)
            {
                uintptr_t stepsBack = (lastPossible - maxAddr + lastDigitsStep) / lastDigitsStep;
                lastPossible -= stepsBack * lastDigitsStep;
            }
            optimizedMaxAddr = std::min(maxAddr, lastPossible + lastDigitsStep);

            if (optimizedMinAddr >= optimizedMaxAddr) return; // No matches possible
        }
    }
    bool allowAlignmentScan = (fastScanFlags & FS_Alignment) && !(fastScanFlags & FS_UltraFast);
    if (allowAlignmentScan)
    {
        std::string v = fastScanValue ? fastScanValue : "";
        bool isHex = v.rfind("0x", 0) == 0 || v.rfind("0X", 0) == 0;
        alignment = isHex ? parseHexDigits(v.c_str()) : std::strtoull(v.c_str(), nullptr, 10);
        if (alignment == 0) alignment = 1;
    }

    MEMORY_BASIC_INFORMATION mbi{};

    // Use optimized range if available
    uintptr_t scanStart = useOptimizedRange ? optimizedMinAddr : minAddr;
    uintptr_t scanEnd = useOptimizedRange ? optimizedMaxAddr : maxAddr;

    for (uintptr_t addr = scanStart; addr < scanEnd; )
    {
        if (VirtualQueryEx(hProc, (LPCVOID)addr, &mbi, sizeof(mbi)) != sizeof(mbi)) { addr += sys.dwPageSize; continue; }
        uintptr_t regionBase = (uintptr_t)mbi.BaseAddress;
        uintptr_t regionEnd = regionBase + mbi.RegionSize;
        addr = regionEnd;
        if (mbi.State != MEM_COMMIT || !isReadableProtect(mbi.Protect)) continue;
        if (!regionMatchesPrefs(mbi.Protect, wantWritable, wantExecutable, wantCopyOnWrite)) continue;

        // FAST PRE-FILTER: Skip region if LastDigits can't match
        if (fastScanFlags & FS_LastDigits && lastDigitsMask > 0)
        {
            uintptr_t firstMatch = (regionBase & ~lastDigitsMask) | lastDigitsValue;
            if (firstMatch < regionBase) firstMatch += lastDigitsStep;
            if (firstMatch < regionBase) firstMatch = regionBase + ((regionBase - firstMatch + lastDigitsStep - 1) / lastDigitsStep) * lastDigitsStep;
            if (firstMatch >= regionEnd) continue; // Skip region
        }

        uintptr_t readPtr = regionBase;
        if ((fastScanFlags & FS_UltraFast) && (fastScanFlags & FS_LastDigits) && lastDigitsMask > 0)
        {
            uintptr_t firstMatch = (regionBase & ~lastDigitsMask) | lastDigitsValue;
            if (firstMatch < regionBase) firstMatch += lastDigitsStep;
            if (firstMatch < regionEnd) {
                uintptr_t pageMask = (uintptr_t)GrejfeatureMem::getSystemInfo().dwPageSize - 1;
                readPtr = firstMatch & ~pageMask;
                if (readPtr < regionBase) readPtr = regionBase;
            }
            else {
                continue;
            }
        }
        size_t overlap = findPattern.size() > 0 ? findPattern.size() - 1 : 0;
        size_t anchorIndex = SIZE_MAX; int anchorByte = -1;
        for (size_t pi = 0; pi < findPattern.size(); ++pi) { if (findPattern[pi] != -1) { anchorIndex = pi; anchorByte = findPattern[pi]; break; } }
        if (anchorIndex == SIZE_MAX) anchorIndex = 0;

        SIZE_T carry = 0;
        while (readPtr < regionEnd)
        {
            SIZE_T toRead = (SIZE_T)std::min<uintptr_t>(regionEnd - readPtr, buffer.size() - carry);
            SIZE_T bytesRead = 0;
            if (!ReadProcessMemory(hProc, (LPCVOID)readPtr, buffer.data() + carry, toRead, &bytesRead) || bytesRead == 0)
            {
                readPtr += sys.dwPageSize; carry = 0; continue;
            }

            SIZE_T window = carry + bytesRead; const uint8_t* data = buffer.data();
            if (anchorByte >= 0)
            {
                const uint8_t* p = data + (anchorIndex < window ? anchorIndex : window);
                while (p && (size_t)(p - data) < window)
                {
                    const void* found = memchr(p, (unsigned char)anchorByte, window - (p - data));
                    if (!found) break;
                    size_t pos = (size_t)((const uint8_t*)found - data);
                    if (pos < anchorIndex) { p = (const uint8_t*)found + 1; continue; }
                    size_t i = pos - anchorIndex;
                    if (i + findPattern.size() <= window)
                    {
                        uintptr_t currentAddress = readPtr - carry + i;

                        // Filter by alignment first (fast check)
                        if ((fastScanFlags & FS_Alignment) && (alignment > 1) && ((currentAddress % alignment) != 0))
                        {
                            p = (const uint8_t*)found + 1;
                            continue;
                        }

                        // OPTIMIZED: Fast LastDigits check with smart jumping
                        if (fastScanFlags & FS_LastDigits)
                        {
                            if ((currentAddress & lastDigitsMask) != lastDigitsValue)
                            {
                                // Jump to next potential match
                                uintptr_t nextCandidate = ((currentAddress & ~lastDigitsMask) | lastDigitsValue);
                                if (nextCandidate <= currentAddress) nextCandidate += lastDigitsStep;
                                uintptr_t baseAddr = readPtr - carry;
                                if (nextCandidate >= baseAddr + window) break;
                                size_t nextOffset = nextCandidate - baseAddr;
                                if (nextOffset >= window) break;
                                p = data + nextOffset + anchorIndex;
                                continue;
                            }
                        }

                        if (aobMatchAt(data, window, i, findPattern)) out.push_back((uint64_t)currentAddress);
                    }
                    p = (const uint8_t*)found + 1;
                }
            }
            else
            {
                // OPTIMIZED step calculation
                size_t step = 1;
                if (allowAlignmentScan) step = (size_t)std::max<uint64_t>(alignment, 1);
                if (fastScanFlags & FS_LastDigits && lastDigitsStep > 1)
                {
                    step = (size_t)std::max<uint64_t>(step, lastDigitsStep);
                }

                // Align to first possible match
                uintptr_t baseAddr = readPtr - carry;
                size_t startOffset = 0;
                if (fastScanFlags & FS_LastDigits)
                {
                    uintptr_t firstMatch = (baseAddr & ~lastDigitsMask) | lastDigitsValue;
                    if (firstMatch < baseAddr) firstMatch += lastDigitsStep;
                    if (firstMatch >= baseAddr && firstMatch < baseAddr + window)
                    {
                        startOffset = firstMatch - baseAddr;
                    }
                }

                for (size_t i = startOffset; i + findPattern.size() <= window; i += step)
                {
                    uintptr_t currentAddress = baseAddr + i;

                    // OPTIMIZED: Fast LastDigits check
                    if (fastScanFlags & FS_LastDigits)
                    {
                        if ((currentAddress & lastDigitsMask) != lastDigitsValue) continue;
                    }

                    if (!aobMatchAt(data, window, i, findPattern)) continue;
                    out.push_back((uint64_t)currentAddress);
                }
            }
            SIZE_T carrySz = (SIZE_T)std::min<size_t>(overlap, (size_t)window);
            if (carrySz) memmove(buffer.data(), data + window - carrySz, carrySz);
            readPtr += bytesRead; carry = carrySz;
        }
    }
}

extern "C" void* newScanner(void* process,
    const char* pattern,
    bool isHexString,
    bool /*replace*/,
    RegionPref wantWritable,
    RegionPref wantExecutable,
    RegionPref wantCopyOnWrite,
    int fastFlags,
    const char* fastValue)
{
    Scanner* s = new Scanner();
    s->process = (HANDLE)process;
    s->pattern = pattern ? pattern : "";
    s->isHex = isHexString;
    s->fastFlags = fastFlags;
    s->fastValue = fastValue ? fastValue : "";
    s->wantWritable = wantWritable;
    s->wantExecutable = wantExecutable;
    s->wantCopyOnWrite = wantCopyOnWrite;
    return s;
}

extern "C" unsigned long startScanner(void* scanner, unsigned long /*threadCount*/)
{
    if (!scanner) return 1;
    Scanner* s = (Scanner*)scanner;

    // Validate process handle
    if (!s->process || s->process == INVALID_HANDLE_VALUE)
    {
        return 2; // Invalid process handle
    }

    // Validate pattern
    if (s->pattern.empty())
    {
        return 3; // Empty pattern
    }

    s->found.clear();
    scanCollectAddresses(s->process, s->pattern.c_str(), s->fastFlags, s->fastValue.c_str(), s->wantWritable, s->wantExecutable, s->wantCopyOnWrite, s->found);
    return 0;
}

extern "C" void* scannerGetFounded(void* scanner)
{
    if (!scanner) return nullptr;
    Scanner* s = (Scanner*)scanner;
    return &s->found;
}

extern "C" void destroyScanner(void* scanner)
{
    if (scanner) delete (Scanner*)scanner;
}

extern "C" bool readBytesEx(void* process, void* address, unsigned char* out, size_t size)
{
    // Prevent reading from executable memory regions (DLL code)

    SIZE_T br = 0; return ReadProcessMemory((HANDLE)process, address, out, (SIZE_T)size, &br) && br == size;
}

extern "C" bool writeBytes(void* process, void* address, const unsigned char* data, size_t size)
{
    return writeProcessBytesSafely((HANDLE)process, (uintptr_t)address, data, (SIZE_T)size);
}

// Helper function to get error message
static std::string getScannerErrorMessage(unsigned long error)
{
    std::ostringstream msg;
    msg << "Error Code: " << error;
    if (error == 1) msg << " (Scanner Null)";
    else if (error == 2) msg << " (Invalid Process Handle)";
    else if (error == 3) msg << " (Empty Pattern)";
    return msg.str();
}

std::unordered_map<INT64, int> originalvalues;
std::unordered_map<INT64, int> originallvalues;
std::unordered_map<INT64, int> originalvalues2;
std::unordered_map<INT64, int> originallvalues2;

#include <mutex>

static std::mutex g_memMapsMutex;

bool AimNeckv21_Restore_Fix()
{
    std::lock_guard<std::mutex> lock(g_memMapsMutex);

    void* Handle = getProcessHandlebyProcessName(L"HD-Player.exe");
    if (!Handle) return false;

    size_t writes = 0;
    // Write chest addresses stored in originalvalues (pre-swap chest)
    for (const auto& kv : originalvalues)
    {
        INT64 addr = kv.first;
        int val = kv.second;
        if (writeBytes(Handle, (void*)addr, (unsigned char*)&val, sizeof(val)))
            ++writes;
        else
        {
            // optional: log failure for addr
        }
    }

    // Write head addresses stored in originallvalues (pre-swap head)
    for (const auto& kv : originallvalues)
    {
        INT64 addr = kv.first;
        int val = kv.second;
        if (writeBytes(Handle, (void*)addr, (unsigned char*)&val, sizeof(val)))
            ++writes;
        else
        {
            // optional: log failure for addr
        }
    }

    // If you also want to clear the post-swap maps (depends on desired semantics)
    // originalvalues2.clear();
    // originallvalues2.clear();

    std::ostringstream ss;
    ss << "Aimbot Head : Disabled";
    notificationSystem.AddNotification("NULL CHEATS", ss.str(), ImGui::GetColorU32(c::accent));
    MemoryLogs = ss.str();
    //Beep(2500, 300);
    freeHandle(Handle);
    return true;
}

bool AimNeckv21_Reapply_Fix()
{
    std::lock_guard<std::mutex> lock(g_memMapsMutex);

    void* Handle = getProcessHandlebyProcessName(L"HD-Player.exe");
    if (!Handle) return false;

    size_t writes = 0;

    // Use the post-swap chest addresses stored in originalvalues2
    for (const auto& kv : originalvalues2)
    {
        INT64 addr = kv.first;
        int val = kv.second;
        if (writeBytes(Handle, (void*)addr, (unsigned char*)&val, sizeof(val)))
            ++writes;
        else
        {
            // optional: log failure for addr
        }
    }

    // Use the post-swap head addresses stored in originallvalues2
    for (const auto& kv : originallvalues2)
    {
        INT64 addr = kv.first;
        int val = kv.second;
        if (writeBytes(Handle, (void*)addr, (unsigned char*)&val, sizeof(val)))
            ++writes;
        else
        {
            // optional: log failure for addr
        }
    }

    std::ostringstream ss;
    ss << "Aimbot Head : Enabled";
    notificationSystem.AddNotification("NULL CHEATS", ss.str(), ImGui::GetColorU32(c::accent));
    MemoryLogs = ss.str();
    //Beep(4000, 300);
    freeHandle(Handle);
    return true;
}

void AimNeckv21()
{
    GrejfeatureMem::setHighestThreadPriority();
    originalvalues.clear();
    originallvalues.clear();
    originalvalues2.clear();
    originallvalues2.clear();

    //Beep(3500, 500);

    notificationSystem.AddNotification("NULL CHEATS", "Aimbot Head : Applying", ImGui::GetColorU32(c::accent));
    MemoryLogs = "Aimbot Head : Applying";

    void* Handle = getProcessHandlebyProcessName(L"HD-player.exe");

    if (Handle != nullptr)
    {
        INT64 readOffset = 0x450;
        INT64 writeOffset = 0x44C;

        void* scanner = newScanner(Handle,
            ("01 ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? 01 ?? ?? ?? 01 ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? 01 ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? 01 ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? 01 01 01 01 ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? 01 ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? 01 ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? 01 ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? A5 43 00 00 00 ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? 80 BF ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? 80 BF"),
            true,
            false,
            Include,
            DontCare,
            Exclude,
            UltraFast + LastDigits,
            "010");

        unsigned long error = startScanner(scanner, 0);
        if (error == 0)
        {
            std::vector<uint64_t>* addrlist = (std::vector<uint64_t>*)scannerGetFounded(scanner);
            if (addrlist && !addrlist->empty())
            {
                for (const uint64_t& CurrentAddress : (*addrlist))
                {
                    unsigned char bytes[sizeof(int)];

                    INT64 addressToSave = CurrentAddress + writeOffset;
                    readBytesEx(Handle, (void*)addressToSave, bytes, sizeof(bytes));
                    int currentValue = *(int*)bytes;
                    originalvalues[addressToSave] = currentValue;

                    INT64 addressToSave9 = CurrentAddress + readOffset;
                    readBytesEx(Handle, (void*)addressToSave9, bytes, sizeof(bytes));
                    int currentValue9 = *(int*)bytes;
                    originallvalues[addressToSave9] = currentValue9;

                    INT64 headBytes = CurrentAddress + readOffset;
                    INT64 chestBytes = CurrentAddress + writeOffset;

                    readBytesEx(Handle, (void*)headBytes, bytes, sizeof(bytes));
                    int Read = *(int*)bytes;
                    readBytesEx(Handle, (void*)chestBytes, bytes, sizeof(bytes));
                    int read2 = *(int*)bytes;

                    writeBytes(Handle, (void*)chestBytes, (unsigned char*)&Read, sizeof(Read));
                    writeBytes(Handle, (void*)headBytes, (unsigned char*)&read2, sizeof(read2));

                    readBytesEx(Handle, (void*)addressToSave, bytes, sizeof(bytes));
                    originalvalues2[addressToSave] = *(int*)bytes;
                    readBytesEx(Handle, (void*)addressToSave9, bytes, sizeof(bytes));
                    originallvalues2[addressToSave9] = *(int*)bytes;
                }
                //Beep(4500, 500);

                std::ostringstream notifyText;
                notifyText << "Aimbot Head : Activated On " << addrlist->size() << " Players";

                notificationSystem.AddNotification("NULL CHEATS", notifyText.str(), ImGui::GetColorU32(c::accent));
                MemoryLogs = notifyText.str();
            }
            else
            {
                //Beep(800, 500);
                notificationSystem.AddNotification("NULL CHEATS", "Aimbot Head : Failed", ImGui::GetColorU32(c::accent));
                MemoryLogs = "Aimbot Head : Failed";
            }
        }
        else
        {
            //Beep(800, 500);
            std::ostringstream errorMsg;
            errorMsg << "Aimbot Head : Failed - " << getScannerErrorMessage(error);
            notificationSystem.AddNotification("NULL CHEATS", errorMsg.str(), ImGui::GetColorU32(c::accent));
            MemoryLogs = errorMsg.str();
        }
        destroyScanner(scanner);
        freeHandle(Handle);
    }
}

//void GlitchFire()
//{
//    GrejfeatureMem::setHighestThreadPriority();
//
//    //Beep(3500, 500);
//    notificationSystem.AddNotification("NULL CHEATS", "Glitch Fire : Applying", ImGui::GetColorU32(c::accent));
//    MemoryLogs = "Glitch Fire : Applying";
//
//    void* Handle = getProcessHandlebyProcessName(L"HD-Player.exe");
//
//    if (Handle != nullptr)
//    {
//
//        const char* findPattern = ("90 C1 00 00 70 41 01 00 00 00 00 00 C0 3F 00 00 00 3F 00 00 80 3F");
//        const char* replacePattern = ("90 C1 00 00 70 41 01 00 00 00 00 00 C0 00 00 00 00 3F 00 00 80 3F");
//
//        void* scanner = newScanner(Handle, findPattern, true, false, Include, DontCare, Exclude, UltraFast + LastDigits, "5A2");
//
//        unsigned long error = startScanner(scanner, 0);
//        if (error == 0)
//        {
//            std::vector<uint64_t>* addrlist = (std::vector<uint64_t>*)scannerGetFounded(scanner);
//            if (addrlist && !addrlist->empty())
//            {
//                std::vector<int> findBytes = parseAobPattern(findPattern);
//                std::vector<int> replaceBytes = parseAobPattern(replacePattern);
//                size_t limit = std::min(findBytes.size(), replaceBytes.size());
//                std::vector<std::pair<size_t, uint8_t>> ops;
//                for (size_t k = 0; k < limit; ++k)
//                {
//                    if (replaceBytes[k] != -1)
//                    {
//                        if (findBytes[k] == -1 || findBytes[k] != replaceBytes[k])
//                        {
//                            ops.emplace_back(k, (uint8_t)replaceBytes[k]);
//                        }
//                    }
//                }
//                for (const uint64_t& CurrentAddress : (*addrlist))
//                {
//                    for (const auto& op : ops)
//                    {
//                        BYTE b = op.second;
//                        writeBytes(Handle, (void*)(CurrentAddress + (INT64)op.first), &b, 1);
//                    }
//                }
//
//                //Beep(4500, 500);
//                std::ostringstream notifyText;
//                notifyText << "Glitch Fire : Activated";
//
//                notificationSystem.AddNotification("NULL CHEATS", notifyText.str(), ImGui::GetColorU32(c::accent));
//                MemoryLogs = notifyText.str();
//            }
//            else
//            {
//                //Beep(800, 500);
//                notificationSystem.AddNotification("NULL CHEATS", "Glitch Fire : Failed", ImGui::GetColorU32(c::accent));
//                MemoryLogs = "Glitch Fire : Failed";
//            }
//        }
//        else
//        {
//            //Beep(800, 500);
//            notificationSystem.AddNotification("NULL CHEATS", "Glitch Fire : Error!", ImGui::GetColorU32(c::accent));
//            MemoryLogs = "Glitch Fire : Error!";
//        }
//        destroyScanner(scanner);
//        freeHandle(Handle);
//    }
//}

void SniperSwitchy()
{
    GrejfeatureMem::setHighestThreadPriority();

    //Beep(3500, 500);
    notificationSystem.AddNotification("NULL CHEATS", "Sniper Switch Y : Applying", ImGui::GetColorU32(c::accent));
    MemoryLogs = "Sniper Switch Y : Applying";

    void* Handle = getProcessHandlebyProcessName(L"HD-Player.exe");

    if (Handle != nullptr)
    {

        const char* findPattern = ("80 3F 00 00 80 3F 0A D7 A3 3D 00 00 00 00 00 00 5C 43 00 00 90 42 00 00 B4 42 96 00 00 00 00 00 00 00 00 00 00 3F 00 00 80 3E 00 00 00 00 04 00 00 00 00 00 80 3F 00 00 20 41 00 00 34 42 01 00 00 00 01 00 00 00 00 00 00 00 00 00 00 00 00 00 80 3F 8F C2 35 3F 9A 99 99 3F 00 00 80 3F 00 00 00 00 00 00 80 3F 00 00 80 3F 00 00 80 3F 00 00 00 00 00 00 00 00 00 00 00 3F 00 00 00 00 00 00 00 00 00 00 00 00 00 00 80 3F 00 00 80 3F 00 00 80 3F ?? ?? ?? ?? 01 00 00 00 0A D7 23 3C CD CC CC 3D 9A 99 19 3F 1F 85 6B 3F 00 00 00 00 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 3F 00 00 00 3F");
        const char* replacePattern = ("80 3F 00 00 80 3F 0A D7 A3 3D 00 00 00 00 00 00 5C 43 00 00 90 42 00 00 B4 42 96 00 00 00 00 00 00 00 00 00 00 3A 00 00 80 3A 00 00 00 00 04 00 00 00 00 00 80 3F 00 00 20 41 00 00 34 42 01 00 00 00 01 00 00 00 00 00 00 00 00 00 00 00 00 00 80 3F 8F C2 35 3F 9A 99 99 3F 00 00 80 3F 00 00 00 00 00 00 80 3F 00 00 80 3F 00 00 80 3F 00 00 00 00 00 00 00 00 00 00 00 3F 00 00 00 00 00 00 00 00 00 00 00 00 00 00 80 3F 00 00 80 3F 00 00 80 3F ?? ?? ?? ?? 01 00 00 00 0A D7 23 3C CD CC CC 3D 9A 99 19 3F 1F 85 6B 3F 00 00 00 00 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 3F 00 00 00 3F");

        void* scanner = newScanner(Handle, findPattern, true, false, Include, DontCare, Exclude, UltraFast + LastDigits, "");

        unsigned long error = startScanner(scanner, 0);
        if (error == 0)
        {
            std::vector<uint64_t>* addrlist = (std::vector<uint64_t>*)scannerGetFounded(scanner);
            if (addrlist && !addrlist->empty())
            {
                std::vector<int> findBytes = parseAobPattern(findPattern);
                std::vector<int> replaceBytes = parseAobPattern(replacePattern);
                size_t limit = std::min(findBytes.size(), replaceBytes.size());
                std::vector<std::pair<size_t, uint8_t>> ops;
                for (size_t k = 0; k < limit; ++k)
                {
                    if (replaceBytes[k] != -1)
                    {
                        if (findBytes[k] == -1 || findBytes[k] != replaceBytes[k])
                        {
                            ops.emplace_back(k, (uint8_t)replaceBytes[k]);
                        }
                    }
                }
                for (const uint64_t& CurrentAddress : (*addrlist))
                {
                    for (const auto& op : ops)
                    {
                        BYTE b = op.second;
                        writeBytes(Handle, (void*)(CurrentAddress + (INT64)op.first), &b, 1);
                    }
                }

                //Beep(4500, 500);
                std::ostringstream notifyText;
                notifyText << "Sniper Switch Y : Activated";

                notificationSystem.AddNotification("NULL CHEATS", notifyText.str(), ImGui::GetColorU32(c::accent));
                MemoryLogs = notifyText.str();
            }
            else
            {
                //Beep(800, 500);
                notificationSystem.AddNotification("NULL CHEATS", "Sniper Switch Y : Failed", ImGui::GetColorU32(c::accent));
                MemoryLogs = "Sniper Switch Y : Failed";
            }
        }
        else
        {
            //Beep(800, 500);
            notificationSystem.AddNotification("NULL CHEATS", "Sniper Switch Y : Error!", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Sniper Switch Y : Error!";
        }
        destroyScanner(scanner);
        freeHandle(Handle);
    }
}

void SniperSwitch()
{
    GrejfeatureMem::setHighestThreadPriority();

    //Beep(3500, 500);
    notificationSystem.AddNotification("NULL CHEATS", "Sniper Switch : Applying", ImGui::GetColorU32(c::accent));
    MemoryLogs = "Sniper Switch : Applying";

    void* Handle = getProcessHandlebyProcessName(L"HD-Player.exe");

    if (Handle != nullptr)
    {

        const char* findPattern = ("3F 00 00 80 3E 00 00 00 00 04 00 00 00 00 00 80 3F 00 00 20 41 00 00 34 42 01 00 00 00 01 00 00 00 00 00 00 00 00 00 00 00 00 00 80 3F");
        const char* replacePattern = ("01 00 00 80 00 00 00 00 00 04 00 00 00 00 00 80 3F 00 00 20 41 00 00 34 42 01 00 00 00 01");

        void* scanner = newScanner(Handle, findPattern, true, false, Include, DontCare, Exclude, UltraFast + LastDigits, "");

        unsigned long error = startScanner(scanner, 0);
        if (error == 0)
        {
            std::vector<uint64_t>* addrlist = (std::vector<uint64_t>*)scannerGetFounded(scanner);
            if (addrlist && !addrlist->empty())
            {
                std::vector<int> findBytes = parseAobPattern(findPattern);
                std::vector<int> replaceBytes = parseAobPattern(replacePattern);
                size_t limit = std::min(findBytes.size(), replaceBytes.size());
                std::vector<std::pair<size_t, uint8_t>> ops;
                for (size_t k = 0; k < limit; ++k)
                {
                    if (replaceBytes[k] != -1)
                    {
                        if (findBytes[k] == -1 || findBytes[k] != replaceBytes[k])
                        {
                            ops.emplace_back(k, (uint8_t)replaceBytes[k]);
                        }
                    }
                }
                for (const uint64_t& CurrentAddress : (*addrlist))
                {
                    for (const auto& op : ops)
                    {
                        BYTE b = op.second;
                        writeBytes(Handle, (void*)(CurrentAddress + (INT64)op.first), &b, 1);
                    }
                }

                //Beep(4500, 500);
                std::ostringstream notifyText;
                notifyText << "Sniper Switch : Activated";

                notificationSystem.AddNotification("NULL CHEATS", notifyText.str(), ImGui::GetColorU32(c::accent));
                MemoryLogs = notifyText.str();
            }
            else
            {
                //Beep(800, 500);
                notificationSystem.AddNotification("NULL CHEATS", "Sniper Switch : Failed", ImGui::GetColorU32(c::accent));
                MemoryLogs = "Sniper Switch : Failed";
            }
        }
        else
        {
            //Beep(800, 500);
            notificationSystem.AddNotification("NULL CHEATS", "Sniper Switch : Error!", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Sniper Switch : Error!";
        }
        destroyScanner(scanner);
        freeHandle(Handle);
    }
}

void M82BSwitch()
{
    GrejfeatureMem::setHighestThreadPriority();

    //Beep(3500, 500);
    notificationSystem.AddNotification("NULL CHEATS", "M82B Switch : Applying", ImGui::GetColorU32(c::accent));
    MemoryLogs = "M82B Switch : Applying";

    void* Handle = getProcessHandlebyProcessName(L"HD-Player.exe");

    if (Handle != nullptr)
    {

        const char* findPattern = ("3F 00 00 80 3E 00 00 00 00 04 00 00 00 00 00 80 3F 00 00 20 41 00 00 34 42 01 00 00 00 01 00 00 00 00 00 00 00 00 00 00 00 00 00 80 3F 9A 99 19 3F CD CC 8C 3F 00 00 80 3F 00 00 00 00 66 66 66 3F 00 00 80 3F 00 00 80 3F 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 80 3F 00 00 80 3F 00 00 80 3F 00 00 00 00 01 00 00 00 0A D7 23 3C CD CC CC 3D 9A 99 19 3F 1F 85 6B 3F 00 00 00 00 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 3F 00 00 00 3F 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00");
        const char* replacePattern = ("3A 00 00 80 3A 00 00 00 00 04 00 00 00 00 00 80 3F 00 00 20 41 00 00 34 42 01 00 00 00 01 00 00 00 00 00 00 00 00 00 00 00 00 00 80 3F 9A 99 19 3F CD CC 8C 3F 00 00 80 3F 00 00 00 00 66 66 66 3F 00 00 80 3F 00 00 80 3F 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 80 3F 00 00 80 3F 00 00 80 3F 00 00 00 00 01 00 00 00 0A D7 23 3C CD CC CC 3D 9A 99 19 3F 1F 85 6B 3F 00 00 00 00 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 3F 00 00 00 3F 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00");

        void* scanner = newScanner(Handle, findPattern, true, false, Include, DontCare, Exclude, UltraFast + LastDigits, "");

        unsigned long error = startScanner(scanner, 0);
        if (error == 0)
        {
            std::vector<uint64_t>* addrlist = (std::vector<uint64_t>*)scannerGetFounded(scanner);
            if (addrlist && !addrlist->empty())
            {
                std::vector<int> findBytes = parseAobPattern(findPattern);
                std::vector<int> replaceBytes = parseAobPattern(replacePattern);
                size_t limit = std::min(findBytes.size(), replaceBytes.size());
                std::vector<std::pair<size_t, uint8_t>> ops;
                for (size_t k = 0; k < limit; ++k)
                {
                    if (replaceBytes[k] != -1)
                    {
                        if (findBytes[k] == -1 || findBytes[k] != replaceBytes[k])
                        {
                            ops.emplace_back(k, (uint8_t)replaceBytes[k]);
                        }
                    }
                }
                for (const uint64_t& CurrentAddress : (*addrlist))
                {
                    for (const auto& op : ops)
                    {
                        BYTE b = op.second;
                        writeBytes(Handle, (void*)(CurrentAddress + (INT64)op.first), &b, 1);
                    }
                }

                //Beep(4500, 500);
                std::ostringstream notifyText;
                notifyText << "M82B Switch : Activated";

                notificationSystem.AddNotification("NULL CHEATS", notifyText.str(), ImGui::GetColorU32(c::accent));
                MemoryLogs = notifyText.str();
            }
            else
            {
                //Beep(800, 500);
                notificationSystem.AddNotification("NULL CHEATS", "M82B Switch : Failed", ImGui::GetColorU32(c::accent));
                MemoryLogs = "M82B Switch : Failed";
            }
        }
        else
        {
            //Beep(800, 500);
            notificationSystem.AddNotification("NULL CHEATS", "M82B Switch : Error!", ImGui::GetColorU32(c::accent));
            MemoryLogs = "M82B Switch : Error!";
        }
        destroyScanner(scanner);
        freeHandle(Handle);
    }
}

void ZeroRecoil()
{
    GrejfeatureMem::setHighestThreadPriority();

    //Beep(3500, 500);
    notificationSystem.AddNotification("NULL CHEATS", "Zero Recoil : Applying", ImGui::GetColorU32(c::accent));
    MemoryLogs = "Zero Recoil : Applying";

    void* Handle = getProcessHandlebyProcessName(L"HD-Player.exe");

    if (Handle != nullptr)
    {

        const char* findPattern = ("81 EE 10 0A 10 EE 10 8C BD E8 00 00 7A 44 F0");
        const char* replacePattern = ("81 EE 10 0A 10 EE 10 8C BD E8 00 00 00 00 F0");

        void* scanner = newScanner(Handle, findPattern, true, false, Include, DontCare, Exclude, UltraFast + LastDigits, "");

        unsigned long error = startScanner(scanner, 0);
        if (error == 0)
        {
            std::vector<uint64_t>* addrlist = (std::vector<uint64_t>*)scannerGetFounded(scanner);
            if (addrlist && !addrlist->empty())
            {
                std::vector<int> findBytes = parseAobPattern(findPattern);
                std::vector<int> replaceBytes = parseAobPattern(replacePattern);
                size_t limit = std::min(findBytes.size(), replaceBytes.size());
                std::vector<std::pair<size_t, uint8_t>> ops;
                for (size_t k = 0; k < limit; ++k)
                {
                    if (replaceBytes[k] != -1)
                    {
                        if (findBytes[k] == -1 || findBytes[k] != replaceBytes[k])
                        {
                            ops.emplace_back(k, (uint8_t)replaceBytes[k]);
                        }
                    }
                }
                for (const uint64_t& CurrentAddress : (*addrlist))
                {
                    for (const auto& op : ops)
                    {
                        BYTE b = op.second;
                        writeBytes(Handle, (void*)(CurrentAddress + (INT64)op.first), &b, 1);
                    }
                }

                //Beep(4500, 500);
                std::ostringstream notifyText;
                notifyText << "Zero Recoil : Activated";

                notificationSystem.AddNotification("NULL CHEATS", notifyText.str(), ImGui::GetColorU32(c::accent));
                MemoryLogs = notifyText.str();
            }
            else
            {
                //Beep(800, 500);
                notificationSystem.AddNotification("NULL CHEATS", "Zero Recoil : Failed", ImGui::GetColorU32(c::accent));
                MemoryLogs = "Zero Recoil : Failed";
            }
        }
        else
        {
            //Beep(800, 500);
            notificationSystem.AddNotification("NULL CHEATS", "Zero Recoil : Error!", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Zero Recoil : Error!";
        }
        destroyScanner(scanner);
        freeHandle(Handle);
    }
}

void SpeedHackoff()
{
    GrejfeatureMem::setHighestThreadPriority();

    //Beep(3500, 500);
    notificationSystem.AddNotification("NULL CHEATS", "Speed Hack  : Applying", ImGui::GetColorU32(c::accent));
    MemoryLogs = "Speed Hack  : Applying";

    void* Handle = getProcessHandlebyProcessName(L"HD-Player.exe");

    if (Handle != nullptr)
    {

        const char* findPattern = ("E3 A5 9B 3C E3 A5 9B 3C 02 2B 07 3D 00 00 00 00 9B 6C");
        const char* replacePattern = ("02 2B 07 3D 02 2B 07 3D 02 2B 07 3D 00 00 00 00 9B 6C");

        void* scanner = newScanner(Handle, findPattern, true, false, Include, DontCare, Exclude, UltraFast + LastDigits, "D08");

        unsigned long error = startScanner(scanner, 0);
        if (error == 0)
        {
            std::vector<uint64_t>* addrlist = (std::vector<uint64_t>*)scannerGetFounded(scanner);
            if (addrlist && !addrlist->empty())
            {
                // Parse both find and replace patterns to track wildcards
                std::vector<int> findBytes = parseAobPattern(findPattern);
                std::vector<int> replaceBytes = parseAobPattern(replacePattern);

                // Ensure replace pattern size matches find pattern size (use find pattern size as base)
                if (replaceBytes.size() != findBytes.size())
                {
                    replaceBytes.resize(findBytes.size(), -1); // Pad with wildcards if needed
                }

                std::vector<uint8_t> replaceTemplate(replaceBytes.size());
                bool hasWildcardsInReplace = false;
                bool hasWildcardsInFind = false;

                // Check for wildcards in both patterns
                for (size_t k = 0; k < findBytes.size(); ++k)
                {
                    if (findBytes[k] == -1)
                        hasWildcardsInFind = true;
                }

                // Pre-build replacement template
                for (size_t k = 0; k < replaceBytes.size(); ++k)
                {
                    if (replaceBytes[k] != -1)
                        replaceTemplate[k] = (uint8_t)replaceBytes[k];
                    else
                        hasWildcardsInReplace = true;
                }

                for (const uint64_t& CurrentAddress : (*addrlist))
                {
                    // Read original bytes from memory (use find pattern size as it's what was scanned)
                    unsigned char originalBytes[256];
                    SIZE_T bytesRead = 0;
                    size_t patternSize = findBytes.size();

                    // Always read memory to handle wildcards properly
                    bool memoryRead = ReadProcessMemory((HANDLE)Handle, (void*)CurrentAddress, originalBytes, (SIZE_T)patternSize, &bytesRead) && bytesRead >= patternSize;

                    std::vector<uint8_t> actualReplaceData = replaceTemplate;

                    if (memoryRead)
                    {
                        // First: Preserve bytes from find pattern wildcard positions
                        // If find pattern had wildcards at position k, preserve original byte at that position
                        for (size_t k = 0; k < findBytes.size() && k < replaceBytes.size(); ++k)
                        {
                            if (findBytes[k] == -1) // Find pattern had wildcard here
                            {
                                actualReplaceData[k] = originalBytes[k]; // Preserve original byte
                            }
                        }

                        // Second: Fill replace pattern wildcards with original bytes
                        if (hasWildcardsInReplace)
                        {
                            for (size_t k = 0; k < replaceBytes.size(); ++k)
                            {
                                if (replaceBytes[k] == -1) // Replace pattern has wildcard here
                                {
                                    // Only fill if find pattern didn't have wildcard at this position
                                    // (if find had wildcard, we already preserved it above)
                                    if (k >= findBytes.size() || findBytes[k] != -1)
                                    {
                                        actualReplaceData[k] = originalBytes[k];
                                    }
                                }
                            }
                        }
                    }
                    else
                    {
                        // Memory read failed
                        if (!hasWildcardsInReplace && !hasWildcardsInFind)
                        {
                            // No wildcards - use template directly
                            actualReplaceData = replaceTemplate;
                        }
                        // If wildcards exist but memory read failed, we still write template (may have issues but better than nothing)
                    }

                    // Always write the replacement data
                    writeBytes(Handle, (void*)CurrentAddress, actualReplaceData.data(), actualReplaceData.size());
                }

                //Beep(4500, 500);
                std::ostringstream notifyText;
                notifyText << "Speed Hack  : Activated";

                notificationSystem.AddNotification("NULL CHEATS", notifyText.str(), ImGui::GetColorU32(c::accent));
                MemoryLogs = notifyText.str();
            }
            else
            {
                //Beep(800, 500);
                notificationSystem.AddNotification("NULL CHEATS", "Speed Hack  : Failed", ImGui::GetColorU32(c::accent));
                MemoryLogs = "Speed Hack  : Failed";
            }
        }
        else
        {
            //Beep(800, 500);
            notificationSystem.AddNotification("NULL CHEATS", "Speed Hack : Error!", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Speed Hack  : Error!";
        }
        destroyScanner(scanner);
        freeHandle(Handle);
    }
}

void SpeedHack()
{
    GrejfeatureMem::setHighestThreadPriority();

    //Beep(3500, 500);
    notificationSystem.AddNotification("NULL CHEATS", "Speed Hack  : Applying", ImGui::GetColorU32(c::accent));
    MemoryLogs = "Speed Hack  : Applying";

    void* Handle = getProcessHandlebyProcessName(L"HD-Player.exe");

    if (Handle != nullptr)
    {

        const char* findPattern = ("02 2B 07 3D 02 2B 07 3D 02 2B 07 3D 00 00 00 00 9B 6C");
        const char* replacePattern = ("E3 A5 9B 3C E3 A5 9B 3C 02 2B 07 3D 00 00 00 00 9B 6C");

        void* scanner = newScanner(Handle, findPattern, true, false, Include, DontCare, Exclude, UltraFast + LastDigits, "D08");

        unsigned long error = startScanner(scanner, 0);
        if (error == 0)
        {
            std::vector<uint64_t>* addrlist = (std::vector<uint64_t>*)scannerGetFounded(scanner);
            if (addrlist && !addrlist->empty())
            {
                // Parse both find and replace patterns to track wildcards
                std::vector<int> findBytes = parseAobPattern(findPattern);
                std::vector<int> replaceBytes = parseAobPattern(replacePattern);

                // Ensure replace pattern size matches find pattern size (use find pattern size as base)
                if (replaceBytes.size() != findBytes.size())
                {
                    replaceBytes.resize(findBytes.size(), -1); // Pad with wildcards if needed
                }

                std::vector<uint8_t> replaceTemplate(replaceBytes.size());
                bool hasWildcardsInReplace = false;
                bool hasWildcardsInFind = false;

                // Check for wildcards in both patterns
                for (size_t k = 0; k < findBytes.size(); ++k)
                {
                    if (findBytes[k] == -1)
                        hasWildcardsInFind = true;
                }

                // Pre-build replacement template
                for (size_t k = 0; k < replaceBytes.size(); ++k)
                {
                    if (replaceBytes[k] != -1)
                        replaceTemplate[k] = (uint8_t)replaceBytes[k];
                    else
                        hasWildcardsInReplace = true;
                }

                for (const uint64_t& CurrentAddress : (*addrlist))
                {
                    // Read original bytes from memory (use find pattern size as it's what was scanned)
                    unsigned char originalBytes[256];
                    SIZE_T bytesRead = 0;
                    size_t patternSize = findBytes.size();

                    // Always read memory to handle wildcards properly
                    bool memoryRead = ReadProcessMemory((HANDLE)Handle, (void*)CurrentAddress, originalBytes, (SIZE_T)patternSize, &bytesRead) && bytesRead >= patternSize;

                    std::vector<uint8_t> actualReplaceData = replaceTemplate;

                    if (memoryRead)
                    {
                        // First: Preserve bytes from find pattern wildcard positions
                        // If find pattern had wildcards at position k, preserve original byte at that position
                        for (size_t k = 0; k < findBytes.size() && k < replaceBytes.size(); ++k)
                        {
                            if (findBytes[k] == -1) // Find pattern had wildcard here
                            {
                                actualReplaceData[k] = originalBytes[k]; // Preserve original byte
                            }
                        }

                        // Second: Fill replace pattern wildcards with original bytes
                        if (hasWildcardsInReplace)
                        {
                            for (size_t k = 0; k < replaceBytes.size(); ++k)
                            {
                                if (replaceBytes[k] == -1) // Replace pattern has wildcard here
                                {
                                    // Only fill if find pattern didn't have wildcard at this position
                                    // (if find had wildcard, we already preserved it above)
                                    if (k >= findBytes.size() || findBytes[k] != -1)
                                    {
                                        actualReplaceData[k] = originalBytes[k];
                                    }
                                }
                            }
                        }
                    }
                    else
                    {
                        // Memory read failed
                        if (!hasWildcardsInReplace && !hasWildcardsInFind)
                        {
                            // No wildcards - use template directly
                            actualReplaceData = replaceTemplate;
                        }
                        // If wildcards exist but memory read failed, we still write template (may have issues but better than nothing)
                    }

                    // Always write the replacement data
                    writeBytes(Handle, (void*)CurrentAddress, actualReplaceData.data(), actualReplaceData.size());
                }

                //Beep(4500, 500);
                std::ostringstream notifyText;
                notifyText << "Speed Hack  : Activated";

                notificationSystem.AddNotification("NULL CHEATS", notifyText.str(), ImGui::GetColorU32(c::accent));
                MemoryLogs = notifyText.str();
            }
            else
            {
                //Beep(800, 500);
                notificationSystem.AddNotification("NULL CHEATS", "Speed Hack  : Failed", ImGui::GetColorU32(c::accent));
                MemoryLogs = "Speed Hack  : Failed";
            }
        }
        else
        {
            //Beep(800, 500);
            notificationSystem.AddNotification("NULL CHEATS", "Speed Hack : Error!", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Speed Hack  : Error!";
        }
        destroyScanner(scanner);
        freeHandle(Handle);
    }
}

void ResetGuest()
{
    GrejfeatureMem::setHighestThreadPriority();

    //Beep(3500, 500);
    notificationSystem.AddNotification("NULL CHEATS", "Reset Guest : Applying", ImGui::GetColorU32(c::accent));
    MemoryLogs = "Reset Guest : Applying";

    void* Handle = getProcessHandlebyProcessName(L"HD-Player.exe");

    if (Handle != nullptr)
    {

        const char* findPattern = ("10 4C 2D E9 08 B0 8D E2 0C 01 9F E5 00 00 8F E0 00 00 D0 E5 00 00 50 E3 06 00 00 1A FC 00 9F E5 00 00 9F E7 00 00 90 E5 70 9C D4 EB F0 00 9F E5 01 10 A0 E3 00 10 CF E7");
        const char* replacePattern = ("01 00 A0 E3 1E FF 2F E1 0C 01 9F E5 00 00 8F E0 00 00 D0 E5 00 00 50 E3 06 00 00 1A FC 00 9F E5 00 00 9F E7 00 00 90 E5 70 9C D4 EB F0 00 9F E5 01 10 A0 E3 00 10 CF E7");

        void* scanner = newScanner(Handle, findPattern, true, false, Include, DontCare, Exclude, UltraFast + LastDigits, "288");

        unsigned long error = startScanner(scanner, 0);
        if (error == 0)
        {
            std::vector<uint64_t>* addrlist = (std::vector<uint64_t>*)scannerGetFounded(scanner);
            if (addrlist && !addrlist->empty())
            {
                // Parse both find and replace patterns to track wildcards
                std::vector<int> findBytes = parseAobPattern(findPattern);
                std::vector<int> replaceBytes = parseAobPattern(replacePattern);

                // Ensure replace pattern size matches find pattern size (use find pattern size as base)
                if (replaceBytes.size() != findBytes.size())
                {
                    replaceBytes.resize(findBytes.size(), -1); // Pad with wildcards if needed
                }

                std::vector<uint8_t> replaceTemplate(replaceBytes.size());
                bool hasWildcardsInReplace = false;
                bool hasWildcardsInFind = false;

                // Check for wildcards in both patterns
                for (size_t k = 0; k < findBytes.size(); ++k)
                {
                    if (findBytes[k] == -1)
                        hasWildcardsInFind = true;
                }

                // Pre-build replacement template
                for (size_t k = 0; k < replaceBytes.size(); ++k)
                {
                    if (replaceBytes[k] != -1)
                        replaceTemplate[k] = (uint8_t)replaceBytes[k];
                    else
                        hasWildcardsInReplace = true;
                }

                for (const uint64_t& CurrentAddress : (*addrlist))
                {
                    // Read original bytes from memory (use find pattern size as it's what was scanned)
                    unsigned char originalBytes[256];
                    SIZE_T bytesRead = 0;
                    size_t patternSize = findBytes.size();

                    // Always read memory to handle wildcards properly
                    bool memoryRead = ReadProcessMemory((HANDLE)Handle, (void*)CurrentAddress, originalBytes, (SIZE_T)patternSize, &bytesRead) && bytesRead >= patternSize;

                    std::vector<uint8_t> actualReplaceData = replaceTemplate;

                    if (memoryRead)
                    {
                        // First: Preserve bytes from find pattern wildcard positions
                        // If find pattern had wildcards at position k, preserve original byte at that position
                        for (size_t k = 0; k < findBytes.size() && k < replaceBytes.size(); ++k)
                        {
                            if (findBytes[k] == -1) // Find pattern had wildcard here
                            {
                                actualReplaceData[k] = originalBytes[k]; // Preserve original byte
                            }
                        }

                        // Second: Fill replace pattern wildcards with original bytes
                        if (hasWildcardsInReplace)
                        {
                            for (size_t k = 0; k < replaceBytes.size(); ++k)
                            {
                                if (replaceBytes[k] == -1) // Replace pattern has wildcard here
                                {
                                    // Only fill if find pattern didn't have wildcard at this position
                                    // (if find had wildcard, we already preserved it above)
                                    if (k >= findBytes.size() || findBytes[k] != -1)
                                    {
                                        actualReplaceData[k] = originalBytes[k];
                                    }
                                }
                            }
                        }
                    }
                    else
                    {
                        // Memory read failed
                        if (!hasWildcardsInReplace && !hasWildcardsInFind)
                        {
                            // No wildcards - use template directly
                            actualReplaceData = replaceTemplate;
                        }
                        // If wildcards exist but memory read failed, we still write template (may have issues but better than nothing)
                    }

                    // Always write the replacement data
                    writeBytes(Handle, (void*)CurrentAddress, actualReplaceData.data(), actualReplaceData.size());
                }

                //Beep(4500, 500);
                std::ostringstream notifyText;
                notifyText << "Reset Guest : Activated";

                notificationSystem.AddNotification("NULL CHEATS", notifyText.str(), ImGui::GetColorU32(c::accent));
                MemoryLogs = notifyText.str();
            }
            else
            {
                //Beep(800, 500);
                notificationSystem.AddNotification("NULL CHEATS", "Reset Guest : Failed", ImGui::GetColorU32(c::accent));
                MemoryLogs = "Reset Guest : Failed";
            }
        }
        else
        {
            //Beep(800, 500);
            notificationSystem.AddNotification("NULL CHEATS", "Reset Guest : Error!", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Reset Guest : Error!";
        }
        destroyScanner(scanner);
        freeHandle(Handle);
    }
}

void FemaleFix1()
{
    GrejfeatureMem::setHighestThreadPriority();

    //Beep(3500, 500);
    notificationSystem.AddNotification("NULL CHEATS", "Female Fix : Applying", ImGui::GetColorU32(c::accent));
    MemoryLogs = "Female Fix : Applying";

    void* Handle = getProcessHandlebyProcessName(L"HD-Player.exe");

    if (Handle != nullptr)
    {

        const char* findPattern = ("6d 00 00 00 f2 a9 06 06 d3 72 17 06 41 23 05 06 45 23 05 06 47 23 05 06 48 23 05 06 49 23 05 06 4a 23 05 06 4c 23 05 06 4d 23 05 06 4e 23 05 06 50 23 05 06 51 23 05 06 52 23 05 06 53 23 05 06 54 23 05 06 55 23 05 06 56 23 05 06 58 23 05 06 59 23 05 06 5a 23 05 06 5b 23 05 06 5c 23 05 06 84 65 14 06 86 65 14 06 87 65 14 06 88 65 14 06 89 65 14 06 8a 65 14 06 8b 65 14 06 8d 65 14 06 8e 65 14 06 91 65 14 06 92 65 14 06 93 65 14 06 95 65 14 06 96 65 14 06 97 65 14 06 98 65 14 06 99 65 14 06 9a 65 14 06 9c 65 14 06 9d 65 14 06 9e 65 14 06 9f 65 14 06 a0 65 14 06 a1 65 14 06 a2 65 14 06 a3 65 14 06 a4 65 14 06 a5 65 14 06 a6 65 14 06 a7 65 14 06 a8 65 14 06 c2 a7 23 06 c3 a7 23 06 c4 a7 23 06 a9 65 14 06 ac 65 14 06 ad 65 14 06 ae 65 14 06 78 b3 12 06 7f 65 14 06 71 23 05 06 72 23 05 06 b3 65 14 06 46 23 05 06 4f 23 05 06 85 65 14 06 9b 65 14 06 4b 23 05 06 57 23 05 06 8c 65 14 06 94 65 14 06 8f 65 14 06 ab 65 14 06 90 65 14 06");
        const char* replacePattern = ("6d 00 00 00 f2 a9 06 06 d3 72 17 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 84 65 14 06 86 65 14 06 87 65 14 06 88 65 14 06 89 65 14 06 8a 65 14 06 8b 65 14 06 8d 65 14 06 8e 65 14 06 91 65 14 06 92 65 14 06 93 65 14 06 95 65 14 06 96 65 14 06 97 65 14 06 98 65 14 06 99 65 14 06 9a 65 14 06 9c 65 14 06 9d 65 14 06 9e 65 14 06 9f 65 14 06 a0 65 14 06 a1 65 14 06 a2 65 14 06 a3 65 14 06 a4 65 14 06 a5 65 14 06 a6 65 14 06 a7 65 14 06 a8 65 14 06 c2 a7 23 06 c3 a7 23 06 c4 a7 23 06 a9 65 14 06 ac 65 14 06 ad 65 14 06 ae 65 14 06 78 b3 12 06 85 65 14 06 85 65 14 06 72 23 05 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 85 65 14 06 57 65 14 06 8c 65 14 06 8f 65 14 06 8f 65 14 06 ab 65 14 06 aa 65 14 06");

        void* scanner = newScanner(Handle, findPattern, true, false, Include, DontCare, Exclude, LastDigits, "");

        unsigned long error = startScanner(scanner, 0);
        if (error == 0)
        {
            std::vector<uint64_t>* addrlist = (std::vector<uint64_t>*)scannerGetFounded(scanner);
            if (addrlist && !addrlist->empty())
            {
                // Parse both find and replace patterns to track wildcards
                std::vector<int> findBytes = parseAobPattern(findPattern);
                std::vector<int> replaceBytes = parseAobPattern(replacePattern);

                // Ensure replace pattern size matches find pattern size (use find pattern size as base)
                if (replaceBytes.size() != findBytes.size())
                {
                    replaceBytes.resize(findBytes.size(), -1); // Pad with wildcards if needed
                }

                std::vector<uint8_t> replaceTemplate(replaceBytes.size());
                bool hasWildcardsInReplace = false;
                bool hasWildcardsInFind = false;

                // Check for wildcards in both patterns
                for (size_t k = 0; k < findBytes.size(); ++k)
                {
                    if (findBytes[k] == -1)
                        hasWildcardsInFind = true;
                }

                // Pre-build replacement template
                for (size_t k = 0; k < replaceBytes.size(); ++k)
                {
                    if (replaceBytes[k] != -1)
                        replaceTemplate[k] = (uint8_t)replaceBytes[k];
                    else
                        hasWildcardsInReplace = true;
                }

                for (const uint64_t& CurrentAddress : (*addrlist))
                {
                    // Read original bytes from memory (use find pattern size as it's what was scanned)
                    unsigned char originalBytes[256];
                    SIZE_T bytesRead = 0;
                    size_t patternSize = findBytes.size();

                    // Always read memory to handle wildcards properly
                    bool memoryRead = ReadProcessMemory((HANDLE)Handle, (void*)CurrentAddress, originalBytes, (SIZE_T)patternSize, &bytesRead) && bytesRead >= patternSize;

                    std::vector<uint8_t> actualReplaceData = replaceTemplate;

                    if (memoryRead)
                    {
                        // First: Preserve bytes from find pattern wildcard positions
                        // If find pattern had wildcards at position k, preserve original byte at that position
                        for (size_t k = 0; k < findBytes.size() && k < replaceBytes.size(); ++k)
                        {
                            if (findBytes[k] == -1) // Find pattern had wildcard here
                            {
                                actualReplaceData[k] = originalBytes[k]; // Preserve original byte
                            }
                        }

                        // Second: Fill replace pattern wildcards with original bytes
                        if (hasWildcardsInReplace)
                        {
                            for (size_t k = 0; k < replaceBytes.size(); ++k)
                            {
                                if (replaceBytes[k] == -1) // Replace pattern has wildcard here
                                {
                                    // Only fill if find pattern didn't have wildcard at this position
                                    // (if find had wildcard, we already preserved it above)
                                    if (k >= findBytes.size() || findBytes[k] != -1)
                                    {
                                        actualReplaceData[k] = originalBytes[k];
                                    }
                                }
                            }
                        }
                    }
                    else
                    {
                        // Memory read failed
                        if (!hasWildcardsInReplace && !hasWildcardsInFind)
                        {
                            // No wildcards - use template directly
                            actualReplaceData = replaceTemplate;
                        }
                        // If wildcards exist but memory read failed, we still write template (may have issues but better than nothing)
                    }

                    // Always write the replacement data
                    writeBytes(Handle, (void*)CurrentAddress, actualReplaceData.data(), actualReplaceData.size());
                }

                //Beep(4500, 500);
                std::ostringstream notifyText;
                notifyText << "Female Fix : Activated";

                notificationSystem.AddNotification("NULL CHEATS", notifyText.str(), ImGui::GetColorU32(c::accent));
                MemoryLogs = notifyText.str();
            }
            else
            {
                //Beep(800, 500);
                notificationSystem.AddNotification("NULL CHEATS", "Female Fix : Failed", ImGui::GetColorU32(c::accent));
                MemoryLogs = "Female Fix : Failed";
            }
        }
        else
        {
            //Beep(800, 500);
            notificationSystem.AddNotification("NULL CHEATS", "Female Fix : Error!", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Female Fix : Error!";
        }
        destroyScanner(scanner);
        freeHandle(Handle);
    }
}

std::vector<INT64> bytesawm;
void SaveScope()
{
    GrejfeatureMem::setHighestThreadPriority();

    bytesawm.clear();

    //Beep(3500, 500);
    notificationSystem.AddNotification("NULL CHEATS", "Sniper Scope : Applying", ImGui::GetColorU32(c::accent));
    MemoryLogs = "Sniper Scope : Applying";

    void* Handle = getProcessHandlebyProcessName(L"HD-player");

    if (Handle != nullptr)
    {

        void* scanner = newScanner(Handle,
            ("FF FF FF FF 08 00 00 00 00 00 60 40 CD CC 8C 3F 8F C2 F5 3C CD CC CC 3D 06 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 80 3F 33 33 13 40"),
            true,
            false,
            Include,
            DontCare,
            Exclude,
            UltraFast,
            "");

        unsigned long error = startScanner(scanner, 0);
        if (error == 0)
        {
            std::vector<uint64_t>* addrlist = (std::vector<uint64_t>*)scannerGetFounded(scanner);
            if (addrlist && !addrlist->empty())
            {
                for (const uint64_t& addr : (*addrlist))
                {
                    bytesawm.push_back((INT64)addr);
                }

                //Beep(4500, 500);
                std::ostringstream notifyText;
                notifyText << "Sniper Scope : Activated";

                notificationSystem.AddNotification("NULL CHEATS", notifyText.str(), ImGui::GetColorU32(c::accent));
                MemoryLogs = notifyText.str();
            }
            else
            {
                //Beep(800, 500);
                notificationSystem.AddNotification("NULL CHEATS", "Sniper Scope : Failed", ImGui::GetColorU32(c::accent));
                MemoryLogs = "Sniper Scope : Failed";
            }
        }
        else
        {
            //Beep(800, 500);
            notificationSystem.AddNotification("NULL CHEATS", "Sniper Scope : Error!", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Sniper Scope : Error!";
        }
        destroyScanner(scanner);
        freeHandle(Handle);
    }
}

void EnableScope() {
    void* Handle = getProcessHandlebyProcessName(L"HD-player");
    if (!Handle || bytesawm.empty()) return;

    std::vector<BYTE> replace1 = { 0xff, 0xff };
    for (const auto& address : bytesawm)
    {
        writeBytes(Handle, (void*)(address + 30L), replace1.data(), 2);
    }

    freeHandle(Handle);
}

void DisableScope() {
    void* Handle = getProcessHandlebyProcessName(L"HD-player");
    if (!Handle || bytesawm.empty()) return;

    std::vector<BYTE> replace1 = { 0x00, 0x00 };
    for (const auto& address : bytesawm)
    {
        writeBytes(Handle, (void*)(address + 30L), replace1.data(), 2);
    }

    freeHandle(Handle);
}

//SPEED HACK

std::vector<INT64> SpeedHackBytes;
void LoadSpeedHack()
{
    GrejfeatureMem::setHighestThreadPriority();

    SpeedHackBytes.clear();

    //Beep(3500, 500);
    notificationSystem.AddNotification("NULL CHEATS", "Speed Hack : Applying", ImGui::GetColorU32(c::accent));
    MemoryLogs = "Speed Hack : Applying";

    void* Handle = getProcessHandlebyProcessName(L"HD-Player.exe");

    if (Handle != nullptr)
    {

        void* scanner = newScanner(Handle,
            ("02 2B 07 3D 02 2B 07 3D 02 2B 07 3D 00 00 00 00 9B 6C"),
            true,
            false,
            Include,
            DontCare,
            Exclude,
            UltraFast,
            "");

        unsigned long error = startScanner(scanner, 0);
        if (error == 0)
        {
            std::vector<uint64_t>* addrlist = (std::vector<uint64_t>*)scannerGetFounded(scanner);
            if (addrlist && !addrlist->empty())
            {
                for (const uint64_t& addr : (*addrlist))
                {
                    SpeedHackBytes.push_back((INT64)addr);
                }

                //Beep(4500, 500);
                std::ostringstream notifyText;
                notifyText << "Speed Hack : Loaded";

                notificationSystem.AddNotification("NULL CHEATS", notifyText.str(), ImGui::GetColorU32(c::accent));
                MemoryLogs = notifyText.str();
            }
            else
            {
                //Beep(800, 500);
                notificationSystem.AddNotification("NULL CHEATS", "Speed Hack : Failed", ImGui::GetColorU32(c::accent));
                MemoryLogs = "Speed Hack : Failed";
            }
        }
        else
        {
            //Beep(800, 500);
            notificationSystem.AddNotification("NULL CHEATS", "Speed Hack : Error!", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Speed Hack : Error!";
        }
        destroyScanner(scanner);
        freeHandle(Handle);
    }
}

void EnableSpeedHack() {
    void* Handle = getProcessHandlebyProcessName(L"HD-Player.exe");
    if (!Handle || SpeedHackBytes.empty()) return;

    std::vector<BYTE> replace1 = { 0xE3, 0xA5, 0x9B, 0x3C, 0xE3, 0xA5, 0x9B, 0x3C };
    for (const auto& address : SpeedHackBytes)
    {
        writeBytes(Handle, (void*)(address + 0L), replace1.data(), 8);
        //Beep(1000, 100);
        notificationSystem.AddNotification("NULL CHEATS", "Speed Hack : On", ImGui::GetColorU32(c::accent));
        MemoryLogs = "Speed Hack : On";
    }

    freeHandle(Handle);
}

void DisableSpeedHack() {
    void* Handle = getProcessHandlebyProcessName(L"HD-Player.exe");
    if (!Handle || SpeedHackBytes.empty()) return;

    std::vector<BYTE> replace1 = { 0x02, 0x2B, 0x07, 0x3D, 0x02, 0x2B, 0x07, 0x3D };
    for (const auto& address : SpeedHackBytes)
    {
        writeBytes(Handle, (void*)(address + 0L), replace1.data(), 8);
        //Beep(300, 100);
        notificationSystem.AddNotification("NULL CHEATS", "Speed Hack : Off", ImGui::GetColorU32(c::accent));
        MemoryLogs = "Speed Hack : Off";
    }

    freeHandle(Handle);
}

// Camera Hack System

std::vector<INT64> CameraHackBytes;
void LoadCameraHack()
{
    GrejfeatureMem::setHighestThreadPriority();

    CameraHackBytes.clear();

    //Beep(3500, 500);
    notificationSystem.AddNotification("NULL CHEATS", "Camera Hack : Applying", ImGui::GetColorU32(c::accent));
    MemoryLogs = "Camera Hack : Applying";

    void* Handle = getProcessHandlebyProcessName(L"HD-Player.exe");

    if (Handle != nullptr)
    {

        void* scanner = newScanner(Handle,
            ("80 3F 00 00 00 00 00 00 80 3F 00 00 00 00 00 00 00 00 00 00 80 BF 00 00 00 00 00 00 80 BF 00 00 00 00 00 00 00 00 00 00 80 3F"),
            true,
            false,
            Include,
            DontCare,
            Exclude,
            UltraFast,
            "F8E");

        unsigned long error = startScanner(scanner, 0);
        if (error == 0)
        {
            std::vector<uint64_t>* addrlist = (std::vector<uint64_t>*)scannerGetFounded(scanner);
            if (addrlist && !addrlist->empty())
            {
                for (const uint64_t& addr : (*addrlist))
                {
                    CameraHackBytes.push_back((INT64)addr);
                }

                //Beep(4500, 500);
                std::ostringstream notifyText;
                notifyText << "Camera Hack : Loaded";

                notificationSystem.AddNotification("NULL CHEATS", notifyText.str(), ImGui::GetColorU32(c::accent));
                MemoryLogs = notifyText.str();
            }
            else
            {
                //Beep(800, 500);
                notificationSystem.AddNotification("NULL CHEATS", "Camera Hack : Failed", ImGui::GetColorU32(c::accent));
                MemoryLogs = "Camera Hack : Failed";
            }
        }
        else
        {
            //Beep(800, 500);
            notificationSystem.AddNotification("NULL CHEATS", "Camera Hack : Error!", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Camera Hack : Error!";
        }
        destroyScanner(scanner);
        freeHandle(Handle);
    }
}

void EnableCameraHack() {
    void* Handle = getProcessHandlebyProcessName(L"HD-Player.exe");
    if (!Handle || CameraHackBytes.empty()) return;

    std::vector<BYTE> replace1 = { 0x22, 0x9E, 0x93, 0x40 };
    for (const auto& address : CameraHackBytes)
    {
        writeBytes(Handle, (void*)(address + 6L), replace1.data(), 4);
        //Beep(1000, 100);
        notificationSystem.AddNotification("NULL CHEATS", "Camera Hack : On", ImGui::GetColorU32(c::accent));
        MemoryLogs = "Camera Hack : On";
    }

    freeHandle(Handle);
}

void DisableCameraHack() {
    void* Handle = getProcessHandlebyProcessName(L"HD-Player.exe");
    if (!Handle || CameraHackBytes.empty()) return;

    std::vector<BYTE> replace1 = { 0x00, 0x00, 0x80, 0x3F };
    for (const auto& address : CameraHackBytes)
    {
        writeBytes(Handle, (void*)(address + 6L), replace1.data(), 4);
        //Beep(300, 100);
        notificationSystem.AddNotification("NULL CHEATS", "Camera Hack : Off", ImGui::GetColorU32(c::accent));
        MemoryLogs = "Camera Hack : Off";
    }

    freeHandle(Handle);
}

void SniperFov()
{
    GrejfeatureMem::setHighestThreadPriority();
    //Beep(3500, 500);
    notificationSystem.AddNotification("NULL CHEATS", "Sniper Fov : Applying", ImGui::GetColorU32(c::accent));
    MemoryLogs = "Sniper Fov : Applying";

    void* Handle = getProcessHandlebyProcessName(L"HD-Player.exe");
    if (Handle != nullptr)
    {
        const char* findPattern = ("01 00 00 00 00 00 00 00 00 00 00 00 ?? 00 00 00 00 00 00 00 00 00 00 00 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 80 3F 00 ?? 00 00");
        const char* replacePattern = ("01 00 00 00 00 00 00 00 00 00 00 00 ?? 00 00 00 00 00 00 00 00 00 00 00 00");

        std::vector<std::string> lastDigitsHex = { "3BC", "6EC", "D4C", "08C", "6EC" };
        size_t totalWrites = 0;

        for (const auto& lastHex : lastDigitsHex)
        {
            void* scanner = newScanner(Handle, findPattern, true, false, Include, DontCare, Exclude, UltraFast + LastDigits, lastHex.c_str());
            unsigned long error = startScanner(scanner, 0);
            if (error == 0)
            {
                std::vector<uint64_t>* addrlist = (std::vector<uint64_t>*)scannerGetFounded(scanner);
                if (addrlist && !addrlist->empty())
                {
                    std::vector<int> findBytes = parseAobPattern(findPattern);
                    std::vector<int> replaceBytes = parseAobPattern(replacePattern);
                    size_t limit = std::min(findBytes.size(), replaceBytes.size());
                    std::vector<std::pair<size_t, uint8_t>> ops;
                    for (size_t k = 0; k < limit; ++k)
                    {
                        if (replaceBytes[k] != -1)
                        {
                            if (findBytes[k] == -1 || findBytes[k] != replaceBytes[k])
                            {
                                ops.emplace_back(k, (uint8_t)replaceBytes[k]);
                            }
                        }
                    }
                    for (const uint64_t& CurrentAddress : (*addrlist))
                    {
                        for (const auto& op : ops)
                        {
                            BYTE b = op.second;
                            writeBytes(Handle, (void*)(CurrentAddress + (INT64)op.first), &b, 1);
                            ++totalWrites;
                        }
                    }
                }
            }
            destroyScanner(scanner);
        }

        if (totalWrites > 0)
        {
            //Beep(4500, 500);
            std::ostringstream notifyText;
            notifyText << "Sniper Fov : Activated";
            notificationSystem.AddNotification("NULL CHEATS", notifyText.str(), ImGui::GetColorU32(c::accent));
            MemoryLogs = notifyText.str();
        }
        else
        {
            //Beep(800, 500);
            notificationSystem.AddNotification("NULL CHEATS", "Sniper Fov : Failed", ImGui::GetColorU32(c::accent));
            MemoryLogs = "Sniper Fov : Failed";
        }
        freeHandle(Handle);
    }
}
