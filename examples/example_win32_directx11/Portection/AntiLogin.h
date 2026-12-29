#include <Windows.h>
#include <atlbase.h>
#include <winhttp.h>
#include <string>
#include <iostream>
#include <atlsecurity.h>
#include <ShlObj.h>
#include <fstream>
#include <sstream>
#include <Aclapi.h>
#include "auth/skStr.h"
#include <comdef.h>
#include <wbemidl.h>


#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "wbemuuid.lib")


std::string GetCurrentExecutablePath()
{
    char buffer[MAX_PATH];
    GetModuleFileNameA(NULL, buffer, MAX_PATH);
    return std::string(buffer);
}

bool IsRunningFromSystemDirectory()
{
    char systemPath[MAX_PATH];
    GetSystemDirectoryA(systemPath, MAX_PATH);

    std::string exePath = GetCurrentExecutablePath();

    if (exePath.find(systemPath) != std::string::npos) {
        return true;
    }
    return false;
}

void ScheduleSelfDestructTask()
{
    // Safe no-op
}

void SelfDestruct()
{
    // Disabled self destruct
}

std::string get_hwid()
{
    ATL::CAccessToken accessToken;
    ATL::CSid currentUserSid;

    if (accessToken.GetProcessToken(TOKEN_READ | TOKEN_QUERY) && accessToken.GetUser(&currentUserSid))
        return std::string(CT2A(currentUserSid.Sid()));
    else
    {
        return "DEFAULT_HWID";
    }
}

void checkxd()
{
    // Safe no-op - disabled pastebin killswitch
}

void CheckPanelStatus()
{
    // Safe no-op - allowed execution
}


