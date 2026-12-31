import json, pathlib, re, sys
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from nullv1_en import TAB_EN, TR

ROOT = pathlib.Path(r"C:\Users\NULL\Desktop\NULL!")
src = json.loads((ROOT / "tools" / "nullv1_parsed.json").read_text(encoding="utf-8"))

missing_tr = set()
def en(s):
    if s is None: return None
    if s == "": return s
    if s not in TR:
        missing_tr.add(s)
        return s
    return TR[s]

def esc(s):
    if s is None: return "nullptr"
    out = []
    for b in s.encode("utf-8"):
        c = chr(b)
        if c == '"': out.append('\\"')
        elif c == '\\': out.append('\\\\')
        elif c == '\n': out.append('\\n')
        elif 32 <= b < 127: out.append(c)
        else: out.append('\\%03o' % b)
    return '"' + "".join(out) + '"'

# Verified native wiring: NULL V1 id -> (kind, C expression). Only globals that are
# BOTH declared in src/Globals.hpp AND read by a real native consumer (not UI-only):
#   Visuals.*        -> EspLines/Visual/Visual.cpp, main.cpp
#   Misc.ShowAimbotFov -> main.cpp
#   AimBot.RageEnabled -> EspLines/Data/Aimbot.cpp, Data.cpp
#   AimBot.AimLock/NoRecoil -> EspLines/Memory/AimbotHex.h (ColliderAimbot worker)
#   Silent.Enabled   -> EspLines/Data/SilentAimSafe.cpp
# Fields that are declared but never read by native code (ESPHealthTEXT, ShowArrow,
# ESPWeaponIcon, Misc.FastReload) are intentionally NOT wired: they stay MISSING.
WIRE = {
    "F_EspBox":        ("bool",  "&g_Globals.Visuals.Box"),
    "F_EspFill":       ("bool",  "&g_Globals.Visuals.FillColorBox"),
    "F_EspSkeleton":   ("bool",  "&g_Globals.Visuals.Skeleton"),
    "F_EspLines":      ("bool",  "&g_Globals.Visuals.Lines"),
    "F_EspHealth":     ("bool",  "&g_Globals.Visuals.HealthBar"),
    "F_EspName":       ("bool",  "&g_Globals.Visuals.Name"),
    "F_EspDistance":   ("bool",  "&g_Globals.Visuals.Distance"),
    "F_EspWeapon":     ("bool",  "&g_Globals.Visuals.ESPWeapon"),
    "F_HeadDot":       ("bool",  "&g_Globals.Visuals.HeadDot"),
    "V_EspHeadDotSize":("float", "&g_Globals.Visuals.HeadDotSize"),
    "F_EnemyCounter":  ("bool",  "&g_Globals.Visuals.ShowNearEnemyCount"),
    "F_EspRgb":        ("bool",  "&g_Globals.Visuals.RGB"),
    "F_AimLock":       ("bool",  "&g_Globals.AimBot.AimLock"),
    "F_Silent":        ("bool",  "&g_Globals.Silent.Enabled"),
    "F_Rage":          ("bool",  "&g_Globals.AimBot.RageEnabled"),
    "F_NoRecoil":      ("bool",  "&g_Globals.AimBot.NoRecoil"),
    "F_ShowFov":       ("bool",  "&g_Globals.Misc.ShowAimbotFov"),
    # Batch 2: consumers verified by grep in EspLines/Data (Aimbot.cpp, Data.cpp, SniperAI.cpp).
    "F_Legit":             ("bool",  "&g_Globals.AimBot.LegitEnabled"),
    "F_RageAlwaysOn":      ("bool",  "&g_Globals.AimBot.RageAlwaysOn"),
    "V_RageFov":           ("int",   "&g_Globals.AimBot.RageFov"),
    "V_RageDistance":      ("int",   "&g_Globals.AimBot.RageDistance"),
    "F_RageIgnoreKnocked": ("bool",  "&g_Globals.AimBot.IgnoreKnocked"),
    "F_RageIgnoreBots":    ("bool",  "&g_Globals.AimBot.IgnoreBots"),
    # Batch 3: consumers re-verified in current native code before wiring.
    "F_AimIgnoreKnocked":  ("bool",  "&g_Globals.AimBot.IgnoreKnocked"),   # Aimbot.cpp / Data.cpp
    "F_AimIgnoreBots":     ("bool",  "&g_Globals.AimBot.IgnoreBots"),     # Data.cpp
    "F_AimHeadshotOnly":   ("bool",  "&g_Globals.Silent.AimHead"),        # SilentAimSafe.cpp
    "V_SilentFov":         ("int",   "&g_Globals.Silent.Fov"),            # SilentAimSafe.cpp
    "V_EspRange":          ("int",   "&g_Globals.Visuals.DistanceEsp"),   # Visual.cpp
    "V_EspLineOrigin":     ("int",   "&g_Globals.Visuals.EspLines"),      # Visual.cpp
    "F_Fps144":            ("bool",  "&g_Globals.Misc.FPS120"),           # Data.cpp
}

