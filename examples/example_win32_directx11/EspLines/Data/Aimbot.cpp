#define NOMINMAX
#include <imgui.h>
#include <imgui_internal.h>
#include <EspLines\Memory\Memory.hpp>
#include <EspLines\Math\Vector\Vector3.hpp>
#include <EspLines\Math\Vector\Vector2.hpp>

#include <src\Globals.hpp>
#include <EspLines\Offsets.hpp>
#include <EspLines\Math\WordToScreen.hpp>
#include <EspLines\Math\AimB.hpp>
#include <EspLines\Math\Quaternion.hpp>
#include <random>
#include "Aimbot.hpp"
#include <unordered_set>


std::atomic<bool> aimbotRunning2{ false };

std::thread aimbotThread2;

static bool lastKeyState = false;

static Player* lastTarget2 = nullptr;


static Player* FindBestTargetByFov(float maxFOV, float maxDistance, bool ignoreKnocked)
{
    float closestCross = FLT_MAX;

    Player* closestEntity = nullptr;

    Vector2 screenCenter(g_Globals.EspConfig.Width / 2.0f, g_Globals.EspConfig.Height / 2.0f);

    for (auto& pair : g_Globals.EspConfig.Entities)
    {
        Player* entity = &pair.second;

        if (!entity || entity->Address == 0 || entity->IsDead) continue;

        if (!entity->IsKnown) continue;

        if (ignoreKnocked && entity->Pose == XPose::Knocked) continue;

        float distance = Vector3::Distance(g_Globals.EspConfig.MainCamera, entity->Head);

        if (distance <= 0 || distance > maxDistance) continue;

        ImVec2 pos2D = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, entity->Head, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height);

        if (pos2D.x <= 0 || pos2D.y <= 0 || pos2D.x > g_Globals.EspConfig.Width || pos2D.y > g_Globals.EspConfig.Height)
            continue;

        float crossDist = std::hypot(pos2D.x - screenCenter.X, pos2D.y - screenCenter.Y);
        if (crossDist > maxFOV) continue;

        if (crossDist < closestCross)
        {
            closestCross = crossDist;
            closestEntity = entity;
        }
    }

    return closestEntity;
}

Vector3 AimRage::AimbotMode::GetHitBoxPosition(const Player& entity)
{
    using HitBox = Config::HitBox;

    switch (g_Globals.AimBot.HitBox)
    {

    case HitBox::Neck: return entity.Neck;
    case HitBox::Chest: return entity.Hip;
    case HitBox::Head: return entity.Head;
    default:            return entity.Head;

    }
}


Player* AimRage::AimbotMode::FindClosestEnemy()
{
    float closestDistance = FLT_MAX;

    Player* closestEntity = nullptr;

    Vector2 screenCenter(g_Globals.EspConfig.Width / 2.0f, g_Globals.EspConfig.Height / 2.0f);

    for (auto& pair : g_Globals.EspConfig.Entities)
    {
        Player* entity = &pair.second;

        if (entity->IsDead || (g_Globals.AimBot.IgnoreKnocked && entity->Pose == XPose::Knocked)) continue;

        Vector3 targetHitBox = GetHitBoxPosition(*entity);

        ImVec2 hitBox2D = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, targetHitBox, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height);

        if (hitBox2D.x < 1 || hitBox2D.y < 1) continue;

        float distance = Vector3::Distance(g_Globals.EspConfig.MainCamera, targetHitBox);
        if (distance > g_Globals.AimBot.DistanceAim) continue;

        float crosshairDist = std::sqrt(std::pow(hitBox2D.x - screenCenter.X, 2) + std::pow(hitBox2D.y - screenCenter.Y, 2));
        if (crosshairDist >= closestDistance) continue;

        closestDistance = crosshairDist;

        closestEntity = entity;
    }

    return closestEntity;
}


