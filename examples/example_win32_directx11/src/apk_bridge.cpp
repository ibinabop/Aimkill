#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <TlHelp32.h>

#include "apk_bridge.h"
#include "embedded_lib.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#pragma comment(lib, "ws2_32.lib")

namespace {
    std::atomic<bool> s_running{ false };
    std::atomic<bool> s_connected{ false };
    std::atomic<bool> s_sessionActive{ false };
    std::atomic<bool> s_forceReconnect{ false };
    std::atomic<bool> s_pushedFiles{ false };

    std::mutex s_sockMtx;
    SOCKET s_sock = INVALID_SOCKET;

    std::mutex g_targetHostMtx;
    char g_targetHost[64] = "127.0.0.1";

    // Explicit manual target package selected by the user (never auto-guessed).
    std::mutex s_targetPkgMtx;
    char s_targetPkg[128] = "com.dts.freefireth";

    std::atomic<bool> s_userDisconnected{ false };
    std::atomic<bool> s_injecting{ false };
    std::mutex s_injectStatusMtx;
    char s_injectStatus[96] = "No inyectado";

    bool IsValidPackageName(const char* pkg) {
        if (!pkg || !pkg[0]) return false;
        size_t len = strlen(pkg);
        if (len >= 120) return false;
        for (size_t i = 0; i < len; ++i) {
            const char c = pkg[i];
            const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                            (c >= '0' && c <= '9') || c == '.' || c == '_';
            if (!ok) return false;
        }
        return true;
    }

    void SetInjectStatus(const char* text) {
        std::lock_guard<std::mutex> lk(s_injectStatusMtx);
        strncpy_s(s_injectStatus, text ? text : "", _TRUNCATE);
    }

    std::mutex s_queueMtx;
    std::vector<std::pair<int, int>> s_pending;

    std::thread s_worker;

