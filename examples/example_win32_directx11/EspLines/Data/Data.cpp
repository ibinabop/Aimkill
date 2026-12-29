#include "Data.hpp"
#include <src/Globals.hpp>
#include <EspLines/Memory/Memory.hpp>
#include <EspLines/Offsets.hpp>
#include <EspLines/Math/TMatrix.hpp>
#include <map>
#include <EspLines/Math/Vector/Vector2.hpp>
#include <EspLines/Math/WordToScreen.hpp>
#include <EspLines/Math/AimB.hpp>
#include <random>
#include <mutex>
#include <unordered_map>
#include <thread>
#include <cmath>
#include <cstdint>
#include <limits>
#include <set>
#include <cfloat> // Added for FLT_MAX fallback if needed
#include <EspLines/Visuals/Visual.hpp>
#include "Aimbot.hpp"
#include "AimbotVisible.hpp"
#include "MarkTeleport.hpp"
#include <unordered_set>
#include "ForceAim.hpp"
#include <EspLines/Memory/AimbotHex.h>
#include "SniperAI.hpp"
#include <EspLines/Features/MarkTeamLand.hpp>
#include "NoGravityFly.hpp"
namespace FWork
{
    static uint32_t lastBloodWriteTime = 0;
    static bool g_RedDamageActive = false;


    bool g_120FPSActive = false;
    bool g_FPS120Active = false;
    uint32_t lastFPSWriteTime = 0;

    static uint32_t savedLocalPlayer = 0;
    static bool s_didMatchExitCleanup = false;
    constexpr float DEFAULT_MAX_FOV = 90.0f;
    constexpr float DEFAULT_MAX_DISTANCE = 200.0f;
    constexpr int MIN_DELAY_MS = 5;
    constexpr int MAX_DELAY_MS = 10;
    constexpr int REQUIRED_STABLE_FRAMES = 3;
    constexpr int SLEEP_ON_INVALID_MS = 500;

    // Static variables
    static std::unordered_map<uint32_t, uint32_t> originalValues; // Address -> Original value
    static uint32_t lastTargetAddr = 0;
    static uint32_t lastMatchAddr = 0;
    static int stableFrames = 0;
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::uniform_int_distribution<> delayDist(MIN_DELAY_MS, MAX_DELAY_MS);
    static uint32_t g_MouseAimTarget = 0;
    static bool g_MouseAimActive = false;
    static uint32_t g_PostWorkLocalPlayer = 0;
    static uint32_t g_PostWorkAimAssistTarget = 0;

    static bool g_InfinitySkylerActive = false;
    bool g_TeleportEnabled = false;
    bool g_LastTeleKeyState = false;

    inline std::atomic<bool> running = false;
    inline std::atomic<bool> cancel = false;
    inline std::thread silentThread;

    std::map<uint32_t, float> originalHeights;

    static bool g_InfinityIceWallActive = false;
    static uintptr_t g_GraphicSettings = 0;

    Player* FindClosestEnemy() {
        float closestDistance = FLT_MAX;
        Player* closestEntity = nullptr;

        Vector2 screenCenter(g_Globals.EspConfig.Width / 2.0f, g_Globals.EspConfig.Height / 2.0f);

        for (auto& pair : g_Globals.EspConfig.Entities) {
            Player* entity = &pair.second;

            if (entity->IsDead || (g_Globals.AimBot.IgnoreKnocked && entity->Pose == XPose::Knocked)) continue;

            ImVec2 head2D = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, entity->Head, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height);
            if (head2D.x < 1 || head2D.y < 1) continue;

            float distance = Vector3::Distance(g_Globals.EspConfig.MainCamera, entity->Head);
            if (distance > g_Globals.AimBot.DistanceAim) continue;

            float crosshairDist = std::sqrt(std::pow(head2D.x - screenCenter.X, 2) + std::pow(head2D.y - screenCenter.Y, 2));
            if (crosshairDist >= closestDistance) continue;

            closestDistance = crosshairDist;
            closestEntity = entity;
        }

