// NULL version + startup update notification.
// Version rule: start at v0.10, every pushed update commit adds 1 to the minor number.
// Update check is async (WinHTTP, no UI block). Endpoint can be overridden with the
// NULL_UPDATE_URL environment variable (any https URL whose body contains "v0.NN",
// e.g. a raw version.txt). Default endpoint is the latest commit of the private repo,
// which needs NULL_GITHUB_TOKEN in the environment (never embedded in the binary).
#pragma once
#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#include <string>
#include <thread>
#include <atomic>
#include <mutex>
#include <cstdio>
#include <cstdlib>
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "shell32.lib")

namespace NullUpdate
{
    inline constexpr const char* kAppVersion = "0.14";
    inline constexpr int kAppMinor = 14;
    inline constexpr const char* kUpdateLink = "https://discord.gg/N7wDG3p3g";
    inline constexpr const char* kDefaultUrl = "https://api.github.com/repos/ibinabop/Aimkill/commits?per_page=1";

    struct State
    {
        std::atomic<bool> started{ false };
        std::atomic<bool> available{ false };
        std::atomic<bool> popupOpened{ false };
        std::atomic<bool> dismissed{ false };
        std::mutex mtx;
        std::string latestLabel;
    };

    inline State& S()
    {
        static State s;
        return s;
    }

    inline std::string GetEnv(const char* name)
    {
        char buf[1024] = {};
        DWORD n = GetEnvironmentVariableA(name, buf, static_cast<DWORD>(sizeof(buf)));
        if (n == 0 || n >= sizeof(buf)) return std::string();
        return std::string(buf, n);
    }

    // First "v<digits>.<digits>" token in text. Returns minor number or -1.
    inline int FindVersionMinor(const std::string& text, std::string& label)
    {
        for (size_t i = 0; i + 3 < text.size(); ++i)
        {
            if (text[i] != 'v' && text[i] != 'V') continue;
            size_t j = i + 1;
            int major = 0, digits = 0;
            while (j < text.size() && text[j] >= '0' && text[j] <= '9' && digits < 4) { major = major * 10 + (text[j] - '0'); ++j; ++digits; }
            if (digits == 0 || j >= text.size() || text[j] != '.') continue;
            ++j;
            int minor = 0, digits2 = 0;
            while (j < text.size() && text[j] >= '0' && text[j] <= '9' && digits2 < 4) { minor = minor * 10 + (text[j] - '0'); ++j; ++digits2; }
            if (digits2 == 0) continue;
            char buf[32];
            std::snprintf(buf, sizeof(buf), "v%d.%d", major, minor);
            label = buf;
            return minor;
        }
        return -1;
    }

    inline std::string HttpGet(const std::string& url, const std::string& token)
    {
        std::wstring wurl(url.begin(), url.end());
        URL_COMPONENTS uc{};
        uc.dwStructSize = sizeof(uc);
        wchar_t host[256] = {}, path[2048] = {};
        uc.lpszHostName = host; uc.dwHostNameLength = _countof(host);
        uc.lpszUrlPath = path; uc.dwUrlPathLength = _countof(path);
        if (!WinHttpCrackUrl(wurl.c_str(), static_cast<DWORD>(wurl.size()), 0, &uc)) return std::string();
        const bool secure = (uc.nScheme == INTERNET_SCHEME_HTTPS);

        std::string body;
        HINTERNET hSession = WinHttpOpen(L"NULL-Cheats-Updater/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                         WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!hSession) return body;
        WinHttpSetTimeouts(hSession, 4000, 4000, 5000, 5000);
        HINTERNET hConnect = WinHttpConnect(hSession, host, uc.nPort, 0);
        HINTERNET hRequest = hConnect ? WinHttpOpenRequest(hConnect, L"GET", path, nullptr, WINHTTP_NO_REFERER,
                                                           WINHTTP_DEFAULT_ACCEPT_TYPES, secure ? WINHTTP_FLAG_SECURE : 0) : nullptr;
        if (hRequest)
        {
            std::wstring headers = L"User-Agent: NULL-Cheats\r\nAccept: application/vnd.github+json, text/plain\r\n";
            if (!token.empty())
            {
                std::wstring wt(token.begin(), token.end());
                headers += L"Authorization: Bearer " + wt + L"\r\n";
            }
            if (WinHttpSendRequest(hRequest, headers.c_str(), static_cast<DWORD>(headers.size()), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(hRequest, nullptr))
            {
                DWORD status = 0, sz = sizeof(status);
                WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX);
                if (status == 200)
                {
                    DWORD avail = 0;
                    while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0 && body.size() < 65536)
                    {
                        char buf[4096];
                        DWORD got = 0;
                        DWORD want = (avail > sizeof(buf)) ? static_cast<DWORD>(sizeof(buf)) : avail;
                        if (!WinHttpReadData(hRequest, buf, want, &got) || got == 0) break;
                        body.append(buf, got);
                    }
                }
            }
            WinHttpCloseHandle(hRequest);
        }
        if (hConnect) WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return body;
    }

    inline void CheckAsync()
    {
        State& s = S();
        bool expected = false;
        if (!s.started.compare_exchange_strong(expected, true)) return;
        std::thread([]()
        {
            std::string url = GetEnv("NULL_UPDATE_URL");
            if (url.empty()) url = kDefaultUrl;
            std::string token = GetEnv("NULL_GITHUB_TOKEN");
            std::string body = HttpGet(url, token);
            if (body.empty()) return; // offline / private repo without token: silent
            std::string label;
            int minor = FindVersionMinor(body, label);
            if (minor < 0) return;
            if (minor > kAppMinor)
            {
                State& st = S();
                {
                    std::lock_guard<std::mutex> lk(st.mtx);
                    st.latestLabel = label;
                }
                st.available = true;
            }
        }).detach();
    }

    inline std::string LatestLabel()
    {
        State& st = S();
        std::lock_guard<std::mutex> lk(st.mtx);
        return st.latestLabel;
    }
}