    bool RunAdbRaw(const wchar_t* adbPath, const wchar_t* args, DWORD timeoutMs = 4000, std::string* outText = nullptr) {
        std::wstring cmd = std::wstring(L"\"") + adbPath + L"\" " + args;
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;

        HANDLE hRead = nullptr;
        HANDLE hWrite = nullptr;
        if (outText) {
            SECURITY_ATTRIBUTES sa{};
            sa.nLength = sizeof(sa);
            sa.bInheritHandle = TRUE;
            if (CreatePipe(&hRead, &hWrite, &sa, 0)) {
                SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);
                si.dwFlags |= STARTF_USESTDHANDLES;
                si.hStdOutput = hWrite;
                si.hStdError = hWrite;
            }
        }

        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, outText ? TRUE : FALSE,
                            CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            if (hRead) CloseHandle(hRead);
            if (hWrite) CloseHandle(hWrite);
            return false;
        }

        if (hWrite) {
            CloseHandle(hWrite);
            hWrite = nullptr;
        }

        if (outText && hRead) {
            outText->clear();
            char buf[512];
            DWORD readBytes = 0;
            ULONGLONG start = GetTickCount64();
            while (GetTickCount64() - start < timeoutMs) {
                DWORD avail = 0;
                if (PeekNamedPipe(hRead, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
                    if (ReadFile(hRead, buf, sizeof(buf) - 1, &readBytes, nullptr) && readBytes > 0) {
                        buf[readBytes] = '\0';
                        outText->append(buf, readBytes);
                    }
                } else {
                    if (WaitForSingleObject(pi.hProcess, 25) == WAIT_OBJECT_0) {
                        while (PeekNamedPipe(hRead, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
                            if (ReadFile(hRead, buf, sizeof(buf) - 1, &readBytes, nullptr) && readBytes > 0) {
                                buf[readBytes] = '\0';
                                outText->append(buf, readBytes);
                            } else {
                                break;
                            }
                        }
                        break;
                    }
                }
            }
        } else {
            WaitForSingleObject(pi.hProcess, timeoutMs);
        }

        if (hRead) CloseHandle(hRead);

        DWORD exitCode = 1;
        GetExitCodeProcess(pi.hProcess, &exitCode);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        return exitCode == 0;
    }

    std::wstring Utf8ToWide(const std::string& s) {
        if (s.empty()) return L"";
        int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
        if (len <= 0) return L"";
        std::wstring w(static_cast<size_t>(len), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &w[0], len);
        return w;
    }

    const wchar_t* FindExistingAdbExe() {
        static wchar_t s_dynBuf[MAX_PATH] = {};

        // 1. Prefer an already-running adb or an adb beside a running emulator process
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snap != INVALID_HANDLE_VALUE) {
            PROCESSENTRY32W pe{};
            pe.dwSize = sizeof(pe);
            if (Process32FirstW(snap, &pe)) {
                do {
                    const bool isAdb = (_wcsicmp(pe.szExeFile, L"HD-Adb.exe") == 0 ||
                                        _wcsicmp(pe.szExeFile, L"adb.exe") == 0 ||
                                        _wcsicmp(pe.szExeFile, L"nox_adb.exe") == 0);
                    const bool isEmu = (_wcsicmp(pe.szExeFile, L"HD-Player.exe") == 0 ||
                                        _wcsicmp(pe.szExeFile, L"MEmu.exe") == 0 ||
                                        _wcsicmp(pe.szExeFile, L"dnplayer.exe") == 0 ||
                                        _wcsicmp(pe.szExeFile, L"Nox.exe") == 0 ||
                                        _wcsicmp(pe.szExeFile, L"MuMuPlayer.exe") == 0);
                    if (!isAdb && !isEmu) continue;
                    HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
                    if (!hp) continue;
                    wchar_t procPath[MAX_PATH] = {};
                    DWORD sz = MAX_PATH;
                    if (QueryFullProcessImageNameW(hp, 0, procPath, &sz)) {
                        if (isAdb && GetFileAttributesW(procPath) != INVALID_FILE_ATTRIBUTES) {
                            wcscpy_s(s_dynBuf, procPath);
                            CloseHandle(hp);
                            CloseHandle(snap);
                            return s_dynBuf;
                        }
                        if (isEmu) {
                            wchar_t* slash = wcsrchr(procPath, L'\\');
                            if (slash) {
                                *(slash + 1) = L'\0';
                                const wchar_t* names[] = { L"HD-Adb.exe", L"adb.exe", L"nox_adb.exe" };
                                for (const wchar_t* nm : names) {
                                    wchar_t cand[MAX_PATH] = {};
                                    swprintf_s(cand, L"%ls%ls", procPath, nm);
                                    if (GetFileAttributesW(cand) != INVALID_FILE_ATTRIBUTES) {
                                        wcscpy_s(s_dynBuf, cand);
                                        CloseHandle(hp);
                                        CloseHandle(snap);
                                        return s_dynBuf;
                                    }
                                }
                            }
                        }
                    }
                    CloseHandle(hp);
                } while (Process32NextW(snap, &pe));
            }
            CloseHandle(snap);
        }

        // 2. Fallback to standard emulator and SDK install paths
        static const wchar_t* kAdbPaths[] = {
            L"C:\\Program Files\\BlueStacks_msi5\\HD-Adb.exe",
            L"C:\\Program Files\\BlueStacks_nxt\\HD-Adb.exe",
            L"C:\\Program Files (x86)\\BlueStacks_nxt\\HD-Adb.exe",
            L"C:\\Program Files\\BlueStacks\\HD-Adb.exe",
            L"D:\\Program Files\\BlueStacks_msi5\\HD-Adb.exe",
            L"D:\\Program Files\\BlueStacks_nxt\\HD-Adb.exe",
            L"C:\\LDPlayer\\LDPlayer9\\adb.exe",
            L"D:\\LDPlayer\\LDPlayer9\\adb.exe",
            L"C:\\LDPlayer\\LDPlayer4.0\\adb.exe",
            L"C:\\Program Files\\Microvirt\\MEmu\\adb.exe",
            L"D:\\Program Files\\Microvirt\\MEmu\\adb.exe",
            L"C:\\Program Files (x86)\\Nox\\bin\\nox_adb.exe",
            L"D:\\Program Files (x86)\\Nox\\bin\\nox_adb.exe",
            L"C:\\Program Files\\Netease\\MuMuPlayerGlobal-12.0\\shell\\adb.exe",
        };
        for (const wchar_t* p : kAdbPaths) {
            if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) {
                return p;
            }
        }

        wchar_t localApp[MAX_PATH] = {};
        if (GetEnvironmentVariableW(L"LOCALAPPDATA", localApp, MAX_PATH) > 0) {
            swprintf_s(s_dynBuf, L"%ls\\Android\\Sdk\\platform-tools\\adb.exe", localApp);
            if (GetFileAttributesW(s_dynBuf) != INVALID_FILE_ATTRIBUTES) {
                return s_dynBuf;
            }
        }

        return L"adb.exe";
    }

    std::string ParseFirstOnlineSerial(const std::string& devicesOut) {
        std::string fallback;
        size_t start = 0;
        while (start < devicesOut.size()) {
            size_t end = devicesOut.find('\n', start);
            if (end == std::string::npos) end = devicesOut.size();
            std::string line = devicesOut.substr(start, end - start);
            start = end + 1;

            while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
                line.pop_back();
            if (line.empty() || line.find("List of devices") != std::string::npos)
                continue;

            size_t sep = line.find_first_of(" \t");
            if (sep == std::string::npos) continue;
            std::string serial = line.substr(0, sep);
            std::string state = line.substr(sep + 1);
            size_t stStart = state.find_first_not_of(" \t");
            if (stStart == std::string::npos) continue;
            state = state.substr(stStart);

            if (state == "device") {
                if (serial.rfind("127.0.0.1:", 0) == 0 || serial.rfind("emulator-", 0) == 0)
                    return serial;
                if (fallback.empty()) fallback = serial;
            }
        }
        return fallback;
    }

    std::vector<int> DiscoverCandidateAdbPorts() {
        std::vector<int> ports;
        std::set<int> seen;
        auto addPort = [&](int p) {
            if (p > 0 && p <= 65535 && seen.insert(p).second) {
                ports.push_back(p);
            }
        };

        wchar_t progData[MAX_PATH] = L"C:\\ProgramData";
        GetEnvironmentVariableW(L"ProgramData", progData, MAX_PATH);
        const wchar_t* confSubpaths[] = {
            L"\\BlueStacks_msi5\\bluestacks.conf",
            L"\\BlueStacks_nxt\\bluestacks.conf",
            L"\\BlueStacks\\bluestacks.conf",
            L"\\BlueStacks_arabica\\bluestacks.conf",
        };
        for (const wchar_t* sub : confSubpaths) {
            std::wstring full = std::wstring(progData) + sub;
            std::ifstream f(full);
            if (!f.is_open()) continue;
            std::string line;
            while (std::getline(f, line)) {
                if (line.find("adb_port") == std::string::npos) continue;
                size_t eq = line.find('=');
                if (eq == std::string::npos) continue;
                std::string val = line.substr(eq + 1);
                std::string digits;
                for (char c : val) {
                    if (c >= '0' && c <= '9') digits.push_back(c);
                }
                if (!digits.empty()) {
                    addPort(atoi(digits.c_str()));
                }
            }
        }

        const int common[] = { 5555, 5556, 5565, 5575, 5585, 5595, 21503, 21513, 62001, 16384, 5554 };
        for (int p : common) addPort(p);
        return ports;
    }

    bool FindWorkingAdb(std::wstring& outAdbPath, std::wstring& outSerial) {
        const wchar_t* p = FindExistingAdbExe();
        if (!p) return false;
        outAdbPath = p;

        std::string devOut;
        if (RunAdbRaw(p, L"devices", 8000, &devOut)) {
            std::string serial = ParseFirstOnlineSerial(devOut);
            if (!serial.empty()) {
                outSerial = Utf8ToWide(serial);
                std::wstring fwd = L"-s \"" + outSerial + L"\" forward tcp:17778 tcp:17778";
                if (RunAdbRaw(p, fwd.c_str(), 2500)) {
                    return true;
                }
            }
        }

        // No online device yet — probe BlueStacks/emulator ADB ports
        const std::vector<int> ports = DiscoverCandidateAdbPorts();
        for (int port : ports) {
            wchar_t connCmd[64];
            swprintf_s(connCmd, L"connect 127.0.0.1:%d", port);
            RunAdbRaw(p, connCmd, 900);

            devOut.clear();
            if (RunAdbRaw(p, L"devices", 1500, &devOut)) {
                std::string serial = ParseFirstOnlineSerial(devOut);
                if (!serial.empty()) {
                    outSerial = Utf8ToWide(serial);
                    std::wstring fwd = L"-s \"" + outSerial + L"\" forward tcp:17778 tcp:17778";
                    if (RunAdbRaw(p, fwd.c_str(), 2500)) {
                        return true;
                    }
                }
            }
        }
        return false;
    }

    void RunSilentAdbForward() {
        static ULONGLONG s_lastFwd = 0;
        const ULONGLONG now = GetTickCount64();
        if (now - s_lastFwd < 3000) return;
        s_lastFwd = now;
        std::wstring adb, serial;
        FindWorkingAdb(adb, serial);
    }

    bool WriteFileIfNeeded(const wchar_t* path, const unsigned char* data, size_t size) {
        WIN32_FILE_ATTRIBUTE_DATA fad{};
        if (GetFileAttributesExW(path, GetFileExInfoStandard, &fad)) {
            ULONGLONG existing = (static_cast<ULONGLONG>(fad.nFileSizeHigh) << 32) | fad.nFileSizeLow;
            if (existing == size) {
                HANDLE hRead = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (hRead != INVALID_HANDLE_VALUE) {
                    std::vector<unsigned char> cur(size);
                    DWORD readBytes = 0;
                    BOOL readOk = ReadFile(hRead, cur.data(), static_cast<DWORD>(size), &readBytes, nullptr);
                    CloseHandle(hRead);
                    if (readOk && readBytes == size && memcmp(cur.data(), data, size) == 0)
                        return true;
                }
            }
        }
        HANDLE hf = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hf == INVALID_HANDLE_VALUE) return false;
        DWORD written = 0;
        BOOL ok = WriteFile(hf, data, static_cast<DWORD>(size), &written, nullptr);
        CloseHandle(hf);
        return ok && written == size;
    }

    bool EnsurePayloadsPushed(const wchar_t* adb, const wchar_t* serial) {
        if (s_pushedFiles.load()) return true;

        wchar_t tempDir[MAX_PATH] = {};
        if (GetTempPathW(MAX_PATH, tempDir) == 0) return false;

        std::wstring localInj = std::wstring(tempDir) + L"gm_libinject.so";
        std::wstring localLib = std::wstring(tempDir) + L"gm_libzeeshanpapa.so";

        if (!WriteFileIfNeeded(localInj.c_str(), kEmbeddedInject, kEmbeddedInjectSize)) return false;
        if (!WriteFileIfNeeded(localLib.c_str(), kEmbeddedZeeshanpapa, kEmbeddedZeeshanpapaSize)) return false;

        std::wstring pushInj = L"-s \"" + std::wstring(serial) + L"\" push \"" + localInj + L"\" /data/local/tmp/libinject";
        std::wstring pushLib = L"-s \"" + std::wstring(serial) + L"\" push \"" + localLib + L"\" /data/local/tmp/libzeeshanpapa.so";

        if (RunAdbRaw(adb, pushInj.c_str(), 5000) && RunAdbRaw(adb, pushLib.c_str(), 6000)) {
            s_pushedFiles = true;
            return true;
        }
        return false;
    }

    // Task 4: inject only into the explicitly selected package's PID. No package loop,
    // no startup/refresh auto-inject. Only called from ApkBridge_Inject (Inject button).
    bool TryAutoInjectViaAdb(const char* package) {
        if (!IsValidPackageName(package)) return false;
        static ULONGLONG s_lastInj = 0;
        const ULONGLONG now = GetTickCount64();
        if (now - s_lastInj < 3500) return false;
        s_lastInj = now;

        std::wstring adb, serial;
        if (!FindWorkingAdb(adb, serial)) return false;

        EnsurePayloadsPushed(adb.c_str(), serial.c_str());

        std::wstring pkgW;
        {
            const size_t len = strlen(package);
            pkgW.reserve(len);
            for (size_t i = 0; i < len; ++i) pkgW.push_back(static_cast<wchar_t>(package[i]));
        }

        // Injects libzeeshanpapa.so only into the PID owned by the selected package.
        std::wstring cmd = L"-s \"" + serial + L"\" shell \""
            L"INNER='"
            L"k=" + pkgW + L"; "
            L"P=$(pidof $k 2>/dev/null); "
            L"[ -n \\\"$P\\\" ] || exit 2; "
            L"grep -q libil2cpp.so /proc/$P/maps || exit 1; "
            L"grep -q libzeeshanpapa.so /proc/$P/maps && exit 0; "
            L"if [ ! -s /data/local/tmp/libinject ]; then "
            L"F=$(find /data/app -name libinjectEmulator.so 2>/dev/null | head -n 1); "
            L"[ -n \\\"$F\\\" ] && cp \\\"$F\\\" /data/local/tmp/libinject; fi; "
            L"if [ ! -s /data/local/tmp/libzeeshanpapa.so ]; then "
            L"F=$(find /data/app -name libzeeshanpapa.so 2>/dev/null | head -n 1); "
            L"[ -n \\\"$F\\\" ] && cp \\\"$F\\\" /data/local/tmp/libzeeshanpapa.so; fi; "
            L"chmod 777 /data/local/tmp/libinject /data/local/tmp/libzeeshanpapa.so 2>/dev/null; "
            L"/data/local/tmp/libinject -pkg $k -lib /data/local/tmp/libzeeshanpapa.so -open -dl_memfd; "
            L"exit $?;"
            L"'; "
            L"if [ \\\"$(id -u)\\\" = \\\"0\\\" ]; then "
            L"sh -c \\\"$INNER\\\"; "
            L"else "
            L"SU=''; "
            L"for s in /boot/android/android/system/xbin/bstk/su /system/xbin/su /system/bin/su /su/bin/su $(command -v su 2>/dev/null); do "
            L"[ -x \\\"$s\\\" ] && { SU=$s; break; }; done; "
            L"[ -n \\\"$SU\\\" ] || exit 1; "
            L"\\\"$SU\\\" -c \\\"$INNER\\\"; "
            L"fi\"";

        return RunAdbRaw(adb.c_str(), cmd.c_str(), 8000);
    }

    void CloseSocketLocked() {
        if (s_sock != INVALID_SOCKET) {
            closesocket(s_sock);
            s_sock = INVALID_SOCKET;
        }
        s_connected = false;
        s_sessionActive = false;
    }

    bool TryConnect() {
        char hostCopy[64];
        {
            std::lock_guard<std::mutex> lk(g_targetHostMtx);
            strncpy_s(hostCopy, g_targetHost, _TRUNCATE);
        }

        const bool isLocal = (strcmp(hostCopy, "127.0.0.1") == 0 || strcmp(hostCopy, "localhost") == 0);
        if (isLocal) {
            RunSilentAdbForward();
        }

        auto attemptTcp = [&](SOCKET& outSock) -> bool {
            SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            if (sock == INVALID_SOCKET) return false;

            DWORD timeout = 800;
            setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
            setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));

            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            addr.sin_port = htons(17778);
            if (inet_pton(AF_INET, hostCopy, &addr.sin_addr) != 1) {
                closesocket(sock);
                return false;
            }

            if (connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
                closesocket(sock);
                return false;
            }

            const char* ping = "PING\n";
            if (send(sock, ping, static_cast<int>(strlen(ping)), 0) <= 0) {
                closesocket(sock);
                return false;
            }
            char resp[64]{};
            int n = recv(sock, resp, sizeof(resp) - 1, 0);
            if (n <= 0 || strncmp(resp, "PONG", 4) != 0) {
                closesocket(sock);
                return false;
            }
            outSock = sock;
            return true;
        };

        // Task 4: no automatic injection here. The socket only connects when the user
        // explicitly pressed the Inject button for the selected package.
        SOCKET sock = INVALID_SOCKET;
        if (!attemptTcp(sock)) {
            return false;
        }

        {
            std::lock_guard<std::mutex> lk(s_sockMtx);
            CloseSocketLocked();
            s_sock = sock;
            s_connected = true;
            s_sessionActive = true;
        }
        return true;
    }

    void WorkerLoop() {
        WSADATA wsa{};
        WSAStartup(MAKEWORD(2, 2), &wsa);

        ULONGLONG lastPing = 0;
        while (s_running) {
            if (s_forceReconnect.exchange(false)) {
                std::lock_guard<std::mutex> lk(s_sockMtx);
                CloseSocketLocked();
                s_pushedFiles = false;
            }

            if (!s_connected) {
                if (s_userDisconnected.load()) {
                    for (int i = 0; i < 10 && s_running && s_userDisconnected.load(); ++i)
                        Sleep(100);
                    continue;
                }
                if (!TryConnect()) {
                    for (int i = 0; i < 20 && s_running && !s_forceReconnect; ++i)
                        Sleep(100);
                    continue;
                }
            }

            // Flush pending feature updates
            std::vector<std::pair<int, int>> batch;
            {
                std::lock_guard<std::mutex> lk(s_queueMtx);
                batch.swap(s_pending);
            }

            bool ioOk = true;
            if (!batch.empty()) {
                std::lock_guard<std::mutex> lk(s_sockMtx);
                if (s_sock == INVALID_SOCKET) {
                    ioOk = false;
                } else {
                    for (const auto& kv : batch) {
                        char msg[64];
                        int len = sprintf_s(msg, "SET %d %d\n", kv.first, kv.second);
                        if (send(s_sock, msg, len, 0) <= 0) {
                            CloseSocketLocked();
                            ioOk = false;
                            break;
                        }
                        char ack[32]{};
                        if (recv(s_sock, ack, sizeof(ack) - 1, 0) <= 0) {
                            CloseSocketLocked();
                            ioOk = false;
                            break;
                        }
                    }
                }
            }

            const ULONGLONG now = GetTickCount64();
            if (ioOk && now - lastPing >= 2000) {
                lastPing = now;
                std::lock_guard<std::mutex> lk(s_sockMtx);
                if (s_sock != INVALID_SOCKET) {
                    const char* ping = "PING\n";
                    char resp[64]{};
                    if (send(s_sock, ping, 5, 0) <= 0 || recv(s_sock, resp, sizeof(resp) - 1, 0) <= 0) {
                        CloseSocketLocked();
                    } else {
                        bool active = (strstr(resp, "PONG 1") != nullptr);
                        if (!active) {
                            const char* inj = "INJECT\n";
                            char injResp[64]{};
                            if (send(s_sock, inj, 7, 0) > 0 && recv(s_sock, injResp, sizeof(injResp) - 1, 0) > 0) {
                                active = (strstr(injResp, "INJECT 1") != nullptr);
                            }
                            // Task 4: never auto-inject from the worker loop; injection
                            // only happens when the user presses Inject for the selected target.
                            if (!active) {
                                if (send(s_sock, ping, 5, 0) > 0) {
                                    memset(resp, 0, sizeof(resp));
                                    if (recv(s_sock, resp, sizeof(resp) - 1, 0) > 0) {
                                        active = (strstr(resp, "PONG 1") != nullptr);
                                    }
                                }
                            }
                        }
                        s_sessionActive = active;
                    }
                }
            }

            Sleep(25);
        }

        {
            std::lock_guard<std::mutex> lk(s_sockMtx);
            CloseSocketLocked();
        }
        WSACleanup();
    }
}

