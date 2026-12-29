#pragma once
#include <Windows.h>
#include <vector>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <iostream>
#include <TlHelp32.h>
#include <tchar.h>
#define WIN32_LEAN_AND_MEAN
#include <winternl.h>
#include <sstream>
#include <windows.h>
#include <mmsystem.h>
#include <map>
#include <mutex>
#include <chrono>
#include <thread>
#include <algorithm>
#include <future>
#include <cstdint>
#include <examples/example_win32_directx11/Auth/skStr.h>
#include "Smarty.h"
#include "AimMem.h"

#pragma comment(lib, "ntdll.lib")
#pragma comment(lib, "winmm.lib")

// Forward declarations
class AimMemory;

extern std::string MemoryLogs;
extern bool botIgnoreOnly;
extern int ScanType;
extern bool midinject;
extern bool fastinject;

// Constants
const int MaxScanResults = 50000;

// Equivalent of Scanner.FastScanMethods enum
enum FastScanMethods {
    None = 0,
    LastDigits = 1,
    UltraFast = 2
};

struct MEMORY_REGION {
    uint64_t dwBaseAddr;
    uint64_t dwMemorySize;
};

// Tuple equivalent
struct EntityTuple {
    std::vector<BYTE> Item1;  // headBytes
    std::vector<BYTE> Item2;  // chestBytes
    float Item3;              // distance
};

class Memory {
private:
    // Private fields
    bool _colliderMode = false;
    std::unordered_map<uint64_t, uint32_t> colliderPatchedEntities;
    std::chrono::steady_clock::time_point colliderHoldStartTime;
    bool colliderMouseHeld = false;
    bool colliderHoldLocked = false;
    std::unordered_map<uint64_t, std::chrono::steady_clock::time_point> entityAimbotStartTimes;
    std::unordered_set<uint64_t> entityAimbotCompleted;
    std::unordered_map<uint64_t, uint32_t> hitboxDetectedEntities;

    // Mutexes
    std::mutex mtx;
    std::mutex entityMutex;
    static std::mutex aliveMutex;

    // Reference to AimMemory instance
    AimMemory* aimMemory;

    // Helper methods using AimMemory's read/write functions
    template<typename T>
    bool ReadWithRetry(uint64_t address, T& value, int attempts = 3) {
        value = T();
        for (int i = 0; i < attempts; i++) {
            if (ReadMemory(address, value))
                return true;
        }
        return false;
    }

    // Generic read using AimMemory's functions
    template<typename T>
    bool ReadMemory(uint64_t address, T& value) {
        return aimMemory->SafeReadProcessMemory(address, reinterpret_cast<int&>(value));
    }

    // Specialized read for different types
    bool ReadMemory(uint64_t address, uint8_t& value) {
        int temp;
        if (aimMemory->SafeReadProcessMemory(address, temp)) {
            value = static_cast<uint8_t>(temp);
            return true;
        }
        return false;
    }

    bool ReadMemory(uint64_t address, uint32_t& value) {
        int temp;
        if (aimMemory->SafeReadProcessMemory(address, temp)) {
            value = static_cast<uint32_t>(temp);
            return true;
        }
        return false;
    }

    bool ReadMemory(uint64_t address, float& value) {
        int temp;
        if (aimMemory->SafeReadProcessMemory(address, temp)) {
            value = *reinterpret_cast<float*>(&temp);
            return true;
        }
        return false;
    }

    // Generic write using AimMemory's functions
    template<typename T>
    bool WriteMemory(uint64_t address, T value) {
        int temp = static_cast<int>(value);
        return aimMemory->SafeWriteProcessMemory(address, temp);
    }

    void SafeRestoreEntity(uint64_t baseAddr, const EntityTuple& entityData) {
        uint64_t headOffset = baseAddr + 0xB2;
        uint64_t chestOffset = baseAddr + (head ? 0xB6 : 0xE6);

        uint32_t dummy;
        if (ReadMemory(headOffset, dummy) && ReadMemory(chestOffset, dummy)) {
            uint32_t targetHead = *reinterpret_cast<const uint32_t*>(entityData.Item1.data());
            uint32_t targetChest = *reinterpret_cast<const uint32_t*>(entityData.Item2.data());

            WriteMemory(headOffset, targetHead);
            WriteMemory(chestOffset, targetChest);
        }
    }

