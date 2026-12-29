#pragma once
#include "Memory.hpp"
#include <cstdint>

class MonoDictionary {
public:
    uintptr_t address;

    MonoDictionary(uintptr_t addr) : address(addr) {}

    uintptr_t getValues() const {
        // Android: rpm<uint64_t>(address + 0x28) + 0x20
        uintptr_t dictValues = Mem.Read<uintptr_t>(address + 0x28);
        return dictValues + 0x20;
    }

    int getNumValues() const {
        // Android: rpm<int>(address + 0x38)
        return Mem.Read<int>(address + 0x38);
    }
};