void ApkBridge_Init() {
    if (s_running.exchange(true)) return;
    s_worker = std::thread(WorkerLoop);
}

void ApkBridge_Shutdown() {
    if (!s_running.exchange(false)) return;
    {
        std::lock_guard<std::mutex> lk(s_sockMtx);
        if (s_sock != INVALID_SOCKET) {
            shutdown(s_sock, SD_BOTH);
            closesocket(s_sock);
            s_sock = INVALID_SOCKET;
        }
    }
    if (s_worker.joinable()) {
        // Don't hang application exit if ADB process call is still running
        s_worker.detach();
    }
}

void ApkBridge_Reconnect() {
    s_userDisconnected = false;
    s_pushedFiles = false;
    s_forceReconnect = true;
}

// Task 4: manual injection for one explicit package (from the Inject button).
bool ApkBridge_Inject(const char* package) {
    if (!IsValidPackageName(package)) {
        SetInjectStatus("Paquete invalido");
        return false;
    }
    if (s_injecting.exchange(true)) return false;
    {
        std::lock_guard<std::mutex> lk(s_targetPkgMtx);
        strncpy_s(s_targetPkg, package, _TRUNCATE);
    }
    SetInjectStatus("Inyectando...");
    const bool ok = TryAutoInjectViaAdb(package);
    if (ok) {
        SetInjectStatus("Inyeccion enviada");
        s_userDisconnected = false;
        s_pushedFiles = false;
        s_forceReconnect = true;
    } else {
        SetInjectStatus("Fallo de inyeccion (ADB/root/PID)");
    }
    s_injecting = false;
    return ok;
}