    bool IsMouseDown() {
        return (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    }

    bool IsProcessAlive() {
        DWORD exitCode;
        if (GetExitCodeProcess(aimMemory->ProcessHandle, &exitCode)) {
            return exitCode == STILL_ACTIVE;
        }
        return false;
    }

public:
    // Public fields
    uint64_t SAddress = 0x0;
    uint64_t EAddress = 0x00007fffffffffff;
    uint32_t ProcessId = 0;
    bool fastMem = false;

    std::unordered_map<uint64_t, EntityTuple> allEntities;

    std::string ScanAimbot24 = "FF FF 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 FF FF FF FF 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? 00 00 00 00 00 00 00 00 00 00 00 00 00 00 A5 43 ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? ?? 80 BF";

    int fastScanMethod = FastScanMethods::LastDigits | FastScanMethods::UltraFast;
    std::string expectedOffset = "3AA";

    bool aimbotRunning = false;
    bool stopAllThreads = false;

    std::vector<BYTE> botValues = { 0x00 };
    std::unordered_set<uint64_t> aliveEntities;
    std::unordered_set<uint64_t> knockedEntities;
    std::unordered_set<uint64_t> deadEntities;
    std::unordered_map<uint64_t, int> missingCounter;
    int maxMissingFrames = 150;
    int aimDelay = 0;
    std::unordered_map<uint64_t, int> missingCounter69;

    bool head = true;
    bool toogleaim = true;
    bool ignorebot69 = false;
    bool ignoreKnocked = false;
    bool distanceMode = true;
    bool hitboxMode = false;
    float maxAimbotDistance = 55000.0f;

    // Collider Mode Config
    bool GetColliderMode() const { return _colliderMode; }
    void SetColliderMode(bool value) {
        _colliderMode = value;
        colliderNoReleaseRestore = value;
        distanceColliderMode = value;
        if (!value) {
            RestoreColliderPatches(true);
        }
    }

    uint64_t colliderReadOffset = 0xFA;
    int64_t colliderWriteOffset = -0x356;
    bool colliderNoReleaseRestore = false;
    bool distanceColliderMode = true;
    bool smartColliderMode = false;

    // Static members
    static int playersAlive;
    static int playersKnocked;
    static int playersDead;
    static int playersInRange;
    static bool isPlayerInMatch;
    static std::string ActiveHitboxTarget;
    static double LastActivationSeconds;

    // SDK patterns
    static std::string LastDigitsSearchPattern;
    static std::string LastDigitsReplacePattern;
    static std::string LastDigitsOffsetHex;
    static std::string AlignedSearchPattern;
    static std::string AlignedReplacePattern;
    static int AlignedValue;

    // Constructor
    Memory(AimMemory* memory) : aimMemory(memory) {
        // Constructor
    }

    void RestoreColliderPatches(bool forceAll = false) {
        if (aimMemory->ProcessHandle == INVALID_HANDLE_VALUE || !IsProcessAlive()) {
            std::lock_guard<std::mutex> lock(mtx);
            colliderPatchedEntities.clear();
            return;
        }

        std::lock_guard<std::mutex> lock(mtx);
        if (!colliderPatchedEntities.empty()) {
            std::vector<uint64_t> keysToRemove;
            for (auto& kvp : colliderPatchedEntities) {
                uint64_t baseAddr = kvp.first;

                if (smartColliderMode && !forceAll && hitboxDetectedEntities.find(baseAddr) != hitboxDetectedEntities.end()) {
                    continue;
                }

                uint32_t originalVal = kvp.second;
                uint64_t writeAddr = (uint64_t)((int64_t)baseAddr + colliderWriteOffset);

                uint32_t dummy;
                if (ReadMemory(writeAddr, dummy)) {
                    WriteMemory(writeAddr, originalVal);
                }
                keysToRemove.push_back(baseAddr);
            }
            for (auto key : keysToRemove) {
                colliderPatchedEntities.erase(key);
            }
        }
    }

    void ExtAimbot() {
        toogleaim = true;
        auto activationSw = std::chrono::steady_clock::now();
        LastActivationSeconds = 0;

        {
            std::lock_guard<std::mutex> lock(entityMutex);
            if (aimMemory->ProcessHandle != INVALID_HANDLE_VALUE) {
                for (auto& entity : allEntities) {
                    SafeRestoreEntity(entity.first, entity.second);
                }
                RestoreColliderPatches(true);
            }

            allEntities.clear();
            aliveEntities.clear();
            knockedEntities.clear();
            deadEntities.clear();
            missingCounter.clear();
            entityAimbotStartTimes.clear();
            entityAimbotCompleted.clear();
            hitboxDetectedEntities.clear();
        }

        {
            std::lock_guard<std::mutex> lock(aliveMutex);
            playersKnocked = 0;
            playersAlive = 0;
            playersDead = 0;
            playersInRange = 0;
            isPlayerInMatch = false;
        }

        aimbotRunning = false;
        stopAllThreads = true;

        if (!aimMemory->AttackProcess("HD-Player")) {
            std::cout << "NOT FOUND" << std::endl;
            return;
        }

        // Get system info for scanning range
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        DWORD_PTR SAddress = (DWORD_PTR)si.lpMinimumApplicationAddress;
        DWORD_PTR EAddress = (DWORD_PTR)si.lpMaximumApplicationAddress;

        std::cout << "Scanning..." << std::endl;
        auto sw = std::chrono::steady_clock::now();

        std::vector<DWORD_PTR> outOffsets;
        int offset = std::stoi(expectedOffset, nullptr, 16);

        // Parse pattern string to bytes
        std::vector<BYTE> pattern = ParsePatternString(ScanAimbot24);

        // Use existing scanning methods from AimMemory
        if (midinject) {
            aimMemory->MidFindPattern(SAddress, EAddress, pattern.data(), pattern.size(), outOffsets);
        }
        else if (fastinject) {
            aimMemory->FastFindPattern(SAddress, EAddress, pattern.data(), outOffsets);
        }
        else {
            aimMemory->SlowFindPattern(SAddress, EAddress, pattern.data(), outOffsets);
        }

        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - sw);
        std::cout << "Scan completed in " << elapsed.count() << " ms. Found: " << outOffsets.size() << std::endl;

        if (outOffsets.empty()) {
            std::cout << "No Enemy Found !" << std::endl;
            return;
        }

        std::vector<uint64_t> validAddresses;
        for (DWORD_PTR baseAddr : outOffsets) {
            DWORD_PTR botOffset = baseAddr - 0x8e;
            DWORD_PTR matchOffset = baseAddr - 0x36e;

            uint8_t matchValue;
            if (!ReadWithRetry(matchOffset, matchValue)) {
                if (missingCounter69.find(baseAddr) == missingCounter69.end()) missingCounter69[baseAddr] = 0;
                missingCounter69[baseAddr]++;
                continue;
            }

            if (ignorebot69) {
                uint8_t botValue;
                if (!ReadWithRetry(botOffset, botValue)) {
                    if (missingCounter69.find(baseAddr) == missingCounter69.end()) missingCounter69[baseAddr] = 0;
                    missingCounter69[baseAddr]++;
                    continue;
                }
                if (botValue == 0) continue;
            }
            validAddresses.push_back(baseAddr);
        }

        if (validAddresses.empty()) {
            std::cout << "No Enemy Found !" << std::endl;
            return;
        }

        {
            std::lock_guard<std::mutex> lock(entityMutex);
            for (uint64_t baseAddr : validAddresses) {
                uint64_t headOffset = baseAddr + 0xB2;
                uint64_t chestOffset = head ? (baseAddr + 0xB6) : (baseAddr + 0xE6);
                uint64_t distanceOffset = baseAddr - 514;

                uint32_t headVal, chestVal;
                float distance;

                if (!ReadWithRetry(headOffset, headVal) ||
                    !ReadWithRetry(chestOffset, chestVal)) {
                    continue;
                }

                if (!ReadWithRetry(distanceOffset, distance)) {
                    continue;
                }

                EntityTuple entity;
                entity.Item1.resize(sizeof(headVal));
                entity.Item2.resize(sizeof(chestVal));
                memcpy(entity.Item1.data(), &headVal, sizeof(headVal));
                memcpy(entity.Item2.data(), &chestVal, sizeof(chestVal));
                entity.Item3 = distance;

                allEntities[baseAddr] = entity;
                missingCounter[baseAddr] = 0;
            }
        }

        if (allEntities.empty()) {
            std::cout << "Failed !" << std::endl;
            return;
        }

        std::cout << "Applied" << std::endl;
        auto activationEnd = std::chrono::steady_clock::now();
        LastActivationSeconds = std::chrono::duration<double>(activationEnd - activationSw).count();

        aimbotRunning = true;
        stopAllThreads = false;

        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
        EntityMonitorNew();
    }

