#include "JoinMatchRequestProbe.hpp"

#include <src/Globals.hpp>
#include <EspLines/Memory/Memory.hpp>
#include <EspLines/Offsets.hpp>

#include <chrono>
#include <cstdint>
#include <ctime>
#include <codecvt>
#include <unordered_set>
#include <iostream>

namespace FWork
{
    namespace
    {
        using GamePointer = std::uint32_t;

        constexpr auto kUpdateInterval =
            std::chrono::milliseconds(250);

        std::chrono::steady_clock::time_point g_lastUpdate{};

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

            int GameServerPort = 0;
            int ProxyPort = 0;
            int ProxyServerPort = 0;

            int ReturnLobbyReason = 0;

            std::string RegionName;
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

            std::int64_t MatchStartTime = 0;
        };

        inline RuntimeAnalyzer Analyzer{};

        struct GameFacadeRead
        {
            bool fieldsReadable = false;

            GamePointer selectedStaticFields = 0;

            GamePointer currentGame = 0;
            GamePointer currentMatchGame = 0;

            std::uint64_t userId = 0;

            std::uint64_t roomId = 0;
            std::uint64_t serviceRoomId = 0;
            std::uint64_t esportsId = 0;

            std::uint32_t roomType = 0;
            std::uint32_t roomRole = 0;

            std::uint32_t gameMode = 0;
            std::uint32_t matchMode = 0;
            std::uint32_t groupMode = 0;

            std::uint32_t difficult = 0;
            std::uint32_t mapId = 0;

            std::uint8_t regionId = 0;

            bool reconnect = false;
            bool reconnectLobby = false;
            bool reconnectWithoutToken = false;
            bool lobbyReconnect = false;
            bool lobbyRoomReconnect = false;
            bool clearReconnectInfo = false;

            bool observer = false;
            bool friendObserver = false;

            bool isPCClient = false;
            bool useRegionalVar = false;
            bool offlineMode = false;

            bool isMUDP = false;
            bool csvError = false;
            bool saveContentLog = false;
            bool replayLoading = false;

            bool isCabinBR = false;
            bool testMode = false;

            int gameServerPort = 0;
            int proxyPort = 0;
            int proxyServerPort = 0;

            int returnLobbyReason = 0;

            std::string regionName;
            std::string notifyRegionName;
            std::string lastRegionName;

            std::string gameServer;
            std::string proxyServer;

            std::string debugNickname;

            std::string gameServerToken;
            std::string gameServerSecret;
            std::string gameServerUDPSecret;

            std::string proxySecret;
            std::string proxyUDPSecret;
        };

        template <typename T>
        bool ReadField(std::uintptr_t objectAddress,
            std::uintptr_t offset,
            T& value)
        {
            if (offset == 0)
                return false;
            return Mem.Read<T>(
                objectAddress + offset,
                value);
        }

        bool HasFlag(uint32_t flag)
        {
            return (Analyzer.Flags & flag);
        }

        void AddFlag(uint32_t flag)
        {
            Analyzer.Flags |= flag;
        }

        void ClearFlags()
        {
            Analyzer.Flags = FLAG_NONE;
        }

        const char* GetModeName(uint32_t gameMode)
        {
            switch (gameMode)
            {
            case 1:  return "Battle Royale";
            case 15: return "Clash Squad";
            case 23: return "Training Ground";
            case 43: return "Lone Wolf";

            default:
            {
                static char buffer[64];
                sprintf_s(buffer, "Unknown (%u)", gameMode);

                static std::unordered_set<uint32_t> logged;

                if (!logged.count(gameMode))
                {
                    logged.insert(gameMode);

                    std::cout << "[MODE] New GameMode Found -> "
                        << gameMode << std::endl;
                }

                return buffer;
            }
            }
        }

