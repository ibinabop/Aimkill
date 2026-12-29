#pragma once
#include <cstdint>
#include <thread>
#include <chrono>
#include <cmath>
#include <EspLines/Math/Vector/Vector3.hpp>
#include <EspLines/Math/Vector/Vector2.hpp>
#include <EspLines/Player.h>
#include <src/Globals.hpp>
#include <EspLines/Memory/Memory.hpp>

namespace AimSniper::SniperMode
{
    // Sniper AI Cache Structure
    struct SniperCache {
        Vector3 lastHeadPos = { 0, 0, 0 };
        Vector3 lastVelocity = { 0, 0, 0 };
        float lastTime = 0;
        float remnantX = 0, remnantY = 0;
        float velocityX = 0, velocityY = 0;
        uintptr_t currentTarget = 0;
        int missedFrames = 0;
        DWORD lastAutoShot = 0;
    };

    // Thread management variables
    extern bool sniperAimbotRunning;
    extern std::thread sniperAimbotThread;
    extern SniperCache g_SniperCache;

    // Main functions
    void StartSniperAimbot();
    void StopSniperAimbot();
    void RunSniperAimbot();

    // Helper functions
    bool IsUsingSniper();
    bool IsScoped();
    Vector3 PredictTargetPosition(Player* target, float distance, bool enablePrediction, SniperCache& cache);
    Vector3 CalculateBulletDrop(const Vector3& targetPos, float distance);
    void SmoothAimToTarget(const Vector2& targetPos, const Vector2& screenCenter,
        float distance, float smoothness, SniperCache& cache);
    Player* FindBestSniperTarget();
    void ResetSniperCache(SniperCache& cache);
}