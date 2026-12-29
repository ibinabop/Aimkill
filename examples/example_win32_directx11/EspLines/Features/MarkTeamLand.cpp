#include "MarkTeamLand.hpp"
#include <EspLines/Memory/Memory.hpp>
#include <EspLines/Math/Vector/Vector3.hpp>
#include <EspLines/Offsets.hpp>
#include <src/Globals.hpp>
#include <Windows.h>
#include <thread>
#include <atomic>

namespace {
    std::atomic<bool> isRunning{ false };
    std::thread worker;
    static bool lastKeyState = false;
    static uint32_t staticGameFacade = 0;
}

namespace MarkTeamLand {

    void Start() {
        if (isRunning) return;
        isRunning = true;

        worker = std::thread([]
            {
            while (isRunning)
            {
                try 
                {

                    if (!g_Globals.Exploits.MarkTeamLand)
                    {
                        std::this_thread::sleep_for(std::chrono::milliseconds(50));
                        continue;
                    }

                    if (!g_Globals.EspConfig.InMatch)
                    {
                        // GameFacade belongs to the match; hold a stale one and
                        // the next match dereferences freed objects.
                        staticGameFacade = 0;
                        std::this_thread::sleep_for(std::chrono::milliseconds(50));
                        continue;
                    }

                    {
                        auto ReadPtr = [](uint32_t addr) -> uint32_t
                            {
                                return Mem.ReadS<uint32_t>(addr);
                            };

                        uint32_t localPlayer = g_Globals.EspConfig.LocalPlayer;
                        if (localPlayer != 0)
                        {
                            // 1. Resolve Static Class (if needed)
                            if (staticGameFacade == 0)
                            {
                                uint32_t selectedBaseOffset = Offsets::InitBase;

                                // Read the GameFacade pointer using selected offset
                                uint32_t baseGameFacade = ReadPtr(Offsets::Il2Cpp + selectedBaseOffset);

                                if (baseGameFacade != 0)
                                {
                                    uint32_t gameFacade = ReadPtr(baseGameFacade);
                                    if (gameFacade != 0)
                                    {
                                        staticGameFacade = ReadPtr(gameFacade + Offsets::StaticClass);
                                    }
                                }
                            }

                            // 2. Traverse Hierarchy to get Marked Position on Map
                            if (staticGameFacade != 0)
                            {
                                uint32_t currentGame = 0;
                                if (Mem.ReadFast2<uint32_t>(staticGameFacade + 0x0, &currentGame) && currentGame != 0)
                                {
                                    uint32_t UIInGameScene = 0;
                                    if (Mem.ReadFast2<uint32_t>(currentGame + Offsets::UIInGameScene, &UIInGameScene) && UIInGameScene != 0)
                                    {
                                        uint32_t m_BigMapCtrl = 0;
                                        if (Mem.ReadFast2<uint32_t>(UIInGameScene + Offsets::m_BigMapCtrl, &m_BigMapCtrl) && m_BigMapCtrl != 0)
                                        {
                                            uint32_t m_MapContentCtrl = 0;
                                            if (Mem.ReadFast2<uint32_t>(m_BigMapCtrl + Offsets::m_MapContentCtrl, &m_MapContentCtrl) && m_MapContentCtrl != 0)
                                            {
                                                uint32_t m_LocalMapMarkController = 0;
                                                if (Mem.ReadFast2<uint32_t>(m_MapContentCtrl + Offsets::m_LocalMapMarkController, &m_LocalMapMarkController) && m_LocalMapMarkController != 0)
                                                {
                                                    Vector3 targetPos;
                                                    if (Mem.ReadFast2<Vector3>(m_LocalMapMarkController + Offsets::selectedPos, &targetPos))
                                                    {
                                                        // 3. Teleport local player to marked position
                                                        uint32_t localRoot = 0;
                                                        if (Mem.ReadFast2<uint32_t>(localPlayer + Offsets::Bones::Root, &localRoot) && localRoot != 0)
                                                        {
                                                            uint32_t t1 = 0, t2 = 0, localMatrix = 0;
                                                            if (Mem.ReadFast2<uint32_t>(localRoot + 0x8, &t1) && t1 != 0 &&
                                                                Mem.ReadFast2<uint32_t>(t1 + 0x8, &t2) && t2 != 0 &&
                                                                Mem.ReadFast2<uint32_t>(t2 + 0x20, &localMatrix) && localMatrix != 0)
                                                            {
                                                                if (g_Globals.EspConfig.InMatch) {
                                                                    float level = g_Globals.Exploits.MarkTeamLandYOffset;
                                                                    float actualYOffset = 20.0f + (level - 1.0f) * (80.0f / 14.0f);
                                                                    targetPos.Y += actualYOffset;
                                                                    Mem.Write<Vector3>(localMatrix + 0x60, targetPos);
                                                                }
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    std::this_thread::sleep_for(std::chrono::milliseconds(20));
                }
                catch (...) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                }
            }
            });

        // worker.detach(); // Removed to allow joining in Stop()
    }

    void Stop() {
        if (!isRunning) return;
        isRunning = false;
        staticGameFacade = 0;
        if (worker.joinable())
        {
            if (worker.get_id() == std::this_thread::get_id())
                worker.detach();
            else
                worker.join();
        }
    }

    // Join the worker before static destruction so process exit never hits
    // std::terminate on a joinable std::thread.
    struct WorkerReaper {
        ~WorkerReaper() { Stop(); }
    };
    static WorkerReaper g_workerReaper;

}
