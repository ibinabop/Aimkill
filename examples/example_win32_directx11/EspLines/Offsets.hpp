
#pragma once

class Offsets {
public:
    // ==================== FREE FIRE MAX (v7a) ====================
    static inline uintptr_t Il2Cpp = 0x0;
    static inline uintptr_t InitBase = 0xA278514;

    static inline uintptr_t GameFacade = 0x0A5BC344;
    static inline uintptr_t GameFacade2 = 0x0A5BC344;

    // ==================== CLASS OFFSETS ====================
    static inline uintptr_t StaticClass = 0x5C;

    // ==================== MATCH & GAME STATE ====================
    static inline uintptr_t CurrentMatch = 0x50;
    static inline uintptr_t CurrentMatchGame = 0x4;
    static inline uintptr_t MatchStatus = 0x8C;
    static inline uintptr_t LocalPlayer = 0x94;
    static inline uintptr_t DictionaryEntities = 0x6C;
    static inline uintptr_t GameTimer = 0x10;
    static inline uintptr_t GameVariables = 0xB0;
    static inline uintptr_t FixedDeltaTime = 0x24;

    // ==================== PLAYER BASE ====================
    static inline uintptr_t Player_IsDead = 0x50;
    static inline uintptr_t Player_Name = 0x35C;
    static inline uintptr_t Player_Data = 0x48;
    static inline uintptr_t IsClientBot = 0x364;
    static inline uintptr_t TeamModeID = 0x294;

    static inline uintptr_t ShadowState = 0x1DC0;
    static inline uintptr_t Player_ShadowBase = 0x1DC0;
    static inline uintptr_t XPose = 0x78;

    // ==================== AVATAR & VISIBILITY ====================
    static inline uintptr_t AvatarManager = 0x544;
    static inline uintptr_t Avatar = 0xA8;
    static inline uintptr_t Avatar_IsVisible = 0x99;
    static inline uintptr_t Avatar_Data = 0x14;
    static inline uintptr_t Avatar_Data_IsTeam = 0x59;

    // ==================== CAMERA SYSTEM ====================
    static inline uintptr_t MainCameraTransform = 0x2CC;
    static inline uintptr_t FollowCamera = 0x4D4;
    static inline uintptr_t Camera_IntPtr = 0x8;
    static inline uintptr_t LockedAimingCollider = 0x54;
    static inline uintptr_t Collider = 0x528;
    static inline uintptr_t AimbotVisible = Collider;
    static inline uintptr_t Camera = 0x18;
    static inline uintptr_t AimRotation = 0x480;
    static inline uintptr_t AuxAimRotation = 0x410;
    static inline uintptr_t ViewMatrix = 0xE0;
    static inline uintptr_t FollowCamera_m_RightOffset = 0x64;
    static inline uintptr_t FollowCamera_m_UpOffset = 0x68;
    static inline uintptr_t FollowCamera_m_VisionSpeed = 0x48;
    static inline uintptr_t CurrentObserver = 0xB4;
    static inline uintptr_t ObserverPlayer = 0x28;

    // ==================== AIM ROTATION SYSTEM ====================
    static inline uintptr_t m_LastAimRotation = 0x11F8;
    static inline uintptr_t m_CurrentAimRotation = 0x1208;
    static inline uintptr_t m_NextAimRotation = 0x1218;
    static inline uintptr_t m_AuxAimResetTime = 0x930;

    // ==================== AIMING INFO FROM WEAPON ====================
    static inline uintptr_t m_LastAimingInfoFromWeapon = 0x948;
    static inline uintptr_t m_LastAuxAimingInfoFromWeapon = 0x94C;
    static inline uintptr_t LastAimingInfoFromWeaponAdjusted = 0x950;
    static inline uintptr_t LastAimingTargetFromWeapon = 0x954;

