#ifndef VMDETECT_H
#define VMDETECT_H

#include <windows.h>
#include <intrin.h>
#include <cstring> // Required for memcpy
#include <iostream>

class VMDetect {
public:
    inline bool invalidTSC() {
        UINT64 timestampOne = __rdtsc();
        UINT64 timestampTwo = __rdtsc();
        return ((timestampTwo - timestampOne) > 500);
    }

    inline bool isVirtualizedCPU() {
        int cpuInfo[4];
        __cpuid(cpuInfo, 1);

        if (!(cpuInfo[2] & (1 << 31))) {
            return false;
        }

        const int queryVendorIdMagic = 0x40000000;
        constexpr int vendorIdLength = 13;
        char hyperVendorId[vendorIdLength];

        __cpuid(cpuInfo, queryVendorIdMagic);
        memcpy(hyperVendorId, &cpuInfo[1], 4);
        memcpy(hyperVendorId + 4, &cpuInfo[2], 4);
        memcpy(hyperVendorId + 8, &cpuInfo[3], 4);
        hyperVendorId[12] = '\0';

        static const char* vendors[] = {
            "KVMKVMKVM\0\0\0",
            "Microsoft Hv",
            "VMwareVMware",
            "XenVMMXenVMM",
            "prl hyperv  ",
            "VBoxVBoxVBox"
        };

        for (const auto& vendor : vendors) {
            if (!memcmp(vendor, hyperVendorId, vendorIdLength)) {
                return true;
            }
        }

        return false;
    }

    inline bool isVM() {
        return invalidTSC() && isVirtualizedCPU();
    }
};

inline void CheckVM() {
    VMDetect vmDetector;

    if (vmDetector.invalidTSC()) {
        std::cout << "Invalid TSC detected! Possible VM environment." << std::endl;
    }
    else {
        std::cout << "TSC check passed." << std::endl;
    }

    if (vmDetector.isVirtualizedCPU()) {
        std::cout << "Virtualized CPU detected! Running inside a VM." << std::endl;
    }
    else {
        std::cout << "No virtualization detected in CPU." << std::endl;
    }

    if (vmDetector.isVM()) {
        std::cout << "VM detected!" << std::endl;
    }
    else {
        std::cout << "Running on a physical machine." << std::endl;
    }
}

#endif // VMDETECT_H