        return closestEntity;
    }


    Player* FindBestScopeTarget() {
        float closestDistance = FLT_MAX;
        Player* closestEntity = nullptr;

        ImVec2 screenCenter = ImVec2(g_Globals.EspConfig.Width / 2.0f, g_Globals.EspConfig.Height / 2.0f);

        for (auto& pair : g_Globals.EspConfig.Entities) {
            Player* entity = &pair.second;

            // Safety check - ensure entity is valid
            if (!entity || entity->Address == 0) continue;

            if (entity->IsDead || (g_Globals.AimBot.IgnoreKnocked && entity->IsKnocked)) continue;
            if (g_Globals.AimBot.IgnoreBots && entity->IsBot) continue;

            ImVec2 head2D = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, entity->Head, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height);
            if (head2D.x < 1 || head2D.y < 1) continue;

            float distance = Vector3::Distance(g_Globals.EspConfig.MainCamera, entity->Head);
            if (distance > g_Globals.AimBot.DistanceAim) continue;

            float crosshairDist = std::sqrt(std::pow(head2D.x - screenCenter.x, 2) + std::pow(head2D.y - screenCenter.y, 2));
            if (crosshairDist >= closestDistance) continue;

            closestDistance = crosshairDist;
            closestEntity = entity;
        }
        return closestEntity;
    }

    namespace Internal {
        static std::chrono::steady_clock::time_point lastAimbotTime = std::chrono::steady_clock::now();
        constexpr auto aimbotDelay = std::chrono::milliseconds(75); // evitar escritura repetitiva
    }

    inline void Ativar120FPS2(uintptr_t GraphicSettings)
    {
		// Verify if the feature is enabled and if the GraphicSettings pointer is valid
        if (!g_Globals.Misc.FPS120 || GraphicSettings == 0) return;

		// Read the current FPS setting 
        int fpsAtual = Mem.ReadS<int>(GraphicSettings + 0xC);


		// If it's not already set to 3 (120 FPS), write the value to enable it
        if (fpsAtual != 3)
        {
            Mem.Write<int>(GraphicSettings + 0xC, 3);
        }

        		// Disable energy saving mode
        Mem.Write<bool>(GraphicSettings + 0x1D, false);
    }


    enum EHighFPS
    {
        HighFPS = 0,
        LowFPS = 1,
        MediumFPS = 2,
        HighFPS120 = 3,
        HighFPS144 = 4
    };

    inline void Ativar120FPS(uintptr_t GraphicSettings)
    {
        if (!g_Globals.Misc.FPS120)
            return;

        uintptr_t highFPSSetting =
            Offsets::Il2Cpp + 0x5A7;

        uintptr_t isHighFps =
            Offsets::Il2Cpp + 0x139;

        Mem.Write<bool>(highFPSSetting, true);

        Mem.Write<bool>(isHighFps, true);

        if (!GraphicSettings)
            return;

        int fpsAtual =
            Mem.ReadS<int>(GraphicSettings + 0xC);

        if (fpsAtual != HighFPS120)
        {
            Mem.Write<int>(GraphicSettings + 0xC, HighFPS120);
        }

        Mem.Write<bool>(GraphicSettings + 0x1D, false);

        Mem.Write<bool>(GraphicSettings + 0x1E, true);
    }


    void ScopeXit() {
        if (g_Globals.Misc.ScopeXit) {
            if (g_Globals.EspConfig.LocalPlayer == 0) {
                return;
            }
            if (!g_Globals.EspConfig.Matrix || g_Globals.EspConfig.Width <= 0 ||
                g_Globals.EspConfig.Height <= 0) {
                return;
            }

            const uint64_t weapon =
                Mem.ReadS<uint64_t>(g_Globals.EspConfig.LocalPlayer + Offsets::Weapon);
            if (weapon == 0) {
                return;
            }

            const bool isSighting =
                Mem.ReadS<bool>(weapon + Offsets::Weapon_IsSighting);
            if (!isSighting) {
                return;
            }

            Player* target = FindBestScopeTarget();
            if (!target || target->Address == 0) {
                return;
            }

            // --- Aimlock Logic (only when scoped and target found) ---
            uintptr_t localPlayer = g_Globals.EspConfig.LocalPlayer;
            if (localPlayer != 0) {
                uintptr_t weaponAddr = Mem.ReadS<uintptr_t>(localPlayer + Offsets::Weapon);
                if (weaponAddr != 0) {
                    // Optional: Only aimlock if a key is pressed
                    // if (keyPressed) {
                    Mem.Write<float>(weaponAddr + 0x4B4, -1.0f);
                    // }
                }
            }
        }
    }

    void Data::Work()
    {
        g_Globals.EspConfig.Matrix = false;
        g_PostWorkLocalPlayer = 0;
        g_PostWorkAimAssistTarget = 0;

        static uint32_t lastMatch = 0;

        try
        {
            if (!Offsets::Il2Cpp)
            {
                Reset();
                return;
            }

            auto ReadPtr = [](uint32_t addr) -> uint32_t
                {
                    return Mem.ReadS<uint32_t>(addr);
                };

            // Read the GameFacade pointer using FF MAX InitBase
            uint32_t baseGameFacadePtr = ReadPtr(Offsets::Il2Cpp + Offsets::InitBase);

            if (!baseGameFacadePtr)
            {
                Reset();
                return;
            }

            // Read the actual GameFacade object
            uint32_t gameFacade = ReadPtr(baseGameFacadePtr);

            if (!gameFacade)
            {
                Reset();
                return;
            }

            uint32_t staticGameFacade = ReadPtr(gameFacade + Offsets::StaticClass);

            if (!staticGameFacade)
            {
                Reset();
                return;
            }

            uint32_t currentGame = ReadPtr(staticGameFacade);

            if (!currentGame)
            {
                Reset();
                return;
            }

            uint32_t currentMatch = ReadPtr(currentGame + Offsets::CurrentMatch);

            if (!currentMatch)
            {
                if (lastMatch)
                {
                    Reset();
                    lastMatch = 0;
                }

                g_Globals.EspConfig.InMatch = false;
                g_Globals.EspConfig.CurrentMatch = 0;

                return;
            }

            uint32_t matchStatus = ReadPtr(currentMatch + Offsets::MatchStatus);

            if (matchStatus != 1)
            {
                if (lastMatch)
                {
                    Reset();
                    lastMatch = 0;
                }

                g_Globals.EspConfig.InMatch = false;
                g_Globals.EspConfig.CurrentMatch = 0;

                return;
            }

            lastMatch = currentMatch;
            s_didMatchExitCleanup = false;

            g_Globals.EspConfig.InMatch = true;
            g_Globals.EspConfig.CurrentMatch = currentMatch;

            uint32_t localPlayer = 0;

            if (!Mem.Read(currentMatch + Offsets::LocalPlayer, localPlayer) || !localPlayer)
            {
                if (!savedLocalPlayer)
                {
                    Reset();
                    return;
                }

                localPlayer = savedLocalPlayer;
            }
            else
            {
                savedLocalPlayer = localPlayer;
            }

            g_Globals.EspConfig.LocalPlayer = localPlayer;




            uint32_t mainTransform = ReadPtr(localPlayer + Offsets::MainCameraTransform);

            if (!mainTransform)
            {
                Reset();
                return;
            }

            TransformUtils::GetPosition(mainTransform, g_Globals.EspConfig.MainCamera);

            uint32_t followCamera = ReadPtr(localPlayer + Offsets::FollowCamera);

            uint32_t camera = followCamera ? ReadPtr(followCamera + Offsets::Camera) : 0;

            uint32_t cameraBase = camera ? ReadPtr(camera + 0x8) : 0;

            if (!cameraBase)
            {
                Reset();
                return;
            }

            g_Globals.EspConfig.ViewMatrix = Mem.ReadS<Matrix4x4>(cameraBase + Offsets::ViewMatrix);

            g_Globals.EspConfig.Matrix = true;

            uint32_t entityDictionary = 0;

            if (!Mem.Read(currentGame + Offsets::DictionaryEntities, entityDictionary) || !entityDictionary)
            {
                return;
            }

            uint32_t count = Mem.ReadS<uint32_t>(entityDictionary + 0x10);

            uint32_t entries = Mem.ReadS<uint32_t>(entityDictionary + 0xC);

            // Raw dictionary header comes straight from game memory — clamp so a
            // corrupt count can never allocate or loop unbounded.
            if (count < 1 || count > 1024 || !entries)
            {
                return;
            }

            const uint32_t start = entries + 0x10;

            std::unordered_set<uint64_t> currentFrame;

            currentFrame.reserve(count);

            g_Globals.EspConfig.previousCount = count;

            for (uint32_t i = 0; i < count; ++i)
            {
                uint32_t entry = start + (i * 0x10);

                int32_t hash = Mem.ReadS<int32_t>(entry);

                if (hash < 0)
                {
                    continue;
                }

                uint32_t entity = Mem.ReadS<uint32_t>(entry + 0xC);

                if (!entity || entity == localPlayer)
                {
                    continue;
                }

                currentFrame.insert(entity);

                auto& player = g_Globals.EspConfig.Entities[entity];

                if (!EntityData(entity, player, g_Globals.EspConfig.MainCamera))
                {
                    g_Globals.EspConfig.Entities.erase(entity);
                }
            }

            uint32_t attributes = ReadPtr(localPlayer + Offsets::PlayerAttributes);



            for (auto it = g_Globals.EspConfig.Entities.begin();
                it != g_Globals.EspConfig.Entities.end();)
            {
                if (!currentFrame.count(it->first))
                {
                    it = g_Globals.EspConfig.Entities.erase(it);
                }
                else
                {
                    ++it;
                }
            }

            Matrix4x4 latest;

            if (Mem.Read(cameraBase + Offsets::ViewMatrix, latest))
            {
                g_Globals.EspConfig.ViewMatrix = latest;
            }

            AimRage::AimbotMode::StartAimbot();
            Exploit::AimVis::Tick();
            Exploit::TpMark::Tick();

            // No Gravity Fly: thread start/stop UI/config ke saath sync
            if (g_Globals.Exploits.NoGravityFly)
            {
                if (!Exploit::NoGravityFly::Running())
                    Exploit::NoGravityFly::Start();
                Exploit::NoGravityFly::Tick();
            }
            else if (Exploit::NoGravityFly::Running())
            {
                Exploit::NoGravityFly::Stop();
            }

            // Veltrix AimBotRage backend (Collider lock + AimRotation)
            static uint32_t s_lastLockedRageTarget = 0;
            auto ClearLockedRageTarget = [&]() {
                if (s_lastLockedRageTarget != 0) {
                    Mem.Write<uint32_t>(s_lastLockedRageTarget + Offsets::LockedAimingCollider, 0);
                    s_lastLockedRageTarget = 0;
                }
            };

            if (g_Globals.AimBot.RageEnabled && (GetAsyncKeyState(VK_LBUTTON) & 0x8000)) {
                uint32_t bestEntity = 0;
                Vector3 bestHeadPos;
                float closestCrosshairDist = FLT_MAX;
                ImVec2 screenCenter(g_Globals.EspConfig.Width / 2.0f, g_Globals.EspConfig.Height / 2.0f);

                {
                    std::lock_guard<std::mutex> lock(g_Globals.EspConfig.EntitiesMutex);
                    for (const auto& pair : g_Globals.EspConfig.Entities) {
                        const Player& entity = pair.second;
                        if (entity.IsDead || !entity.IsKnown || entity.IsKnocked || !entity.IsVisible) continue;
                        if (entity.Address == localPlayer) continue;
                        if (entity.Distance > (float)g_Globals.AimBot.RageDistance || entity.Distance < 1.0f) continue;

                        ImVec2 headScreen = W2S::WorldToScreenImVec2(
                            g_Globals.EspConfig.ViewMatrix, entity.Head,
                            g_Globals.EspConfig.Width, g_Globals.EspConfig.Height);
                        if (headScreen.x < 1.0f || headScreen.y < 1.0f) continue;

                        float dx = headScreen.x - screenCenter.x;
                        float dy = headScreen.y - screenCenter.y;
                        float crossDist = sqrtf(dx * dx + dy * dy);
                        if (crossDist < closestCrosshairDist) {
                            closestCrosshairDist = crossDist;
                            bestEntity = entity.Address;
                            bestHeadPos = entity.Head;
                        }
                    }
                }

                if (bestEntity != 0) {
                    if (s_lastLockedRageTarget != 0 && s_lastLockedRageTarget != bestEntity) {
                        Mem.Write<uint32_t>(s_lastLockedRageTarget + Offsets::LockedAimingCollider, 0);
                        s_lastLockedRageTarget = 0;
                    }
                    uint32_t headCollider = Mem.ReadS<uint32_t>(bestEntity + Offsets::Collider);
                    if (headCollider != 0) {
                        uint32_t currentCollider = Mem.ReadS<uint32_t>(bestEntity + Offsets::LockedAimingCollider);
                        if (currentCollider != headCollider) {
                            Mem.Write<uint32_t>(bestEntity + Offsets::LockedAimingCollider, headCollider);
                        }
                        s_lastLockedRageTarget = bestEntity;
                    }

                    Quaternion targetRotation = AimB::GetRotationToLocation(bestHeadPos, 0.1f, g_Globals.EspConfig.MainCamera);
                    Mem.Write<Quaternion>(localPlayer + Offsets::AimRotation, targetRotation);
                }
                else {
                    ClearLockedRageTarget();
                }
            }
            else {
                ClearLockedRageTarget();
            }

            // AIM X backend (NULL CHEATS regedit LockedAimingCollider pulse)
            // Non-blocking pulse: write collider, clear it on a later frame once
            // the hold window expires. No sleep on the render thread.
            struct AimXPulseState {
                uint32_t addr = 0;
                uint64_t restoreAt = 0;
            };
            static AimXPulseState g_aimXPulse;

            if (g_aimXPulse.addr != 0 && GetTickCount64() >= g_aimXPulse.restoreAt) {
                Mem.Write<uint32_t>(g_aimXPulse.addr, 0);
                g_aimXPulse.addr = 0;
            }

            if (g_Globals.AimBot.AimXEnabled) {
                bool aimxKeyDown = ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0) ||
                    (g_Globals.AimBot.AimXKey > 0 && ((GetAsyncKeyState(g_Globals.AimBot.AimXKey) & 0x8000) != 0));
                if (aimxKeyDown && g_aimXPulse.addr == 0) {
                    uint32_t aimxBestEntity = 0;
                    float aimxClosestDist = FLT_MAX;
                    ImVec2 aimxCenter(g_Globals.EspConfig.Width / 2.0f, g_Globals.EspConfig.Height / 2.0f);

                    {
                        std::lock_guard<std::mutex> lock(g_Globals.EspConfig.EntitiesMutex);
                        for (const auto& pair : g_Globals.EspConfig.Entities) {
                            const Player& entity = pair.second;
                            if (entity.IsDead || !entity.IsKnown || !entity.IsVisible) continue;
                            if (entity.Address == localPlayer) continue;
                            if (entity.Distance > (float)g_Globals.AimBot.RageDistance || entity.Distance < 1.0f) continue;

                            ImVec2 head2d = W2S::WorldToScreenImVec2(
                                g_Globals.EspConfig.ViewMatrix, entity.Head,
                                g_Globals.EspConfig.Width, g_Globals.EspConfig.Height);
                            if (head2d.x < 1.0f || head2d.y < 1.0f) continue;

                            float dx = head2d.x - aimxCenter.x;
                            float dy = head2d.y - aimxCenter.y;
                            float crossDist = sqrtf(dx * dx + dy * dy);
                            if (crossDist < aimxClosestDist) {
                                aimxClosestDist = crossDist;
                                aimxBestEntity = entity.Address;
                            }
                        }
                    }

                    if (aimxBestEntity != 0) {
                        uint32_t headCollider = Mem.ReadS<uint32_t>(aimxBestEntity + Offsets::Collider);
                        if (headCollider != 0) {
                            uint32_t lockedAddr = aimxBestEntity + Offsets::LockedAimingCollider;
                            uint32_t current = Mem.ReadS<uint32_t>(lockedAddr);
                            if (current != headCollider) {
                                Mem.Write<uint32_t>(lockedAddr, 0);
                                Mem.Write<uint32_t>(lockedAddr, headCollider);
                                g_aimXPulse.addr = lockedAddr;
                                g_aimXPulse.restoreAt = GetTickCount64() + 15;
                            }
                        }
                    }
                }
            }


            //AimSniper::SniperMode::StartSniperAimbot();

            if (g_Globals.Misc.FPS120) {
                if (!g_120FPSActive) {
                    if (Offsets::m_fpsCap) Mem.Write<int32_t>(staticGameFacade + Offsets::m_fpsCap, 3);
                    if (Offsets::m_energySaving) Mem.Write<bool>(staticGameFacade + Offsets::m_energySaving, false);
                    g_120FPSActive = true;
                }
            }
            else if (g_120FPSActive) {
                if (Offsets::m_fpsCap) Mem.Write<int32_t>(staticGameFacade + Offsets::m_fpsCap, 0);
                if (Offsets::m_energySaving) Mem.Write<bool>(staticGameFacade + Offsets::m_energySaving, true);
                g_120FPSActive = false;
            }


            if (g_Globals.Exploits.RedDamage) {
                if (!g_RedDamageActive) {
                    if (Offsets::m_bloodType) Mem.Write<int32_t>(staticGameFacade + Offsets::m_bloodType, 2);
                    if (Offsets::m_BloodConfigType) Mem.Write<int32_t>(staticGameFacade + Offsets::m_BloodConfigType, 2);
                    g_RedDamageActive = true;
                }
            }
            else if (g_RedDamageActive) {
                if (Offsets::m_bloodType) Mem.Write<int32_t>(staticGameFacade + Offsets::m_bloodType, 0);
                if (Offsets::m_BloodConfigType) Mem.Write<int32_t>(staticGameFacade + Offsets::m_BloodConfigType, 0);
                g_RedDamageActive = false;
            }

            if (g_Globals.Exploits.InfinitySkyler) {
                if (Offsets::InfinitySkylerOffsets) Mem.Write<float>(attributes + Offsets::InfinitySkylerOffsets, 1.0f);
                g_InfinitySkylerActive = true;
            }
            else if (g_InfinitySkylerActive) {
                if (Offsets::InfinitySkylerOffsets) Mem.Write<float>(attributes + Offsets::InfinitySkylerOffsets, 0.0f);
                g_InfinitySkylerActive = false;
            }


            if (g_Globals.AimBot.AimLock2) {
                uintptr_t localPlayer = g_Globals.EspConfig.LocalPlayer;
                if (localPlayer != 0) {
                    uintptr_t weaponAddr = Mem.ReadS<uintptr_t>(localPlayer + Offsets::Weapon);
                    if (weaponAddr != 0) {
                        Mem.Write<float>(weaponAddr + Offsets::AimLock, -1.0f);
                    }
                }
            }

            ScopeXit();


            if (g_Globals.Exploits.MarkTeamLand)
                MarkTeamLand::Start();

        }
        catch (...)
        {
            // Throttled logging: a failed read must not spam stderr every frame.
            static uint64_t s_lastLog = 0;
            const uint64_t now = GetTickCount64();
            if (now - s_lastLog > 5000) {
                s_lastLog = now;
                OutputDebugStringA("[Data::Work] exception\n");
            }
        }
    }


    bool Data::EntityData(uint32_t entity, Player& player, Vector3& mainPos)
    {
        player.Address = entity;

        try
        {
            auto ReadPtr = [&](uint32_t addr) -> uint32_t
                {
                    return Mem.ReadS<uint32_t>(addr);
                };

            auto ReadBool = [&](uint32_t addr) -> bool
                {
                    return Mem.ReadS<bool>(addr);
                };

            uint32_t avatarManager = Mem.ReadS<uint32_t>(entity + Offsets::AvatarManager);

            if (!avatarManager)
            {
                return false;
            }

            uint32_t avatar = Mem.ReadS<uint32_t>(avatarManager + Offsets::Avatar);

            if (!avatar)
            {
                return false;
            }

            player.IsVisible = Mem.ReadS<bool>(avatar + Offsets::Avatar_IsVisible);

            if (!player.IsVisible)
            {
                return false;
            }

            uint32_t avatarData = ReadPtr(avatar + Offsets::Avatar_Data);

            if (avatarData)
            {
                bool isTeam = ReadBool(avatarData + Offsets::Avatar_Data_IsTeam);

                player.IsTeam = isTeam ? Bool3::True : Bool3::False;

                player.IsKnown = !isTeam;
            }

            uint32_t shadowBase = ReadPtr(entity + Offsets::ShadowState);

            if (shadowBase)
            {
                player.Pose = static_cast<XPose>(Mem.ReadS<int>(shadowBase + Offsets::XPose));
            }

            player.IsDead = ReadBool(entity + Offsets::Player_IsDead);

            player.IsBot = ReadBool(entity + Offsets::IsClientBot);

            player.IsFemale = ReadBool(entity + Offsets::Player_IsFemale);

            uint32_t dataPool = ReadPtr(entity + Offsets::Player_Data);

            if (dataPool)
            {
                uint32_t poolObj = ReadPtr(dataPool + 0x8);

                if (poolObj)
                {
                    uint32_t weaponPool = ReadPtr(poolObj + 0x20);

                    if (weaponPool)
                    {
                        player.WeaponID = Mem.ReadS<short>(weaponPool + 0x10);
                    }

                    uint32_t healthPool = ReadPtr(poolObj + 0x10);

                    if (healthPool)
                    {
                        player.Health = Mem.ReadS<short>(healthPool + 0x10);
                    }
                }
            }


            

            auto ReadBone = [&](uint32_t offset, Vector3& out)
                {
                    uint32_t bonePtr;

                    if (Mem.Read(entity + offset, bonePtr) && bonePtr)
                    {
                        TransformUtils::GetNodePosition(bonePtr, out);
                    }
                };

            ReadBone(Offsets::Bones::Head, player.Head);
            ReadBone(Offsets::Bones::Neck, player.Neck);
            ReadBone(Offsets::Bones::LeftShoulder, player.LeftShoulder);
            ReadBone(Offsets::Bones::RightShoulder, player.RightShoulder);
            ReadBone(Offsets::Bones::LeftElbow, player.LeftElbow);
            ReadBone(Offsets::Bones::RightElbow, player.RightElbow);
            ReadBone(Offsets::Bones::LeftWrist, player.LeftWrist);
            ReadBone(Offsets::Bones::RightWrist, player.RightWrist);
            ReadBone(Offsets::Bones::LeftHand, player.LeftHand);
            ReadBone(Offsets::Bones::RightHand, player.RightHand);
            ReadBone(Offsets::Bones::Hip, player.Hip);
            ReadBone(Offsets::Bones::Groin, player.Groin);
            ReadBone(Offsets::Bones::Root, player.Root);
            ReadBone(Offsets::Bones::RootBone, player.RootBone);
            ReadBone(Offsets::Bones::LeftAnkle, player.LeftAnkle);
            ReadBone(Offsets::Bones::RightAnkle, player.RightAnkle);
            ReadBone(Offsets::Bones::LeftFoot, player.LeftFoot);
            ReadBone(Offsets::Bones::RightFoot, player.RightFoot);


            Vector3 targetPos = Vector3::Zero();

            if (player.Head != Vector3::Zero())
            {
                targetPos = player.Head;
            }
            else if (player.Neck != Vector3::Zero())
            {
                targetPos = player.Neck;
            }
            else if (player.Root != Vector3::Zero())
            {
                targetPos = player.Root;
            }

            if (targetPos != Vector3::Zero() && mainPos != Vector3::Zero())
            {
                player.Distance = Vector3::Distance(mainPos, targetPos);
            }
            else
            {
                player.Distance = 0.0f;
            }

            uint32_t nameAddr;

            if (Mem.Read(entity + Offsets::Player_Name, nameAddr) && nameAddr)
            {
                std::string name = Mem.String(nameAddr + 0xC, 128, true);

                if (!name.empty())
                {
                    player.Name = name;
                }
            }

            player.ID = Mem.ReadS<uint64_t>(entity + Offsets::m_PlayerID);

            uint32_t profileInfo = ReadPtr(entity + Offsets::LevelUp);

            if (profileInfo)
            {
                player.Level = Mem.ReadS<int>(profileInfo + 0x14);
            }

            return true;
        }
        catch (...)
        {
            return false;
        }
    }


    void Data::Reset()
    {
        try
        {
            g_MouseAimTarget = 0;
            g_MouseAimActive = false;
            g_PostWorkLocalPlayer = 0;
            g_PostWorkAimAssistTarget = 0;

            if (!g_Globals.EspConfig.Entities.empty())
            {
                g_Globals.EspConfig.Entities.clear();
            }

            g_Globals.EspConfig.Matrix = false;
            g_Globals.EspConfig.ViewMatrix = Matrix4x4();

            // CAMERA RESET
            g_Globals.EspConfig.MainCamera = Vector3(0, 0, 0);

            // Heavy cache flushes only once when leaving a match; running them
            // every out-of-match frame stalled the render thread.
            const bool wasInMatch = g_Globals.EspConfig.InMatch;
            g_Globals.EspConfig.InMatch = false;
            g_Globals.EspConfig.CurrentMatch = 0;
            if (wasInMatch && !s_didMatchExitCleanup)
            {
                s_didMatchExitCleanup = true;
                Mem.ClearCache();
                Mem.ClearEngineCaches();
                Mem.FullFlush();
            }
        }
        catch (...)
        {
        }
    }
}