    // ==================== AIM STATE FLAGS ====================
    static inline uintptr_t m_IsAuxAiming = 0x430;
    static inline uintptr_t m_WaitAfterAuxAiming = 0x435;
    static inline uintptr_t m_NeedLerpAuxAiming = 0x432;
    static inline uintptr_t m_InBlockViewTriggerSet = 0x438;

    // ==================== AIM ASSIST SYSTEM ====================
    static inline uintptr_t m_EAimAssit = 0x438;
    static inline uintptr_t EAimAssistMode = 0x438;
    static inline uintptr_t m_AimAssistOnSighting = 0x480;
    static inline uintptr_t m_AimAssistForIceWall = 0x468;
    static inline uintptr_t m_AimAssist = 0x438;
    static inline uintptr_t m_TargetHeuristic = 0xC;
    static inline uintptr_t m_Entity = 0xC;
    static inline uintptr_t AimLock = 0x3C8;

    // ==================== WEAPON SYSTEM ====================
    static inline uintptr_t Weapon = 0x474;
    static inline uintptr_t WeaponData = 0x58;
    static inline uintptr_t WeaponRecoil = 0xC;
    static inline uintptr_t WeaponOnHand = 0x54;
    static inline uintptr_t Weapon_IsSighting = 0x5CC;
    static inline uintptr_t Weapon_FireComponent = 0x58;
    static inline uintptr_t Weapon_ChangeWeaponTime = 0x44;
    static inline uintptr_t Weapon_ChangeWeaponAnimSpeed = 0x48;
    static inline uintptr_t Weapon_LastFireTickCount = 0x444;
    static inline uintptr_t Weapon_LastFiringTime = 0x43C;
    static inline uintptr_t Weapon_LastPullBoltTime = 0x440;
    static inline uintptr_t Weapon_NotReadyTimeFromPreWeapon = 0x44;
    static inline uintptr_t Weapon_LastStartFireReqTickCount = 0x448;
    static inline uintptr_t Weapon_LastSwapSuccessTime = 0x3E8;
    static inline uintptr_t WeaponFireComponent_FireInterval = 0x120;
    static inline uintptr_t Player_SecondaryWeapon = 0x3F8;
    static inline uintptr_t Player_WeaponFireComponent = 0x8FC;

    // ==================== NO GRAVITY FLY / MOVEMENT COMPONENT ====================
    // OB56 v7a Player layout (matches the rest of this table; OldDump OB55 V7A + 0x40).
    // The component itself is Player.GFLBFKKDAMK (OldDump.cs) / DLELIGPICPB (KcDump.cs):
    //   +0x08 owner Player* (32-bit), +0x14 Vector3, +0x20 Vector3 position,
    //   +0x2C float vertical speed.
    static inline uintptr_t MovementComponent = 0x1528;
    static inline uintptr_t MovementPosition = 0x20;
    static inline uintptr_t MovementVSpeed = 0x2C;
    static inline uintptr_t GroundHitResult = 0x1594;

    // ==================== PLAYER ATTRIBUTES & V7A ====================
    static inline uintptr_t LocalPlayerAttributes = 0x540;
    static inline uintptr_t PlayerAttributes = 0x540;
    static inline uintptr_t ReloadNoConsumeAmmoclip = 0xC0; // v7a
    static inline uintptr_t NoReload = 0xC1;
    static inline uintptr_t BuffAmmo = 0x104;               // v7a
    static inline uintptr_t InfiniteIceWall = 0x78;         // v7a
    static inline uintptr_t UnlimitedAmmo = 0xE0;
    static inline uintptr_t RapidfirePtr = 0x1C8;
    static inline uintptr_t FireInterval = RapidfirePtr;
    static inline uintptr_t FireIntervalScaleTwo = RapidfirePtr;
    static inline uintptr_t FallingSpeedUpScale = 0x1D4;
    static inline uintptr_t RunSpeedUpScale = 0x1D8;
    static inline uintptr_t WalkDownSpeedScale = 0x1DC;

