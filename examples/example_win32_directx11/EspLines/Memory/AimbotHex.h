#pragma once
#include <Windows.h>
#include <atomic>
#include <thread>
#include <chrono>
#include <random>
#include <cstdint>
#include "EspLines/Player.h"
#include "EspLines/Math/Vector/Vector3.hpp"
#include "EspLines/Math/WordToScreen.hpp"
#include "EspLines/Memory/Memory.hpp"
#include "src/Globals.hpp"



enum class TargetBone { Head, Spine, Hip };

namespace ColliderStealth 
{
    inline std::random_device rd;
    inline std::mt19937 gen(rd());

    inline void HumanDelay(int baseMs, int variationMs) 
    {
        std::uniform_int_distribution<> delayDist(0, variationMs);
        int delay = baseMs + delayDist(gen);
        std::this_thread::sleep_for(std::chrono::milliseconds(delay));
    }

    inline bool IsValidAddress(uintptr_t addr) 
    {
        return (addr != 0 && addr != 0xFFFFFFFF);
    }
}

class ColliderAimbot 
{
private:
    std::thread workerThread;
    std::atomic<bool> isRunning{ false };
    std::atomic<bool> cancelToken{ false };

    uintptr_t lastTarget = 0;
    int targetSwitchCooldown = 0;
    std::chrono::steady_clock::time_point lastCheck;

public:
    bool Enabled = false;
    int AimKey = VK_LBUTTON;
    float FOV = 150.0f;
    float MaxDistance = 300.0f;
    float Smooth = 5.0f;
    TargetBone TargetBoneType = TargetBone::Head;
    bool IgnoreKnocked = true;
    float Delay = 0.0f;

private:
    Vector3 GetTargetPosition(const Player& player) 
    {
        switch (TargetBoneType) 
        {
        case TargetBone::Head: return player.Head;
        case TargetBone::Spine: return player.Groin;
        case TargetBone::Hip: return player.Hip;
        }
        return player.Head;
    }

    Player* FindBestTarget() 
    {
        Player* bestTarget = nullptr;
        float minScore = FLT_MAX;

        ImVec2 screenCenter(g_Globals.EspConfig.Width / 2.0f, g_Globals.EspConfig.Height / 2.0f);
        float fovSq = FOV * FOV;

        for (auto& pair : g_Globals.EspConfig.Entities) 
        {
            Player& entity = pair.second;

            if (entity.IsDead || !entity.IsKnown) continue;
            if (IgnoreKnocked && entity.IsKnocked) continue;

            Vector3 targetPos = GetTargetPosition(entity);

            float distSq = Vector3::SqrMagnitude(g_Globals.EspConfig.MainCamera - targetPos);
            if (distSq > MaxDistance * MaxDistance) continue;

            ImVec2 screenPos = W2S::WorldToScreenImVec2(
                g_Globals.EspConfig.ViewMatrix, targetPos,
                g_Globals.EspConfig.Width, g_Globals.EspConfig.Height
            );
            if (screenPos.x < 1.0f || screenPos.y < 1.0f) continue;

            float dx = screenPos.x - screenCenter.x;
            float dy = screenPos.y - screenCenter.y;
            float crosshairDistSq = dx * dx + dy * dy;
            if (crosshairDistSq > fovSq) continue;

            float score = crosshairDistSq * 0.7f + distSq * 0.3f;

            if (score < minScore) 
            {
                minScore = score;
                bestTarget = &entity;
            }
        }

        return bestTarget;
    }

