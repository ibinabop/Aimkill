
#include <algorithm>
#include <EspLines/Math/Vector/Vector2.hpp>
#include <EspLines/Math/Quaternion.hpp>
#include <src/Globals.hpp>
#include "SniperAI.hpp"
#include <EspLines/Offsets.hpp>
#include <EspLines/Math/WordToScreen.hpp>
#include <EspLines/Memory/Memory.hpp>

namespace AimSniper::SniperMode
{
    // Thread management variables
    bool sniperAimbotRunning = false;
    std::thread sniperAimbotThread;
    SniperCache g_SniperCache;

    void StartSniperAimbot()
    {
        if (sniperAimbotRunning) return;
        sniperAimbotRunning = true;

        sniperAimbotThread = std::thread([]()
            {
                while (sniperAimbotRunning)
                {
                    if (g_Globals.AimBot.SniperAIEnabled)
                    {
                        RunSniperAimbot();
                        std::this_thread::sleep_for(std::chrono::milliseconds(1));
                    }
                    else
                    {
                        std::this_thread::sleep_for(std::chrono::milliseconds(8));
                    }
                }
            });

        sniperAimbotThread.detach();
    }

    void StopSniperAimbot()
    {
        sniperAimbotRunning = false;
        if (sniperAimbotThread.joinable())
        {
            sniperAimbotThread.join();
        }
    }

    bool IsUsingSniper()
    {
        auto& Esp = g_Globals.EspConfig;

        uint32_t dataPool = Mem.ReadS<uint32_t>(Esp.LocalPlayer + Offsets::Player_Data);
        if (!dataPool) return false;

        uint32_t poolObj = Mem.ReadS<uint32_t>(dataPool + 0x8);
        if (!poolObj) return false;

        uint32_t pool = Mem.ReadS<uint32_t>(poolObj + 0x20);
        if (!pool) return false;

        short weaponId = Mem.ReadS<short>(pool + 0x10);

        return (weaponId == 4 || weaponId == 65 || weaponId == 21 ||
            weaponId == 64 || weaponId == 128 || weaponId == 129 ||
            weaponId == 45 || weaponId == 75 || weaponId == 197);
    }

    bool IsScoped()
    {
        auto& Esp = g_Globals.EspConfig;

        uint64_t weapon = Mem.ReadS<uint64_t>(Esp.LocalPlayer + Offsets::Weapon);
        if (weapon == 0) return false;

        return Mem.ReadS<bool>(weapon + Offsets::Weapon_IsSighting);
    }

    // ========== NEW: Helper functions from the better implementation ==========
    inline bool IsFinite(float v) {
        return std::isfinite(v);
    }

    inline bool IsFiniteVec3(const Vector3& v) {
        return IsFinite(v.X) && IsFinite(v.Y) && IsFinite(v.Z);
    }

    inline Vector3 NormalizeVec3(const Vector3& v) {
        const float m2 = (v.X * v.X) + (v.Y * v.Y) + (v.Z * v.Z);
        if (!IsFinite(m2) || m2 <= 0.0000001f) {
            return Vector3::Zero();
        }
        const float inv = 1.0f / std::sqrt(m2);
        return Vector3(v.X * inv, v.Y * inv, v.Z * inv);
    }

    inline Quaternion NormalizeQuat(const Quaternion& q) {
        const float n = (q.X * q.X) + (q.Y * q.Y) + (q.Z * q.Z) + (q.W * q.W);
        if (!IsFinite(n) || n <= 0.0000001f) {
            return Quaternion::Identity();
        }
        const float inv = 1.0f / std::sqrt(n);
        return Quaternion(q.X * inv, q.Y * inv, q.Z * inv, q.W * inv);
    }