    static inline uintptr_t Player_IsFemale = 0x7D8;
    static inline uintptr_t m_PlayerID = 0x268;
    static inline uintptr_t m_IsLocalPlayer = 0x94;
    static inline uintptr_t LevelUp = 0x18CC;

    static inline uintptr_t PlayerID = 0x268;
    static inline uintptr_t Player_Profile = 0x18CC;
    static inline uintptr_t Player_LevelPtr = 0x18CC;
    static inline uintptr_t Profile_Level = 0x14;
    static inline uintptr_t Profile_Rank = 0x58;
    static inline uintptr_t Profile_RankPoint = 0x5C;

    // ==================== COLLIDERS & AIM HACKS ====================
    static inline uintptr_t ColliderHead = 0x528;
    static inline uintptr_t ColliderWrite = 0x54;
    static inline uintptr_t Vida = 0x10;

    static inline uintptr_t isFiring = 0x5CC;
    static inline uintptr_t sAim1 = 0x5CC;
    static inline uintptr_t sAim2 = 0x9CC;
    static inline uintptr_t sAim3 = 0x38;
    static inline uintptr_t sAim4 = 0x2C;
    static inline uintptr_t LPEIEILIKGC = 0x540;

    static inline uintptr_t LocalPlayerIsFiring = sAim1;
    static inline uintptr_t LastAimingInfoFromWeapon = sAim2;
    static inline uintptr_t WeaponInfo = sAim2;
    static inline uintptr_t GunTipPosition = sAim3;
    static inline uintptr_t BulletHit = sAim4;

    static inline uintptr_t isBotOffs = 0x1B0;
    static inline uintptr_t HeadCollider = 0x528;
    static inline uintptr_t ReplaceCollider = LockedAimingCollider;
    static inline uintptr_t SilentFiring = 0x6C0;
    static inline uintptr_t SilentHit = 0x7D0;
    static inline uintptr_t Silents = sAim3;
    static inline uintptr_t Silentr = sAim4;

    // ==================== GAMEVARDEF (FF MAX v7a) ====================
    static inline uintptr_t GameVarDefTypeInfo = 0xA66541C;
    static inline uintptr_t EnableAccelerationOnFalling = 0x291B;
    static inline uintptr_t EnableLowFallingSwapWeapon = 0x2C65;
    static inline uintptr_t GameVarRotSensMin = 0xFD4;
    static inline uintptr_t GameVarRotSensMax = 0xFD8;
    static inline uintptr_t GameVarAimRotSensMin = 0xFDC;
    static inline uintptr_t GameVarAimRotSensMax = 0xFE0;

    // ==================== MISC / MAP / UI ====================
    static inline uintptr_t telepneu = 0x0;
    static inline uintptr_t GhostMode = 0x38;
    static inline uintptr_t m_LookAtComponent = 0x218;

    static inline uintptr_t UIInGameScene = 0x8;
    static inline uintptr_t m_BigMapCtrl = 0x25C;
    static inline uintptr_t m_MapContentCtrl = 0x60;
    static inline uintptr_t m_LocalMapMarkController = 0x9C;
    static inline uintptr_t selectedPos = 0x64;

    static inline uintptr_t StaticFields = 0x5C;
    static inline uintptr_t CurrentGame = 0x0;

    // ==================== UNSET / LEGACY OFFSETS (guarded against 0x0) ====================
    static inline uintptr_t m_fpsCap = 0x0;
    static inline uintptr_t m_energySaving = 0x0;
    static inline uintptr_t m_bloodType = 0x0;
    static inline uintptr_t m_BloodConfigType = 0x0;
    static inline uintptr_t InfinitySkylerOffsets = 0x0;