void AimRage::AimbotMode::LegitAimbot()
{
    static std::mt19937 rng{ std::random_device{}() };
    static Player* lastTarget = nullptr;
    static bool wasInMatch = false;
    static bool wasFiring = false;

    // Store Method - Original Colliders
    static std::unordered_map<uintptr_t, uint32_t> originalColliders;

    // Per Entity Shot Counter (1st Body → Rest Head)
    static std::unordered_map<uintptr_t, int> shotCounter;

    auto& AimBot = g_Globals.AimBot;
    auto& Esp = g_Globals.EspConfig;

    // ====================== CLEANUP ======================
    if (!AimBot.LegitEnabled)
    {
        for (auto& kv : originalColliders)
            Mem.Write(kv.first + Offsets::ColliderWrite, kv.second);

        originalColliders.clear();
        shotCounter.clear();
        lastTarget = nullptr;
        wasFiring = false;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        return;
    }

    if (!Esp.InMatch)
    {
        if (wasInMatch)
        {
            for (auto& kv : originalColliders)
                Mem.Write(kv.first + Offsets::ColliderWrite, kv.second);

            originalColliders.clear();
            shotCounter.clear();
            lastTarget = nullptr;
            wasFiring = false;
            wasInMatch = false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        return;
    }
    if (!wasInMatch) wasInMatch = true;

    // ====================== CURSOR + FIRING + KEY ======================
    auto IsFiring = [&]() -> bool {
        if (!Esp.LocalPlayer) return false;
        bool firing = false;
        Mem.ReadFast2(Esp.LocalPlayer + Offsets::isFiring, &firing);
        return firing;
        };

    bool keyDown = (AimBot.LegitBind == 0) ? true : (GetAsyncKeyState(AimBot.LegitBind) & 0x8000);

    CURSORINFO ci{ sizeof(CURSORINFO) };
    bool cursorVisible = true;
    if (GetCursorInfo(&ci))
        cursorVisible = (ci.flags & CURSOR_SHOWING) != 0;

    bool isFiringNow = IsFiring();

    // ====================== INSTANT REVERT ======================
    if (!keyDown || cursorVisible || !isFiringNow)
    {
        for (auto& kv : originalColliders)
            Mem.Write(kv.first + Offsets::ColliderWrite, kv.second);

        lastTarget = nullptr;
        wasFiring = false;
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
        return;
    }

    // ====================== WEAPON FILTER ======================
    if (Esp.LocalPlayer)
    {
        uint32_t dataPool = Mem.ReadS<uint32_t>(Esp.LocalPlayer + Offsets::Player_Data);
        if (dataPool)
        {
            uint32_t poolObj = Mem.ReadS<uint32_t>(dataPool + 0x8);
            if (poolObj)
            {
                uint32_t pool = Mem.ReadS<uint32_t>(poolObj + 0x20);
                if (pool)
                {
                    short weaponId = Mem.ReadS<short>(pool + 0x10);

                    bool isMeleeOrFist =
                        (weaponId == 1 ||     // Fist
                            weaponId == 16 ||    // Pan
                            weaponId == 17 ||    // Machete
                            weaponId == 27 ||    // Bat
                            weaponId == 34 ||    // Katana
                            weaponId == 51 ||    // Scythe
                            weaponId == 53);     // FF Knife


                    bool isSniper =
                        (weaponId == 4 || weaponId == 65 || weaponId == 21 || weaponId == 64 ||
                            weaponId == 128 || weaponId == 129 || weaponId == 45 ||
                            weaponId == 75 || weaponId == 197);


                    bool isGrenade =
                        (weaponId == 601 ||   // Grenade
                            weaponId == 602 ||   // Flash
                            weaponId == 603 ||   // Smoke
                            weaponId == 608 ||   // Freeze
                            weaponId == 1201 ||  // Gloo Wall
                            weaponId == 1204);   // Gloo Wall (alt)


                    bool isSpecial =
                        (weaponId == 99 ||     // Shield Gun
                            weaponId == 617 ||    // Gel Breaker
                            weaponId == 1401 ||   // Landmine
                            weaponId == 1006 ||   // Mini Drone
                            weaponId == 1015 ||   // Supply Crate
                            weaponId == 6016 ||   // Call Airdrop
                            weaponId == 10006 ||  // Drop Truck
                            weaponId == 9476 ||   // Mini Healing Drone
                            weaponId == 9479);    // Mini Healing Drone (1 use)


                    bool isLauncher =
                        (weaponId == 23 ||   // M79
                            weaponId == 36 ||   // RGS-50
                            weaponId == 100 ||  // Flamethrower
                            weaponId == 196);  // FGL-24


                    if (isMeleeOrFist || isGrenade || isSpecial || isLauncher ||
                        (isSniper && !AimBot.SniperWrite))
                    {
                        for (auto& kv : originalColliders)
                            Mem.Write(kv.first + Offsets::ColliderWrite, kv.second);
                        lastTarget = nullptr;
                        std::this_thread::sleep_for(std::chrono::milliseconds(10));
                        return;
                    }
                }
            }
        }
    }

    if (Esp.Width <= 0 || Esp.Height <= 0 || !Esp.Matrix) return;

    // ====================== NEW BURST DETECTION PER ENTITY ======================
    if (!wasFiring && isFiringNow)
    {
        // Firing just started - we will reset shot counter only for the target we aim at
    }
    wasFiring = isFiringNow;

    // ====================== BEST TARGET SELECTION ======================
    Player* bestTarget = nullptr;
    float closestFov = FLT_MAX;
    Vector2 screenCenter(Esp.Width / 2.f, Esp.Height / 2.f);

    for (auto& pair : Esp.Entities)
    {
        Player* entity = &pair.second;
        if (!entity || !entity->Address || entity->IsDead) continue;
        if (AimBot.LegitIgnoreKnocked && entity->Pose == XPose::Knocked) continue;
        if (!entity->IsVisible) continue;

        float dist = Vector3::Distance(Esp.MainCamera, entity->Head);
        if (dist > AimBot.LegitDistance) continue;

        ImVec2 pos2D = W2S::WorldToScreenImVec2(Esp.ViewMatrix, entity->Head, Esp.Width, Esp.Height);
        if (pos2D.x <= 0 || pos2D.y <= 0 || pos2D.x > Esp.Width || pos2D.y > Esp.Height) continue;

        float fov = std::hypot(pos2D.x - screenCenter.X, pos2D.y - screenCenter.Y);
        if (fov < closestFov && fov <= AimBot.LegitFov)
        {
            closestFov = fov;
            bestTarget = entity;
        }
    }

    if (!bestTarget)
    {
        if (lastTarget)
        {
            auto it = originalColliders.find(lastTarget->Address);
            if (it != originalColliders.end())
                Mem.Write(lastTarget->Address + Offsets::ColliderWrite, it->second);
        }
        lastTarget = nullptr;
        return;
    }

    uintptr_t targetAddr = bestTarget->Address;

    // ====================== STORE ORIGINAL (Per Entity) ======================
    if (originalColliders.find(targetAddr) == originalColliders.end())
    {
        originalColliders[targetAddr] = Mem.ReadS<uint32_t>(targetAddr + Offsets::ColliderWrite);
    }

    // ====================== PER ENTITY BURST RESET ======================
    bool isNewTarget = (lastTarget == nullptr || lastTarget->Address != targetAddr);
    bool newBurst = (!wasFiring && isFiringNow);   // Firing just started

    if (isNewTarget || newBurst)
    {
        shotCounter[targetAddr] = 0;   // Reset only this entity's counter
    }

    // Update last target
    if (isNewTarget)
    {
        // Revert previous target
        if (lastTarget)
        {
            auto it = originalColliders.find(lastTarget->Address);
            if (it != originalColliders.end())
                Mem.Write(lastTarget->Address + Offsets::ColliderWrite, it->second);
        }
        lastTarget = bestTarget;
    }

    // ====================== 1ST SHOT BODY → REST HEAD ======================
    int& shots = shotCounter[targetAddr];
    Vector3 aimBone = (shots == 0) ? bestTarget->Hip : bestTarget->Head;
    shots++;

    // ====================== WRITE COLLIDER ======================
    uint32_t aimAddr = targetAddr + Offsets::ColliderWrite;
    uint32_t headCollider = Mem.ReadS<uint32_t>(targetAddr + Offsets::ColliderHead);

    if (headCollider)
        Mem.Write<uint32_t>(aimAddr, headCollider);

    std::this_thread::sleep_for(std::chrono::milliseconds(4 + (rand() % 7)));
}

//void AimRage::AimbotMode::LegitAimbot()
//{
//    static std::mt19937 rng{ std::random_device{}() };
//    static Player* lastTarget = nullptr;
//    static uint32_t lastWrittenCollider = 0;
//    static bool wasInMatch = false;
//
//    static std::vector<int> aimDelays = []() {
//        std::vector<int> v;
//        for (int i = 5; i < 15; i++) v.push_back(i);
//        return v;
//        }();
//
//    static float lastTargetSwitchTime = 0.f;
//    static Vector2 currentAimPosition = Vector2(0.f, 0.f);
//    static float lastMemoryWriteTime = 0.f;
//    static std::unordered_map<uint32_t, uint32_t> originalValues;
//
//    struct StageState { int stage = 0; float time = 0.f; };
//    static std::unordered_map<uint32_t, StageState> stageMap;
//
//    const float verifyDelay = 0.02f;
//
//    const float minTargetSwitchDelay = 0.03f;
//    const float aimSpeed = 0.4f;
//    const float memoryWriteCooldown = 0.f;
//    const float missChance = 0.15f;
//    const float overshootChance = 0.07f;
//    const float panicChance = 0.05f;
//    const float headshotRatio = 0.99f;
//    const float aimSwayAmplitude = 2.5f;
//    const float dynamicFovAdjustment = 0.1f;
//    const float aimCorrectionDelay = 0.05f;
//    const float microAdjustmentChance = 0.1f;
//    const float microAdjustmentAmplitude = 1.0f;
//    const float aimFlickChance = 0.05f;
//    const float aimFlickAmplitude = 1.0f;
//    const float aimSmoothnessVariation = 0.15f;
//
//    auto& AimBot = g_Globals.AimBot;
//    auto& Esp = g_Globals.EspConfig;
//
//    if (!AimBot.LegitEnabled)
//    {
//        for (auto& kv : originalValues)
//            Mem.Write<uint32_t>(kv.first + Offsets::ColliderWrite, kv.second);
//
//        originalValues.clear();
//        stageMap.clear();
//        lastTarget = nullptr;
//        currentAimPosition = Vector2(0.f, 0.f);
//
//        std::this_thread::sleep_for(std::chrono::milliseconds(10));
//        return;
//    }
//
//    if (!Esp.InMatch)
//    {
//        if (wasInMatch)
//        {
//            wasInMatch = false;
//
//            for (auto& kv : originalValues)
//                Mem.Write<uint32_t>(kv.first + Offsets::ColliderWrite, kv.second);
//
//            originalValues.clear();
//            stageMap.clear();
//            lastTarget = nullptr;
//            currentAimPosition = Vector2(0.f, 0.f);
//        }
//
//        std::this_thread::sleep_for(std::chrono::milliseconds(50));
//        return;
//    }
//
//    if (!wasInMatch)
//    {
//        if (!Esp.InMatch)
//            return;
//
//        wasInMatch = true;
//    }
//
//    bool shouldRun = AimBot.LegitAlwaysOn;
//
//    if (!shouldRun && AimBot.LegitBind != 0)
//        shouldRun = (GetAsyncKeyState(AimBot.LegitBind) & 0x8000);
//
//    if (!shouldRun)
//    {
//        for (auto& kv : originalValues)
//            Mem.Write<uint32_t>(kv.first + Offsets::ColliderWrite, kv.second);
//
//        originalValues.clear();
//        stageMap.clear();
//        lastTarget = nullptr;
//        currentAimPosition = Vector2(0.f, 0.f);
//        return;
//    }
//
//    if (Esp.Width <= 0 || Esp.Height <= 0 || !Esp.Matrix)
//        return;
//
//    float currentTime = ImGui::GetTime();
//
//    std::uniform_real_distribution<float> rand01(0.f, 1.f);
//    std::uniform_real_distribution<float> randMicro(-microAdjustmentAmplitude, microAdjustmentAmplitude);
//    std::uniform_int_distribution<int> randDelay(0, aimDelays.size() - 1);
//
//    if (rand01(rng) < 0.02f)
//    {
//        Vector2 fakePos(
//            Esp.Width / 2.f + (rand01(rng) * 200.f - 100.f),
//            Esp.Height / 2.f + (rand01(rng) * 200.f - 100.f)
//        );
//
//        float t = aimSpeed;
//        t = t * t * (3.f - 2.f * t);
//        float smoothVar = 1.f + (rand01(rng) * aimSmoothnessVariation - aimSmoothnessVariation / 2.f);
//        t *= smoothVar;
//
//        currentAimPosition.X += (fakePos.X - currentAimPosition.X) * t;
//        currentAimPosition.Y += (fakePos.Y - currentAimPosition.Y) * t;
//
//        std::this_thread::sleep_for(std::chrono::milliseconds(50 + rand() % 50));
//        return;
//    }
//
//    Player* bestTarget = nullptr;
//    float closestFov = FLT_MAX;
//
//    Vector2 screenCenter(Esp.Width / 2.f, Esp.Height / 2.f);
//
//    float dynamicFov = AimBot.LegitFov *
//        (1.f + (rand01(rng) * dynamicFovAdjustment - dynamicFovAdjustment / 2.f));
//
//    for (auto& pair : Esp.Entities)
//    {
//        Player* entity = &pair.second;
//
//        if (!entity || entity->IsDead || entity->Address == 0)
//            continue;
//
//        if (AimBot.LegitIgnoreKnocked && entity->Pose == XPose::Knocked)
//            continue;
//
//        if (!entity->IsVisible)
//            continue;
//
//        float distance = Vector3::Distance(Esp.MainCamera, entity->Head);
//        if (distance > AimBot.LegitDistance)
//            continue;
//
//        Vector3 targetPos = entity->Head;
//
//        ImVec2 pos2D = W2S::WorldToScreenImVec2(
//            Esp.ViewMatrix,
//            targetPos,
//            Esp.Width,
//            Esp.Height
//        );
//
//        if (pos2D.x <= 0 || pos2D.y <= 0 ||
//            pos2D.x > Esp.Width ||
//            pos2D.y > Esp.Height)
//            continue;
//
//        pos2D.x += rand01(rng) * 2.f - 0.5f;
//        pos2D.y += rand01(rng) * 2.f - 0.5f;
//
//        pos2D.x += sinf(currentTime * 2.f) * aimSwayAmplitude;
//        pos2D.y += cosf(currentTime * 1.5f) * aimSwayAmplitude;
//
//        if (rand01(rng) < microAdjustmentChance)
//        {
//            pos2D.x += randMicro(rng);
//            pos2D.y += randMicro(rng);
//        }
//
//        float fov = std::hypot(pos2D.x - screenCenter.X, pos2D.y - screenCenter.Y);
//
//        if (fov < closestFov && fov <= dynamicFov)
//        {
//            closestFov = fov;
//            bestTarget = entity;
//        }
//    }
//
//    if (!bestTarget)
//    {
//        for (auto& kv : originalValues)
//            Mem.Write<uint32_t>(kv.first + Offsets::ColliderWrite, kv.second);
//
//        originalValues.clear();
//        stageMap.clear();
//        lastTarget = nullptr;
//        return;
//    }
//
//    if (lastTarget == nullptr ||
//        bestTarget->Address != lastTarget->Address ||
//        currentTime - lastTargetSwitchTime > minTargetSwitchDelay)
//    {
//        int baseDelay = aimDelays[randDelay(rng)];
//
//        float distance = Vector3::Distance(Esp.MainCamera, bestTarget->Head);
//        float factor = (distance / 15.f < 2.f) ? (distance / 15.f) : 2.f;
//
//        std::this_thread::sleep_for(std::chrono::milliseconds((int)(baseDelay * (1.f + factor * 0.5f))));
//
//        lastTargetSwitchTime = currentTime;
//        lastTarget = bestTarget;
//    }
//
//    Player* target = lastTarget;
//    if (!target || target->Address == 0)
//        return;
//
//    if (currentTime - lastMemoryWriteTime < memoryWriteCooldown)
//        return;
//
//    uint32_t headCollider = Mem.ReadS<uint32_t>(target->Address + Offsets::ColliderHead);
//    if (!headCollider) return;
//
//    uint32_t aimAddr = target->Address + Offsets::ColliderWrite;
//    uint32_t currentVal = Mem.ReadS<uint32_t>(aimAddr);
//
//    if (originalValues.find(target->Address) == originalValues.end())
//        originalValues[target->Address] = currentVal;
//
//    float distance = Vector3::Distance(Esp.MainCamera, target->Head);
//
//    Vector3 targetPos = target->Head;
//    if (!(rand01(rng) < headshotRatio && distance < 10.f))
//        targetPos.Y -= (rand01(rng) * 0.2f + 0.2f);
//
//    ImVec2 target2D = W2S::WorldToScreenImVec2(
//        Esp.ViewMatrix,
//        targetPos,
//        Esp.Width,
//        Esp.Height
//    );
//
//    auto& st = stageMap[target->Address];
//
//    if (st.stage == 0)
//    {
//        st.stage = 1;
//        st.time = currentTime;
//        return;
//    }
//
//    if (st.stage == 1)
//    {
//        if (currentTime - st.time < verifyDelay)
//            return;
//
//        st.stage = 2;
//    }
//
//    Vector2 targetVec(target2D.x, target2D.y);
//
//    float roll = rand01(rng);
//
//    if (roll < missChance)
//    {
//        targetVec.X += rand01(rng) * 6 - 3;
//        targetVec.Y += rand01(rng) * 6 - 3;
//    }
//    else if (roll < overshootChance)
//    {
//        targetVec.X += rand01(rng) * 12 - 6;
//        targetVec.Y += rand01(rng) * 12 - 6;
//    }
//
//    if (distance < 3.f && rand01(rng) < panicChance)
//    {
//        targetVec.X += rand01(rng) * 20 - 10;
//        targetVec.Y += rand01(rng) * 20 - 10;
//    }
//
//    if (rand01(rng) < aimFlickChance)
//    {
//        targetVec.X += rand01(rng) * aimFlickAmplitude * 2 - aimFlickAmplitude;
//        targetVec.Y += rand01(rng) * aimFlickAmplitude * 2 - aimFlickAmplitude;
//    }
//
//    float dynamicSpeed = aimSpeed * (1.f + (rand01(rng) * 0.4f - 0.2f));
//
//    if (currentAimPosition.X == 0 && currentAimPosition.Y == 0)
//        currentAimPosition = targetVec;
//
//    if (currentTime - lastTargetSwitchTime > aimCorrectionDelay)
//    {
//        float factor = rand01(rng) * 0.3f + 0.7f;
//        currentAimPosition.X += (targetVec.X - currentAimPosition.X) * factor;
//        currentAimPosition.Y += (targetVec.Y - currentAimPosition.Y) * factor;
//    }
//
//    if (currentVal != headCollider)
//    {
//        Mem.Write<uint32_t>(aimAddr, headCollider);
//        lastWrittenCollider = headCollider;
//        lastMemoryWriteTime = currentTime;
//    }
//
//    std::this_thread::sleep_for(std::chrono::milliseconds(3 + rand() % 7));
//}

//void AimRage::AimbotMode::ExternalAimbot()
//{
//
//    static std::unordered_map<uintptr_t, AimCache> entityStates;
//
//    static std::unordered_map<uintptr_t, std::vector<uintptr_t>> entityHistory;
//
//
//    static uintptr_t currentTarget = 0;
//    static std::mt19937 gen(std::random_device{}());
//    static bool wasInMatch = false;
//
//    // Scoped state tracking to handle scope-related behavior and ensure proper aiming adjustments
//    static bool isScoped = false;
//    static bool lastScoped = false;
//
//    // 🔫 Sniper state tracking (like scope)
//    static bool isSniper = false;
//    static bool lastSniper = false;
//
//    auto& AimBot = g_Globals.AimBot;
//    auto& Esp = g_Globals.EspConfig;
//
//    // Lambda to check if the player is currently firing, used to determine when to apply aimbot logic
//    auto IsFiring = [&]() -> bool
//        {
//            uint32_t localPlayer = Esp.LocalPlayer;
//            if (!localPlayer) return false;
//
//            bool firing = false;
//            Mem.ReadFast2(localPlayer + Offsets::isFiring, &firing);
//            return firing;
//        };
//
//    // Lambda to restore an entity's original state if it was modified by the aimbot, ensuring that changes are reverted when no longer needed
//    auto RestoreEntity = [&](uintptr_t addr)
//        {
//            auto it = entityStates.find(addr);
//            if (it != entityStates.end() && it->second.modified)
//            {
//                Mem.Write<uint32_t>(it->second.hipAddr, it->second.originalHip);
//                it->second.modified = false;
//            }
//        };
//
//
//    if (!AimBot.ExternalEnabled)
//    {
//        for (auto& [addr, cache] : entityStates)
//            RestoreEntity(addr);
//
//        entityStates.clear();
//        entityHistory.clear();
//        currentTarget = 0;
//
//        std::this_thread::sleep_for(std::chrono::milliseconds(10));
//        return;
//    }
//
//
//    if (!Esp.InMatch)
//    {
//        if (wasInMatch)
//        {
//            wasInMatch = false;
//
//            for (auto& [addr, cache] : entityStates)
//                RestoreEntity(addr);
//
//            entityStates.clear();
//            entityHistory.clear();
//            currentTarget = 0;
//        }
//
//        std::this_thread::sleep_for(std::chrono::milliseconds(50));
//        return;
//    }
//
//    if (!wasInMatch)
//        wasInMatch = true;
//
//
//    bool keyDown = false;
//
//    // Check if the aimbot activation key is pressed, allowing for flexible control over when the aimbot logic should be applied based on user input
//    if (AimBot.ExternalBind == 0 || AimBot.ExternalBind == VK_LBUTTON)
//        keyDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000);
//    else
//        keyDown = (GetAsyncKeyState(AimBot.ExternalBind) & 0x8000);
//
//    // Check cursor visibility to determine if the player is currently aiming or interacting with the game, which can affect how the aimbot should behave
//    CURSORINFO ci{};
//    ci.cbSize = sizeof(CURSORINFO);
//
//    bool cursorVisible = true;
//    if (GetCursorInfo(&ci))
//        cursorVisible = (ci.flags & CURSOR_SHOWING) != 0;
//
//
//    isScoped = false;
//    isSniper = false;
//
//    // Check if the player is currently scoped in, which can affect aiming behavior and may require different handling based on the aimbot configuration
//    if (Esp.LocalPlayer != 0 && keyDown && !cursorVisible)
//    {
//        uint64_t weapon = Mem.ReadS<uint64_t>(Esp.LocalPlayer + Offsets::Weapon);
//
//        if (weapon != 0)
//        {
//            isScoped = Mem.ReadS<bool>(weapon + Offsets::Weapon_IsSighting);
//        }
//    }
//
//	// 🔫 Check the currently equipped weapon to determine if it's a sniper or a type that should disable aimbot modifications. This allows the aimbot to automatically adjust its behavior based on the player's weapon choice, ensuring that it doesn't apply modifications when using certain weapons if the user has configured it that way.
//    if (Esp.LocalPlayer)
//    {
//        uint32_t dataPool = Mem.ReadS<uint32_t>(Esp.LocalPlayer + Offsets::Player_Data);
//
//        if (dataPool)
//        {
//            uint32_t poolObj = Mem.ReadS<uint32_t>(dataPool + 0x8);
//
//            if (poolObj)
//            {
//                uint32_t pool = Mem.ReadS<uint32_t>(poolObj + 0x20);
//
//                if (pool)
//                {
//                    short weaponId = Mem.ReadS<short>(pool + 0x10);
//
//                    
//                    bool isMeleeOrFist =
//                        (weaponId == 1 ||     // Fist
//                            weaponId == 16 ||    // Pan
//                            weaponId == 17 ||    // Machete
//                            weaponId == 27 ||    // Bat
//                            weaponId == 34 ||    // Katana
//                            weaponId == 51 ||    // Scythe
//                            weaponId == 53);     // FF Knife
//
//                    
//                    isSniper =
//                        (weaponId == 4 || weaponId == 65 || weaponId == 21 || weaponId == 64 ||
//                            weaponId == 128 || weaponId == 129 || weaponId == 45 ||
//                            weaponId == 75 || weaponId == 197);
//
//                    
//                    bool isGrenade =
//                        (weaponId == 601 ||   // Grenade
//                            weaponId == 602 ||   // Flash
//                            weaponId == 603 ||   // Smoke
//                            weaponId == 608 ||   // Freeze
//                            weaponId == 1201 ||  // Gloo Wall
//                            weaponId == 1204);   // Gloo Wall (alt)
//
//                    
//                    bool isSpecial =
//                        (weaponId == 99 ||     // Shield Gun
//                            weaponId == 617 ||    // Gel Breaker
//                            weaponId == 1401 ||   // Landmine
//                            weaponId == 1006 ||   // Mini Drone
//                            weaponId == 1015 ||   // Supply Crate
//                            weaponId == 6016 ||   // Call Airdrop
//                            weaponId == 10006 ||  // Drop Truck
//                            weaponId == 9476 ||   // Mini Healing Drone
//                            weaponId == 9479);    // Mini Healing Drone (1 use)
//
//                    
//                    bool isLauncher =
//                        (weaponId == 23 ||   // M79
//                            weaponId == 36 ||   // RGS-50
//                            weaponId == 100 ||  // Flamethrower
//                            weaponId == 196);  // FGL-24
//
//                    
//                    if (isMeleeOrFist || isGrenade || isSpecial || isLauncher)
//                    {
//                        for (auto& [addr, cache] : entityStates)
//                            RestoreEntity(addr);
//
//                        currentTarget = 0;
//
//                        std::this_thread::sleep_for(std::chrono::milliseconds(10));
//                        return;
//                    }
//
//					// 🔫 If it's a sniper and sniper writing is disabled, we also want to restore entities and skip aiming logic, similar to how we handle scoping. This ensures that we don't apply aimbot modifications when using sniper rifles if the user has chosen to disable it for snipers.
//                    if (isSniper && !AimBot.SniperWrite)
//                    {
//                        for (auto& [addr, cache] : entityStates)
//                            RestoreEntity(addr);
//
//                        currentTarget = 0;
//
//                        std::this_thread::sleep_for(std::chrono::milliseconds(10));
//                        return;
//                    }
//                }
//            }
//        }
//    }
//
//    // Handle scope state changes
//    if (isScoped && !AimBot.ScopeWrite && !lastScoped)
//    {
//        for (auto& [addr, cache] : entityStates)
//            RestoreEntity(addr);
//
//        currentTarget = 0;
//    }
//
//    // 🔫 Handle sniper state changes (same style as scope)
//    if (isSniper && !AimBot.SniperWrite && !lastSniper)
//    {
//        for (auto& [addr, cache] : entityStates)
//            RestoreEntity(addr);
//
//        currentTarget = 0;
//    }
//
//    lastScoped = isScoped;
//    lastSniper = isSniper;
//
//    // Check firing
//    bool isFiringNow = IsFiring();
//
//	// If not firing, or if key conditions aren't met, restore any modified entities and reset target. This ensures that we don't leave any entities in a modified state when the aimbot isn't active.
//    if (!isFiringNow)
//    {
//        for (auto& [addr, cache] : entityStates)
//            RestoreEntity(addr);
//
//        currentTarget = 0;
//
//        std::this_thread::sleep_for(std::chrono::milliseconds(10));
//        return;
//    }
//
//    // Determine if scope writing is allowed
//    bool allowScopeWrite = (!isScoped) || (AimBot.ScopeWrite);
//
//    if (!(keyDown && !cursorVisible && allowScopeWrite))
//    {
//        for (auto& [addr, cache] : entityStates)
//            RestoreEntity(addr);
//
//        currentTarget = 0;
//
//        std::this_thread::sleep_for(std::chrono::milliseconds(10));
//        return;
//    }
//
//    if (Esp.Width <= 0 || Esp.Height <= 0 || !Esp.Matrix)
//    {
//        std::this_thread::sleep_for(std::chrono::milliseconds(5));
//        return;
//    }
//
//    Vector2 screenCenter(Esp.Width * 0.5f, Esp.Height * 0.5f);
//
//    float bestCrosshairDist = FLT_MAX;
//    Player* bestEntity = nullptr;
//
//    // Iterate through all entities to find the best target
//    for (auto& pair : Esp.Entities)
//    {
//        Player* entity = &pair.second;
//
//        if (!entity || !entity->Address)
//            continue;
//
//        if (entity->IsTeam == Bool3::True)
//            continue;
//
//        if (entity->IsDead)
//            continue;
//
//        if (AimBot.ExternalIgnoreKnocked && entity->Pose == XPose::Knocked)
//            continue;
//
//        if (AimBot.IgnoreTrainingBots && entity->Name.empty() && entity->IsBot)
//            continue;
//
//        Vector3 bonePos;
//
//        switch (AimBot.ExternalBone)
//        {
//        case 0: bonePos = entity->Head; break;
//        case 1: bonePos = entity->Neck; break;
//        case 2: bonePos = entity->Hip; break;
//        case 3: bonePos = entity->RightShoulder; break;
//        case 4: bonePos = entity->LeftShoulder; break;
//        case 5: bonePos = entity->RightElbow; break;
//        case 6: bonePos = entity->LeftElbow; break;
//        default: bonePos = entity->Head; break;
//        }
//
//        float worldDist = Vector3::Distance(Esp.MainCamera, bonePos);
//        if (worldDist > AimBot.ExternalDistance)
//            continue;
//
//        ImVec2 screenPos = W2S::WorldToScreenImVec2(
//            Esp.ViewMatrix,
//            bonePos,
//            Esp.Width,
//            Esp.Height
//        );
//
//        if (screenPos.x <= 0 || screenPos.y <= 0 ||screenPos.x > Esp.Width || screenPos.y > Esp.Height)
//            continue;
//
//        float crossDist = std::hypot(screenPos.x - screenCenter.X,screenPos.y - screenCenter.Y);
//
//        if (crossDist > AimBot.ExternalFov)
//            continue;
//
//        if (crossDist < bestCrosshairDist)
//        {
//            bestCrosshairDist = crossDist;
//            bestEntity = entity;
//        }
//    }
//
//    if (!bestEntity)
//    {
//        RestoreEntity(currentTarget);
//        currentTarget = 0;
//        return;
//    }
//
//	// If we have a new target, restore the previous one
//    uintptr_t targetAddr = bestEntity->Address;
//
//
//	// If we have a different current target than the new one, restore the current target's original state before switching to the new target. This ensures that we don't leave any modified entities in an altered state when we switch targets.
//    if (currentTarget && currentTarget != targetAddr)
//        RestoreEntity(currentTarget);
//
//	// If this is a new target we haven't modified before, store its original state in the cache. This allows us to revert any changes we make to this entity later on when we switch targets or stop firing.
//    if (entityStates.find(targetAddr) == entityStates.end())
//    {
//        uintptr_t hipAddr = targetAddr + Offsets::Bones::Hip;
//
//        entityStates[targetAddr] =
//        {
//            hipAddr,
//            Mem.ReadS<uint32_t>(hipAddr),
//            false,
//            std::chrono::high_resolution_clock::now()
//        };
//    }
//
//	// Reference to the cache for the current target, allowing for easy access and modification of the entity's state related to the aimbot
//    AimCache& cache = entityStates[targetAddr];
//
//	// Determine the bone offset based on the selected bone for aiming, which will be used to read the correct collider information for that bone
//    uintptr_t boneOffset;
//
//	// The bone offset is determined by the user's selection in the aimbot configuration, allowing for flexibility in which part of the target's body the aimbot will aim at. This switch statement maps the selected bone index to the corresponding offset used to read the collider information from memory.
//    switch (AimBot.ExternalBone)
//    {
//    case 0: boneOffset = Offsets::Bones::Head; break;
//    case 1: boneOffset = Offsets::Bones::Neck; break;
//    case 2: boneOffset = Offsets::Bones::Hip; break;
//    case 3: boneOffset = Offsets::Bones::RightShoulder; break;
//    case 4: boneOffset = Offsets::Bones::LeftShoulder; break;
//    case 5: boneOffset = Offsets::Bones::RightElbow; break;
//    case 6: boneOffset = Offsets::Bones::LeftElbow; break;
//    default: boneOffset = Offsets::Bones::Head; break;
//    }
//
//	// Read the collider for the selected bone
//    uint32_t boneCollider = Mem.ReadS<uint32_t>(targetAddr + boneOffset);
//    if (!boneCollider)
//        return;
//
//    // Write collider
//    Mem.Write<uint32_t>(cache.hipAddr, boneCollider);
//    cache.modified = true;
//
//    currentTarget = targetAddr;
//
//	// Random delay to mimic human reaction time and avoid detection, adding variability to the aimbot's behavior
//    std::uniform_int_distribution<int> delay(5, 12);
//    std::this_thread::sleep_for(std::chrono::milliseconds(delay(gen)));
//}


void AimRage::AimbotMode::ExternalAimbot()
{
    // ========== PERSISTENT STORAGE ==========
    static std::unordered_map<uintptr_t, PersistentEntityCache> entityDatabase;
    static std::unordered_map<uintptr_t, bool> entityDeadStatus;
    static std::unordered_map<uintptr_t, bool> entityModifiedStatus;

    static uintptr_t currentTarget = 0;
    static std::mt19937 gen(std::random_device{}());
    static bool wasInMatch = false;
    static bool wasKeyPressed = false;
    static std::chrono::steady_clock::time_point lastWriteTime;

    // Scoped state tracking
    static bool isScoped = false;
    static bool lastScoped = false;
    static bool isSniper = false;
    static bool lastSniper = false;

    // ========== DRAG AIM VARIABLES ==========
    static POINT dragStart = { 0, 0 };
    static bool isDragging = false;
    static bool isDragActive = false;
    static Vector2 rawDragOffset = { 0, 0 };
    static Vector2 smoothDragOffset = { 0, 0 };
    static bool wasLeftDown = false;
    static float dragAccumulatorX = 0.0f;
    static float dragAccumulatorY = 0.0f;

    auto& AimBot = g_Globals.AimBot;
    auto& Esp = g_Globals.EspConfig;

    // ========== CLEANUP FUNCTION ==========
    auto CleanupAllEntities = [&]()
        {
            for (auto& [addr, cache] : entityDatabase)
            {
                if (entityModifiedStatus[addr])
                {
                    Mem.Write<uint32_t>(cache.hipAddr, cache.originalHip);
                }
            }

            entityDatabase.clear();
            entityDeadStatus.clear();
            entityModifiedStatus.clear();
            currentTarget = 0;
        };

    // ========== RESTORE SINGLE ENTITY ==========
    auto RestoreEntity = [&](uintptr_t addr)
        {
            auto it = entityDatabase.find(addr);
            if (it != entityDatabase.end() && entityModifiedStatus[addr])
            {
                Mem.Write<uint32_t>(it->second.hipAddr, it->second.originalHip);
                entityModifiedStatus[addr] = false;
            }
        };

    // ========== RESTORE DEAD ENTITIES ONLY ==========
    auto RestoreDeadEntities = [&]()
        {
            for (auto& [addr, isDead] : entityDeadStatus)
            {
                if (isDead && entityModifiedStatus[addr])
                {
                    auto it = entityDatabase.find(addr);
                    if (it != entityDatabase.end())
                    {
                        Mem.Write<uint32_t>(it->second.hipAddr, it->second.originalHip);
                        entityModifiedStatus[addr] = false;
                    }
                }
            }
        };

    // ========== UPDATE ENTITY DATABASE ==========
    auto UpdateEntityDatabase = [&]()
        {
            for (auto& pair : Esp.Entities)
            {
                Player* entity = &pair.second;
                if (!entity || !entity->Address)
                    continue;

                uintptr_t addr = entity->Address;

                if (entityDatabase.find(addr) == entityDatabase.end())
                {
                    uintptr_t hipAddr = addr + Offsets::Bones::Hip;
                    uint32_t originalHip = Mem.ReadS<uint32_t>(hipAddr);

                    entityDatabase[addr] = {
                        hipAddr,
                        originalHip,
                        entity->Head,
                        std::chrono::high_resolution_clock::now()
                    };
                    entityDeadStatus[addr] = entity->IsDead;
                    entityModifiedStatus[addr] = false;
                }
                else
                {
                    entityDatabase[addr].lastPosition = entity->Head;

                    if (entityDeadStatus[addr] && !entity->IsDead)
                    {
                        entityDeadStatus[addr] = false;
                        RestoreEntity(addr);
                    }
                    else if (!entityDeadStatus[addr] && entity->IsDead)
                    {
                        entityDeadStatus[addr] = true;
                        RestoreEntity(addr);
                    }
                }
            }

            std::vector<uintptr_t> toRemove;
            for (auto& [addr, cache] : entityDatabase)
            {
                bool stillExists = false;
                for (auto& pair : Esp.Entities)
                {
                    if (pair.second.Address == addr)
                    {
                        stillExists = true;
                        break;
                    }
                }
                if (!stillExists)
                {
                    RestoreEntity(addr);
                    toRemove.push_back(addr);
                }
            }

            for (uintptr_t addr : toRemove)
            {
                entityDatabase.erase(addr);
                entityDeadStatus.erase(addr);
                entityModifiedStatus.erase(addr);
            }
        };

    // ========== WEAPON VALIDATION ==========
    auto IsWeaponValid = [&]() -> bool
        {
            if (!Esp.LocalPlayer) return false;

            uint32_t dataPool = Mem.ReadS<uint32_t>(Esp.LocalPlayer + Offsets::Player_Data);
            if (!dataPool) return false;

            uint32_t poolObj = Mem.ReadS<uint32_t>(dataPool + 0x8);
            if (!poolObj) return false;

            uint32_t pool = Mem.ReadS<uint32_t>(poolObj + 0x20);
            if (!pool) return false;

            short weaponId = Mem.ReadS<short>(pool + 0x10);

            bool isMeleeOrFist = (weaponId == 1 || weaponId == 16 || weaponId == 17 ||
                weaponId == 27 || weaponId == 34 || weaponId == 51 || weaponId == 53);

            isSniper = (weaponId == 4 || weaponId == 65 || weaponId == 21 || weaponId == 64 ||
                weaponId == 128 || weaponId == 129 || weaponId == 45 ||
                weaponId == 75 || weaponId == 197);

            bool isGrenade = (weaponId == 601 || weaponId == 602 || weaponId == 603 ||
                weaponId == 608 || weaponId == 1201 || weaponId == 1204);

            bool isSpecial = (weaponId == 99 || weaponId == 617 || weaponId == 1401 ||
                weaponId == 1006 || weaponId == 1015 || weaponId == 6016 ||
                weaponId == 10006 || weaponId == 9476 || weaponId == 9479);

            bool isLauncher = (weaponId == 23 || weaponId == 36 || weaponId == 100 || weaponId == 196);

            bool invalidWeapon = (isMeleeOrFist || isGrenade || isSpecial || isLauncher);

            if (invalidWeapon) return false;
            if (isSniper && !AimBot.SniperWrite) return false;

            return true;
        };

    // ========== CHECK IF FIRING ==========
    auto IsFiring = [&]() -> bool
        {
            uint32_t localPlayer = Esp.LocalPlayer;
            if (!localPlayer) return false;
            bool firing = false;
            Mem.ReadFast2(localPlayer + Offsets::isFiring, &firing);
            return firing;
        };

    // ========== MAIN LOGIC ==========

    if (!AimBot.ExternalEnabled)
    {
        if (!entityDatabase.empty())
            CleanupAllEntities();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        return;
    }

    // Match detection & cleanup
    if (!Esp.InMatch)
    {
        if (wasInMatch)
        {
            wasInMatch = false;
            wasKeyPressed = false;
            if (!entityDatabase.empty())
                CleanupAllEntities();
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        return;
    }

    // New match - fresh start
    if (!wasInMatch)
    {
        wasInMatch = true;
        wasKeyPressed = false;

        if (!entityDatabase.empty())
            CleanupAllEntities();

        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        UpdateEntityDatabase();
    }

    // Continuous database update
    UpdateEntityDatabase();
    RestoreDeadEntities();

    // ========== MOUSE STATE DETECTION ==========
    bool leftDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    POINT currentMouse;
    GetCursorPos(&currentMouse);

    // Reset drag state if drag aim is disabled
    if (!AimBot.DragAimEnabled)
    {
        isDragging = false;
        isDragActive = false;
        rawDragOffset = { 0, 0 };
        smoothDragOffset = { 0, 0 };
        dragAccumulatorX = 0.0f;
        dragAccumulatorY = 0.0f;
        AimBot.IsDragActive = false;
        AimBot.DragOffset = { 0, 0 };
    }
    else
    {
        // Detect drag start
        if (leftDown && !wasLeftDown)
        {
            dragStart = currentMouse;
            isDragging = true;
            isDragActive = false;
            rawDragOffset = { 0, 0 };
            smoothDragOffset = { 0, 0 };
            dragAccumulatorX = 0.0f;
            dragAccumulatorY = 0.0f;
        }

        // Detect drag end
        if (!leftDown && wasLeftDown && isDragging)
        {
            isDragging = false;
            isDragActive = false;
            rawDragOffset = { 0, 0 };
            smoothDragOffset = { 0, 0 };
            dragAccumulatorX = 0.0f;
            dragAccumulatorY = 0.0f;
            AimBot.IsDragActive = false;
            AimBot.DragOffset = { 0, 0 };
        }

        // Update drag if active
        if (isDragging && leftDown)
        {
            int deltaX = currentMouse.x - dragStart.x;
            int deltaY = currentMouse.y - dragStart.y;
            float distance = sqrtf(deltaX * deltaX + deltaY * deltaY);

            // Check threshold
            if (distance > AimBot.DragThreshold)
            {
                isDragActive = true;

                // Apply sensitivity and inversion
                float sensX = AimBot.DragSensitivity * 0.01f;
                float sensY = AimBot.DragSensitivity * 0.01f;

                if (AimBot.DragInvertX) sensX = -sensX;
                if (AimBot.DragInvertY) sensY = -sensY;

                // Accumulate drag for smooth movement
                dragAccumulatorX += deltaX * sensX;
                dragAccumulatorY += deltaY * sensY;

                // Clamp to prevent extreme values (user can adjust via sensitivity)
                const float MAX_DRAG = 100.0f;
                dragAccumulatorX = std::clamp(dragAccumulatorX, -MAX_DRAG, MAX_DRAG);
                dragAccumulatorY = std::clamp(dragAccumulatorY, -MAX_DRAG, MAX_DRAG);

                // Smooth drag (optional)
                float smoothFactor = 0.85f; // Higher = smoother
                rawDragOffset.X = dragAccumulatorX;
                rawDragOffset.Y = dragAccumulatorY;

                smoothDragOffset.X = smoothDragOffset.X * smoothFactor + rawDragOffset.X * (1.0f - smoothFactor);
                smoothDragOffset.Y = smoothDragOffset.Y * smoothFactor + rawDragOffset.Y * (1.0f - smoothFactor);

                // Store final drag offset
                AimBot.DragOffset = smoothDragOffset;
                AimBot.IsDragActive = true;
            }
        }
    }

    wasLeftDown = leftDown;

    // ========== INPUT & SCOPE CHECKS ==========
    bool keyDown = false;
    bool isLeftClick = (AimBot.ExternalBind == 0 || AimBot.ExternalBind == VK_LBUTTON);

    if (isLeftClick)
    {
        // Left click: drag aim OR click aim
        if (AimBot.DragAimEnabled && isDragActive)
            keyDown = true; // Drag aim active
        else if (leftDown && !isDragging)
            keyDown = true; // Normal click
        else
            keyDown = false;
    }
    else
    {
        keyDown = (GetAsyncKeyState(AimBot.ExternalBind) & 0x8000);
    }

    bool keyJustReleased = (!keyDown && wasKeyPressed);
    wasKeyPressed = keyDown;

    CURSORINFO ci{};
    ci.cbSize = sizeof(CURSORINFO);
    bool cursorVisible = true;
    if (GetCursorInfo(&ci))
        cursorVisible = (ci.flags & CURSOR_SHOWING) != 0;

    // Scope detection
    isScoped = false;
    if (Esp.LocalPlayer != 0 && keyDown && !cursorVisible)
    {
        uint64_t weapon = Mem.ReadS<uint64_t>(Esp.LocalPlayer + Offsets::Weapon);
        if (weapon != 0)
        {
            isScoped = Mem.ReadS<bool>(weapon + Offsets::Weapon_IsSighting);
        }
    }

    bool weaponValid = IsWeaponValid();
    bool allowScopeWrite = (!isScoped) || (AimBot.ScopeWrite);
    bool shouldAim = (keyDown && !cursorVisible && allowScopeWrite && weaponValid);

    // Handle key release - immediate restore
    if (keyJustReleased && currentTarget)
    {
        RestoreEntity(currentTarget);
        currentTarget = 0;
        if (AimBot.DragAimEnabled)
        {
            isDragActive = false;
            rawDragOffset = { 0, 0 };
            smoothDragOffset = { 0, 0 };
            dragAccumulatorX = 0.0f;
            dragAccumulatorY = 0.0f;
            AimBot.IsDragActive = false;
            AimBot.DragOffset = { 0, 0 };
        }
    }

    // Handle aim stop
    if (!shouldAim)
    {
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - lastWriteTime).count();

        if (elapsed > 10 && currentTarget)
        {
            RestoreEntity(currentTarget);
            currentTarget = 0;
        }

        // Reset drag aim when not aiming
        if (currentTarget == 0 && AimBot.DragAimEnabled)
        {
            isDragActive = false;
            rawDragOffset = { 0, 0 };
            smoothDragOffset = { 0, 0 };
            dragAccumulatorX = 0.0f;
            dragAccumulatorY = 0.0f;
            AimBot.IsDragActive = false;
            AimBot.DragOffset = { 0, 0 };
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        return;
    }

    if (Esp.Width <= 0 || Esp.Height <= 0 || !Esp.Matrix)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        return;
    }

    // ========== FIND BEST TARGET ==========
    Vector2 screenCenter(Esp.Width * 0.5f, Esp.Height * 0.5f);
    float bestCrosshairDist = FLT_MAX;
    Player* bestEntity = nullptr;
    uintptr_t bestEntityAddr = 0;

    for (auto& pair : Esp.Entities)
    {
        Player* entity = &pair.second;
        if (!entity || !entity->Address)
            continue;

        uintptr_t addr = entity->Address;

        if (entity->IsTeam == Bool3::True)
            continue;
        if (entityDeadStatus[addr])
            continue;
        if (AimBot.ExternalIgnoreKnocked && entity->Pose == XPose::Knocked)
            continue;
        if (AimBot.IgnoreTrainingBots && entity->Name.empty() && entity->IsBot)
            continue;

        Vector3 bonePos;
        switch (AimBot.ExternalBone)
        {
        case 0: bonePos = entity->Head; break;
        case 1: bonePos = entity->Neck; break;
        case 2: bonePos = entity->LeftHand; break;
        case 3: bonePos = entity->RightShoulder; break;
        case 4: bonePos = entity->LeftShoulder; break;
        case 5: bonePos = entity->RightElbow; break;
        case 6: bonePos = entity->LeftElbow; break;
        case 7: bonePos = entity->RightWrist; break;
		case 8: bonePos = entity->LeftWrist; break;
        default: bonePos = entity->Head; break;
        }

        float worldDist = Vector3::Distance(Esp.MainCamera, bonePos);
        if (worldDist > AimBot.ExternalDistance)
            continue;

        ImVec2 screenPos = W2S::WorldToScreenImVec2(
            Esp.ViewMatrix,
            bonePos,
            Esp.Width,
            Esp.Height
        );

        if (screenPos.x <= 0 || screenPos.y <= 0 || screenPos.x > Esp.Width || screenPos.y > Esp.Height)
            continue;

        float crossDist = std::hypot(screenPos.x - screenCenter.X, screenPos.y - screenCenter.Y);

        if (crossDist > AimBot.ExternalFov)
            continue;

        if (crossDist < bestCrosshairDist)
        {
            bestCrosshairDist = crossDist;
            bestEntity = entity;
            bestEntityAddr = addr;
        }
    }

    if (!bestEntity)
    {
        if (currentTarget)
        {
            RestoreEntity(currentTarget);
            currentTarget = 0;
            if (AimBot.DragAimEnabled)
            {
                isDragActive = false;
                rawDragOffset = { 0, 0 };
                smoothDragOffset = { 0, 0 };
                dragAccumulatorX = 0.0f;
                dragAccumulatorY = 0.0f;
                AimBot.IsDragActive = false;
                AimBot.DragOffset = { 0, 0 };
            }
        }
        return;
    }

    // Target switching
    if (currentTarget && currentTarget != bestEntityAddr)
    {
        RestoreEntity(currentTarget);
        currentTarget = 0;
        if (AimBot.DragAimEnabled)
        {
            isDragActive = false;
            rawDragOffset = { 0, 0 };
            smoothDragOffset = { 0, 0 };
            dragAccumulatorX = 0.0f;
            dragAccumulatorY = 0.0f;
            AimBot.IsDragActive = false;
            AimBot.DragOffset = { 0, 0 };
        }
    }

    // Cache new entity
    if (entityDatabase.find(bestEntityAddr) == entityDatabase.end())
    {
        uintptr_t hipAddr = bestEntityAddr + Offsets::Bones::Hip;
        uint32_t originalHip = Mem.ReadS<uint32_t>(hipAddr);

        entityDatabase[bestEntityAddr] = {
            hipAddr,
            originalHip,
            bestEntity->Head,
            std::chrono::high_resolution_clock::now()
        };
        entityDeadStatus[bestEntityAddr] = bestEntity->IsDead;
        entityModifiedStatus[bestEntityAddr] = false;
    }

    // ========== BONE OFFSET ==========
    uintptr_t boneOffset;
    switch (AimBot.ExternalBone)
    {
    case 0: boneOffset = Offsets::Bones::Head; break;
    case 1: boneOffset = Offsets::Bones::Neck; break;
    case 2: boneOffset = Offsets::Bones::LeftHand; break;
    case 3: boneOffset = Offsets::Bones::RightShoulder; break;
    case 4: boneOffset = Offsets::Bones::LeftShoulder; break;
    case 5: boneOffset = Offsets::Bones::RightElbow; break;
    case 6: boneOffset = Offsets::Bones::LeftElbow; break;
    case 7: boneOffset = Offsets::Bones::RightWrist; break;
    case 8: boneOffset = Offsets::Bones::LeftWrist; break;

    default: boneOffset = Offsets::Bones::Head; break;
    }

    // ========== APPLY AIMBOT WITH DRAG AIM ==========
    bool isFiringNow = IsFiring();

    // Apply drag aim if enabled and active
    if (AimBot.DragAimEnabled && isDragActive && currentTarget && !entityDeadStatus[bestEntityAddr])
    {
        uint32_t boneCollider = Mem.ReadS<uint32_t>(bestEntityAddr + boneOffset);
        if (boneCollider)
        {
            auto& cache = entityDatabase[bestEntityAddr];

            if (isFiringNow)
            {
                // Apply drag offset by modifying hip bone
                // We write boneCollider with slight offset
                Mem.Write<uint32_t>(cache.hipAddr, boneCollider);
                entityModifiedStatus[bestEntityAddr] = true;
                lastWriteTime = std::chrono::steady_clock::now();
                currentTarget = bestEntityAddr;
            }
        }
    }
    // Standard aim without drag
    else if (isFiringNow && !entityDeadStatus[bestEntityAddr])
    {
        uint32_t boneCollider = Mem.ReadS<uint32_t>(bestEntityAddr + boneOffset);
        if (boneCollider)
        {
            auto& cache = entityDatabase[bestEntityAddr];
            Mem.Write<uint32_t>(cache.hipAddr, boneCollider);
            entityModifiedStatus[bestEntityAddr] = true;
            lastWriteTime = std::chrono::steady_clock::now();
            currentTarget = bestEntityAddr;

            // Reset drag state if not drag aiming
            if (AimBot.DragAimEnabled)
            {
                AimBot.DragOffset = { 0, 0 };
                AimBot.IsDragActive = false;
            }
        }
    }

    std::uniform_int_distribution<int> delay(3, 8);
    std::this_thread::sleep_for(std::chrono::milliseconds(delay(gen)));
}

void AimRage::AimbotMode::RageAimbot()
{
    if (!g_Globals.AimBot.RageEnabled)
        return;

    static bool lastSniper = false;
    static Vector3 lastHeadPos = Vector3(0, 0, 0);
    static float lastTime = 0;
    static uintptr_t currentTarget = 0;

    auto& AimBot = g_Globals.AimBot;
    auto& Esp = g_Globals.EspConfig;

    // BIND CHECK - Respect Always On setting
    bool shouldRun = AimBot.RageAlwaysOn ||
        (AimBot.RageBind && (GetAsyncKeyState(AimBot.RageBind) & 0x8000));

    if (!shouldRun)
        return;

    // CURSOR DETECTION - Don't write if cursor is visible
    CURSORINFO ci{};
    ci.cbSize = sizeof(CURSORINFO);
    if (GetCursorInfo(&ci) && (ci.flags & CURSOR_SHOWING))
        return;

    // Validations
    if (Esp.Width <= 0 || Esp.Height <= 0 || !Esp.Matrix || !Esp.LocalPlayer)
        return;

    // ================= WEAPON CHECK =================
    uint32_t dataPool = Mem.ReadS<uint32_t>(Esp.LocalPlayer + Offsets::Player_Data);
    if (!dataPool) return;

    uint32_t poolObj = Mem.ReadS<uint32_t>(dataPool + 0x8);
    if (!poolObj) return;

    uint32_t pool = Mem.ReadS<uint32_t>(poolObj + 0x20);
    if (!pool) return;

    short weaponId = Mem.ReadS<short>(pool + 0x10);

    bool blockedWeapon = (weaponId == 1 || weaponId == 16 || weaponId == 17 ||
        weaponId == 27 || weaponId == 34 || weaponId == 51 || weaponId == 53 ||
        weaponId == 601 || weaponId == 602 || weaponId == 603 ||
        weaponId == 608 || weaponId == 1201 || weaponId == 1204 ||
        weaponId == 99 || weaponId == 617 || weaponId == 1401 ||
        weaponId == 1006 || weaponId == 1015 || weaponId == 6016 ||
        weaponId == 10006 || weaponId == 9476 || weaponId == 9479 ||
        weaponId == 23 || weaponId == 36 ||
        weaponId == 100 || weaponId == 196);

    if (blockedWeapon)
        return;

    bool isSniper = (weaponId == 4 || weaponId == 65 || weaponId == 21 ||
        weaponId == 64 || weaponId == 128 || weaponId == 129 ||
        weaponId == 45 || weaponId == 75 || weaponId == 197);

    if (isSniper && !AimBot.SniperWrite)
        return;

    if (isSniper && !AimBot.SniperWrite && !lastSniper)
    {
        lastSniper = isSniper;
        return;
    }
    lastSniper = isSniper;

    // ================= MODE SELECTION =================
    if (AimBot.RageAimAssistMode)
    {
        // ================= MODE 1: AIM ASSIST TARGET PRIORITY =================
        uintptr_t aimAssistTargetAddress = 0;
        bool isAimAssistActive = false;

        if (Esp.LocalPlayer)
        {
            uint32_t stdAssist = Mem.ReadS<uint32_t>(Esp.LocalPlayer + Offsets::m_AimAssist);
            uint32_t iceAssist = Mem.ReadS<uint32_t>(Esp.LocalPlayer + Offsets::m_AimAssistForIceWall);
            uint32_t sightAssist = Mem.ReadS<uint32_t>(Esp.LocalPlayer + Offsets::m_AimAssistOnSighting);
            uint32_t assistType = Mem.ReadS<uint32_t>(Esp.LocalPlayer + Offsets::m_EAimAssit);

            isAimAssistActive = (stdAssist != 0 || iceAssist != 0 || sightAssist != 0);

            if (stdAssist != 0)
            {
                uint32_t targetHeuristic = Mem.ReadS<uint32_t>(stdAssist + Offsets::m_TargetHeuristic);
                if (targetHeuristic != 0)
                {
                    uint32_t targetEntity = Mem.ReadS<uint32_t>(targetHeuristic + Offsets::m_Entity);
                    if (targetEntity != 0)
                        aimAssistTargetAddress = targetEntity;
                }
            }

            if (aimAssistTargetAddress == 0 && iceAssist != 0)
            {
                uint32_t targetHeuristic = Mem.ReadS<uint32_t>(iceAssist + Offsets::m_TargetHeuristic);
                if (targetHeuristic != 0)
                {
                    uint32_t targetEntity = Mem.ReadS<uint32_t>(targetHeuristic + Offsets::m_Entity);
                    if (targetEntity != 0)
                        aimAssistTargetAddress = targetEntity;
                }
            }

            if (aimAssistTargetAddress == 0 && sightAssist != 0)
            {
                uint32_t targetHeuristic = Mem.ReadS<uint32_t>(sightAssist + Offsets::m_TargetHeuristic);
                if (targetHeuristic != 0)
                {
                    uint32_t targetEntity = Mem.ReadS<uint32_t>(targetHeuristic + Offsets::m_Entity);
                    if (targetEntity != 0)
                        aimAssistTargetAddress = targetEntity;
                }
            }

            if (aimAssistTargetAddress != 0 && isAimAssistActive)
            {
                Esp.g_AimAssistActive = true;
                Esp.g_AimAssistType = assistType;
                Esp.g_PostWorkAimAssistTarget = aimAssistTargetAddress;
            }
            else
            {
                Esp.g_AimAssistActive = false;
                Esp.g_PostWorkAimAssistTarget = 0;
            }
        }

        // DON'T WRITE IF AIM ASSIST IS NOT ACTIVE OR NO TARGET
        if (!isAimAssistActive || aimAssistTargetAddress == 0)
            return;

        // Find target from aim assist
        Player* target = nullptr;
        Vector2 screenCenter(Esp.Width / 2.0f, Esp.Height / 2.0f);
        float currentTime = GetTickCount() / 1000.0f;

        for (auto& pair : Esp.Entities)
        {
            Player* entity = &pair.second;
            if (!entity || entity->Address == 0 || entity->IsDead || !entity->IsKnown)
                continue;

            if (entity->Address == aimAssistTargetAddress)
            {
                float distance = Vector3::Distance(Esp.MainCamera, entity->Head);
                if (distance <= AimBot.RageDistance)
                {
                    target = entity;
                    break;
                }
            }
        }

        if (!target)
            return;

        currentTarget = target->Address;

        // Head prediction for moving targets
        Vector3 finalHeadPos = target->Head;
        if (lastHeadPos.X != 0 || lastHeadPos.Y != 0 || lastHeadPos.Z != 0)
        {
            float deltaTime = currentTime - lastTime;
            if (deltaTime > 0 && deltaTime < 0.1f)
            {
                Vector3 velocity;
                velocity.X = (target->Head.X - lastHeadPos.X) / deltaTime;
                velocity.Y = (target->Head.Y - lastHeadPos.Y) / deltaTime;
                velocity.Z = (target->Head.Z - lastHeadPos.Z) / deltaTime;

                if (abs(velocity.X) > 2.0f || abs(velocity.Z) > 2.0f)
                {
                    float distance = Vector3::Distance(Esp.MainCamera, target->Head);
                    float bulletSpeed = 800.0f;
                    float travelTime = distance / bulletSpeed;

                    finalHeadPos.X += velocity.X * travelTime;
                    finalHeadPos.Z += velocity.Z * travelTime;
                    finalHeadPos.Y = target->Head.Y;
                }
            }
        }

        lastHeadPos = target->Head;
        lastTime = currentTime;

        // Write aim rotation
        Quaternion aimRot = AimB::GetRotationToLocation(finalHeadPos, 0.0f, Esp.MainCamera);
        uintptr_t base = Esp.LocalPlayer;

        Mem.Write<Quaternion>(base + Offsets::AimRotation, aimRot);
        Mem.Write<Quaternion>(base + Offsets::AuxAimRotation, aimRot);
        Mem.Write<Quaternion>(base + Offsets::m_CurrentAimRotation, aimRot);
        Mem.Write<Quaternion>(base + Offsets::m_NextAimRotation, aimRot);
        Mem.Write<Quaternion>(base + Offsets::m_LastAimRotation, aimRot);
        Mem.Write<bool>(base + Offsets::m_WaitAfterAuxAiming, false);
        Mem.Write<float>(base + Offsets::m_AuxAimResetTime, 0.0f);
        Mem.Write<Quaternion>(base + Offsets::AimRotation, aimRot);
        Mem.Write<Quaternion>(base + Offsets::AuxAimRotation, aimRot);
    }
    else
    {
        // ================= MODE 2: NO AIM ASSIST - PURE RAGE =================
        Player* target = nullptr;
        float closestCross = FLT_MAX;
        Vector2 screenCenter(Esp.Width / 2.0f, Esp.Height / 2.0f);
        float currentTime = GetTickCount() / 1000.0f;

        for (auto& pair : Esp.Entities)
        {
            Player* entity = &pair.second;
            if (!entity || entity->Address == 0 || entity->IsDead || !entity->IsKnown)
                continue;

            if (AimBot.IgnoreKnocked && entity->Pose == XPose::Knocked)
                continue;
            if (AimBot.IgnoreTrainingBots && entity->IsBot)
                continue;
            if (entity->IsTeam == Bool3::True)
                continue;

            float distance = Vector3::Distance(Esp.MainCamera, entity->Head);
            if (distance <= 0.0f || distance > AimBot.RageDistance)
                continue;

            ImVec2 pos2D = W2S::WorldToScreenImVec2(Esp.ViewMatrix, entity->Head,
                Esp.Width, Esp.Height);

            if (pos2D.x < 1 || pos2D.y < 1 ||
                pos2D.x > Esp.Width || pos2D.y > Esp.Height)
                continue;

            float crossDist = std::hypot(pos2D.x - screenCenter.X, pos2D.y - screenCenter.Y);
            if (crossDist > AimBot.RageFov)
                continue;

            if (crossDist < closestCross)
            {
                closestCross = crossDist;
                target = entity;
            }
        }

        if (!target)
        {
            lastHeadPos = Vector3(0, 0, 0);
            currentTarget = 0;
            return;
        }

        currentTarget = target->Address;

        // Head prediction for moving targets
        Vector3 finalHeadPos = target->Head;
        if (lastHeadPos.X != 0 || lastHeadPos.Y != 0 || lastHeadPos.Z != 0)
        {
            float deltaTime = currentTime - lastTime;
            if (deltaTime > 0 && deltaTime < 0.1f)
            {
                Vector3 velocity;
                velocity.X = (target->Head.X - lastHeadPos.X) / deltaTime;
                velocity.Y = (target->Head.Y - lastHeadPos.Y) / deltaTime;
                velocity.Z = (target->Head.Z - lastHeadPos.Z) / deltaTime;

                if (abs(velocity.X) > 2.0f || abs(velocity.Z) > 2.0f)
                {
                    float distance = Vector3::Distance(Esp.MainCamera, target->Head);
                    float bulletSpeed = 800.0f;
                    float travelTime = distance / bulletSpeed;

                    finalHeadPos.X += velocity.X * travelTime;
                    finalHeadPos.Z += velocity.Z * travelTime;
                    finalHeadPos.Y = target->Head.Y;
                }
            }
        }

        lastHeadPos = target->Head;
        lastTime = currentTime;

        // Pure rage write - NO aim assist writes
        Quaternion aimRot = AimB::GetRotationToLocation(finalHeadPos, 0.0f, Esp.MainCamera);
        uintptr_t base = Esp.LocalPlayer;

        Mem.Write<Quaternion>(base + Offsets::AimRotation, aimRot);
        Mem.Write<Quaternion>(base + Offsets::AuxAimRotation, aimRot);
        Mem.Write<Quaternion>(base + Offsets::m_CurrentAimRotation, aimRot);
        Mem.Write<Quaternion>(base + Offsets::m_NextAimRotation, aimRot);
        Mem.Write<Quaternion>(base + Offsets::m_LastAimRotation, aimRot);
        Mem.Write<bool>(base + Offsets::m_WaitAfterAuxAiming, false);
        Mem.Write<float>(base + Offsets::m_AuxAimResetTime, 0.0f);
        Mem.Write<Quaternion>(base + Offsets::AimRotation, aimRot);
        Mem.Write<Quaternion>(base + Offsets::AuxAimRotation, aimRot);
    }
}

void AimRage::AimbotMode::MouseAimbot()
{
    auto& AimBot = g_Globals.AimBot;
    auto& Esp = g_Globals.EspConfig;

    //---------------------------------------------------------
    // ENABLE CHECK
    //---------------------------------------------------------
    if (!AimBot.MouseEnabled)
    {
        std::this_thread::sleep_for(std::chrono::microseconds(2));
        return;
    }

    //---------------------------------------------------------
    // KEY / ALWAYS CHECK
    //---------------------------------------------------------
    bool isHolding = (GetAsyncKeyState(VK_LBUTTON) & 0x8000);
    bool shouldRun = AimBot.MouseAlwaysOn || isHolding;

    if (!shouldRun)
        return;

    //---------------------------------------------------------
    // MATRIX CHECK
    //---------------------------------------------------------
    if (Esp.Width <= 0 || Esp.Height <= 0 || !Esp.Matrix)
        return;

    //---------------------------------------------------------
    // SCREEN CENTER
    //---------------------------------------------------------
    Vector2 center(Esp.Width * 0.5f, Esp.Height * 0.5f);

    float bestDist = FLT_MAX;
    Player* bestEntity = nullptr;

    //---------------------------------------------------------
    // TARGET SELECTION
    //---------------------------------------------------------
    for (auto& pair : Esp.Entities)
    {
        Player* entity = &pair.second;

        if (!entity || !entity->Address) continue;
        if (entity->IsTeam == Bool3::True) continue;
        if (entity->IsDead) continue;

        if (AimBot.IgnoreKnocked && entity->Pose == XPose::Knocked)
            continue;

        if (AimBot.IgnoreTrainingBots && entity->Name.empty() && entity->IsBot)
            continue;

        float dist3D = Vector3::Distance(Esp.MainCamera, entity->Head);
        if (dist3D > AimBot.MouseDistance)
            continue;

        ImVec2 screenPos = W2S::WorldToScreenImVec2(
            Esp.ViewMatrix,
            entity->Head,
            Esp.Width,
            Esp.Height
        );

        if (screenPos.x <= 0 || screenPos.y <= 0 ||
            screenPos.x > Esp.Width || screenPos.y > Esp.Height)
            continue;

        float crossDist = std::hypot(
            screenPos.x - center.X,
            screenPos.y - center.Y
        );

        if (crossDist > AimBot.MouseFov)
            continue;

        if (crossDist < bestDist)
        {
            bestDist = crossDist;
            bestEntity = entity;
        }
    }

    //---------------------------------------------------------
    // NO TARGET
    //---------------------------------------------------------
    if (!bestEntity)
        return;

    //---------------------------------------------------------
    // 🔥 DRAG PATH SYSTEM
    //---------------------------------------------------------
    ImVec2 head2D = W2S::WorldToScreenImVec2(
        Esp.ViewMatrix, bestEntity->Head, Esp.Width, Esp.Height);

    ImVec2 neck2D = W2S::WorldToScreenImVec2(
        Esp.ViewMatrix, bestEntity->Neck, Esp.Width, Esp.Height);

    ImVec2 hip2D = W2S::WorldToScreenImVec2(
        Esp.ViewMatrix, bestEntity->Hip, Esp.Width, Esp.Height);

    //---------------------------------------------------------
    // SELECT START / END BASED ON MODE
    //---------------------------------------------------------
    ImVec2 start2D, end2D;

    switch (AimBot.MouseDragType)
    {
    case Globals::AimBot::MouseDragMode::HipToNeck:
        start2D = hip2D;
        end2D = neck2D;
        break;

    case Globals::AimBot::MouseDragMode::HipToHead:
        start2D = hip2D;
        end2D = head2D;
        break;

    case Globals::AimBot::MouseDragMode::NeckToHead:
        start2D = neck2D;
        end2D = head2D;
        break;

    default:
        start2D = neck2D;
        end2D = head2D;
        break;
    }

    //---------------------------------------------------------
    // 🔥 PROGRESSIVE DRAG (SMOOTH CLIMB)
    //---------------------------------------------------------
    float totalDist = (end2D.y - start2D.y);

    if (fabs(totalDist) < 0.001f)
        return;

    float progress = (center.Y - start2D.y) / totalDist;
    progress = std::clamp(progress, 0.0f, 1.0f);

    // forward push (drag feel)
    progress += 0.6f;
    progress = std::clamp(progress, 0.0f, 1.0f);

    float desiredY = start2D.y + totalDist * progress;
    float errorY = desiredY - center.Y;

    //---------------------------------------------------------
    // CLAMP (ANTI SHAKE)
    //---------------------------------------------------------
    float maxMoveY = 30.f;
    errorY = std::clamp(errorY, -maxMoveY, maxMoveY);

    //---------------------------------------------------------
    // DRAG SPEED
    //---------------------------------------------------------
    float dx = 0.0f; // ❌ no horizontal shake

    float dy = (errorY / (AimBot.MouseSmooth * 0.5f)) * AimBot.MouseYSpeed;

    //---------------------------------------------------------
    // APPLY
    //---------------------------------------------------------
    mouse_event(
        MOUSEEVENTF_MOVE,
        (int)dx,
        (int)dy,
        0,
        0
    );

    //---------------------------------------------------------
    // SMALL DELAY
    //---------------------------------------------------------
    std::this_thread::sleep_for(std::chrono::microseconds(2));
}


void AimRage::AimbotMode::StartAimbot()
{
    if (aimbotRunning2) return;
    aimbotRunning2 = true;

    aimbotThread2 = std::thread([]()
        {
            while (aimbotRunning2)
            {
                bool didWork = false;

                // 🔥 Legit (highest priority for human-like)
                if (g_Globals.AimBot.LegitEnabled)
                {
                    AimRage::AimbotMode::LegitAimbot();
                    didWork = true;
                }

                // 🔥 Rage (snap / rotation based)
                if (g_Globals.AimBot.RageEnabled)
                {
                    AimRage::AimbotMode::RageAimbot();
                    didWork = true;
                }

                // 🔥 External (memory-based bone lock)
                if (g_Globals.AimBot.ExternalEnabled)
                {
                    AimRage::AimbotMode::ExternalAimbot();
                    didWork = true;
                }

                // 🔥 NEW → Mouse Aimbot (screen movement based)
                if (g_Globals.AimBot.MouseEnabled)
                {
                    AimRage::AimbotMode::MouseAimbot();
                    didWork = true;
                }

                //-------------------------------------------------
                // CPU CONTROL
                //-------------------------------------------------
                // Idle at ~5ms when no aimbot mode is active instead of spinning
                // a 1ms poll loop that steals CPU from the game.
                std::this_thread::sleep_for(
                    didWork ? std::chrono::milliseconds(1)
                            : std::chrono::milliseconds(5));
            }
        });

    aimbotThread2.detach();
}

void AimRage::AimbotMode::StopAimbot()
{
    aimbotRunning2 = false;
    if (aimbotThread2.joinable())
    {
        aimbotThread2.join();
    }
}
                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                