    // Helper to parse pattern string
    std::vector<BYTE> ParsePatternString(const std::string& pattern) {
        std::vector<BYTE> result;
        std::istringstream iss(pattern);
        std::string byteStr;

        while (iss >> byteStr) {
            if (byteStr == "??" || byteStr == "?") {
                result.push_back('?'); // Wildcard marker
            }
            else {
                try {
                    int val = std::stoi(byteStr, nullptr, 16);
                    result.push_back(static_cast<BYTE>(val));
                }
                catch (...) {
                    result.push_back('?');
                }
            }
        }
        return result;
    }

    void EntityMonitorNew() {
        std::vector<uint64_t> entitiesToRemove;
        std::unordered_map<uint64_t, int> pendingMissing;
        std::vector<std::string> activeHbList;
        std::vector<std::pair<uint64_t, EntityTuple>> snapshot;

        while (aimbotRunning && !stopAllThreads) {
            if (aimMemory->ProcessHandle == INVALID_HANDLE_VALUE) break;

            bool mouseDown = IsMouseDown();

            if (_colliderMode) {
                if (colliderHoldLocked) {
                    if (!mouseDown) {
                        colliderHoldLocked = false;
                        colliderMouseHeld = false;
                        std::lock_guard<std::mutex> lock(entityMutex);
                        entityAimbotStartTimes.clear();
                        entityAimbotCompleted.clear();
                    }
                    RestoreColliderPatches();
                }
                else if (!mouseDown) {
                    if (colliderMouseHeld) {
                        if (!colliderNoReleaseRestore) {
                            RestoreColliderPatches();
                        }
                        colliderMouseHeld = false;
                    }
                    std::lock_guard<std::mutex> lock(entityMutex);
                    entityAimbotStartTimes.clear();
                    entityAimbotCompleted.clear();
                }
                else {
                    if (!colliderMouseHeld) {
                        colliderMouseHeld = true;
                        colliderHoldStartTime = std::chrono::steady_clock::now();
                    }

                    if (std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - colliderHoldStartTime).count() >= 1000) {
                        RestoreColliderPatches();
                        colliderHoldLocked = true;
                    }
                }
            }

            entitiesToRemove.clear();
            pendingMissing.clear();
            activeHbList.clear();
            bool anyAimbotRunning = false;

            {
                std::lock_guard<std::mutex> lock(entityMutex);
                snapshot.clear();
                for (auto& kvp : allEntities) {
                    snapshot.push_back(kvp);
                }
            }

            aliveEntities.clear();
            knockedEntities.clear();
            deadEntities.clear();
            int rangeCount = 0;

            for (auto& entity : snapshot) {
                uint64_t baseAddr = entity.first;
                uint64_t headOffset = baseAddr + 0xB2;
                uint64_t chestOffset = head ? (baseAddr + 0xB6) : (baseAddr + 0xE6);
                uint64_t deadOffset = baseAddr - 858;
                uint64_t nockOffset = baseAddr + 1653;
                uint64_t matchOffset = baseAddr - 874;
                uint64_t distanceOffset = baseAddr - 514;

                uint8_t matchValue, nockByte, deadByte1;
                if (!ReadMemory(matchOffset, matchValue) ||
                    !ReadMemory(nockOffset, nockByte) ||
                    !ReadMemory(deadOffset, deadByte1)) {

                    int miss = pendingMissing.find(baseAddr) != pendingMissing.end() ? pendingMissing[baseAddr] + 1 : 1;
                    pendingMissing[baseAddr] = miss;
                    if (miss >= maxMissingFrames) entitiesToRemove.push_back(baseAddr);
                    continue;
                }

                bool isInMatch = (matchValue != 0);
                bool isAlive = (nockByte == 0x3F && deadByte1 == 0x00);
                bool isKnock = (nockByte != 0x3F && deadByte1 == 0x00);
                bool isDead = (deadByte1 == 0x01);

                if (isInMatch) {
                    isPlayerInMatch = true;

                    if (isAlive || isKnock) {
                        float distVal = 0;
                        ReadMemory(distanceOffset, distVal);
                        if (distVal * 50 > 0 && distVal * 50 <= maxAimbotDistance) {
                            rangeCount++;
                        }
                    }

                    if (isAlive) {
                        aliveEntities.insert(baseAddr);
                        pendingMissing[baseAddr] = 0;

                        if (_colliderMode) {
                            bool hasHitboxVal = false;
                            uint32_t hitboxVal = 0;
                            if (mouseDown && ReadMemory(baseAddr + colliderReadOffset, hitboxVal) && hitboxVal != 0) {
                                hasHitboxVal = true;
                            }

                            bool inColliderRange = true;
                            if (distanceColliderMode) {
                                float entityDist;
                                if (ReadMemory(distanceOffset, entityDist)) {
                                    inColliderRange = (entityDist * 50 > 0 && entityDist * 50 <= maxAimbotDistance);
                                }
                                else {
                                    inColliderRange = false;
                                }
                            }

                            bool runAimbot = false;
                            bool runCollider = false;
                            uint32_t currentHitboxVal = 0;

                            if (toogleaim) {
                                if (smartColliderMode) {
                                    auto hitIt = hitboxDetectedEntities.find(baseAddr);
                                    if (hitIt != hitboxDetectedEntities.end()) {
                                        currentHitboxVal = hitIt->second;
                                        runCollider = true;
                                    }

                                    if (mouseDown && inColliderRange) {
                                        if (hasHitboxVal) {
                                            hitboxDetectedEntities[baseAddr] = hitboxVal;
                                            currentHitboxVal = hitboxVal;
                                            runCollider = true;
                                        }

                                        if (!runCollider) {
                                            if (entityAimbotCompleted.find(baseAddr) == entityAimbotCompleted.end()) {
                                                auto timeIt = entityAimbotStartTimes.find(baseAddr);
                                                if (timeIt == entityAimbotStartTimes.end()) {
                                                    entityAimbotStartTimes[baseAddr] = std::chrono::steady_clock::now();
                                                }

                                                double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - entityAimbotStartTimes[baseAddr]).count();
                                                if (elapsed < 0.5) {
                                                    runAimbot = true;
                                                    anyAimbotRunning = true;
                                                }
                                                else {
                                                    entityAimbotCompleted.insert(baseAddr);
                                                }
                                            }
                                        }
                                    }

                                    if (runCollider) {
                                        runAimbot = false;
                                    }
                                }
                                else {
                                    if (mouseDown && inColliderRange) {
                                        if (hasHitboxVal) {
                                            hitboxDetectedEntities[baseAddr] = hitboxVal;
                                            currentHitboxVal = hitboxVal;
                                            runCollider = true;
                                        }
                                        else {
                                            auto hitIt = hitboxDetectedEntities.find(baseAddr);
                                            if (hitIt != hitboxDetectedEntities.end()) {
                                                currentHitboxVal = hitIt->second;
                                                runCollider = true;
                                            }
                                        }
                                    }
                                }
                            }

                            if (runAimbot) {
                                uint32_t curHead, curChest;
                                if (ReadMemory(headOffset, curHead) &&
                                    ReadMemory(chestOffset, curChest)) {

                                    uint32_t smartTargetHead = *reinterpret_cast<const uint32_t*>(entity.second.Item1.data());
                                    uint32_t smartTargetChest = *reinterpret_cast<const uint32_t*>(entity.second.Item2.data());

                                    if (curHead != smartTargetChest)
                                        WriteMemory(headOffset, smartTargetChest);
                                    if (curChest != smartTargetHead)
                                        WriteMemory(chestOffset, smartTargetHead);
                                }
                            }
                            else {
                                uint32_t currentHeadVal, currentChestVal;
                                if (ReadMemory(headOffset, currentHeadVal) &&
                                    ReadMemory(chestOffset, currentChestVal)) {

                                    uint32_t colTargetHead = *reinterpret_cast<const uint32_t*>(entity.second.Item1.data());
                                    uint32_t colTargetChest = *reinterpret_cast<const uint32_t*>(entity.second.Item2.data());

                                    if (currentHeadVal != colTargetHead)
                                        WriteMemory(headOffset, colTargetHead);
                                    if (currentChestVal != colTargetChest)
                                        WriteMemory(chestOffset, colTargetChest);
                                }
                            }

                            if (((hasHitboxVal && hitboxMode) || ((smartColliderMode || hitboxMode) && hitboxDetectedEntities.find(baseAddr) != hitboxDetectedEntities.end())) && inColliderRange) {
                                std::stringstream ss;
                                ss << "0x" << std::hex << baseAddr;
                                activeHbList.push_back(ss.str());
                            }

                            uint64_t writeAddr = (uint64_t)((int64_t)baseAddr + colliderWriteOffset);
                            if (runCollider) {
                                std::lock_guard<std::mutex> lock(mtx);
                                if (colliderPatchedEntities.find(baseAddr) == colliderPatchedEntities.end()) {
                                    uint32_t currentWriteVal;
                                    if (ReadMemory(writeAddr, currentWriteVal)) {
                                        colliderPatchedEntities[baseAddr] = currentWriteVal;
                                        if (currentWriteVal != currentHitboxVal) {
                                            WriteMemory(writeAddr, currentHitboxVal);
                                        }
                                    }
                                }
                                else {
                                    uint32_t currentWriteVal;
                                    if (ReadMemory(writeAddr, currentWriteVal) && currentWriteVal != currentHitboxVal) {
                                        WriteMemory(writeAddr, currentHitboxVal);
                                    }
                                }
                            }
                            else {
                                if (!colliderNoReleaseRestore) {
                                    std::lock_guard<std::mutex> lock(mtx);
                                    auto it = colliderPatchedEntities.find(baseAddr);
                                    if (it != colliderPatchedEntities.end()) {
                                        uint32_t originalWriteVal = it->second;
                                        if (smartColliderMode && hitboxDetectedEntities.find(baseAddr) != hitboxDetectedEntities.end()) {
                                            // Keep it written in memory
                                        }
                                        else {
                                            WriteMemory(writeAddr, originalWriteVal);
                                            colliderPatchedEntities.erase(it);
                                        }
                                    }
                                }
                            }
                            continue;
                        }

                        uint32_t currentHead, currentChest;
                        if (!ReadMemory(headOffset, currentHead) ||
                            !ReadMemory(chestOffset, currentChest)) {

                            int miss = pendingMissing.find(baseAddr) != pendingMissing.end() ? pendingMissing[baseAddr] + 1 : 1;
                            pendingMissing[baseAddr] = miss;
                            if (miss >= maxMissingFrames) entitiesToRemove.push_back(baseAddr);
                            continue;
                        }

                        uint32_t targetHead = *reinterpret_cast<const uint32_t*>(entity.second.Item1.data());
                        uint32_t targetChest = *reinterpret_cast<const uint32_t*>(entity.second.Item2.data());

                        float distance = 0;
                        if (distanceMode) {
                            ReadMemory(distanceOffset, distance);
                        }

                        bool inDistanceRange = !distanceMode || (distance * 50 > 0 && distance * 50 <= maxAimbotDistance);
                        bool shouldSwap = toogleaim && inDistanceRange;

                        if (hitboxMode) {
                            int hitboxValue = 0;
                            ReadMemory(baseAddr + 0xFA, reinterpret_cast<uint32_t&>(hitboxValue));
                            if (shouldSwap && hitboxValue != 0) {
                                std::stringstream ss;
                                ss << "0x" << std::hex << baseAddr;
                                activeHbList.push_back(ss.str());
                            }
                        }

                        if (shouldSwap) {
                            if (currentHead != targetChest)
                                WriteMemory(headOffset, targetChest);
                            if (currentChest != targetHead)
                                WriteMemory(chestOffset, targetHead);
                        }
                        else {
                            if (currentHead != targetHead)
                                WriteMemory(headOffset, targetHead);
                            if (currentChest != targetChest)
                                WriteMemory(chestOffset, targetChest);
                        }
                    }
                    else if (isKnock && !ignoreKnocked) {
                        knockedEntities.insert(baseAddr);
                        pendingMissing[baseAddr] = 0;

                        uint32_t currentHead, currentChest;
                        if (ReadMemory(headOffset, currentHead) &&
                            ReadMemory(chestOffset, currentChest)) {

                            uint32_t targetHead = *reinterpret_cast<const uint32_t*>(entity.second.Item1.data());
                            uint32_t targetChest = *reinterpret_cast<const uint32_t*>(entity.second.Item2.data());

                            if (currentHead != targetHead)
                                WriteMemory(headOffset, targetHead);
                            if (currentChest != targetChest)
                                WriteMemory(chestOffset, targetChest);
                        }
                    }
                    else if (isDead) {
                        deadEntities.insert(baseAddr);
                        pendingMissing[baseAddr] = 0;

                        uint32_t currentHead, currentChest;
                        if (ReadMemory(headOffset, currentHead) &&
                            ReadMemory(chestOffset, currentChest)) {

                            uint32_t targetHead = *reinterpret_cast<const uint32_t*>(entity.second.Item1.data());
                            uint32_t targetChest = *reinterpret_cast<const uint32_t*>(entity.second.Item2.data());

                            if (currentHead != targetHead)
                                WriteMemory(headOffset, targetHead);
                            if (currentChest != targetChest)
                                WriteMemory(chestOffset, targetChest);
                        }
                    }
                }
                else {
                    entitiesToRemove.push_back(baseAddr);
                }
            }

