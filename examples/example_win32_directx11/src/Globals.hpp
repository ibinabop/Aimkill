#pragma once
#include <Windows.h>
#include <EspLines/Player.h>
#include <EspLines/Math/Matrix4v4.hpp>
#include <unordered_map>
#include <mutex>
#include <cstdint>
#include <chrono>
#include <EspLines\Math\Vector\Vector2.hpp>

namespace Config {
    static float CornerHeight = 20.0f;

    enum class HitBox {
        Head,
        Neck,
        Chest
    };

    enum class Priority {
        High,
        Normal,
        Low
    };
}


struct ItemData {
    uint32_t Address = 0;
    uint32_t ItemID = 0;
    Vector3 Position = Vector3::Zero();
    float Distance = 0.0f;
};

class Globals {
public:

    struct AimBot
    {
        int ExternalWriteDelay = 10; // default (ms)
        bool AimbotEnable = false;
        bool ExternalEnabled = false;
        bool ExternalAlwaysOn = false;
        bool ExternalUseAimAssist = false; // 🔥 new (aimassist mode toggle)
        int ExternalWriteDelayMs = 0; // 0 → 3000 ms

        int ExternalKey = 0;
        int ExternalBind = VK_LBUTTON;
        int ExternalBone = 1;
        int ExternalDelayMin = 5;
        int ExternalDelayMax = 20;
        int ExternalDistance = 150;

        float ExternalFov = 120.f;


        bool ExternalIgnoreKnocked = true;
        bool IgnoreTrainingBots = true;
        bool DragAimEnabled = false;        // Toggle drag aim on/off
        float MAX_DRAG = 1000.0f;                 // Maximum drag distance in pixels
		float dragSmooth = 0.85f;                // 0.1 to 1.0 (how smooth the drag is)
        float DragSensitivity = 0.5f;       // 0.1 to 2.0 (how much drag affects aim)
        float DragThreshold = 5.0f;         // 1-20 pixels (minimum drag to activate)
        bool DragInvertX = false;           // Invert horizontal drag
        bool DragInvertY = false;           // Invert vertical drag
        Vector2 DragOffset = { 0, 0 };
        bool IsDragActive = false;
        int DragMode = 0;
        // Visual feedback
        bool ShowDragIndicator = true;

        float DragIndicatorColor[4] = { 0.7f,0.7f,0.7f,1.f };




        bool LegitEnabled = false;
        bool LegitAlwaysOn = false;

        float LegitFov = 120.f;
        int LegitDistance = 150;

        bool LegitIgnoreKnocked = true;

        bool RevertOnKnock = true;
        bool RevertOnDeath = true;

        int LegitBone = 0;

        int LegitDelayMin = 5;
        int LegitDelayMax = 20;

        int LegitKey = 0;
        int LegitBind = VK_LBUTTON;

        int RageKey = 0;

        bool Enabled;
        bool AimLockActive = false;
        bool AimLock;
        bool AimLock2x;
        bool AimLock2xActive = false;
        bool FastFireActive = false;
        bool AimRage;
        bool NoRecoil;
        int NoRecoilKey = 0;
        bool FastReload;
        bool FastFire;
        bool AimbotFFMAX;
        bool IgnoreKnocked;
        bool IgnoreBots;
        int DistanceAim = 50;
        int ScopeAim = 130;
        int Fov = 50.0f;
        float Fillcolor[4] = { 0.f, 0.f, 0.f, 0.2f };
        int AimbotBind = VK_LBUTTON;
        bool MouseAim;
        int MouseAimBind = 0;
        int UpdateInterval = 100;
        int ShotDelay = 100;
        int Smooth = 0;

        float Smoothing = 0.5f;
        Config::HitBox HitBox = Config::HitBox::Head;


        //Aimbot Rage
        bool RageEnabled = false;
        bool AimXEnabled = false;
        int AimXKey = 0;
        bool UseAimAssist = false; // 🔥 new (aimassist mode toggle)
        bool RageAlwaysOn = false;
        int RageBind = VK_LBUTTON;
        int RageFov = 80;
        int RageDistance = 130;
        int RageSmooth = 0;
        bool RageAimAssistMode = false;  // false = pure rage, true = with aim assist





        enum class MouseDragMode
        {
            HipToNeck = 0,
            HipToHead = 1,
            NeckToHead = 2
        };

        MouseDragMode MouseDragType = MouseDragMode::HipToNeck;

        int MouseDragKey = 0;
        bool MouseEnabled = false;
        bool MouseAlwaysOn = false;


        bool EnableHeadLimit = false;
        float HeadStopThreshold = 50.0f;

        // Mouse aimbot settings
        float MouseFov = 100.0f;
        int MouseDistance = 150;
        float MouseSmooth = 100.0f;
        float DownwardBoost = 0.0f;
        bool SmartAdjustment = true;

