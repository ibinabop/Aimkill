#include <imgui.h>
#include <imgui_internal.h>

#include <EspLines/Memory/Memory.hpp>
#include <EspLines/Math/Vector/Vector3.hpp>
#include <EspLines/Math/Vector/Vector2.hpp>
#include <EspLines/Math/WordToScreen.hpp>

#include <src/Globals.hpp>
#include <EspLines/Offsets.hpp>

#include <unordered_map>
#include <thread>
#include <atomic>
#include <chrono>
#include <algorithm>

#include "ForceAim.hpp"

static std::atomic<bool> ForceAimRunning{ false };
static std::thread ForceAimThread;

static std::unordered_map<uint32_t, Vector3> ForceAimOrgPos;
static uint32_t ForceAimCurrentTargetId = 0;
static bool isTargetPositionLocked = false;

static inline bool IsZeroVec(const Vector3& v, float eps = 0.001f)
{
    return Vector3::Distance(v, Vector3{ 0,0,0 }) < eps;
}

bool HeadOnly::HeadOnlyAim::IsLocalFiring()
{
    uint32_t localPlayer = g_Globals.EspConfig.LocalPlayer;
    if (!localPlayer) return false;

    bool firing = false;
    Mem.ReadFast2(localPlayer + Offsets::isFiring, &firing);
    return firing;
}

uint32_t HeadOnly::HeadOnlyAim::FindBestTarget()
{
    auto& Esp = g_Globals.EspConfig;
    auto& Exploit = g_Globals.Exploits;

    if (Esp.Width <= 0 || Esp.Height <= 0 || !Esp.Matrix || Esp.Entities.empty())
        return 0;

    Vector2 screenCenter{ Esp.Width * 0.5f, Esp.Height * 0.5f };

    float closestDistance = FLT_MAX;
    uint32_t bestTarget = 0;

    for (const auto& [addr, entity] : Esp.Entities)
    {
        // --------------------------------------------------
        // BASIC FILTERS
        // --------------------------------------------------

        if (!addr)
            continue;

        if (addr == Esp.LocalPlayer)
            continue;

        if (!entity.IsKnown)
            continue;

        if (entity.IsDead)
            continue;

        if (entity.IsTeam == Bool3::True)
            continue;

        if (Exploit.ForceAimIgnoreKnocked && entity.IsKnocked)
            continue;

        // --------------------------------------------------
        // BOT FILTER
        // --------------------------------------------------

        if (Exploit.ForceAimignoreBots)
        {
            if (entity.IsBot || entity.Name.empty())
                continue;

            bool isBot = false;
            if (Mem.ReadFast2(addr + Offsets::IsClientBot, &isBot) && isBot)
                continue;
        }

        // --------------------------------------------------
        // INVALID HEAD POSITION
        // --------------------------------------------------

        if (IsZeroVec(entity.Head))
            continue;

        // --------------------------------------------------
        // DISTANCE CHECK (matches C# logic)
        // --------------------------------------------------

        float playerDistance = Vector3::Distance(Esp.MainCamera, entity.Head);

        if (playerDistance > Exploit.ForceAimMaxDistance ||
            playerDistance <= Exploit.minDistanceToSkip)  // Matches C# `distance <= 6f`
            continue;

        // --------------------------------------------------
        // WORLD TO SCREEN
        // --------------------------------------------------

        Vector2 head2D = W2S::WorldToScreen(
            Esp.ViewMatrix,
            entity.Head,
            Esp.Width,
            Esp.Height
        );

        // Matches C#: `if (head2D.X < 0 || head2D.Y < 0) continue;`
        if (head2D.X < 0 || head2D.Y < 0)
            continue;

        // --------------------------------------------------
        // CROSSHAIR DISTANCE (matches C# exactly)
        // --------------------------------------------------

        float crosshairDistance = Vector2::Distance(screenCenter, head2D);

        if (crosshairDistance < closestDistance)
        {
            closestDistance = crosshairDistance;
            bestTarget = addr;
        }
    }

    // Matches C#: returns best target (no FOV check here in C#)
    return bestTarget;
}