            {
                std::lock_guard<std::mutex> lock(entityMutex);
                for (auto& kv : pendingMissing) {
                    if (missingCounter.find(kv.first) == missingCounter.end()) missingCounter[kv.first] = 0;
                    missingCounter[kv.first] = kv.second;
                }

                for (auto baseAddr : entitiesToRemove) {
                    auto it = allEntities.find(baseAddr);
                    if (it != allEntities.end()) {
                        SafeRestoreEntity(baseAddr, it->second);
                    }

                    {
                        std::lock_guard<std::mutex> colliderLock(mtx);
                        auto colliderIt = colliderPatchedEntities.find(baseAddr);
                        if (colliderIt != colliderPatchedEntities.end()) {
                            uint64_t writeAddr = (uint64_t)((int64_t)baseAddr + colliderWriteOffset);
                            uint32_t dummy;
                            if (ReadMemory(writeAddr, dummy)) {
                                WriteMemory(writeAddr, colliderIt->second);
                            }
                            colliderPatchedEntities.erase(colliderIt);
                        }
                    }

                    allEntities.erase(baseAddr);
                    aliveEntities.erase(baseAddr);
                    knockedEntities.erase(baseAddr);
                    deadEntities.erase(baseAddr);
                    missingCounter.erase(baseAddr);
                    entityAimbotStartTimes.erase(baseAddr);
                    entityAimbotCompleted.erase(baseAddr);
                    hitboxDetectedEntities.erase(baseAddr);
                }
            }