        // Optimizer settings
        int OptimizerLevel = 5;
        int OptimizerCustomPixels = 2;
        bool OptimizerUseCustom = false;

        int MouseAimbotBind = 0;

        float MouseYSpeed = 0.0f; // 🔥 new (vertical drag control)

        bool IgnoreTeam = true;

        bool SniperWrite = false; // toggle like ScopeWrite
        bool ScopeWrite = false;

        bool LegitScopeWrite = true;

        bool Collider = false;

        int HexKey = 0;

        bool AimLock2 = false;



        bool SniperAIEnabled = false;
        bool SniperAIAlwaysOn = false;
        int SniperAIBind = VK_LBUTTON;
        float SniperAIFov = 60.0f;
        float SniperAIDistance = 130.0f;
        float SniperAISmooth = 0.0f;
        bool SniperAIPrediction = false;
        bool SniperAIAutoFire = false;
        bool SniperAIOnlyScoped = true;
        bool SniperAIBulletDrop = false;
        bool SniperAIShowFOV = false;
    }
    AimBot;


    struct Silent
    {
        bool Enabled = false;
        bool SafeSilent = false;
        bool IgnoreKnocked = false;
        bool IgnoreBots = false;

        int HeadRate = 0;
        int ChestRate = 2;

        float Fillcolor[4] = { 0.f,0.f,0.f,0.2f };

        int SilentBind = 0;
        int MaxDistance = 50;
        int UpdateInterval = 10;
        int DistanceAim = 50;
        int Fov = 50;
        bool AimHead = true;
        int TargetMode = 0; // 0: Closest to Crosshair, 1: Nearest Enemy (360)

        Config::HitBox HitBox = Config::HitBox::Head;

    } Silent;


    struct Exploits
    {
        bool UpPlayer = false;
        float Delay = 1.0f;
        float Distance = 1.0f;

        bool SpeedHack = false;
        int UpPlayerBind = 0;

        bool Ghost = false;
        int GhostBind = 0;

        bool DownPlayer = false;
        bool TeleportCar = false;
        int DownPlayerBind = 0;

        bool TpWall = false;
        int TpWallBind = 0;

        bool TeleKill = false;
        bool GodMode = false;
        int TeleKillBind = 0;

        bool WallHack = false;
        bool HighJump = false;

        bool CameraHack = false;
        bool CameraHack1 = false;
        bool CameraHack2 = false;
        bool CameraHack3 = false;

        bool UnderCam = false;

        bool SpeedHack1 = false;
        bool SpeedHack2 = false;

        bool InfiniteAmmo = false;
        bool FastMedkit = false;

        bool TpWay = false;
        bool FastSwitch = false;

        bool Magnetic = false;
        int MagneticBind = 0;

        bool DamageBoost = false;
        bool FlyHack = false;
        bool Parachute = false;

        // No Gravity Fly (WASD move, Space up, Ctrl down)
        bool NoGravityFly = false;
        int NoGravityFlyBind = 0;
        float NoGravityFlySpeed = 9.0f;
        float NoGravityFlyUpSpeed = 6.0f;
        float NoGravityFlyMaxHeight = 500.0f;

        int UnderCamBind = 0;
        int WallHackBind = 0;
        int TeleportCarBind = 0;

        bool DownLocalPlayer = false;
        bool Telepneu = false;
        int DownLocalPlayerBind = 0;

        bool GhostActive = false;
        bool SpeedHackActive = false;
        bool InfiniteAmmoActive = false;
        bool FastMedkitActive = false;
        bool CameraHackActive = false;
        bool UnderCamActive = false;
        bool HighJumpActive = false;
        bool ParachuteActive = false;
        bool FlyHackActive = false;
        bool FastSwitchActive = false;

        bool EnemyPullEnabled = false;
        int EnemyPullBind = 0;
        int EnemyPullBind2 = 0;

        int EnemyPullStrength = 1;
        int EnemyPullMaxDistance = 150;
        int EnemyPullTickMs = 0;

        float PullHeightOffset = 0.40f;

        bool EnemyPullHeadEnabled = false;
        int EnemyPullHeadTickMs = 0;
        int EnemyPullHeadDistance = 150;

        float PullHeadStrengthX = 0.0f;
        float PullHeadStrengthY = 0.0f;

        int PullHeadFOV = 200;
        int PullHeadMaxDistance = 100;

        bool PullHeadIgnoreBots = true;
        bool PullHeadIgnoreKnocked = true;

        int ToggleChestModeBind = 0;
        int EnemyPullHeadBind = 0;

        Config::HitBox HitBox = Config::HitBox::Head;

        bool ChestModeHips = true;

        int PullHeadEnemymaxDistance = 200;
        int pullIntervalMs = 4;
        int screenPullRange = 140;

        float minDistanceToSkip = 0.0f;

