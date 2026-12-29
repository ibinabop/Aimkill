#pragma once

#include <cstdint>
#include <string>

namespace FWork
{
    enum MatchType
    {
        MATCH_UNKNOWN,
        MATCH_BR,
        MATCH_CS,
        MATCH_CS_RANK,
        MATCH_LW,
        MATCH_TRAINING
    };

    enum RuntimeFlags : uint32_t
    {
        FLAG_NONE = 0,
        FLAG_IN_MATCH = 1 << 0,
        FLAG_LOADING = 1 << 1,
        FLAG_RECONNECT = 1 << 2,
        FLAG_OBSERVER = 1 << 3,
        FLAG_CUSTOM_ROOM = 1 << 4,
        FLAG_ESPORT = 1 << 5
    };

    struct RuntimeAnalyzer
    {
        uint32_t Flags = FLAG_NONE;

        uint64_t UID = 0;

        uint64_t MatchID = 0;
        uint64_t ServiceMatchID = 0;
        uint64_t EsportsID = 0;

        uint32_t GameMode = 0;
        uint32_t MatchMode = 0;
        uint32_t GroupMode = 0;
        uint32_t RoomRole = 0;
        uint32_t RoomType = 0;
        uint32_t Difficult = 0;
        uint32_t MapID = 0;

        uint32_t CurrentGame = 0;
        uint32_t CurrentMatchGame = 0;

        uint8_t RegionID = 0;

        bool Reconnect = false;
        bool ReconnectLobby = false;
        bool ReconnectWithoutToken = false;
        bool LobbyReconnect = false;
        bool LobbyRoomReconnect = false;
        bool ClearReconnectInfo = false;

        bool Observer = false;
        bool FriendObserver = false;

        bool IsPCClient = false;
        bool UseRegionalVar = false;
        bool OfflineMode = false;

        bool IsMUDP = false;
        bool CSVError = false;
        bool SaveContentLog = false;
        bool ReplayLoading = false;

        bool IsCabinBR = false;
        bool TestMode = false;

        int GameServerPort;
        int ProxyPort;
        int ProxyServerPort;

        int ReturnLobbyReason = 0;

        std::string RegionName;
        std::string Port;
        std::string NotifyRegionName;
        std::string LastRegionName;

        std::string GameServer;
        std::string ProxyServer;

        std::string DebugNickname;

        std::string GameServerToken;
        std::string GameServerSecret;
        std::string GameServerUDPSecret;

        std::string ProxySecret;
        std::string ProxyUDPSecret;

        std::string ModeName;
        std::string MatchStateName;
        std::string PhaseName;

        std::string RoomTypeName;
        std::string GroupModeName;
        std::string MatchModeName;

        std::string MapName;
        std::string ServerName;

        std::string QueueState;
        std::string ConnectionState;

        std::string UIDText;
        std::string MatchIDText;

        std::string StatusText;
        std::string ObserverState;

        std::string ReplayState;
        std::string ReconnectState;

        std::string LoadingState;
        std::string SpectatorState;

        std::string DeviceType;
        std::string PlatformName;

        std::string TimeText;
        std::string SessionText;

        std::string BloodTypeText;
        std::string BloodConfigText;

        std::string UILoadingText;
        std::string UIReloadingText;

        std::string RegionalVarState;
        std::string OfflineState;

        std::string MUDPState;
        std::string CSVState;

        std::string SaveLogState;
        std::string ReplayLoadingState;

        std::string CabinState;
        std::string TestModeState;

        std::string DifficultyName;
        std::string LobbyReasonText;

        std::string ObserverType;
        std::string ReconnectType;

        std::string ServerAddressText;
        std::string ProxyAddressText;

        std::string RegionDisplay;
        std::string MatchDisplay;

        std::string MatchTimeText;
        std::string FullStateText;

        std::int64_t MatchStartTime = 0;
    };

    inline RuntimeAnalyzer Analyzer{};

    inline bool HasFlag(uint32_t flag)
    {
        return (Analyzer.Flags & flag);
    }

    inline void AddFlag(uint32_t flag)
    {
        Analyzer.Flags |= flag;
    }

    inline void RemoveFlag(uint32_t flag)
    {
        Analyzer.Flags &= ~flag;
    }

    inline void ClearFlags()
    {
        Analyzer.Flags = FLAG_NONE;
    }

    inline MatchType GetMatchType(uint32_t gameMode)
    {
        switch (gameMode)
        {
        case 1:
            return MATCH_BR;

        case 15:
            return MATCH_CS;

        case 25:
            return MATCH_CS_RANK;

        case 43:
            return MATCH_LW;

        case 23:
            return MATCH_TRAINING;

        default:
            return MATCH_UNKNOWN;
        }
    }

    inline const char* MatchTypeName(MatchType type)
    {
        switch (type)
        {
        case MATCH_BR:
            return "Battle Royale";

        case MATCH_CS:
            return "Clash Squad";

        case MATCH_CS_RANK:
			return "Clash Squad Ranked";

        case MATCH_LW:
            return "Lone Wolf";

        case MATCH_TRAINING:
            return "Training";

        default:
            return "Unknown";
        }
    }

    inline const char* ModeNameFromId(uint32_t gameMode)
    {
        switch (gameMode)
        {
        case 1:
            return "Battle Royale";

        case 15:
            return "Clash Squad";

		case 25:
			return "Clash Squad Ranked";

        case 43:
            return "Lone Wolf";

        case 23:
            return "Training Ground";

        default:
            return "Unknown Match";
        }
    }

    class JoinMatchRequestProbe
    {
    public:
        static void Update();

        static const char* ModeName(
            std::uint32_t gameMode);
    };
}