    static inline uintptr_t UserId = 0x0;
    static inline uintptr_t RoomId = 0x0;
    static inline uintptr_t ServiceRoomId = 0x0;
    static inline uintptr_t RoomType = 0x0;
    static inline uintptr_t RoomRole = 0x0;
    static inline uintptr_t GameMode = 0x0;
    static inline uintptr_t MatchMode = 0x0;
    static inline uintptr_t GroupMode = 0x0;
    static inline uintptr_t MapId = 0x0;
    static inline uintptr_t Difficult = 0x0;
    static inline uintptr_t RegionId = 0x0;
    static inline uintptr_t EsportsId = 0x0;
    static inline uintptr_t Reconnect = 0x0;
    static inline uintptr_t Observer = 0x0;
    static inline uintptr_t FriendObserver = 0x0;
    static inline uintptr_t IsPCClient = 0x0;
    static inline uintptr_t UseRegionalVar = 0x0;
    static inline uintptr_t OfflineMode = 0x0;
    static inline uintptr_t MUDPMode = 0x0;
    static inline uintptr_t CSVError = 0x0;
    static inline uintptr_t SaveLog = 0x0;
    static inline uintptr_t ReplayLoading = 0x0;
    static inline uintptr_t CabinBR = 0x0;
    static inline uintptr_t TestMode = 0x0;
    static inline uintptr_t ReconnectLobby = 0x0;
    static inline uintptr_t ReconnectNoToken = 0x0;
    static inline uintptr_t LobbyReconnect = 0x0;
    static inline uintptr_t LobbyRoomReconnect = 0x0;
    static inline uintptr_t ClearReconnect = 0x0;
    static inline uintptr_t GameServerPort = 0x0;
    static inline uintptr_t ProxyPort = 0x0;
    static inline uintptr_t ProxyServerPort = 0x0;
    static inline uintptr_t ReturnLobbyReason = 0x0;
    static inline uintptr_t RegionName = 0x0;
    static inline uintptr_t NotifyRegionName = 0x0;
    static inline uintptr_t LastRegionName = 0x0;
    static inline uintptr_t GameServer = 0x0;
    static inline uintptr_t ProxyServer = 0x0;
    static inline uintptr_t DebugNickname = 0x0;
    static inline uintptr_t GameServerToken = 0x0;
    static inline uintptr_t GameServerSecret = 0x0;
    static inline uintptr_t GameServerUDPSecret = 0x0;
    static inline uintptr_t ProxySecret = 0x0;
    static inline uintptr_t ProxyUDPSecret = 0x0;

    class Bones {
    public:
        // ===== HEAD / NECK =====
        static inline uintptr_t Head = 0x4DC;
        static inline uintptr_t Neck = 0x4E4;
        static inline uintptr_t RightEye = 0x4E8;

        // ===== SHOULDERS / ARMS =====
        static inline uintptr_t RightShoulder = 0x514;
        static inline uintptr_t LeftShoulder = 0x510;
        static inline uintptr_t RightElbow = 0x520;
        static inline uintptr_t LeftElbow = 0x524;
        static inline uintptr_t RightWrist = 0x518;
        static inline uintptr_t LeftWrist = 0x51C;
        static inline uintptr_t RightHand = 0x4D8;
        static inline uintptr_t LeftHand = 0x508;

        // ===== BODY =====
        static inline uintptr_t Hip = 0x4E0;
        static inline uintptr_t Groin = 0x4EC;

        // ===== LEGS =====
        static inline uintptr_t RightAnkle = 0x4FC;
        static inline uintptr_t LeftAnkle = 0x4F8;
        static inline uintptr_t RightFoot = 0x504;
        static inline uintptr_t LeftFoot = 0x500;

        // ===== ROOT =====
        static inline uintptr_t Root = 0x4F0;
        static inline uintptr_t RootBone = 0x4F4;

        static inline uintptr_t HeadCollider = 0x528;
        static inline uintptr_t m_SpineBone = 0x600;
        static inline uintptr_t m_ShoulderBone = 0x604;
        static inline uintptr_t m_RightLegBone = 0x608;
        static inline uintptr_t m_HeadBone = 0x60C;
        static inline uintptr_t m_HipsBone = 0x67C;
        static inline uintptr_t m_BoneLeftWeapon = 0x614;
    };
};