        bool EnemyPullHeadV2Enabled = false;
        int EnemyPullHeadV2TickMs = 6;
        int EnemyPullHeadV2Distance = 200;

        float PullHeadV2StrengthX = 0.0f;
        float PullHeadV2StrengthY = 0.0f;

        int PullHeadV2FOV = 200;
        int PullHeadMaxDistanceV2 = 150;

        bool PullHeadIgnoreBotsV2 = false;
        bool PullHeadIgnoreKnockedV2 = false;

        float PullHeightOffsetV2 = 0.40f;
        int screenPullRangeV2 = 140;

        enum class PullBone : int {
            Head = 0,
            Hip = 1
        };

        PullBone g_PullBoneTarget = PullBone::Head;

        int PullBoneBind = 0;


        bool ForceAimEnable = false;
        bool ForceAimIgnoreKnocked = true;
        bool ForceAimignoreBots = true;
        bool ForceAimTurboPulse = true;
        int ForceAimPullRange = 120;
        int ForceAimMaxDistance = 150;


        int TickMs = 6;

        int g_PullBoneTarget1 = 0; // 0 = head, 1 = hip

        float InfinitSkillValue = 1.0f;
        bool InfinitSkill = false;
        int InfinitSkillKey = 0;
        bool InfinitySkyler = false;
        int InfinitySkylerKey = 0;
        bool InfinityIceWall = false;


        bool SpeedHackEnabled = false;
        int SpeedHackEnabledKey = 0;
        bool SpeedTimerEnable = false;
        uint64_t lastValidSpeedTimer = 0;

        uint64_t SpeedHackAddress = 0;   // SpeedHackk

        bool RedDamage = false;

        bool MarkTeamLand = false;
        int MarkTeamLandYOffset = 0;
        int MarkTeamLandBind = 0;

        bool AimVisEnabled = false;
        float AimVisFov = 15.0f;

        bool TpMark = false;

    } Exploits;


    struct Visuals
    {
        bool ESPAimAssist = false;
        bool StreamerESP = false;

        int FemaleDetectionDistance = 20;

        float IconOffsetX = 85.0f;
        float IconOffsetY = 0.7f;
        float IconScale = 0.92f;

        float IconOutline = 1.11f;
        float IconOutlineAlpha = 1.0f;

        bool Enable = true;
        bool Enemy = true;
        bool Observe = false;
        bool Watermark = false;
        bool FPS = false;

        int DistanceEsp = 130;

        bool Glows = false;
        bool RGB = false;
        bool RainbowLines = false;

        bool Lines = true;
        int EspLines = 1;

        float LinesColor[4] = { 1.f,1.f,1.f,1.f };
        float KnockedColor[4] = { 0.184f,0.424f,0.6f,1.0f };

        bool GlowLines = false;
        float GlowRadius = 0.10f;
        float GlowFeather = 0.10f;
        float LineThickness = 0.50f;

        bool Box = true;
        int players_box = 2;

        float BoxColor[4] = { 1.f,1.f,1.f,1.f };

        bool FilledBox = false;
        float Filledboxcolor[4] = { 0.f,0.f,0.f,0.4f };

        bool FillColorBox = false;
        float FillColor[4] = { 1.f,1.f,1.f,0.2f };

        bool ESPHealthTEXT = false;

        bool HealthBar = true;
        int players_healthbar = 2;
        int players_name_pos = 3;
        int players_distance_pos = 4;
        int players_weapon_pos = 4;

        float texthColor[4] = { 1.f,1.f,1.f,1.f };

        bool ShieldBar = false;
        int players_shieldbar = 0;

        bool ESPWeapon = false;
        bool ESPWeaponIcon = false;

        float ESPWeaponColor[4] = { 1.f,1.f,1.f,1.f };

        bool esparmas = false;
        float GunColor[4] = { 1.f,1.f,1.f,1.f };

        bool showIcons = false;

        bool Skeleton = false;

        float SkeletonColor[4] = { 1.f,1.f,1.f,1.f };

        float SkeletonThickness = 0.5f;

        bool Alvo = false;

        float AlvoColor[4] = { 1.f,1.f,1.f,1.f };

        bool AimPointESP = false;

        bool Name = true;
        float NameColor[4] = { 1.f,1.f,1.f,1.f };

        bool Distance = true;
        float DistColor[4] = { 0.7f,0.7f,0.7f,1.f };

        bool ESPGranada = false;

        float ESPGranadaColor[4] = { 0.184f,0.424f,0.6f,1.0f };

        bool Wukong = false;
        bool moco = false;
        bool Prevision = false;
        bool SnakeText = false;

        bool RadarHack = false;
        bool Radar = false;
        bool minimap = false;

        float RadarPosX = 100.0f;
        float RadarPosY = 100.0f;

        bool ShowArrow = false;
        float ArrowOffsetY = 7.0f;