void ApkBridge_Disconnect() {
    s_userDisconnected = true;
    {
        std::lock_guard<std::mutex> lk(s_sockMtx);
        CloseSocketLocked();
    }
    SetInjectStatus("Desconectado");
}

bool ApkBridge_IsInjecting() {
    return s_injecting.load();
}

const char* ApkBridge_InjectStatusText() {
    std::lock_guard<std::mutex> lk(s_injectStatusMtx);
    return s_injectStatus;
}

void ApkBridge_SetTargetPackage(const char* package) {
    if (!IsValidPackageName(package)) return;
    std::lock_guard<std::mutex> lk(s_targetPkgMtx);
    strncpy_s(s_targetPkg, package, _TRUNCATE);
}

const char* ApkBridge_GetTargetPackage() {
    std::lock_guard<std::mutex> lk(s_targetPkgMtx);
    return s_targetPkg;
}

bool ApkBridge_IsConnected() {
    return s_connected.load();
}

bool ApkBridge_IsSessionActive() {
    return s_sessionActive.load();
}

const char* ApkBridge_StatusText() {
    if (!s_connected.load()) return "WAIT FOR CONNECT";
    return s_sessionActive.load() ? "NULL CHEATS CONNECTED" : "WAITING GAME";
}

void ApkBridge_SetHost(const char* ip) {
    if (!ip || !ip[0]) return;
    {
        std::lock_guard<std::mutex> lk(g_targetHostMtx);
        strncpy_s(g_targetHost, ip, _TRUNCATE);
    }
    s_forceReconnect = true;
}

const char* ApkBridge_GetHost() {
    return g_targetHost;
}

void ApkBridge_SetFeature(int id, int value) {
    std::lock_guard<std::mutex> lk(s_queueMtx);
    s_pending.emplace_back(id, value);
}

void ApkBridge_SyncAll(const std::vector<std::pair<int, int>>& items) {
    std::lock_guard<std::mutex> lk(s_queueMtx);
    for (const auto& kv : items) {
        s_pending.push_back(kv);
    }
}
