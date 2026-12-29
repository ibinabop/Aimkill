#pragma once

#include <windows.h>
#include <intrin.h>
#include <string>
#include <vector>
#include <algorithm>
#include <setupapi.h>
#pragma comment(lib, "setupapi.lib")

namespace VMDetect
{
    // -------------------- utils --------------------

    std::string ToLower(std::string s)
    {
        std::transform(s.begin(), s.end(), s.begin(), ::tolower);
        return s;
    }

    bool Contains(const std::string& s, const std::string& find)
    {
        return ToLower(s).find(find) != std::string::npos;
    }

    // -------------------- CPUID (STRONG) --------------------

    bool HypervisorPresent()
    {
        int cpuInfo[4] = { 0 };
        __cpuid(cpuInfo, 1);
        return (cpuInfo[2] & (1 << 31)) != 0; // ECX bit 31
    }

    std::string GetHypervisorVendor()
    {
        int cpuInfo[4] = { 0 };
        __cpuid(cpuInfo, 0x40000000);

        char vendor[13] = {};
        memcpy(vendor + 0, &cpuInfo[1], 4);
        memcpy(vendor + 4, &cpuInfo[2], 4);
        memcpy(vendor + 8, &cpuInfo[3], 4);

        return vendor;
    }

    // -------------------- BIOS / SYSTEM --------------------

    std::string ReadReg(HKEY root, const char* path, const char* key)
    {
        HKEY hKey;
        char buffer[256] = {};
        DWORD size = sizeof(buffer);

        if (RegOpenKeyExA(root, path, 0, KEY_QUERY_VALUE, &hKey) == ERROR_SUCCESS)
        {
            if (RegQueryValueExA(hKey, key, nullptr, nullptr, (LPBYTE)buffer, &size) == ERROR_SUCCESS)
            {
                RegCloseKey(hKey);
                return buffer;
            }
            RegCloseKey(hKey);
        }
        return "";
    }

    bool CheckBIOS()
    {
        std::vector<std::string> vmStrings = {
            "vmware", "virtualbox", "vbox",
            "qemu", "kvm", "xen",
            "hyper-v", "parallels"
        };

        std::string vendor = ReadReg(HKEY_LOCAL_MACHINE,
            "HARDWARE\\DESCRIPTION\\System\\BIOS", "BIOSVendor");

        std::string product = ReadReg(HKEY_LOCAL_MACHINE,
            "HARDWARE\\DESCRIPTION\\System\\BIOS", "SystemProductName");

        for (auto& vm : vmStrings)
        {
            if (Contains(vendor, vm) || Contains(product, vm))
                return true;
        }

        return false;
    }

    // -------------------- DEVICE CHECK (VERY STRONG) --------------------

    bool CheckDevices()
    {
        HDEVINFO hDevInfo = SetupDiGetClassDevs(NULL, 0, 0, DIGCF_ALLCLASSES | DIGCF_PRESENT);
        if (hDevInfo == INVALID_HANDLE_VALUE)
            return false;

        SP_DEVINFO_DATA devInfo;
        devInfo.cbSize = sizeof(devInfo);

        char buffer[512];

        for (DWORD i = 0; SetupDiEnumDeviceInfo(hDevInfo, i, &devInfo); i++)
        {
            if (SetupDiGetDeviceRegistryPropertyA(
                hDevInfo,
                &devInfo,
                SPDRP_DEVICEDESC,
                NULL,
                (PBYTE)buffer,
                sizeof(buffer),
                NULL))
            {
                std::string dev = ToLower(buffer);

                if (dev.find("vmware") != std::string::npos ||
                    dev.find("virtualbox") != std::string::npos ||
                    dev.find("vbox") != std::string::npos ||
                    dev.find("qemu") != std::string::npos ||
                    dev.find("xen") != std::string::npos)
                {
                    SetupDiDestroyDeviceInfoList(hDevInfo);
                    return true;
                }
            }
        }

        SetupDiDestroyDeviceInfoList(hDevInfo);
        return false;
    }

    // -------------------- MAIN --------------------

    bool IsVM(std::string& reason)
    {
        if (HypervisorPresent())
        {
            reason = "Hypervisor Detected: " + GetHypervisorVendor();
            return true;
        }

        if (CheckBIOS())
        {
            reason = "VM BIOS Detected";
            return true;
        }

        if (CheckDevices())
        {
            reason = "VM Device Detected";
            return true;
        }

        return false;
    }
}