        bool ShowTopLineAndArrow = false;

        bool ShowAvatar = false;
        bool Level = false;
        bool ID = false;
        bool Pose = false;

        bool HeadDot = false;

        float HeadDotSize = 1.11f;
        float HeadDotColor[4] = { 1.f,0.f,0.f,1.f };

        bool g_UpActive = false;
        float g_OriginalY = 0.0f;
        float g_LiftedY = 0.0f;

        Player* g_ActiveEnemy = nullptr;

        float TextSize = 12.0f;
        float LogoScale = 1.0f;
        float Thickness = 1.0f;

        float WatermarkColor[4] = { 0.184f,0.424f,0.6f,1.0f };
        float EnemyColor[4] = { 0.184f,0.424f,0.6f,1.0f };

        bool Debug = false;

        float x = 0;
        float y = 0;

        float LeftKneeOffset = -0.25f;
        float RightKneeOffset = -0.35f;

        float HipHeightOffset = 0.7f;
        float HipWidthOffset = 0.33f;
        float HipWidthScale = 0.19f;

        float LeftHipHeightOffset = 0.82f;
        float RightHipHeightOffset = 0.98f;

        float LeftKneeHeightOffset = 0.5f;
        float RightKneeHeightOffset = 0.5f;

        float KneeWidthScale = 0.5f;

        float LeftKneeWidthOffset = 0.1f;
        float RightKneeWidthOffset = 0.1f;

        float LeftKneeFlexionOffset = 0.1f;
        float RightKneeFlexionOffset = 0.1f;

        bool ShowNearEnemyCount = false;

        bool ESPBotIgnore = false;

        bool ESPIgnoreTeam = true;

    } Visuals;


    struct Misc
    {
		bool Observe = false;
        bool ShowAimbotFov = false;
        bool ShowAimbotFov2 = false;
        bool ShowAimbotFov3 = false;
        bool ShowAimbotFov4 = false;
        bool ShowAimbotFov5 = false;

        float AimbotFovColor[4] = { 0.184f,0.424f,0.6f,1.0f };
        float AimbotFovColor2[4] = { 1.f,0.f,0.f,1.f };

        bool ScopeXit = false;
        int ScopeXitKey = 0;
        bool RemoveFireDelay = false;
        int RemoveFireDelayKey = 0;
        bool FastFire = false;
        int FastFireKey = 0;
        bool FastReload = false;
        int FastReloadKey = 0;
        bool FPS120 = false;
    } Misc;


    struct General
    {
        char Username[255] = "";
        char Password[255] = "";
        char Key[255] = "";
        char License[255] = "";

        bool ShutDown = false;
        bool Capture = false;

        int CaptureKeyBind = 0;

        Config::Priority Priority = Config::Priority::Normal;

        int Delay = 0;
        int MenuKey = VK_INSERT;

    } General;


    struct Esp
    {
        int selectedIndex = 0;

        uint32_t g_PostWorkLocalPlayer = 0;

        uint32_t g_PostWorkAimAssistTarget = 0;
        bool g_AimAssistActive = false;
        uint32_t g_AimAssistType = 0;
        uint32_t g_LocalPlayer = 0;

        std::unordered_map<uint64_t, Player> Entities;

        std::unordered_map<uint32_t, ItemData> Items;
        Matrix4x4 ViewMatrix{};

        Vector3 MainCamera{};

        Player Local;

        uint64_t LocalPlayer = 0;

        uint64_t previousCount = 0;

        bool Matrix = false;

        int Width = 0;
        int Height = 0;

        Vector3 playerpos{};

        float maxDistance = 200;

        int pullIntervalMs = 2;

        float screenPullRange = 10000;

        float maxPullDistance = 200;

        bool EnemyTimerEnabled = true;
        bool EnemyTimerActive = false;
        bool EnemyTimerEnded = false;

        int EnemyTimerDuration = 180;

        uint64_t PreviousMatchID = 0;

        std::chrono::steady_clock::time_point EnemyTimerStart;
        std::chrono::steady_clock::time_point EnemyTimerEndedAt;

        bool InMatch = false;
        uint32_t CurrentMatch = 0;

        std::mutex EntitiesMutex;
        std::mutex ItemsMutex;

    } EspConfig;

    struct JoinMatchState
    {
        bool HasData = false;
        bool IsInMatch = false;
        bool IsReconnect = false;

        uint64_t UserId = 0;
        uint64_t RoomId = 0;
        uint64_t ServiceRoomId = 0;

        uint32_t RoomType = 0;
        uint32_t GameMode = 0;
        uint32_t MapId = 0;
        uint32_t CurrentGame = 0;
        uint32_t CurrentMatchGame = 0;

        int64_t MatchStartTimestamp = 0;

    } JoinMatch;

};

inline Globals g_Globals;