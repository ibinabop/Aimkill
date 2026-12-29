#include <Windows.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <filesystem>
#include <vector>
#include <string>
#include <algorithm>

// ======================= UTIL =======================

bool Exists(const std::string& path)
{
    try {
        return std::filesystem::exists(path);
    }
    catch (...) {
        return false;
    }
}

std::string GetFolder(int csidl)
{
    char path[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathA(nullptr, csidl, nullptr, 0, path)))
        return std::string(path);
    return "";
}

// ======================= PATH DETECTION =======================

bool DetectPaths(std::string& detected)
{
    std::vector<std::string> paths = {
        GetFolder(CSIDL_LOCAL_APPDATA) + "\\dnSpy",
        GetFolder(CSIDL_APPDATA) + "\\dnSpy",
        GetFolder(CSIDL_LOCAL_APPDATA) + "\\Hex Rays",
        "C:\\Program Files\\IDA Pro",
        "C:\\Program Files\\IDA Freeware",
        "C:\\Program Files\\Cheat Engine",
        "C:\\Program Files (x86)\\Cheat Engine"
    };

    for (const auto& p : paths)
    {
        if (!p.empty() && Exists(p))
        {
            detected = p;
            return true;
        }
    }

    return false;
}

// ======================= DRIVER DETECTION =======================

bool DetectDrivers(std::string& detected)
{
    std::vector<std::string> drivers = {
        "C:\\Windows\\Capcom.sys",
        "C:\\Windows\\KsDumperDriver.sys"
    };

    for (const auto& d : drivers)
    {
        if (Exists(d))
        {
            detected = d;
            return true;
        }
    }

    return false;
}

// ======================= PROCESS DETECTION =======================

bool DetectProcesses(std::string& detected)
{
    std::vector<std::string> blacklist = {
        "cheatengine.exe",
        "ida64.exe",
        "ida.exe",
        "dnspy.exe"
    };

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE)
        return false;

    PROCESSENTRY32 pe;
    pe.dwSize = sizeof(pe);

    if (Process32First(snap, &pe))
    {
        do
        {
            std::string proc = pe.szExeFile;
            std::transform(proc.begin(), proc.end(), proc.begin(), ::tolower);

            for (const auto& bad : blacklist)
            {
                if (proc == bad)
                {
                    detected = proc;
                    CloseHandle(snap);
                    return true;
                }
            }

        } while (Process32Next(snap, &pe));
    }

    CloseHandle(snap);
    return false;
}

// ======================= MAIN DETECTOR =======================

void FileDetector()
{
    std::string detected;

    // 🔹 Driver check
    if (DetectDrivers(detected))
    {
        MessageBoxA(
            nullptr,
            ("Driver detected:\n" + detected).c_str(),
            "Security Warning",
            MB_OK | MB_ICONWARNING
        );
        ExitProcess(0);
    }

    // 🔹 Path check
    if (DetectPaths(detected))
    {
        MessageBoxA(
            nullptr,
            ("Tool detected:\n" + detected).c_str(),
            "Security Warning",
            MB_OK | MB_ICONWARNING
        );
        ExitProcess(0);
    }

    // 🔹 Process check
    if (DetectProcesses(detected))
    {
        MessageBoxA(
            nullptr,
            ("Process detected:\n" + detected).c_str(),
            "Security Warning",
            MB_OK | MB_ICONWARNING
        );
        ExitProcess(0);
    }
}