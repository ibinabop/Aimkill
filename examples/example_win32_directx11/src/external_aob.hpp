// External (pre-Connect-Lib) AOB patch table + wildcard scanner.
// Codes supplied by the user for OB56 V7A NORMAL and PLAY STORE V8A.
// Runs against the emulator process (HD-Player / MEmu) like the existing
// SmartyMemory one-shot patches; nothing here is mixed into EspLines/OffsetsTable.hpp.
#pragma once
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <cstdint>
#include <cstring>

namespace ExtAob
{
    struct Entry
    {
        const char* id;
        const char* name;
        int target;              // 0 = Free Fire v7a (OB56 normal), 1 = Play Store v8a
        bool scanOnly;           // pattern only (no replacement / copy rule supplied)
        int readOff;             // >= 0: copy 4 bytes from match+readOff ...
        int writeOff;            // ... to match+writeOff
        const char* search;
        const char* replace;
        const char* note;
    };

    static const Entry kEntries[] = {
#include "external_aob_table.inl"
    };
    inline constexpr int kEntryCount = static_cast<int>(sizeof(kEntries) / sizeof(kEntries[0]));

    struct State
    {
        std::atomic<bool> on{ false };
        std::atomic<bool> running{ false };
        std::atomic<int> status{ 0 }; // 1 running, 2 ok, 3 failed
        std::atomic<int> hits{ 0 };
        std::atomic<uintptr_t> firstAddr{ 0 };
    };
    inline State g_state[64];

    inline std::mutex& MsgMutex() { static std::mutex m; return m; }
    inline std::string& Msg() { static std::string s; return s; }
    inline void SetMsg(const std::string& m) { std::lock_guard<std::mutex> lk(MsgMutex()); Msg() = m; }
    inline std::string GetMsg() { std::lock_guard<std::mutex> lk(MsgMutex()); return Msg(); }

    inline int HexNibble(char c)
    {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        return -1;
    }

    // Parses "FF 00 ?? ..." into tokens; -1 = wildcard.
    inline std::vector<int> Parse(const char* s)
    {
        std::vector<int> out;
        if (!s) return out;
        while (*s)
        {
            while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') ++s;
            if (!*s) break;
            if (s[0] == '?' && s[1] == '?') { out.push_back(-1); s += 2; continue; }
            const int hi = HexNibble(s[0]);
            const int lo = s[1] ? HexNibble(s[1]) : -1;
            if (hi < 0 || lo < 0) { ++s; continue; }
            out.push_back((hi << 4) | lo);
            s += 2;
        }
        return out;
    }

    // Wildcard match over a byte buffer; records match offsets (capped).
    inline void FindAll(const BYTE* data, size_t size, const std::vector<int>& pat,
                        std::vector<size_t>& out, int maxHits)
    {
        const size_t m = pat.size();
        if (m == 0 || size < m || (int)out.size() >= maxHits) return;
        size_t anchor = 0;
        while (anchor < m && pat[anchor] < 0) ++anchor;
        if (anchor >= m) return; // all-wildcard pattern is meaningless
        const BYTE a = static_cast<BYTE>(pat[anchor]);
        const size_t limit = size - m;
        size_t pos = 0;
        while (pos <= limit && (int)out.size() < maxHits)
        {
            const BYTE* f = static_cast<const BYTE*>(memchr(data + pos + anchor, a, limit - pos + 1));
            if (!f) break;
            const size_t cand = static_cast<size_t>(f - data) - anchor;
            bool ok = true;
            for (size_t i = 0; i < m; ++i)
            {
                if (pat[i] >= 0 && data[cand + i] != static_cast<BYTE>(pat[i])) { ok = false; break; }
            }
            if (ok) { out.push_back(cand); pos = cand + m; }
            else pos = cand + 1;
        }
    }