    bool ComputeAimQuaternion(const Vector3& from, const Vector3& to, Quaternion& out)
    {
        if (!IsFiniteVec3(from) || !IsFiniteVec3(to)) {
            return false;
        }

        const Vector3 forward = NormalizeVec3(to - from);
        if (forward == Vector3::Zero()) {
            return false;
        }

        Vector3 up(0.0f, 1.0f, 0.0f);
        Vector3 right = NormalizeVec3(Vector3::Cross(up, forward));
        if (right == Vector3::Zero()) {
            right = Vector3(1.0f, 0.0f, 0.0f);
        }
        up = Vector3::Cross(forward, right);

        Quaternion q;
        const float trace = right.X + up.Y + forward.Z;
        if (trace > 0.0f) {
            q.W = std::sqrt(trace + 1.0f) * 0.5f;
            const float s = 0.25f / q.W;
            q.X = (up.Z - forward.Y) * s;
            q.Y = (forward.X - right.Z) * s;
            q.Z = (right.Y - up.X) * s;
        }
        else if (right.X > up.Y && right.X > forward.Z) {
            q.X = std::sqrt(1.0f + right.X - up.Y - forward.Z) * 0.5f;
            const float s = 0.25f / q.X;
            q.W = (up.Z - forward.Y) * s;
            q.Y = (right.Y + up.X) * s;
            q.Z = (forward.X + right.Z) * s;
        }
        else if (up.Y > forward.Z) {
            q.Y = std::sqrt(1.0f + up.Y - right.X - forward.Z) * 0.5f;
            const float s = 0.25f / q.Y;
            q.W = (forward.X - right.Z) * s;
            q.X = (right.Y + up.X) * s;
            q.Z = (up.Z + forward.Y) * s;
        }
        else {
            q.Z = std::sqrt(1.0f + forward.Z - right.X - up.Y) * 0.5f;
            const float s = 0.25f / q.Z;
            q.W = (right.Y - up.X) * s;
            q.X = (forward.X + right.Z) * s;
            q.Y = (up.Z + forward.Y) * s;
        }

        out = NormalizeQuat(q);
        return IsFinite(out.X) && IsFinite(out.Y) && IsFinite(out.Z) && IsFinite(out.W);
    }

    Vector3 GetBestAimPoint(Player* target)
    {
        // Prefer chest for snipers (larger hitbox, easier hit)
        if (IsFiniteVec3(target->Neck) && IsFiniteVec3(target->Hip) &&
            (target->Neck != Vector3::Zero()) && (target->Hip != Vector3::Zero())) {
            return Vector3(
                (target->Neck.X + target->Hip.X) * 0.5f,
                (target->Neck.Y + target->Hip.Y) * 0.5f,
                (target->Neck.Z + target->Hip.Z) * 0.5f
            );
        }

        // Fallback to head
        return target->Head;
    }

    Vector3 PredictTargetPosition(Player* target, float distance, bool enablePrediction, SniperCache& cache)
    {
        if (!enablePrediction)
            return GetBestAimPoint(target);

        Vector3 predictedPos = GetBestAimPoint(target);
        float currentTime = GetTickCount() / 1000.0f;

        if (cache.lastHeadPos.X != 0 || cache.lastHeadPos.Z != 0)
        {
            float deltaTime = currentTime - cache.lastTime;
            if (deltaTime > 0 && deltaTime < 0.1f)
            {
                Vector3 currentVelocity;
                currentVelocity.X = (target->Head.X - cache.lastHeadPos.X) / deltaTime;
                currentVelocity.Y = (target->Head.Y - cache.lastHeadPos.Y) / deltaTime;
                currentVelocity.Z = (target->Head.Z - cache.lastHeadPos.Z) / deltaTime;

                cache.lastVelocity.X = (cache.lastVelocity.X * 0.7f) + (currentVelocity.X * 0.3f);
                cache.lastVelocity.Y = (cache.lastVelocity.Y * 0.7f) + (currentVelocity.Y * 0.3f);
                cache.lastVelocity.Z = (cache.lastVelocity.Z * 0.7f) + (currentVelocity.Z * 0.3f);

                float bulletSpeed = 800.0f;
                float travelTime = distance / bulletSpeed;

                if (abs(cache.lastVelocity.X) > 0.5f || abs(cache.lastVelocity.Z) > 0.5f)
                {
                    predictedPos.X += cache.lastVelocity.X * travelTime;
                    predictedPos.Z += cache.lastVelocity.Z * travelTime;

                    if (abs(cache.lastVelocity.Y) > 2.0f)
                        predictedPos.Y += cache.lastVelocity.Y * travelTime * 0.3f;
                }
            }
        }

        cache.lastHeadPos = target->Head;
        cache.lastTime = currentTime;

        return predictedPos;
    }

