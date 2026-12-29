#include "NoGravityFly.hpp"
#include <EspLines/Math/Matrix4v4.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

// No Gravity Fly - movement-component implementation (same mechanism as the
// SILENT AIM reference: camera-relative WASD on the movement component's
// position, Space/Ctrl drive its vertical speed, hover when idle, no gravity).
//
// Offsets are derived from the FF MAX dumps:
//
//   [1] OB56 v7a (project layout, Offsets.hpp): OldDump OB55 V7A Player
//       layout shifted by +0x40 (MainCameraTransform 0x28C->0x2CC,
//       FollowCamera 0x494->0x4D4, PlayerAttributes 0x500->0x540,
//       AvatarManager 0x504->0x544, movement component 0x14E8->0x1528,
//       m_GroundHitResult 0x1554->0x1594).
//   [2] OB55 v7a (OldDump.cs, 1.130.1 armeabi-v7a):
//       Player.GFLBFKKDAMK* GBJCJJNPPEC @0x14E8, m_GroundHitResult @0x1554.
//   [3] OB56 arm64 (KcDump.cs, 2.136.1 arm64-v8a):
//       Player.DLELIGPICPB* MIFFPBABMFI @0x2198, m_GroundHitResult @0x2214.
//
// Inside the component (same field order in both dumps, only pointer width
// differs: 0x14->0x28, 0x20->0x34, 0x2C->0x40):
//   +0x14/+0x28 Vector3, +0x20/+0x34 Vector3 position, +0x2C/+0x40 float vSpeed.
//
// If none of the dump layouts validates on the live build, the component is
// located by scanning Player for the component's owner back-pointer
// (+0x08 == Player on 32-bit) plus its position/vertical-speed/aux signatures;
// the ground flag then sits at component field offset + 0x6C (0x1554-0x14E8).