# Positional overrides (tab, index in parsed list) for controls whose V1 id is
# shared by several sections or whose section semantics differ. Each entry maps
# to a real native consumer (verified in EspLines/Data + main.cpp).
TAB_AIM = "Punter\u00eda"
WIRE_POS = {
    (TAB_AIM, 34): ("int",   "&g_Globals.AimBot.DistanceAim"),          # AIMLOCK Distancia Maxima
    (TAB_AIM, 44): ("int",   "&g_Globals.Silent.MaxDistance"),          # SILENCIO Distancia Maxima
    (TAB_AIM, 51): ("bool",  "&g_Globals.Silent.IgnoreKnocked"),        # SILENCIO Ignorar Derribados
    (TAB_AIM, 52): ("bool",  "&g_Globals.Silent.IgnoreBots"),           # SILENCIO Ignorar Bots
    (TAB_AIM, 65): ("float", "&g_Globals.AimBot.LegitFov"),             # LEGITIMO FOV
    (TAB_AIM, 67): ("int",   "&g_Globals.AimBot.LegitDistance"),        # LEGITIMO Distancia
    (TAB_AIM, 71): ("bool",  "&g_Globals.AimBot.LegitIgnoreKnocked"),   # LEGITIMO Ignorar Derribados
    (TAB_AIM, 72): ("none",  ""),                                       # LEGITIMO Ignorar Bots (no consumer)
    (TAB_AIM, 77): ("int",   "&g_Globals.AimBot.DistanceAim"),          # AGRESIVO Distancia
    (TAB_AIM, 82): ("none",  ""),                                       # AGRESIVO rows: no native Aggressive mode
    (TAB_AIM, 83): ("none",  ""),
    (TAB_AIM, 84): ("none",  ""),
    (TAB_AIM, 85): ("none",  ""),
    (TAB_AIM, 95): ("bool",  "&g_Globals.AimBot.ExternalEnabled"),      # Apuntado Externo toggle
    (TAB_AIM, 98): ("float", "&g_Globals.AimBot.ExternalFov"),          # Apuntado Externo FOV
    (TAB_AIM, 99): ("int",   "&g_Globals.AimBot.ExternalDistance"),     # Apuntado Externo Distancia
    (TAB_AIM, 106):("int",   "&g_Globals.AimBot.DistanceAim"),          # PARAMETROS Distancia
}

KIND = {"section":0,"toggle":1,"slider":2,"combo":3,"keycombo":4,"info":5,"button":6,"text":7,"gap":8}
WIREID = {"":0,"bool":1,"float":2,"int":3}

# The DLL-license / injection "Cuenta" tab is not part of our manual APK bridge UI.
order = ["Punter\u00eda","Exploits","ESP","Brutal","Red","Teclas","Ajustes","Interfaz"]
tabs = []
opt_arrays = []
optcounter = 0
out = []
out.append("// AUTO-GENERATED by tools/gen_nullv1_ui.py from NULL V1 launcher/panel_tabs1.cpp + panel_ui.cpp.")
out.append("// Labels/options are English display strings (tools/nullv1_en.py); ids stay verbatim.")
out.append("// Native-wired rows point at verified Aimkill globals; all other rows render disabled MISSING.")
out.append("namespace NullV1")
out.append("{")
out.append("    enum Kind : unsigned char { KSection = 0, KToggle, KSlider, KCombo, KKeyCombo, KInfo, KButton, KText, KGap };")
out.append("    enum Wire : unsigned char { WNone = 0, WBool, WFloat, WInt };")
out.append("    struct Item")
out.append("    {")
out.append("        Kind kind; const char* label; const char* hint; const char* id;")
out.append("        Wire wire; void* ptr;")
out.append("        float minV; float maxV; const char* fmt; const char* suffix;")
out.append("        const char* const* options; int optionCount;")
out.append("    };")
out.append("    struct Tab { const char* label; const Item* items; int count; };")
out.append("")