            {
                std::lock_guard<std::mutex> lock(aliveMutex);
                playersAlive = (int)aliveEntities.size();
                playersKnocked = (int)knockedEntities.size();
                playersDead = (int)deadEntities.size();
                playersInRange = rangeCount;
            }

            if (hitboxMode || smartColliderMode) {
                ActiveHitboxTarget = std::to_string(activeHbList.size());
            }
            else {
                ActiveHitboxTarget = "0";
            }

            if (playersAlive == 0 && playersKnocked == 0 && playersDead == 0 && aimbotRunning && !stopAllThreads) {
                if (!aimbotRunning || stopAllThreads) break;

                std::lock_guard<std::mutex> lock(entityMutex);
                for (auto& entity : allEntities) {
                    SafeRestoreEntity(entity.first, entity.second);
                }
                allEntities.clear();
                aliveEntities.clear();
                knockedEntities.clear();
                deadEntities.clear();
                missingCounter.clear();
                hitboxDetectedEntities.clear();

                std::lock_guard<std::mutex> aliveLock(aliveMutex);
                playersKnocked = 0;
                playersAlive = 0;
                playersDead = 0;
                playersInRange = 0;
                isPlayerInMatch = false;

                std::cout << "Match ended" << std::endl;
                aimbotRunning = false;
                stopAllThreads = true;
            }