        void ResetState()
        {
            auto& state = g_Globals.JoinMatch;

            state.HasData = false;
            state.IsInMatch = false;
            state.IsReconnect = false;

            Analyzer.Flags = FLAG_NONE;
        }
        GameFacadeRead ReadGameFacade()
        {
            GameFacadeRead result{};


            const std::uintptr_t typeInfoSlot = Offsets::Il2Cpp + Offsets::InitBase;

            GamePointer slotValue = 0;

            if (!Mem.Read<GamePointer>(typeInfoSlot, slotValue) || slotValue <= MemoryUtils::MIN_VALID_ADDRESS)
            {
                return result;
            }

            GamePointer directStaticFields = 0;

            bool directReadable = Mem.Read<GamePointer>(slotValue + Offsets::StaticFields, directStaticFields);

            GamePointer classPointer = 0;
            GamePointer indirectStaticFields = 0;

            bool classReadable = Mem.Read<GamePointer>(slotValue, classPointer);

            bool indirectReadable = classReadable &&
                classPointer > MemoryUtils::MIN_VALID_ADDRESS &&
                Mem.Read<GamePointer>(classPointer + Offsets::StaticFields, indirectStaticFields);

            if (indirectReadable && indirectStaticFields > MemoryUtils::MIN_VALID_ADDRESS)
            {
                result.selectedStaticFields = indirectStaticFields;
            }
            else if (directReadable && directStaticFields > MemoryUtils::MIN_VALID_ADDRESS)
            {
                result.selectedStaticFields = directStaticFields;
            }
            else
            {
                return result;
            }

            bool ok = true;

            ok &= ReadField(result.selectedStaticFields, Offsets::CurrentGame, result.currentGame);
            ok &= ReadField(result.selectedStaticFields, Offsets::CurrentMatchGame, result.currentMatchGame);
            ok &= ReadField(result.selectedStaticFields, Offsets::UserId, result.userId);
            ok &= ReadField(result.selectedStaticFields, Offsets::RoomId, result.roomId);
            ok &= ReadField(result.selectedStaticFields, Offsets::ServiceRoomId, result.serviceRoomId);
            ok &= ReadField(result.selectedStaticFields, Offsets::RoomType, result.roomType);
            ok &= ReadField(result.selectedStaticFields, Offsets::RoomRole, result.roomRole);
            ok &= ReadField(result.selectedStaticFields, Offsets::GameMode, result.gameMode);
            ok &= ReadField(result.selectedStaticFields, Offsets::MatchMode, result.matchMode);
            ok &= ReadField(result.selectedStaticFields, Offsets::GroupMode, result.groupMode);
            ok &= ReadField(result.selectedStaticFields, Offsets::MapId, result.mapId);
            ok &= ReadField(result.selectedStaticFields, Offsets::Difficult, result.difficult);
            ok &= ReadField(result.selectedStaticFields, Offsets::RegionId, result.regionId);
            ok &= ReadField(result.selectedStaticFields, Offsets::EsportsId, result.esportsId);
            ok &= ReadField(result.selectedStaticFields, Offsets::Reconnect, result.reconnect);
            ok &= ReadField(result.selectedStaticFields, Offsets::Observer, result.observer);
            ok &= ReadField(result.selectedStaticFields, Offsets::FriendObserver, result.friendObserver);
            ok &= ReadField(result.selectedStaticFields, Offsets::IsPCClient, result.isPCClient);
            ok &= ReadField(result.selectedStaticFields, Offsets::UseRegionalVar, result.useRegionalVar);
            ok &= ReadField(result.selectedStaticFields, Offsets::OfflineMode, result.offlineMode);
            ok &= ReadField(result.selectedStaticFields, Offsets::MUDPMode, result.isMUDP);
            ok &= ReadField(result.selectedStaticFields, Offsets::CSVError, result.csvError);
            ok &= ReadField(result.selectedStaticFields, Offsets::SaveLog, result.saveContentLog);
            ok &= ReadField(result.selectedStaticFields, Offsets::ReplayLoading, result.replayLoading);
            ok &= ReadField(result.selectedStaticFields, Offsets::CabinBR, result.isCabinBR);
            ok &= ReadField(result.selectedStaticFields, Offsets::TestMode, result.testMode);
            ok &= ReadField(result.selectedStaticFields, Offsets::ReconnectLobby, result.reconnectLobby);
            ok &= ReadField(result.selectedStaticFields, Offsets::ReconnectNoToken, result.reconnectWithoutToken);
            ok &= ReadField(result.selectedStaticFields, Offsets::LobbyReconnect, result.lobbyReconnect);
            ok &= ReadField(result.selectedStaticFields, Offsets::LobbyRoomReconnect, result.lobbyRoomReconnect);
            ok &= ReadField(result.selectedStaticFields, Offsets::ClearReconnect, result.clearReconnectInfo);
            ok &= ReadField(result.selectedStaticFields, Offsets::GameServerPort, result.gameServerPort);
            ok &= ReadField(result.selectedStaticFields, Offsets::ProxyPort, result.proxyPort);
            ok &= ReadField(result.selectedStaticFields, Offsets::ProxyServerPort, result.proxyServerPort);
            ok &= ReadField(result.selectedStaticFields, Offsets::ReturnLobbyReason, result.returnLobbyReason);

            auto ReadMonoString = [](uint32_t stringPtr) -> std::string
                {
                    if (stringPtr <= MemoryUtils::MIN_VALID_ADDRESS)
                        return "";

                    const int len = Mem.ReadS<int>(stringPtr + 0x8);

                    if (len <= 0 || len > 128)
                        return "";

                    // IL2CPP MonoString: 16-bit chars at +0x0C, stride 2, even on
                    // 32-bit targets. Read as uint16_t and encode UTF-8 manually
                    // so malformed UTF-16 never throws std::range_error.
                    wchar_t buffer[128]{};
                    for (int i = 0; i < len; i++)
                    {
                        uint16_t ch = Mem.ReadS<uint16_t>(stringPtr + 0xC + (static_cast<uint32_t>(i) * 2));
                        if (ch == 0)
                            break;
                        buffer[i] = static_cast<wchar_t>(ch);
                    }

                    int needed = WideCharToMultiByte(CP_UTF8, 0, buffer, -1, nullptr, 0, nullptr, nullptr);
                    if (needed <= 1)
                        return "";
                    std::string out(static_cast<size_t>(needed - 1), '\0');
                    WideCharToMultiByte(CP_UTF8, 0, buffer, -1, out.data(), needed - 1, nullptr, nullptr);
                    return out;
                };

            uint32_t regionNamePtr = 0;
            uint32_t notifyRegionNamePtr = 0;
            uint32_t lastRegionNamePtr = 0;
            uint32_t gameServerPtr = 0;
            uint32_t proxyServerPtr = 0;
            uint32_t debugNicknamePtr = 0;
            uint32_t gameServerTokenPtr = 0;
            uint32_t gameServerSecretPtr = 0;
            uint32_t gameServerUDPSecretPtr = 0;
            uint32_t proxySecretPtr = 0;
            uint32_t proxyUDPSecretPtr = 0;

            ReadField(result.selectedStaticFields, Offsets::RegionName, regionNamePtr);
            ReadField(result.selectedStaticFields, Offsets::NotifyRegionName, notifyRegionNamePtr);
            ReadField(result.selectedStaticFields, Offsets::LastRegionName, lastRegionNamePtr);
            ReadField(result.selectedStaticFields, Offsets::GameServer, gameServerPtr);
            ReadField(result.selectedStaticFields, Offsets::ProxyServer, proxyServerPtr);
            ReadField(result.selectedStaticFields, Offsets::DebugNickname, debugNicknamePtr);
            ReadField(result.selectedStaticFields, Offsets::GameServerToken, gameServerTokenPtr);
            ReadField(result.selectedStaticFields, Offsets::GameServerSecret, gameServerSecretPtr);
            ReadField(result.selectedStaticFields, Offsets::GameServerUDPSecret, gameServerUDPSecretPtr);
            ReadField(result.selectedStaticFields, Offsets::ProxySecret, proxySecretPtr);
            ReadField(result.selectedStaticFields, Offsets::ProxyUDPSecret, proxyUDPSecretPtr);

            result.regionName = ReadMonoString(regionNamePtr);
            result.notifyRegionName = ReadMonoString(notifyRegionNamePtr);
            result.lastRegionName = ReadMonoString(lastRegionNamePtr);
            result.gameServer = ReadMonoString(gameServerPtr);
            result.proxyServer = ReadMonoString(proxyServerPtr);
            result.debugNickname = ReadMonoString(debugNicknamePtr);
            result.gameServerToken = ReadMonoString(gameServerTokenPtr);
            result.gameServerSecret = ReadMonoString(gameServerSecretPtr);
            result.gameServerUDPSecret = ReadMonoString(gameServerUDPSecretPtr);
            result.proxySecret = ReadMonoString(proxySecretPtr);
            result.proxyUDPSecret = ReadMonoString(proxyUDPSecretPtr);

            result.fieldsReadable = ok;

            return result;
        }
        void UpdateAnalyzer(const GameFacadeRead& facade)
        {
            const bool wasInMatch =
                FWork::HasFlag(
                    FWork::FLAG_IN_MATCH);

            FWork::ClearFlags();

            FWork::Analyzer.UID =
                facade.userId;

            FWork::Analyzer.MatchID =
                facade.roomId;

            FWork::Analyzer.ServiceMatchID =
                facade.serviceRoomId;

            FWork::Analyzer.EsportsID =
                facade.esportsId;

            FWork::Analyzer.GameMode =
                facade.gameMode;

            FWork::Analyzer.MatchMode =
                facade.matchMode;

            FWork::Analyzer.GroupMode =
                facade.groupMode;

            FWork::Analyzer.RoomRole =
                facade.roomRole;

            FWork::Analyzer.RoomType =
                facade.roomType;

            FWork::Analyzer.MapID =
                facade.mapId;

            FWork::Analyzer.Difficult =
                facade.difficult;

            FWork::Analyzer.RegionID =
                facade.regionId;

            FWork::Analyzer.CurrentGame =
                facade.currentGame;

            FWork::Analyzer.CurrentMatchGame =
                facade.currentMatchGame;

            FWork::Analyzer.Reconnect =
                facade.reconnect;

            FWork::Analyzer.Observer =
                facade.observer;

            FWork::Analyzer.FriendObserver =
                facade.friendObserver;

            FWork::Analyzer.RegionName =
                facade.regionName;

            FWork::Analyzer.GameServer =
                facade.gameServer;

            FWork::Analyzer.ModeName =
                GetModeName(
                    facade.gameMode);

            FWork::Analyzer.NotifyRegionName =
                facade.notifyRegionName;

            FWork::Analyzer.LastRegionName =
                facade.lastRegionName;

            FWork::Analyzer.ProxyServer =
                facade.proxyServer;

            FWork::Analyzer.DebugNickname =
                facade.debugNickname;

            FWork::Analyzer.GameServerToken =
                facade.gameServerToken;

            FWork::Analyzer.GameServerSecret =
                facade.gameServerSecret;

            FWork::Analyzer.GameServerUDPSecret =
                facade.gameServerUDPSecret;

            FWork::Analyzer.ProxySecret =
                facade.proxySecret;

            FWork::Analyzer.ProxyUDPSecret =
                facade.proxyUDPSecret;

            const bool inMatch =
                facade.currentMatchGame >
                MemoryUtils::MIN_VALID_ADDRESS &&
                facade.currentGame >
                MemoryUtils::MIN_VALID_ADDRESS;

            const bool loading =
                facade.currentGame >
                MemoryUtils::MIN_VALID_ADDRESS &&
                facade.currentMatchGame <=
                MemoryUtils::MIN_VALID_ADDRESS;

            if (inMatch)
            {
                FWork::AddFlag(
                    FWork::FLAG_IN_MATCH);
            }

            if (loading)
            {
                FWork::AddFlag(
                    FWork::FLAG_LOADING);
            }

            if (facade.reconnect)
            {
                FWork::AddFlag(
                    FWork::FLAG_RECONNECT);
            }

            if (facade.observer ||
                facade.friendObserver)
            {
                FWork::AddFlag(
                    FWork::FLAG_OBSERVER);
            }

            if (facade.roomType == 2)
            {
                FWork::AddFlag(
                    FWork::FLAG_CUSTOM_ROOM);
            }

            if (facade.esportsId != 0)
            {
                FWork::AddFlag(
                    FWork::FLAG_ESPORT);
            }

            if (inMatch)
            {
                if (!wasInMatch)
                {
                    FWork::Analyzer.MatchStartTime =
                        static_cast<std::int64_t>(
                            std::time(nullptr));
                }
            }
            else
            {
                FWork::Analyzer.MatchStartTime = 0;
            }
        }

