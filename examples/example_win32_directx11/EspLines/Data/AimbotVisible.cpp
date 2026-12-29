#include "AimbotVisible.hpp"
#include <cfloat>
#include <mutex>

namespace Exploit {
namespace AimVis {

static bool s_running = false;
static uint32_t s_patchedAddr = 0;
static uint32_t s_origValue = 0;
static uint32_t s_patchedEntity = 0;
static bool s_patched = false;

static bool IsFiring(uint32_t lp)
{
    return Mem.ReadS<bool>(lp + Offsets::isFiring);
}

static void RestorePatch()
{
    if (!s_patched) return;
    if (s_patchedAddr)
        Mem.Write<uint32_t>(s_patchedAddr, s_origValue);
    s_patched = false;
    s_patchedAddr = 0;
    s_patchedEntity = 0;
    s_origValue = 0;
}

static uint32_t PickTarget()
{
    const uint32_t local = g_Globals.EspConfig.LocalPlayer;
    const int W = g_Globals.EspConfig.Width, H = g_Globals.EspConfig.Height;
    const float fovPx = g_Globals.Exploits.AimVisFov * 8.0f;
    const float fovSq = fovPx * fovPx;
    const float cx = W * 0.5f, cy = H * 0.5f;

    uint32_t best = 0;
    float bestSq = FLT_MAX;

    std::lock_guard<std::mutex> lock(g_Globals.EspConfig.EntitiesMutex);
    for (const auto& kv : g_Globals.EspConfig.Entities)
    {
        const Player& e = kv.second;
        if (e.Address == 0 || e.Address == local) continue;
        if (e.IsDead || !e.IsKnown || !e.IsVisible || e.IsTeam == Bool3::True) continue;

        const Vector3 check = e.Head != Vector3::Zero() ? e.Head : e.Root;
        if (check == Vector3::Zero()) continue;
        const ImVec2 s = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, check, W, H);
        if (s.x < 1.f || s.y < 1.f) continue;
        const float dx = s.x - cx, dy = s.y - cy;
        const float dSq = dx * dx + dy * dy;
        if (fovPx > 0.0f && dSq > fovSq) continue;
        if (dSq < bestSq) { bestSq = dSq; best = static_cast<uint32_t>(e.Address); }
    }
    return best;
}

static bool LockCollider(uint32_t entity)
{
    const uint32_t headCol = Mem.ReadS<uint32_t>(entity + Offsets::HeadCollider);
    if (!headCol) return false;

    const uint32_t patchAddr = entity + static_cast<uint32_t>(Offsets::LockedAimingCollider);

    if (s_patched && s_patchedEntity != entity)
        RestorePatch();

    if (!s_patched)
    {
        s_origValue = Mem.ReadS<uint32_t>(patchAddr);
        s_patchedAddr = patchAddr;
        s_patchedEntity = entity;
    }

    Mem.Write<uint32_t>(patchAddr, headCol);
    s_patched = true;
    return true;
}

void Start() { s_running = true; }

void Stop()
{
    s_running = false;
    RestorePatch();
}

bool Running() { return s_running; }

void Tick()
{
    const uint32_t lp = static_cast<uint32_t>(g_Globals.EspConfig.LocalPlayer);
    if (!s_running || !lp || !g_Globals.EspConfig.InMatch)
    {
        RestorePatch();
        return;
    }

    if (!IsFiring(lp))
    {
        RestorePatch();
        return;
    }

    const uint32_t target = PickTarget();
    if (!target)
    {
        RestorePatch();
        return;
    }

    LockCollider(target);
}

}
}