    Vector3 CalculateBulletDrop(const Vector3& targetPos, float distance)
    {
        Vector3 adjustedPos = targetPos;
        float bulletSpeed = 800.0f;
        float gravity = 9.8f;

        float travelTime = distance / bulletSpeed;
        float dropAmount = 0.5f * gravity * (travelTime * travelTime);

        if (dropAmount > 5.0f)
            dropAmount = 5.0f;

        adjustedPos.Y -= dropAmount;
        return adjustedPos;
    }

    Player* FindBestSniperTarget()
    {
        auto& AimBot = g_Globals.AimBot;
        auto& Esp = g_Globals.EspConfig;

        Player* bestTarget = nullptr;
        float bestScore = -FLT_MAX;
        Vector2 screenCenter(Esp.Width / 2.0f, Esp.Height / 2.0f);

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
            if (distance > AimBot.SniperAIDistance)
                continue;

            ImVec2 head2D = W2S::WorldToScreenImVec2(Esp.ViewMatrix, entity->Head,
                Esp.Width, Esp.Height);

            if (head2D.x < 1 || head2D.y < 1 ||
                head2D.x > Esp.Width || head2D.y > Esp.Height)
                continue;

            float dx = head2D.x - screenCenter.X;
            float dy = head2D.y - screenCenter.Y;
            float distToCenter = std::sqrt(dx * dx + dy * dy);

            if (distToCenter > AimBot.SniperAIFov)
                continue;

            float score = (1000.0f / (distToCenter + 1.0f)) + (100.0f / (distance + 1.0f));

            if (score > bestScore)
            {
                bestScore = score;
                bestTarget = entity;
            }
        }

        return bestTarget;
    }

    void ResetSniperCache(SniperCache& cache)
    {
        cache = SniperCache();
        cache.lastTime = GetTickCount() / 1000.0f;
    }

    void RunSniperAimbot()
    {
        auto& AimBot = g_Globals.AimBot;
        auto& Esp = g_Globals.EspConfig;

        if (!AimBot.SniperAIEnabled)
            return;

        bool shouldRun = AimBot.SniperAIAlwaysOn ||
            (AimBot.SniperAIBind && (GetAsyncKeyState(AimBot.SniperAIBind) & 0x8000));

        if (!shouldRun)
            return;

        if (Esp.Width <= 0 || Esp.Height <= 0 || !Esp.Matrix || !Esp.LocalPlayer)
            return;

        if (!IsUsingSniper())
            return;

        if (AimBot.SniperAIOnlyScoped && !IsScoped())
            return;

        // Use real fire input check like the better implementation
        bool isFiring = false;
        Mem.ReadFast2(Esp.LocalPlayer + Offsets::isFiring, &isFiring);

        if (!isFiring || !(GetAsyncKeyState(AimBot.SniperAIBind) & 0x8000))
            return;

        Player* target = FindBestSniperTarget();
        if (!target)
            return;

        float distance = Vector3::Distance(Esp.MainCamera, target->Head);
        if (distance > AimBot.SniperAIDistance)
            return;

        Vector3 aimPoint = PredictTargetPosition(target, distance, AimBot.SniperAIPrediction, g_SniperCache);

        // ========== KEY CHANGE: Use Quaternion AIM Rotation instead of mouse_event ==========
        Quaternion desiredRotation;
        if (ComputeAimQuaternion(Esp.MainCamera, aimPoint, desiredRotation))
        {
            Mem.Write<Quaternion>(Esp.LocalPlayer + Offsets::AimRotation, desiredRotation);
            Mem.Write<Quaternion>(Esp.LocalPlayer + Offsets::m_CurrentAimRotation, desiredRotation);
            Mem.Write<Quaternion>(Esp.LocalPlayer + Offsets::m_NextAimRotation, desiredRotation);
            Mem.Write<Quaternion>(Esp.LocalPlayer + Offsets::m_LastAimRotation, desiredRotation);
        }
    }
}