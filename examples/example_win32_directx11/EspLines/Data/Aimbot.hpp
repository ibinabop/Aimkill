#pragma once
#include <cstdint>
#include <EspLines/Math/Vector/Vector3.hpp>
#include <EspLines/Player.h>
#include <src/Globals.hpp>
#include <EspLines/Memory/Memory.hpp>

namespace AimRage {
    class AimbotMode {
    public:
        struct PersistentEntityCache
        {
            uintptr_t hipAddr;
            uint32_t originalHip;
            Vector3 lastPosition;
            std::chrono::high_resolution_clock::time_point lastUpdate;
        };
        /*struct AimCache
        {

            uintptr_t hipAddr;
            uint32_t originalHip;
            bool modified;

            std::chrono::high_resolution_clock::time_point lastWriteTime;
        };*/

        //static std::unordered_map<uintptr_t, AimCache> entityCache;

        static void LegitAimbot();
        static void RageAimbot();
        static void ExternalAimbot();
        static void StartAimbot();
        static void StopAimbot();

        static void MouseAimbot();
    private:
        static bool EntityData(uint32_t entity, Player& player, Vector3& mainPos);
        static Vector3 GetHitBoxPosition(const Player& entity);
        static Player* FindClosestEnemy();
    };
}