namespace Exploit {
namespace NoGravityFly {

namespace {

struct Layout
{
    uintptr_t moveCompOffset;
    uintptr_t groundedOffset;
    uintptr_t positionOffset;
    uintptr_t vspeedOffset;
    bool widePointers;
};

// Hover value keeps the character floating (counteracts gravity).
constexpr float kHoverSpeed = 0.02f;

// Dynamic-scan window inside the 32-bit Player object (component field is at
// 0x14E8 in OB55 v7a and 0x1528 in OB56 v7a; Player size is > 0x1A00).
constexpr uintptr_t kScanStart = 0x1000;
constexpr uintptr_t kScanEnd = 0x1B00;
constexpr uintptr_t kGroundDeltaFromComponent = 0x6C;

const Layout kLayouts[] = {
    // [1] OB56 v7a - project Offsets.hpp table (primary).
    { Offsets::MovementComponent, Offsets::GroundHitResult,
      Offsets::MovementPosition, Offsets::MovementVSpeed, false },
    // [2] OB55 v7a - OldDump.cs exact dump offsets.
    { 0x14E8, 0x1554, 0x20, 0x2C, false },
    // [3] OB56 arm64 - KcDump.cs exact dump offsets.
    { 0x2198, 0x2214, 0x34, 0x40, true },
};

bool s_running = false;
bool s_heightReady = false;
float s_baseY = 0.0f;
uint64_t s_lastTickMs = 0;

bool s_hasLayout = false;
Layout s_layout{};
uintptr_t s_cachedPlayer = 0;
uintptr_t s_cachedMoveComp = 0;
uintptr_t s_heightPlayer = 0;

bool Finite(const Vector3& v)
{
    return std::isfinite(v.X) && std::isfinite(v.Y) && std::isfinite(v.Z);
}

bool PlausiblePosition(const Vector3& v)
{
    constexpr float kMaxCoord = 100000.0f;
    if (!Finite(v))
        return false;
    if (std::fabs(v.X) > kMaxCoord || std::fabs(v.Y) > kMaxCoord || std::fabs(v.Z) > kMaxCoord)
        return false;
    return v.X != 0.0f || v.Y != 0.0f || v.Z != 0.0f;
}

bool PlausiblePointer(uintptr_t p, bool wide)
{
    if (p < 0x10000)
        return false;
    if (wide)
        return p < (1ULL << 48);
    return p < 0x100000000ULL;
}

bool ReadPointer(uintptr_t address, bool wide, uintptr_t& out)
{
    if (wide)
    {
        uint64_t value = 0;
        if (!Mem.Read<uint64_t>(address, value) || value == 0)
            return false;
        out = static_cast<uintptr_t>(value);
    }
    else
    {
        uint32_t value = 0;
        if (!Mem.Read<uint32_t>(address, value) || value == 0)
            return false;
        out = static_cast<uintptr_t>(value);
    }
    return true;
}

// Checks the movement-component signature at `comp`:
//   - plausible pointer
//   - owner back-pointer equals lp (component+0x08 on 32-bit, +0x10 on 64-bit)
//   - plausible position vector at layout.positionOffset
//   - finite vertical speed float at layout.vspeedOffset
//   - finite aux vector (component+0x14 / +0x28 in the dumps)
bool ComponentMatches(uintptr_t lp, uintptr_t comp, const Layout& layout, bool& ownerOk, bool& auxOk)
{
    ownerOk = false;
    auxOk = false;

    if (!PlausiblePointer(comp, layout.widePointers))
        return false;

    uintptr_t owner = 0;
    if (ReadPointer(comp + (layout.widePointers ? 0x10u : 0x8u), layout.widePointers, owner) && owner == lp)
        ownerOk = true;

    Vector3 pos{};
    if (!Mem.Read<Vector3>(comp + layout.positionOffset, pos) || !PlausiblePosition(pos))
        return false;

    float vspeed = 0.0f;
    if (!Mem.Read<float>(comp + layout.vspeedOffset, vspeed) ||
        !std::isfinite(vspeed) || std::fabs(vspeed) > 10000.0f)
        return false;

    Vector3 aux{};
    auxOk = Mem.Read<Vector3>(comp + (layout.widePointers ? 0x28u : 0x14u), aux) && Finite(aux);
    return true;
}

bool ValidateLayout(uintptr_t lp, const Layout& layout, uintptr_t& moveCompOut)
{
    uintptr_t comp = 0;
    if (!ReadPointer(lp + layout.moveCompOffset, layout.widePointers, comp))
        return false;

    bool ownerOk = false;
    bool auxOk = false;
    if (!ComponentMatches(lp, comp, layout, ownerOk, auxOk))
        return false;

    if (!ownerOk)
    {
        // Without the owner back-pointer require the remaining evidence:
        // aux vector present and the ground flag readable as a bool.
        if (!auxOk)
            return false;

        uint8_t grounded = 0xFF;
        if (!Mem.Read<uint8_t>(lp + layout.groundedOffset, grounded) || grounded > 1)
            return false;
    }

    moveCompOut = comp;
    return true;
}

// Fallback for a build whose Player->component field offset differs from the
// dump tables: scan the Player object for the component's back-pointer to the
// owning Player and validate it with the component field signature.
bool ScanForComponent(uintptr_t lp, uintptr_t& moveCompOut, uintptr_t& moveCompOffsetOut)
{
    constexpr size_t kScanBytes = static_cast<size_t>(kScanEnd - kScanStart);
    std::vector<uint8_t> raw(kScanBytes, 0);
    if (!Mem.ReadArray(lp + kScanStart, raw))
        return false;

    Layout probe{ 0, 0, Offsets::MovementPosition, Offsets::MovementVSpeed, false };

    for (size_t i = 0; i + sizeof(uint32_t) <= raw.size(); i += sizeof(uint32_t))
    {
        uint32_t value = 0;
        std::memcpy(&value, raw.data() + i, sizeof(value));

        const uintptr_t candidate = static_cast<uintptr_t>(value);
        if (candidate < 0x20000 || candidate >= 0x100000000ULL)
            continue;

        bool ownerOk = false;
        bool auxOk = false;
        if (!ComponentMatches(lp, candidate, probe, ownerOk, auxOk))
            continue;
        if (!ownerOk && !auxOk)
            continue;

        const uintptr_t offset = kScanStart + static_cast<uintptr_t>(i);
        moveCompOut = candidate;
        moveCompOffsetOut = offset;
        return true;
    }

    return false;
}

void ResetRuntime()
{
    s_heightReady = false;
    s_baseY = 0.0f;
    s_lastTickMs = 0;
    s_hasLayout = false;
    s_layout = Layout{};
    s_cachedPlayer = 0;
    s_cachedMoveComp = 0;
    s_heightPlayer = 0;
}

bool DetectLayout(uintptr_t lp)
{
    for (const Layout& layout : kLayouts)
    {
        uintptr_t comp = 0;
        if (ValidateLayout(lp, layout, comp))
        {
            s_layout = layout;
            s_hasLayout = true;
            s_cachedPlayer = lp;
            s_cachedMoveComp = comp;
            return true;
        }
    }

    uintptr_t comp = 0;
    uintptr_t compOffset = 0;
    if (ScanForComponent(lp, comp, compOffset))
    {
        s_layout = Layout{
            compOffset,
            compOffset + kGroundDeltaFromComponent,
            Offsets::MovementPosition,
            Offsets::MovementVSpeed,
            false
        };
        s_hasLayout = true;
        s_cachedPlayer = lp;
        s_cachedMoveComp = comp;
        return true;
    }

    return false;
}

} // namespace

void Start()
{
    if (s_running)
        return;

    s_running = true;
    ResetRuntime();
}

void Stop()
{
    s_running = false;
    ResetRuntime();
}

bool Running()
{
    return s_running;
}

void Tick()
{
    if (!s_running)
        return;

    const uintptr_t lp = static_cast<uintptr_t>(g_Globals.EspConfig.LocalPlayer);
    if (!lp)
    {
        s_heightReady = false;
        return;
    }

    if (!s_hasLayout || s_cachedPlayer != lp || !s_cachedMoveComp)
    {
        if (!DetectLayout(lp))
        {
            s_hasLayout = false;
            s_cachedMoveComp = 0;
            return;
        }
    }

    if (s_heightPlayer != lp)
    {
        s_heightReady = false;
        s_heightPlayer = lp;
        s_lastTickMs = 0;
    }

    // Base height is captured on the first tick for this player.
    if (!s_heightReady)
    {
        Vector3 initial{};
        if (!Mem.Read<Vector3>(s_cachedMoveComp + s_layout.positionOffset, initial) || !Finite(initial))
            return;

        s_baseY = initial.Y;
        s_heightReady = true;
    }

    // Keep airborne: clear Player.m_GroundHitResult every tick.
    Mem.Write<uint8_t>(lp + s_layout.groundedOffset, static_cast<uint8_t>(0));

    Vector3 pos{};
    if (!Mem.Read<Vector3>(s_cachedMoveComp + s_layout.positionOffset, pos) || !Finite(pos))
    {
        // Component moved or despawned - re-detect on the next tick.
        s_hasLayout = false;
        s_cachedMoveComp = 0;
        return;
    }

    const uint64_t now = GetTickCount64();
    float dt = 0.016f;
    if (s_lastTickMs != 0)
    {
        const uint64_t elapsedMs = now > s_lastTickMs ? now - s_lastTickMs : 0;
        dt = std::clamp(static_cast<float>(elapsedMs) / 1000.0f, 0.001f, 0.05f);
    }
    s_lastTickMs = now;

    const float configuredMaxHeight = g_Globals.Exploits.NoGravityFlyMaxHeight;
    const float maxHeight = configuredMaxHeight > 0.0f ? configuredMaxHeight : 0.0f;
    const float maxAllowedHeight = s_baseY + maxHeight;

    // Camera-relative horizontal movement (ViewMatrix columns 2 and 0, flattened).
    Vector3 moveDir = Vector3::Zero();
    if (g_Globals.EspConfig.Matrix)
    {
        const Matrix4x4& vm = g_Globals.EspConfig.ViewMatrix;

        const Vector3 forward = Vector3::Normalized(Vector3(vm.m02, 0.0f, vm.m22));
        const Vector3 right = Vector3::Normalized(Vector3(vm.m00, 0.0f, vm.m20));

        if (GetAsyncKeyState('W') & 0x8000) moveDir = moveDir + forward;
        if (GetAsyncKeyState('S') & 0x8000) moveDir = moveDir - forward;
        if (GetAsyncKeyState('D') & 0x8000) moveDir = moveDir + right;
        if (GetAsyncKeyState('A') & 0x8000) moveDir = moveDir - right;
    }

    const float moveLen = std::sqrt(moveDir.X * moveDir.X + moveDir.Z * moveDir.Z);
    const float horizontalSpeed = std::clamp(g_Globals.Exploits.NoGravityFlySpeed, 0.0f, 100.0f);
    if (moveLen > 0.0f)
    {
        moveDir.X = (moveDir.X / moveLen) * horizontalSpeed;
        moveDir.Z = (moveDir.Z / moveLen) * horizontalSpeed;
    }

    pos.X += moveDir.X * dt;
    pos.Z += moveDir.Z * dt;

    if (pos.Y > maxAllowedHeight)
        pos.Y = maxAllowedHeight;

    Mem.Write<Vector3>(s_cachedMoveComp + s_layout.positionOffset, pos);

    // Hover by default; Space ascends (until max height), Ctrl descends.
    const float verticalSpeed = std::clamp(g_Globals.Exploits.NoGravityFlyUpSpeed, 0.0f, 100.0f);
    float vSpeed = kHoverSpeed;

    if ((GetAsyncKeyState(VK_SPACE) & 0x8000) && pos.Y < maxAllowedHeight - 0.1f)
        vSpeed = verticalSpeed;
    else if (GetAsyncKeyState(VK_LCONTROL) & 0x8000)
        vSpeed = -verticalSpeed;

    Mem.Write<float>(s_cachedMoveComp + s_layout.vspeedOffset, vSpeed);
}

} // namespace NoGravityFly
} // namespace Exploit
