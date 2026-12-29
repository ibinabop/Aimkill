#include "MarkTeleport.hpp"

namespace Exploit {
namespace TpMark {

static bool s_running = false;

static void Log(const std::string& msg)
{
    OutputDebugStringA((msg + "\n").c_str());
}

static bool Finite(const Vector3& v)
{
    return std::isfinite(v.X) && std::isfinite(v.Y) && std::isfinite(v.Z);
}

static bool TryReadMark(Vector3& out)
{
    const uint32_t facade = Mem.ReadS<uint32_t>(Offsets::Il2Cpp + Offsets::InitBase);
    const uint32_t gameFacade = facade ? Mem.ReadS<uint32_t>(facade) : 0;
    const uint32_t staticFacade = gameFacade ? Mem.ReadS<uint32_t>(gameFacade + Offsets::StaticClass) : 0;
    const uint32_t game = staticFacade ? Mem.ReadS<uint32_t>(staticFacade) : 0;
    if (!game) return false;
    const uint32_t uiScene = Mem.ReadS<uint32_t>(game + Offsets::UIInGameScene);
    if (!uiScene) return false;

    const uint32_t ctrl = Mem.ReadS<uint32_t>(uiScene + Offsets::m_BigMapCtrl);
    if (!ctrl) return false;
    const uint32_t content = Mem.ReadS<uint32_t>(ctrl + Offsets::m_MapContentCtrl);
    if (!content) return false;
    const uint32_t markCtrl = Mem.ReadS<uint32_t>(content + Offsets::m_LocalMapMarkController);
    if (!markCtrl) return false;

    Vector3 p{};
    if (Mem.Read(markCtrl + Offsets::selectedPos, p) &&
        Finite(p) && p != Vector3::Zero() &&
        fabsf(p.X) < 5000.f && fabsf(p.Z) < 5000.f &&
        !(fabsf(p.X) < 0.05f && fabsf(p.Z) < 0.05f))
    {
        out = p;
        return true;
    }
    return false;
}

static uint32_t RootMatrix(uint32_t lp)
{
    const uint32_t node = Mem.ReadS<uint32_t>(lp + Offsets::Bones::Root);
    if (!node) return 0;
    const uint32_t transform = Mem.ReadS<uint32_t>(node + 0x8);
    if (!transform) return 0;
    const uint32_t obj = Mem.ReadS<uint32_t>(transform + 0x8);
    if (!obj) return 0;
    return Mem.ReadS<uint32_t>(obj + 0x1C);
}

static void WritePlayerPos(uint32_t lp, const Vector3& pos)
{
    const uint32_t m = RootMatrix(lp);
    if (!m) return;
    Mem.Write<Vector3>(m + 0x60, pos);
}

static bool s_levitating = false;
static bool s_descending = false;
static uint64_t s_levStart = 0;
static uint64_t s_descStart = 0;
static Vector3 s_target{};
static float s_floatY = 0.0f;

void Start() { s_running = true; Log("[tpmark] on"); }

void Stop()
{
    s_running = false;
    s_levitating = s_descending = false;
    s_floatY = 0.0f;
    Log("[tpmark] off");
}

bool Running() { return s_running; }

void Tick()
{
    const uint32_t lp = static_cast<uint32_t>(g_Globals.EspConfig.LocalPlayer);
    if (!s_running || !lp)
    {
        s_levitating = s_descending = false;
        s_floatY = 0.0f;
        return;
    }

    const uint64_t now = GetTickCount64();

    if (!s_levitating && !s_descending)
    {
        Vector3 mark{};
        if (TryReadMark(mark))
        {
            s_target = mark;
            s_levitating = true;
            s_levStart = now;
            s_floatY = 0.0f;
            Log("[tpmark] mark found");
        }
        return;
    }

    if (s_levitating)
    {
        if (now - s_levStart < 1000)
        {
            if (s_floatY == 0.0f) s_floatY = s_target.Y + 5.0f;
            WritePlayerPos(lp, { s_target.X, s_floatY, s_target.Z });
        }
        else { s_levitating = false; s_descending = true; s_descStart = now; }
    }
    else if (s_descending)
    {
        if (now - s_descStart < 500)
            WritePlayerPos(lp, s_target);
        else
        {
            s_descending = false;
            s_floatY = 0.0f;
            s_running = false;
            g_Globals.Exploits.TpMark = false;
            Log("[tpmark] done, auto off");
        }
    }
}

}
}