void HeadOnly::HeadOnlyAim::RestoreOriginalPosition()
{
    if (!isTargetPositionLocked || !ForceAimCurrentTargetId)
        return;

    auto it = ForceAimOrgPos.find(ForceAimCurrentTargetId);
    if (it == ForceAimOrgPos.end())
        return;

    uint32_t root, tVal, tObj, matrix;

    if (Mem.ReadFast2(ForceAimCurrentTargetId + Offsets::Bones::Root, &root) && root &&
        Mem.ReadFast2(root + 0x8, &tVal) && tVal &&
        Mem.ReadFast2(tVal + 0x8, &tObj) && tObj &&
        Mem.ReadFast2(tObj + 0x20, &matrix) && matrix)
    {
        Mem.Write<Vector3>(matrix + 0x60, it->second);
    }

    ForceAimOrgPos.erase(it);
    ForceAimCurrentTargetId = 0;
    isTargetPositionLocked = false;
}

void HeadOnly::HeadOnlyAim::MoveTargetToCrosshair(uint32_t entityAddr)
{
    auto& Esp = g_Globals.EspConfig;
    auto& Exploit = g_Globals.Exploits;

    if (!entityAddr)
        return;

    //---------------------------------------------------------
    // ENTITY LOOKUP
    //---------------------------------------------------------

    auto it = Esp.Entities.find(entityAddr);
    if (it == Esp.Entities.end())
        return;

    const Player& entity = it->second;

    //---------------------------------------------------------
    // ENEMY FILTER (matches C#)
    //---------------------------------------------------------

    if (!entity.IsKnown)
        return;

    if (entity.IsDead)
        return;

    if (entity.IsTeam == Bool3::True)
        return;

    //---------------------------------------------------------
    // IGNORE KNOCKED (matches C#)
    //---------------------------------------------------------

    if (Exploit.ForceAimIgnoreKnocked)
    {
        if (entity.IsKnocked)
            return;

        int pose = 0;
        if (Mem.ReadFast2(entityAddr + Offsets::XPose, &pose))
        {
            if (pose == (int)XPose::Knocked)
                return;
        }
    }

    //---------------------------------------------------------
    // IGNORE BOTS (matches C#)
    //---------------------------------------------------------

    if (Exploit.ForceAimignoreBots)
    {
        if (entity.IsBot || entity.Name.empty())
            return;

        bool isBot = false;
        if (Mem.ReadFast2(entityAddr + Offsets::IsClientBot, &isBot) && isBot)
            return;
    }

    //---------------------------------------------------------
    // SELECT BONE (matches C#: Head or Hip)
    //---------------------------------------------------------

    Vector3 bone;

    if ((int)Exploit.g_PullBoneTarget == 0)
        bone = entity.Head;
    else
        bone = entity.Hip;

    if (IsZeroVec(bone))
        return;

    //---------------------------------------------------------
    // SCREEN CENTER (matches C#)
    //---------------------------------------------------------

    Vector2 screenCenter{
        Esp.Width * 0.5f,
        Esp.Height * 0.5f
    };

    //---------------------------------------------------------
    // WORLD TO SCREEN (matches C#)
    //---------------------------------------------------------

    Vector2 boneScreen = W2S::WorldToScreen(
        Esp.ViewMatrix,
        bone,
        Esp.Width,
        Esp.Height
    );

    // Matches C#: `if (head2D.X < 0 || head2D.Y < 0) continue;`
    if (boneScreen.X < 0 || boneScreen.Y < 0)
        return;

    // Matches C#: screen distance check
    float screenDistance = Vector2::Distance(boneScreen, screenCenter);
    if (screenDistance > Exploit.ForceAimPullRange)
        return;

    //---------------------------------------------------------
    // UNITY TRANSFORM CHAIN (matches C#)
    //---------------------------------------------------------

    uint32_t root = 0;
    uint32_t access = 0;
    uint32_t data = 0;
    uint32_t matrix = 0;

    Vector3 rootPos;

    // Root Transform
    if (!Mem.ReadFast2(entityAddr + Offsets::Bones::Root, &root) || !root)
        return;

    // TransformAccess
    if (!Mem.ReadFast2(root + 0x8, &access) || !access)
        return;

    // TransformData
    if (!Mem.ReadFast2(access + 0x8, &data) || !data)
        return;

    // Matrix
    if (!Mem.ReadFast2(data + 0x20, &matrix) || !matrix)
        return;

    // Get current root position (matches C#)
    if (!Mem.ReadFast2(matrix + 0x60, &rootPos))
        return;

    //---------------------------------------------------------
    // DEPTH CALCULATION (matches C#)
    //---------------------------------------------------------

    float depth = Vector3::Distance(Esp.MainCamera, bone);

    //---------------------------------------------------------
    // CAMERA FORWARD VECTOR (matches C# ViewDir approach)
    //---------------------------------------------------------

    Vector3 viewDir{
        Esp.ViewMatrix.m02,
        Esp.ViewMatrix.m12,
        Esp.ViewMatrix.m22
    };

    viewDir = Vector3::Normalized(viewDir);

    //---------------------------------------------------------
    // PROJECT TARGET TO CROSSHAIR (matches C# ScreenToWorldForMagnet)
    //---------------------------------------------------------

    Vector3 targetHeadPos = Esp.MainCamera + viewDir * depth;

    //---------------------------------------------------------
    // CALCULATE DELTA (matches C# exactly)
    //---------------------------------------------------------

    float deltaX = targetHeadPos.X - bone.X;
    float deltaY = targetHeadPos.Y - bone.Y;
    float deltaZ = targetHeadPos.Z - bone.Z;

    // ==========================================================
    // ⚡ MAGNET PULL DOWNWARD-ONLY RESTRICTION ⚡
    // Matches C# exactly
    // ==========================================================

    // ONLY ALLOW DOWNWARD MOVEMENT, BLOCK UPWARD
    if (deltaY > 0)
        deltaY = 0;  // UP movement completely blocked

    // DOWN movement allowed (no limit)
    // C# comment: "Agar down limit chahiye toh: else if (deltaY < -2f) deltaY = -2f;"
    // if (deltaY < -2.0f) deltaY = -2.0f;  // Optional limit

    //---------------------------------------------------------
    // CALCULATE NEW POSITION (matches C#)
    //---------------------------------------------------------

    Vector3 newRootPos{
        rootPos.X + deltaX,
        rootPos.Y + deltaY,  // Only down movement, no up
        rootPos.Z + deltaZ
    };

    //---------------------------------------------------------
    // WRITE NEW POSITION (matches C#)
    //---------------------------------------------------------

    Mem.Write<Vector3>(matrix + 0x60, newRootPos);
}