    inline int RunEntry(int idx)
    {
        if (idx < 0 || idx >= kEntryCount) return 0;
        const Entry& e = kEntries[idx];
        State& st = g_state[idx];
        if (st.running.exchange(true)) return 0;
        st.status = 1;
        st.hits = 0;
        st.firstAddr = 0;
        SetMsg(std::string(e.name) + ": buscando...");

        int result = 3;
        const std::vector<int> pat = Parse(e.search);
        // Replacement tokens: -1 = keep the original byte (?? in a replace block).
        std::vector<int> rep;
        if (e.replace && e.replace[0]) rep = Parse(e.replace);

        const bool hasCopy = (e.readOff >= 0 && e.writeOff >= 0);
        const bool hasPatch = !rep.empty();
        if (pat.empty() || (!hasCopy && !hasPatch && !e.scanOnly))
        {
            SetMsg(std::string(e.name) + ": codigo invalido");
            st.status = 3; st.on = false; st.running = false;
            return 0;
        }

        const char* proc = Memory.GetEmulatorRunning();
        if (!proc || !proc[0] || !Memory.AttackProcess(proc))
        {
            SetMsg(std::string(e.name) + ": emulador no encontrado");
            st.status = 3; st.on = false; st.running = false;
            return 0;
        }
        HANDLE h = Memory.ProcessHandle;
        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        uintptr_t addr = reinterpret_cast<uintptr_t>(si.lpMinimumApplicationAddress);
        const uintptr_t maxAddr = reinterpret_cast<uintptr_t>(si.lpMaximumApplicationAddress);
        const size_t kChunk = 4u * 1024u * 1024u;
        const size_t overlap = pat.size() > 1 ? pat.size() - 1 : 0;
        const int kMaxHits = 64;
        int hits = 0;
        int modified = 0;
        MEMORY_BASIC_INFORMATION mbi{};

        while (addr < maxAddr && hits < kMaxHits && VirtualQueryEx(h, reinterpret_cast<LPCVOID>(addr), &mbi, sizeof(mbi)))
        {
            const uintptr_t base = reinterpret_cast<uintptr_t>(mbi.BaseAddress);
            const uintptr_t end = base + mbi.RegionSize;
            const DWORD prot = mbi.Protect & 0xFF;
            const bool readable = (mbi.State == MEM_COMMIT) && !(mbi.Protect & PAGE_GUARD) &&
                                  (prot == PAGE_READONLY || prot == PAGE_READWRITE || prot == PAGE_WRITECOPY ||
                                   prot == PAGE_EXECUTE_READ || prot == PAGE_EXECUTE_READWRITE || prot == PAGE_EXECUTE_WRITECOPY);
            if (readable && mbi.RegionSize > 0)
            {
                std::vector<BYTE> buf;
                for (uintptr_t cur = base; cur < end && hits < kMaxHits; )
                {
                    const size_t want = static_cast<size_t>((std::min)(static_cast<uintptr_t>(kChunk), end - cur));
                    buf.resize(want);
                    SIZE_T got = 0;
                    if (ReadProcessMemory(h, reinterpret_cast<LPCVOID>(cur), buf.data(), want, &got) && got >= pat.size())
                    {
                        std::vector<size_t> found;
                        FindAll(buf.data(), static_cast<size_t>(got), pat, found, kMaxHits - hits);
                        for (size_t off : found)
                        {
                            const uintptr_t matchAddr = cur + off;
                            if (hits == 0) st.firstAddr = matchAddr;
                            ++hits;
                            if (hasPatch)
                            {
                                DWORD old = 0;
                                if (VirtualProtectEx(h, reinterpret_cast<LPVOID>(matchAddr), rep.size(), PAGE_EXECUTE_READWRITE, &old))
                                {
                                    bool any = false;
                                    for (size_t bi = 0; bi < rep.size(); ++bi)
                                    {
                                        if (rep[bi] < 0) continue; // keep original byte
                                        const BYTE b = static_cast<BYTE>(rep[bi]);
                                        SIZE_T wr = 0;
                                        if (WriteProcessMemory(h, reinterpret_cast<LPVOID>(matchAddr + bi), &b, 1, &wr) && wr == 1)
                                            any = true;
                                    }
                                    if (any) ++modified;
                                    VirtualProtectEx(h, reinterpret_cast<LPVOID>(matchAddr), rep.size(), old, &old);
                                }
                            }
                            else if (hasCopy)
                            {
                                DWORD val = 0; SIZE_T rd = 0;
                                if (ReadProcessMemory(h, reinterpret_cast<LPCVOID>(matchAddr + e.readOff), &val, sizeof(val), &rd) && rd == sizeof(val))
                                {
                                    DWORD old = 0;
                                    if (VirtualProtectEx(h, reinterpret_cast<LPVOID>(matchAddr + e.writeOff), sizeof(val), PAGE_EXECUTE_READWRITE, &old))
                                    {
                                        SIZE_T wr = 0;
                                        if (WriteProcessMemory(h, reinterpret_cast<LPVOID>(matchAddr + e.writeOff), &val, sizeof(val), &wr) && wr == sizeof(val))
                                            ++modified;
                                        VirtualProtectEx(h, reinterpret_cast<LPVOID>(matchAddr + e.writeOff), sizeof(val), old, &old);
                                    }
                                }
                            }
                            if (hits >= kMaxHits) break;
                        }
                    }
                    if (end - cur <= kChunk) break;
                    const size_t step = kChunk - overlap;
                    if (step == 0) break;
                    cur += step;
                }
            }
            if (end <= addr) break;
            addr = end;
        }
        CloseHandle(h);
        Memory.ProcessHandle = nullptr;

        st.hits = hits;
        if (e.scanOnly)
        {
            result = hits > 0 ? 2 : 3;
            char buf[160];
            std::snprintf(buf, sizeof(buf), "%s: %d coincidencia(s)", e.name, hits);
            SetMsg(buf);
        }
        else if (hits > 0 && modified > 0)
        {
            result = 2;
            char buf[160];
            std::snprintf(buf, sizeof(buf), "%s: aplicado (%d)", e.name, modified);
            SetMsg(buf);
        }
        else
        {
            result = 3;
            SetMsg(std::string(e.name) + (hits > 0 ? ": no se pudo escribir" : ": sin coincidencias"));
        }
        st.status = result;
        st.on = (result == 2);
        st.running = false;
        return result;
    }

    inline void RequestRun(int idx)
    {
        if (idx < 0 || idx >= kEntryCount) return;
        State& st = g_state[idx];
        if (st.running.load()) return;
        st.on = true;
        std::thread([idx]() { RunEntry(idx); }).detach();
    }
}