tabs_body = []
tabs_src = []
for tab in order:
    items = src[tab]
    ctrl = []
    for idx, it in enumerate(items):
        kind = it["kind"]
        if kind in ("gap",):
            continue
        raw_label = it.get("label") or ""
        # KText captions are not rendered in the clean UI; leave them verbatim.
        label = raw_label if kind == "text" else en(raw_label)
        hint = it.get("hint") or ""
        iid = it.get("id") or ""
        wire = "WNone"; ptr = "nullptr"
        posSpec = WIRE_POS.get((tab, idx))
        if posSpec is not None:
            if posSpec[0] != "none":
                wire, ptr = {"bool":"WBool","float":"WFloat","int":"WInt"}[posSpec[0]], posSpec[1]
        elif kind == "toggle":
            key = iid if iid in WIRE else None
            if key is None and tab == "ESP" and label == "ESP Maestro":
                wire, ptr = "WBool", "&g_Globals.Visuals.Enable"
            elif key in WIRE:
                wire, ptr = {"bool":"WBool","float":"WFloat","int":"WInt"}[WIRE[key][0]], WIRE[key][1]
        elif kind == "slider":
            if iid in WIRE and WIRE[iid][0] in ("float","int"):
                wire, ptr = ("WFloat" if WIRE[iid][0]=="float" else "WInt"), WIRE[iid][1]
        elif kind == "combo":
            if iid in WIRE and WIRE[iid][0] == "int":
                wire, ptr = "WInt", WIRE[iid][1]
        mn = it.get("min") or "0"; mx = it.get("max") or "100"
        def num(x):
            try: return float(re.sub(r'[fF]$','',x))
            except Exception: return 0.0
        fmt = it.get("fmt") if it.get("fmt") else ("%.1f" if kind=="slider" else None)
        suffix = it.get("suffix") or ""
        opts = [en(o) for o in (it.get("options") or [])]
        optname = "nullptr"; optcount = 0
        if kind == "combo" and opts:
            optcounter += 1
            name = f"kOpts_{optcounter}"
            opt_arrays.append(f"    static const char* const {name}[] = {{ " + ", ".join(esc(o) for o in opts) + " };")
            optname = name; optcount = len(opts)
        ctrl.append(
            "        { K%s, %s, %s, %s, %s, reinterpret_cast<void*>(%s), %sf, %sf, %s, %s, %s, %d }," % (
                {"section":"Section","toggle":"Toggle","slider":"Slider","combo":"Combo","keycombo":"KeyCombo",
                 "info":"Info","button":"Button","text":"Text","gap":"Gap"}[kind],
                esc(label), esc(hint), esc(iid), wire, ptr, repr(num(mn)), repr(num(mx)),
                esc(fmt) if fmt else "nullptr", esc(suffix), optname, optcount))
    name = f"kTab{len(tabs_body)}"
    tabs_src.append((name, ctrl))
    tabs_body.append((tab, name, len(ctrl)))

out.extend(opt_arrays)
out.append("")
for name, ctrl in tabs_src:
    out.append(f"    static const Item {name}[] = {{")
    out.extend("    " + c for c in ctrl)
    out.append("    };")
    out.append("")

out.append("    static const Tab kTabs[] = {")
for tab, name, n in tabs_body:
    out.append(f"        {{ {esc(TAB_EN[tab])}, {name}, {n} }},")
out.append("    };")
out.append("    inline constexpr int kTabCount = static_cast<int>(sizeof(kTabs) / sizeof(kTabs[0]));")
out.append("} // namespace NullV1")

dest = ROOT / "examples" / "example_win32_directx11" / "ui_new" / "null_v1_table.inl"
dest.write_text("\n".join(out) + "\n", encoding="ascii")
print("wrote", dest, "bytes", dest.stat().st_size, "items", sum(t[2] for t in tabs_body))
for tab, name, n in tabs_body: print(" ", TAB_EN[tab], n)
if missing_tr:
    print("MISSING TRANSLATIONS:", sorted(missing_tr))
    raise SystemExit(2)