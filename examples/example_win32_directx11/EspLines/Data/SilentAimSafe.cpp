#include <atomic>
#include <cmath>
#include <cfloat>
#include <thread>
#include <src/Globals.hpp>
#include <EspLines/Offsets.hpp>
#include <EspLines/Memory/Memory.hpp>
#include <EspLines/Math/WordToScreen.hpp>
#include "SilentAimSafe.hpp"

namespace {

    std::atomic<bool> g_Running{ false };
    std::atomic<bool> g_Cancel{ false };
    std::thread g_SilentThread;

    // Get aim position based on setting (Head or Hip/Body)
    Vector3 GetAimPosition(const Player& entity, bool aimHead)
    {
        return aimHead ? entity.Head : entity.Hip;
    }

    Player* FindBestTargetForSilent()
    {
        auto& esp = g_Globals.EspConfig;
        auto& silent = g_Globals.Silent;

        if (g_Globals.EspConfig.Width <= 0 || g_Globals.EspConfig.Height <= 0 || !g_Globals.EspConfig.Matrix || g_Globals.EspConfig.Entities.empty())
            return nullptr;

        Player* bestTarget = nullptr;
        float bestPriority = FLT_MAX;

        const Vector2 screenCenter(g_Globals.EspConfig.Width * 0.5f, g_Globals.EspConfig.Height * 0.5f);
        const float maxDistance = static_cast<float>(silent.MaxDistance);
        const float maxFov = static_cast<float>(silent.Fov);

        for (auto& [addr, entity] : g_Globals.EspConfig.Entities)
        {
            if (!addr || addr == g_Globals.EspConfig.LocalPlayer)
                continue;

            if (!entity.IsKnown || entity.IsTeam == Bool3::True || entity.IsDead)
                continue;

            if (silent.IgnoreKnocked && entity.Pose == XPose::Knocked)
                continue;

            if (silent.IgnoreBots && entity.IsBot)
                continue;

            // Get aim position (Head or Hip)
            Vector3 aimPos = GetAimPosition(entity, silent.AimHead);

            const float playerDistance = Vector3::Distance(g_Globals.EspConfig.MainCamera, aimPos);
            if (playerDistance > maxDistance)
                continue;

            if (silent.TargetMode == 0) // Closest to Crosshair
            {
                const Vector2 target2D = W2S::WorldToScreen(
                    g_Globals.EspConfig.ViewMatrix,
                    aimPos,
                    g_Globals.EspConfig.Width,
                    g_Globals.EspConfig.Height);

                if (target2D.X < 1.0f || target2D.Y < 1.0f ||
                    target2D.X >= g_Globals.EspConfig.Width || target2D.Y >= g_Globals.EspConfig.Height)
                    continue;

                const float x = target2D.X - screenCenter.X;
                const float y = target2D.Y - screenCenter.Y;
                const float screenDist = std::sqrt(x * x + y * y);

                if (screenDist > maxFov)
                    continue;

                const float priority = screenDist + (playerDistance * 0.1f);
                if (priority < bestPriority)
                {
                    bestPriority = priority;
                    bestTarget = &entity;
                }
            }
            else // TargetMode == 1: Nearest Enemy (360)
            {
                if (playerDistance < bestPriority)
                {
                    bestPriority = playerDistance;
                    bestTarget = &entity;
                }
            }
        }

        return bestTarget;
    }

    void SilentLoop()
    {
        while (!g_Cancel.load())
        {
            if (!g_Globals.Silent.Enabled)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }

            if (!g_Globals.EspConfig.InMatch)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                continue;
            }

            // Check if player is shooting
            uint32_t localPlayer = g_Globals.EspConfig.LocalPlayer;
            if (!localPlayer)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                continue;
            }

            bool isShooting = false;
            Mem.ReadFast2(localPlayer + Offsets::sAim1, &isShooting);

            bool mousePressed = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;

            if (isShooting || mousePressed)
            {
                try
                {
                    SilentAim::HandleSilentAim();
                }
                catch (...)
                {
                    // Silent fail
                }
            }
            else
            {
                // Not shooting - save CPU
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
    }

}

void SilentAim::HandleSilentAim()
{
    if (!g_Globals.Silent.Enabled)
        return;

    const uint32_t localPlayer = g_Globals.EspConfig.LocalPlayer;
    if (!localPlayer || !g_Globals.EspConfig.Matrix)
        return;

    try
    {
        Player* bestTarget = FindBestTargetForSilent();
        if (!bestTarget)
            return;

        bool isShooting = false;
        if (!Mem.ReadFast2(localPlayer + Offsets::sAim1, &isShooting) || !isShooting)
            return;

        uint32_t weaponData = 0;
        if (!Mem.ReadFast2(localPlayer + Offsets::sAim2, &weaponData) || weaponData == 0)
            return;

        // Get aim position (Head or Hip)
        Vector3 aimPos = GetAimPosition(*bestTarget, g_Globals.Silent.AimHead);

        Vector3 startPos{};
        if (!Mem.ReadFast2(weaponData + Offsets::sAim3, &startPos))
            return;

        const Vector3 finalAim = aimPos - startPos;
        Mem.Write<Vector3>(weaponData + Offsets::sAim4, finalAim);
    }
    catch (...)
    {
    }
}

void SilentAim::Start()
{
    if (g_Running.load())
        return;

    g_Cancel.store(false);
    g_Running.store(true);

    if (g_SilentThread.joinable())
        g_SilentThread.join();

    g_SilentThread = std::thread(SilentLoop);
}

void SilentAim::Stop()
{
    if (!g_Running.load())
        return;

    g_Cancel.store(true);

    if (g_SilentThread.joinable())
        g_SilentThread.join();

    g_Running.store(false);
}

bool SilentAim::IsRunning()
{
    return g_Running.load();
}