void HeadOnly::HeadOnlyAim::Start()
{
    bool expected = false;
    if (!ForceAimRunning.compare_exchange_strong(expected, true))
        return;

    ForceAimThread = std::thread([] {

        while (ForceAimRunning)
        {
            auto& Exploit = g_Globals.Exploits;
            auto& Esp = g_Globals.EspConfig;

            if (!Exploit.ForceAimEnable ||
                Esp.Width <= 0 ||
                Esp.Height <= 0 ||
                !Esp.Matrix)
            {
                RestoreOriginalPosition();
                std::this_thread::sleep_for(
                    std::chrono::milliseconds(Exploit.TickMs));
                continue;
            }

            if (!IsLocalFiring())
            {
                RestoreOriginalPosition();
                std::this_thread::sleep_for(
                    std::chrono::milliseconds(Exploit.TickMs));
                continue;
            }

            uint32_t target = FindBestTarget();

            if (!target)
            {
                RestoreOriginalPosition();
                std::this_thread::sleep_for(
                    std::chrono::milliseconds(Exploit.TickMs));
                continue;
            }

            // Store original position if not already stored (matches C#)
            if (ForceAimOrgPos.find(target) == ForceAimOrgPos.end())
            {
                uint32_t root, tVal, tObj, matrix;
                Vector3 pos;

                if (Mem.ReadFast2(target + Offsets::Bones::Root, &root) && root &&
                    Mem.ReadFast2(root + 0x8, &tVal) && tVal &&
                    Mem.ReadFast2(tVal + 0x8, &tObj) && tObj &&
                    Mem.ReadFast2(tObj + 0x20, &matrix) && matrix &&
                    Mem.ReadFast2(matrix + 0x60, &pos))
                {
                    ForceAimOrgPos[target] = pos;
                }
            }

            // Apply magnet pull
            MoveTargetToCrosshair(target);

            ForceAimCurrentTargetId = target;
            isTargetPositionLocked = true;

            std::this_thread::sleep_for(
                std::chrono::milliseconds(Exploit.TickMs));
        }

        RestoreOriginalPosition();
        });
}

void HeadOnly::HeadOnlyAim::Stop()
{
    ForceAimRunning = false;

    if (ForceAimThread.joinable())
        ForceAimThread.join();

    RestoreOriginalPosition();
}

bool HeadOnly::HeadOnlyAim::IsRunning()
{
    return ForceAimRunning.load();
}