        void Publish(const GameFacadeRead& facade)
        {
            auto& state = g_Globals.JoinMatch;

            const bool wasInMatch =
                state.IsInMatch;

            const bool isInMatch =
                facade.currentMatchGame > MemoryUtils::MIN_VALID_ADDRESS &&
                facade.currentGame > MemoryUtils::MIN_VALID_ADDRESS;

            state.HasData = true;

            state.IsInMatch = isInMatch;

            if (facade.userId != 0)
                state.UserId = facade.userId;

            state.RoomId = facade.roomId;
            state.ServiceRoomId = facade.serviceRoomId;

            state.RoomType = facade.roomType;
            state.GameMode = facade.gameMode;
            state.MapId = facade.mapId;

            state.CurrentGame = facade.currentGame;
            state.CurrentMatchGame = facade.currentMatchGame;

            state.IsReconnect = facade.reconnect;

            if (isInMatch)
            {
                if (!wasInMatch)
                {
                    state.MatchStartTimestamp =
                        static_cast<std::int64_t>(
                            std::time(nullptr));
                }
            }
            else
            {
                state.MatchStartTimestamp = 0;
            }
        }
    }

    void JoinMatchRequestProbe::Update()
    {
        const auto now =
            std::chrono::steady_clock::now();

        if (now - g_lastUpdate <
            kUpdateInterval)
        {
            return;
        }

        g_lastUpdate = now;

        try
        {
            if (!MemoryUtils::IsReady() ||
                Offsets::Il2Cpp == 0)
            {
                ResetState();
                return;
            }

            const GameFacadeRead facade =
                ReadGameFacade();

            if (!facade.fieldsReadable)
            {
                return;
            }

            Publish(facade);

            UpdateAnalyzer(facade);
        }
        catch (...)
        {
            return;
        }

        if (FWork::HasFlag(
            FWork::FLAG_RECONNECT))
        {

        }

        if (FWork::HasFlag(
            FWork::FLAG_OBSERVER))
        {

        }

        switch (FWork::Analyzer.GameMode)
        {
        case 1:
        {
            g_Globals.AimBot.Fov = 60.f;
            break;
        }

        case 15:
        {
            g_Globals.AimBot.Fov = 180.f;
            break;
        }

        case 43:
        {
            g_Globals.AimBot.Fov = 220.f;
            break;
        }
        }
    }

    const char* JoinMatchRequestProbe::ModeName(
        std::uint32_t gameMode)
    {
        return GetModeName(gameMode);
    }
}