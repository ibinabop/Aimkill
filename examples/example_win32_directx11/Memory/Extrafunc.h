#include <winnt.h>
#include <filesystem>

#include <Kernal/maps_service.hpp>
#include <Kernal/app_config.hpp>
#include <Kernal/kernel_structs.hpp>
#include <Kernal/memoryengine.hpp>
#include <Kernal/overlay_runtime.hpp>
#include <iostream>

namespace fs = std::filesystem;
using namespace externaltest;



const wchar_t* GetDefaultProcessName() {
    return kDefaultProcessName;
}
const wchar_t* GetDefaultModuleName() {
    return kDefaultModuleName;
}
const char* GetDefaultGuestProcessFilter() {
    return kDefaultGuestProcessFilter;
}
const char* GetDefaultGuestLibraryFilter() {
    return kDefaultGuestLibraryFilter;
}
const char* GetDefaultLicenseTimeUrl() {
    return kDefaultLicenseTimeUrl;
}




void ShowLastError(const std::string& message) {
    DWORD error = GetLastError();
    std::string fullMessage = message + " | Error Code: " + std::to_string(error);
    // MessageBox(NULL, fullMessage.c_str(), "Error", MB_OK | MB_ICONERROR);
    std::cout << fullMessage << std::endl; // Log to console for now
}

void ExtractAndWriteDLL(int resourceID, const std::string& outputPath) {
    // Neutralized dropper
}


void ExtractDLL()
{
    // Neutralized dropper
}

void ExtractDLL2()
{
    // Neutralized dropper
}

enum class ServiceState
{
    None,
    Restarting,
    Running,
    Stopped,
    Failed
};


static ServiceState g_BstkNxtState = ServiceState::None;
static ServiceState g_BstkMsiState = ServiceState::None;

bool KillProcessByPID(DWORD pid)
{
    HANDLE hProcess = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
    if (!hProcess) return false;

    bool result = TerminateProcess(hProcess, 0);
    CloseHandle(hProcess);
    return result;
}

ServiceState ForceStopDriverServiceEx(const std::string& serviceName)
{
    SC_HANDLE hSCManager = OpenSCManagerA(nullptr, nullptr, SC_MANAGER_ALL_ACCESS);
    if (!hSCManager)
        return ServiceState::Failed;

    SC_HANDLE hService = OpenServiceA(
        hSCManager,
        serviceName.c_str(),
        SERVICE_STOP | SERVICE_QUERY_STATUS
    );

    if (!hService)
    {
        CloseServiceHandle(hSCManager);
        return ServiceState::Failed;
    }

    SERVICE_STATUS_PROCESS status{};
    DWORD bytesNeeded = 0;

    ControlService(hService, SERVICE_CONTROL_STOP, (LPSERVICE_STATUS)&status);

    for (int i = 0; i < 30; i++)
    {
        QueryServiceStatusEx(hService, SC_STATUS_PROCESS_INFO,
            (LPBYTE)&status, sizeof(status), &bytesNeeded);

        if (status.dwCurrentState == SERVICE_STOPPED)
        {
            CloseServiceHandle(hService);
            CloseServiceHandle(hSCManager);
            return ServiceState::Stopped;
        }

        Sleep(100);
    }

    CloseServiceHandle(hService);
    CloseServiceHandle(hSCManager);

    return ServiceState::Failed;
}

void DrawServiceStatus(const char* name, ServiceState state)
{
    ImVec4 color;
    const char* text;

    switch (state)
    {
    case ServiceState::Running:
        color = ImVec4(0.0f, 1.0f, 0.0f, 1.0f);
        text = "Running";
        break;

    case ServiceState::Restarting:
        color = ImVec4(1.0f, 0.8f, 0.0f, 1.0f);
        text = "Restarting...";
        break;

    case ServiceState::Stopped:
        color = ImVec4(1.0f, 0.0f, 0.0f, 1.0f);
        text = "Stopped";
        break;

    default:
        color = ImVec4(1.0f, 0.2f, 0.2f, 1.0f);
        text = "Failed";
        break;
    }

    ImGui::Text("%s :", name);
    ImGui::SameLine();
    ImGui::TextColored(color, "%s", text);
}

ServiceState ForceRestartDriverService(const std::string& serviceName)
{
    SC_HANDLE hSCManager = OpenSCManagerA(nullptr, nullptr, SC_MANAGER_ALL_ACCESS);
    if (!hSCManager)
        return ServiceState::Failed;

    SC_HANDLE hService = OpenServiceA(
        hSCManager,
        serviceName.c_str(),
        SERVICE_STOP | SERVICE_START | SERVICE_QUERY_STATUS
    );

    if (!hService)
    {
        CloseServiceHandle(hSCManager);
        return ServiceState::Failed;
    }

    SERVICE_STATUS_PROCESS status{};
    DWORD bytesNeeded = 0;

    // 🔴 Restarting
    ServiceState currentState = ServiceState::Restarting;

    // STOP
    ControlService(hService, SERVICE_CONTROL_STOP, (LPSERVICE_STATUS)&status);

    for (int i = 0; i < 30; i++)
    {
        QueryServiceStatusEx(hService, SC_STATUS_PROCESS_INFO,
            (LPBYTE)&status, sizeof(status), &bytesNeeded);

        if (status.dwCurrentState == SERVICE_STOPPED)
            break;

        Sleep(100);
    }

    // START
    StartServiceA(hService, 0, nullptr);

    for (int i = 0; i < 30; i++)
    {
        QueryServiceStatusEx(hService, SC_STATUS_PROCESS_INFO,
            (LPBYTE)&status, sizeof(status), &bytesNeeded);

        if (status.dwCurrentState == SERVICE_RUNNING)
        {
            currentState = ServiceState::Running;
            break;
        }

        Sleep(100);
    }

    if (status.dwCurrentState != SERVICE_RUNNING)
        currentState = ServiceState::Failed;

    CloseServiceHandle(hService);
    CloseServiceHandle(hSCManager);

    return currentState;
}




bool KillProcessByName(const std::wstring& processName) {
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE)
        return false;

    PROCESSENTRY32W pe32;
    pe32.dwSize = sizeof(PROCESSENTRY32W);

    bool success = false;
    if (Process32FirstW(hSnap, &pe32)) {
        do {
            if (_wcsicmp(pe32.szExeFile, processName.c_str()) == 0) {
                HANDLE hProcess = OpenProcess(PROCESS_TERMINATE, FALSE, pe32.th32ProcessID);
                if (hProcess) {
                    TerminateProcess(hProcess, 0);
                    CloseHandle(hProcess);
                    std::wcout << L"Killed: " << processName << std::endl;
                    success = true;
                }
            }
        } while (Process32NextW(hSnap, &pe32));
    }

    CloseHandle(hSnap);
    return success;
}


void KillEmulatorAndADB()
{
    std::thread taskThread([]()
        {
            std::vector<std::wstring> targets =
            {
                // Bluestacks
                L"HD-Player.exe",
                L"HD-Adb.exe",
                L"BstkSVC.exe",

                // MEmu
                L"MEmu.exe",
                L"MEmuHeadless.exe",
                L"MEmuService.exe",

                // LDPlayer
                L"dnplayer.exe",
                L"dnplayer64.exe",
                L"ldconsole.exe",
                L"ldconsole64.exe",

                // GameLoop
                L"AndroidEmulator.exe",
                L"aow_exe.exe",
                L"AppMarket.exe",

                // ADB
                L"adb.exe"
            };

            for (const auto& proc : targets)
            {
                KillProcessByName(proc);
            }
        });

    taskThread.detach();
}