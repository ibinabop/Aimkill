#pragma once
#include <Windows.h>
#include <string>
#include <vector>
#include <algorithm>

namespace DetectVM
{
    namespace HyperV
    {
        // 🔹 convert to lowercase
        inline std::string ToLower(std::string s)
        {
            std::transform(s.begin(), s.end(), s.begin(), ::tolower);
            return s;
        }

        // 🔹 read registry value safely
        inline std::string ReadRegValue(const char* valueName)
        {
            HKEY hKey{};
            char buffer[256]{};
            DWORD size = sizeof(buffer);

            if (RegOpenKeyExA(HKEY_LOCAL_MACHINE,
                "SYSTEM\\HardwareConfig\\Current\\",
                0, KEY_QUERY_VALUE, &hKey) == ERROR_SUCCESS)
            {
                if (RegGetValueA(hKey, NULL, valueName,
                    RRF_RT_REG_SZ, NULL, buffer, &size) == ERROR_SUCCESS)
                {
                    RegCloseKey(hKey);
                    return std::string(buffer);
                }
                RegCloseKey(hKey);
            }
            return {};
        }

        // 🔹 check for VM keywords
        inline bool ContainsVMHint(const std::string& value)
        {
            static std::vector<std::string> vmHints = {
                "microsoft corporation",
                "virtual machine",
                "vmware",
                "virtualbox",
                "vbox",
                "qemu",
                "kvm",
                "xen",
                "hyper-v",
                "parallels"
            };

            std::string lower = ToLower(value);

            for (const auto& hint : vmHints)
            {
                if (lower.find(hint) != std::string::npos)
                    return true;
            }
            return false;
        }

        // 🔥 unified check
        inline bool IsHyperV()
        {
            std::string manufacturer = ReadRegValue("SystemManufacturer");
            std::string biosVendor = ReadRegValue("BIOSVendor");
            std::string family = ReadRegValue("SystemFamily");
            std::string product = ReadRegValue("SystemProductName");

#ifdef _DEBUG
            printf("Manufacturer: %s\n", manufacturer.c_str());
            printf("BIOS Vendor : %s\n", biosVendor.c_str());
            printf("Family      : %s\n", family.c_str());
            printf("Product     : %s\n", product.c_str());
#endif

            return ContainsVMHint(manufacturer) ||
                ContainsVMHint(biosVendor) ||
                ContainsVMHint(family) ||
                ContainsVMHint(product);
        }
    }
}