    void Worker() 
    {
        using namespace ColliderStealth;

        while (!cancelToken.load()) 
        {
            auto now = std::chrono::steady_clock::now();

            int interval = Enabled ? 16 : 50;
            if (std::chrono::duration_cast<std::chrono::milliseconds>(now - lastCheck).count() < interval) 
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                continue;
            }
            lastCheck = now;

            bool keyPressed = (GetAsyncKeyState(AimKey) & 0x8000) != 0;


            if (g_Globals.AimBot.NoRecoil) 
            {
                uintptr_t localPlayer = g_Globals.EspConfig.LocalPlayer;
                if (localPlayer != 0) 
                {
                    uintptr_t weaponAddr = Mem.ReadS<uintptr_t>(localPlayer + Offsets::Weapon);
                    if (weaponAddr != 0)
                    {
                        uintptr_t weaponData = Mem.ReadS<uintptr_t>(weaponAddr + Offsets::WeaponData);
                        if (weaponData != 0) 
                        {
                            float recoil = Mem.ReadS<float>(weaponData + Offsets::WeaponRecoil);
                            if (recoil != 0.0f) 
                            {
                                Mem.Write<float>(weaponData + Offsets::WeaponRecoil, 0.0f);
                            }
                        }
                    }
                }
            }

            if ((!Enabled && !g_Globals.AimBot.AimLock) || !keyPressed) 
            {
                if (lastTarget != 0)
                {
                    Mem.Write<int>(lastTarget + Offsets::ColliderWrite, 0);
                    lastTarget = 0;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
                continue;
            }


            Player* target = FindBestTarget();

            if (target == nullptr) {
                if (lastTarget != 0) {
                    Mem.Write<int>(lastTarget + Offsets::ColliderWrite, 0);
                    lastTarget = 0;
                }
                HumanDelay(10, 5);
                continue;
            }

            // --- Aimlock Logic ---
            if (g_Globals.AimBot.AimLock && keyPressed) {
                uintptr_t localPlayer = g_Globals.EspConfig.LocalPlayer;
                if (localPlayer != 0) {
                    uintptr_t weaponAddr = Mem.ReadS<uintptr_t>(localPlayer + Offsets::Weapon);
                    if (weaponAddr != 0) {
                        Mem.Write<float>(weaponAddr + Offsets::AimLock, -1.0f);
                    }
                }
            }

            uintptr_t targetAddr = target->Address;

            if (lastTarget != 0 && lastTarget != targetAddr && targetSwitchCooldown > 0) {
                targetSwitchCooldown -= interval;
                HumanDelay(10, 10);
                continue;
            }

            uint32_t headColliderAddr = static_cast<uint32_t>(targetAddr + Offsets::Collider);
            uint32_t lockedAimAddr = static_cast<uint32_t>(targetAddr + Offsets::LockedAimingCollider);

            if (!IsValidAddress(headColliderAddr) || !IsValidAddress(lockedAimAddr)) {
                HumanDelay(10, 5);
                continue;
            }

            uint32_t collider = Mem.ReadS<uint32_t>(headColliderAddr);
            if (collider == 0) {
                HumanDelay(10, 5);
                continue;
            }

            uint32_t current = Mem.ReadS<uint32_t>(lockedAimAddr);
            if (current != collider) {
                if (Delay > 0.0f) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(static_cast<int>(Delay)));
                }

                Mem.Write<uint32_t>(lockedAimAddr, 0);
                Mem.Write<uint32_t>(lockedAimAddr, collider);
                std::this_thread::sleep_for(std::chrono::milliseconds(15));
                Mem.Write<uint32_t>(lockedAimAddr, 0);
                lastTarget = targetAddr;
            }
            else {
                HumanDelay(3, 3);
            }
        }
    }

public:
    void Start() {
        if (isRunning.load()) return;
        cancelToken.store(false);
        isRunning.store(true);
        workerThread = std::thread(&ColliderAimbot::Worker, this);
    }

    void Stop() {
        if (!isRunning.load()) return;
        cancelToken.store(true);
        isRunning.store(false);
        if (workerThread.joinable()) workerThread.join();

        if (lastTarget != 0) {
            Mem.Write<int>(lastTarget + Offsets::ColliderWrite, 0);
            lastTarget = 0;
        }
    }

    bool IsRunning() const { return isRunning.load(); }

    ~ColliderAimbot() { Stop(); }
};

inline ColliderAimbot g_ColliderAimbot;