            if (_colliderMode && anyAimbotRunning) {
                colliderHoldStartTime = std::chrono::steady_clock::now();
            }

            int sleepMs = aimDelay > 0 ? aimDelay : 10;
            std::this_thread::sleep_for(std::chrono::milliseconds(sleepMs));
        }

        ActiveHitboxTarget = "0";
        RestoreColliderPatches(true);
    }

    void ToggleAimbot() {
        toogleaim = !toogleaim;
        std::cout << "Aimbot Toggle: " << (toogleaim ? "ON" : "OFF") << std::endl;

        if (!toogleaim) {
            std::lock_guard<std::mutex> lock(entityMutex);
            if (aimMemory->ProcessHandle != INVALID_HANDLE_VALUE) {
                for (auto& entity : allEntities) {
                    SafeRestoreEntity(entity.first, entity.second);
                }
                RestoreColliderPatches(true);
            }
            entityAimbotStartTimes.clear();
            entityAimbotCompleted.clear();
            hitboxDetectedEntities.clear();
        }
    }

    void StopAimbot() {
        aimbotRunning = false;
        stopAllThreads = true;

        std::lock_guard<std::mutex> lock(entityMutex);
        if (aimMemory->ProcessHandle != INVALID_HANDLE_VALUE) {
            for (auto& entity : allEntities) {
                SafeRestoreEntity(entity.first, entity.second);
            }
            RestoreColliderPatches(true);
        }
        allEntities.clear();
        aliveEntities.clear();
        knockedEntities.clear();
        deadEntities.clear();
        missingCounter.clear();
        entityAimbotStartTimes.clear();
        entityAimbotCompleted.clear();
        hitboxDetectedEntities.clear();

        std::lock_guard<std::mutex> aliveLock(aliveMutex);
        playersKnocked = 0;
        playersAlive = 0;
        playersDead = 0;
        playersInRange = 0;
        isPlayerInMatch = false;
        ActiveHitboxTarget = "0";

        std::cout << "Aimbot STOPPED" << std::endl;
    }

    // SDK Methods
    bool LastDigitsOn() {
        if (LastDigitsSearchPattern.empty() || LastDigitsReplacePattern.empty()) {
            std::cout << "[-] Memory.LastDigitsSearchPattern / LastDigitsReplacePattern set koren." << std::endl;
            return false;
        }

        if (!aimMemory->AttackProcess("HD-Player")) {
            std::cout << "[-] HD-Player not found." << std::endl;
            return false;
        }

        SYSTEM_INFO si;
        GetSystemInfo(&si);
        DWORD_PTR SAddress = (DWORD_PTR)si.lpMinimumApplicationAddress;
        DWORD_PTR EAddress = (DWORD_PTR)si.lpMaximumApplicationAddress;

        int offset = std::stoi(LastDigitsOffsetHex, nullptr, 16);

        std::vector<BYTE> searchPattern = ParsePatternString(LastDigitsSearchPattern);
        std::vector<BYTE> replacePattern = ParsePatternString(LastDigitsReplacePattern);

        std::vector<DWORD_PTR> foundAddresses;

        if (midinject) {
            aimMemory->MidFindPattern(SAddress, EAddress, searchPattern.data(), searchPattern.size(), foundAddresses);
        }
        else if (fastinject) {
            aimMemory->FastFindPattern(SAddress, EAddress, searchPattern.data(), foundAddresses);
        }
        else {
            aimMemory->SlowFindPattern(SAddress, EAddress, searchPattern.data(), foundAddresses);
        }

        if (foundAddresses.empty()) {
            std::cout << "[-] LastDigits scan failed." << std::endl;
            return false;
        }

        // Apply offset and replace
        int replaced = 0;
        DWORD oldProtect;
        for (auto addr : foundAddresses) {
            DWORD_PTR targetAddr = addr + offset;
            ZwProtectVirtualMemory(aimMemory->ProcessHandle, (LPVOID)targetAddr, replacePattern.size(), PAGE_EXECUTE_READWRITE, &oldProtect);
            WriteProcessMemory(aimMemory->ProcessHandle, (LPVOID)targetAddr, replacePattern.data(), replacePattern.size(), NULL);
            ZwProtectVirtualMemory(aimMemory->ProcessHandle, (LPVOID)targetAddr, replacePattern.size(), PAGE_EXECUTE_READ, &oldProtect);
            replaced++;
        }

        if (replaced > 0) {
            std::cout << "[+] LastDigits scan + replace success: " << replaced << std::endl;
            return true;
        }

        std::cout << "[-] LastDigits scan + replace failed." << std::endl;
        return false;
    }

    bool AlignedOn() {
        if (AlignedSearchPattern.empty() || AlignedReplacePattern.empty()) {
            std::cout << "[-] Memory.AlignedSearchPattern / AlignedReplacePattern set koren." << std::endl;
            return false;
        }

        if (!aimMemory->AttackProcess("HD-Player")) {
            std::cout << "[-] HD-Player not found." << std::endl;
            return false;
        }

        SYSTEM_INFO si;
        GetSystemInfo(&si);
        DWORD_PTR SAddress = (DWORD_PTR)si.lpMinimumApplicationAddress;
        DWORD_PTR EAddress = (DWORD_PTR)si.lpMaximumApplicationAddress;

        std::vector<BYTE> searchPattern = ParsePatternString(AlignedSearchPattern);
        std::vector<BYTE> replacePattern = ParsePatternString(AlignedReplacePattern);

        std::vector<DWORD_PTR> foundAddresses;

        if (midinject) {
            aimMemory->MidFindPattern(SAddress, EAddress, searchPattern.data(), searchPattern.size(), foundAddresses);
        }
        else if (fastinject) {
            aimMemory->FastFindPattern(SAddress, EAddress, searchPattern.data(), foundAddresses);
        }
        else {
            aimMemory->SlowFindPattern(SAddress, EAddress, searchPattern.data(), foundAddresses);
        }

        if (foundAddresses.empty()) {
            std::cout << "[-] Aligned scan failed." << std::endl;
            return false;
        }

        // Apply alignment offset and replace
        int replaced = 0;
        DWORD oldProtect;
        for (auto addr : foundAddresses) {
            DWORD_PTR targetAddr = addr + AlignedValue;
            ZwProtectVirtualMemory(aimMemory->ProcessHandle, (LPVOID)targetAddr, replacePattern.size(), PAGE_EXECUTE_READWRITE, &oldProtect);
            WriteProcessMemory(aimMemory->ProcessHandle, (LPVOID)targetAddr, replacePattern.data(), replacePattern.size(), NULL);
            ZwProtectVirtualMemory(aimMemory->ProcessHandle, (LPVOID)targetAddr, replacePattern.size(), PAGE_EXECUTE_READ, &oldProtect);
            replaced++;
        }

        if (replaced > 0) {
            std::cout << "[+] Aligned scan + replace success: " << replaced << std::endl;
            return true;
        }

        std::cout << "[-] Aligned scan + replace failed." << std::endl;
        return false;
    }
};

// Static member definitions
std::mutex Memory::aliveMutex;

int Memory::playersAlive = 0;
int Memory::playersKnocked = 0;
int Memory::playersDead = 0;
int Memory::playersInRange = 0;
bool Memory::isPlayerInMatch = false;
std::string Memory::ActiveHitboxTarget = "0";
double Memory::LastActivationSeconds = 0;

std::string Memory::LastDigitsSearchPattern = "";
std::string Memory::LastDigitsReplacePattern = "";
std::string Memory::LastDigitsOffsetHex = "3AA";
std::string Memory::AlignedSearchPattern = "";
std::string Memory::AlignedReplacePattern = "";
int Memory::AlignedValue = 2;