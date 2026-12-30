import re, pathlib, datetime

OUT = pathlib.Path(r"C:\Users\NULL\Desktop\NULL!\examples\example_win32_directx11\EspLines\OffsetsTable.hpp")
P_CUR = r"C:\Users\NULL\Desktop\NULL!\examples\example_win32_directx11\EspLines\Offsets.hpp"
P_NV1 = r"C:\Users\NULL\Desktop\Inspection\NULL\dll\EspLines\Offsets.hpp"
P_OFF = r"C:\Users\NULL\Desktop\Offsets\Offsets.hpp"
P_OB56 = r"C:\Users\NULL\Desktop\Inspection\Full Dump Ob56\Offset.hpp"
P_AIM = r"C:\Users\NULL\Desktop\New offsets\Aimkill_Full_Method_by NULL\AimkillOffsets.hpp"
P_INT = r"C:\Users\NULL\Desktop\Inspection\INTERNAL\example_win32_directx11\EspLines\Offsets.hpp"
P_KRIS = r"C:\Users\NULL\Desktop\Offsets.cs"

def parse_offsets(path):
    main={}; bones={}; scope=None
    for raw in pathlib.Path(path).read_text(encoding="utf-8", errors="replace").splitlines():
        line=raw.split('//')[0].strip()
        if re.match(r'^(class|struct)\s+Bones\b', line): scope='bones'; continue
        if re.match(r'^struct\s+(Antihack|GameVarDef)\b', line): scope='other'; continue
        m=re.match(r'^static\s+inline\s+uintptr_t\s+(\w+)\s*=\s*([^;]+);', line)
        if m:
            n,e=m.group(1),m.group(2).strip()
            if scope is None: main[n]=e
            elif scope=='bones': bones[n]=e
        if scope and re.match(r'^\};', line): scope=None
    return main,bones

def resolve(fields):
    vals={}
    def ev(expr):
        expr=expr.strip()
        if re.fullmatch(r'0[xX][0-9A-Fa-f]+', expr): return int(expr,16)
        if re.fullmatch(r'\d+', expr): return int(expr)
        if re.fullmatch(r'\w+', expr):
            if expr in vals: return vals[expr]
            if expr in fields: return ev(fields[expr])
        raise ValueError("cannot eval: "+expr)
    for k in fields: vals[k]=ev(fields[k])
    return vals

def parse_cs(path):
    main={}
    for raw in pathlib.Path(path).read_text(encoding="utf-8", errors="replace").splitlines():
        line=raw.split('//')[0].strip()
        m=re.match(r'^(?:public|internal)\s+(?:static\s+)?const\s+uint\s+(\w+)\s*=\s*([^;]+);', line)
        if m: main[m.group(1)]=m.group(2).strip()
    return main

cur_m, cur_b = parse_offsets(P_CUR)
cur_mv, cur_bv = resolve(cur_m), resolve(cur_b)
nv_m, nv_b = parse_offsets(P_NV1)
nv_mv, nv_bv = resolve(nv_m), resolve(nv_b)
off_m, off_b = parse_offsets(P_OFF)
off_mv, off_bv = resolve(off_m), resolve(off_b)
ob_m, ob_b = parse_offsets(P_OB56)
ob_mv, ob_bv = resolve(ob_m), resolve(ob_b)
int_m, int_b = parse_offsets(P_INT)
int_mv, int_bv = resolve(int_m), resolve(int_b)
kris_m = parse_cs(P_KRIS)
kris_mv = resolve(kris_m)

# --- AIMKILL_OFFSETS ProfileOffsets kDefault / kFFIndia ---
aim_text = pathlib.Path(P_AIM).read_text(encoding="utf-8", errors="replace")
m = re.search(r'struct ProfileOffsets\s*\{(.*?)\};', aim_text, re.S)
names=[]
for decl in m.group(1).split(';'):
    decl=re.sub(r'//.*','',decl).strip()
    if not decl: continue
    if 'packageName' in decl:
        names.append('packageName'); continue
    decl=re.sub(r'^const\s+char\s*\*\s*','',decl).strip()
    decl=re.sub(r'^uintptr_t\s+','',decl).strip()
    for n in decl.split(','):
        n=n.strip()
        if n: names.append(n)
m = re.search(r'static const ProfileOffsets kDefault\s*=\s*\{(.*?)\};', aim_text, re.S)
body = re.sub(r'//.*','',m.group(1))
vals=[]
for tok in body.split(','):
    tok=tok.strip()
    if not tok: continue
    if tok.startswith('"') and tok.endswith('"'): vals.append(tok.strip('"'))
    else: vals.append(int(tok,0))
assert len(names)==len(vals), (len(names), len(vals), names[len(vals):])
aim_default = dict(zip(names, vals))
# kFFIndia = kDefault + package override
aim_india = dict(aim_default); aim_india['packageName']='com.garena.game.ffi'

# --- alias resolution for FF_V7A (corroborating sources sharing the 0xA150120 / 0xA3E7334 anchor) ---
def pick(src_mv, src_bv, name, aliases):
    if name in src_mv: return src_mv[name], name
    if name in aliases and aliases[name] in src_mv: return src_mv[aliases[name]], aliases[name]
    return None, None

v7a_aliases = {
 'GameFacade2':'GameFacade', 'm_LastAimingInfoFromWeapon':'LastAimingInfoFromWeapon',
 'm_LastAuxAimingInfoFromWeapon':'m_LastAuxAimingInfoFromWeapon', 'LastAimingInfoFromWeaponAdjusted':'LastAimingInfoAdjusted',
 'LastAimingTargetFromWeapon':'LastAimingTargetFromWeapon', 'm_IsAuxAiming':'IsAuxAiming', 'm_WaitAfterAuxAiming':'m_WaitAfterAuxAiming',
 'm_NeedLerpAuxAiming':'NeedLerpAuxAiming', 'm_InBlockViewTriggerSet':'m_InBlockViewTriggerSet', 'MovementPosition':'Position',
 'MovementVSpeed':'VSpeed', 'GroundHitResult':'m_GroundHitResult', 'ReloadNoConsumeAmmoclip':'ReloadNoConsumeAmmoclip',
 'BuffAmmo':'BuffAmmo', 'InfiniteIceWall':'InfiniteIceWall', 'Player_LevelPtr':'LevelUp', 'm_LookAtComponent':'m_LookAtComponent',
 'selectedPos':'selectedPos',
}
# Only allow aliases from the source whose anchor matches (NULL_V1 primary, then OFFSETS_DIR / OB56 if same anchor).
# AIMKILL_OFFSETS kDefault/kFFNormal is a different build (InitBase 0x0A3E6EF4 vs the OB56 1.135.1 anchor
# 0xA150120 shared by NULL_V1 / OFFSETS_DIR / DUMP_OB56), so its module-anchored fields are never mixed into FF_V7A.
# It is still a v7a source (per the mandatory source list): it is the last-resort fill for build-independent
# class-relative fields that the anchored sources do not define (GameVarRotSensMin/Max, GameVarAimRotSensMin/Max).
AIM_V7A_ANCHORED = {'InitBase', 'InitBase2', 'GameVarDefTypeInfo', 'WardrobeClass', 'WardrobeClass2'}
v7a_aim_aliases = {'m_IsAuxAiming': 'IsAuxAiming', 'm_NeedLerpAuxAiming': 'NeedLerpAuxAiming'}
# NULL_V1 values that independent post-18/12 OB56 (1.135.1) sources contradict (2+ agree):
#   INTERNAL "FF NORMAL - OB56 ARM32" (synced against authoritative Updates OFFESETS.cpp),
#   OFFSETS_DIR defaults + OFFSET_MAP.txt (FF TH 2.136.1 dump), KRISHU_X_CHEATS Offsets.cs,
#   DUMP_OB56 where present. These are class-relative layout fields of the live OB56 build.
v7a_corrections = {
    'TeamModeID':           (0x294, 'INTERNAL+OFFSETS_DIR'),
    'm_PlayerID':           (0x268, 'INTERNAL+OFFSETS_DIR+KRIS'),
    'PlayerID':             (0x268, 'INTERNAL+KRIS'),
    'LocalPlayerAttributes':(0x540, 'INTERNAL+KRIS+DUMP_OB56.PlayerAttributes'),
    'Weapon_IsSighting':    (0x5CC, 'INTERNAL+OFFSETS_DIR+KRIS (sAim1)'),
    'm_EAimAssit':          (0x4A4, 'INTERNAL+OFFSET_MAP (m_AimAssist)'),
}
def v7a_field(name):
    if name in v7a_corrections:
        v, s = v7a_corrections[name]
        return v, s
    if name in nv_mv: return nv_mv[name], 'NULL_V1'
    if name in off_mv: return off_mv[name], 'OFFSETS_DIR'
    if name in ob_mv: return ob_mv[name], 'DUMP_OB56'
    if int_mv.get(name): return int_mv[name], 'INTERNAL_OB56'
    if kris_mv.get(name): return kris_mv[name], 'KRIS_OB56'
    al = v7a_aliases.get(name)
    if al:
        if al in nv_mv: return nv_mv[al], 'NULL_V1.'+al
        if al in off_mv: return off_mv[al], 'OFFSETS_DIR.'+al
        if int_mv.get(al): return int_mv[al], 'INTERNAL_OB56.'+al
    if name not in AIM_V7A_ANCHORED:
        if name in aim_default and name != 'packageName': return aim_default[name], 'AIMKILL_OFFSETS.kDefault'
        al2 = v7a_aim_aliases.get(name)
        if al2 and al2 in aim_default: return aim_default[al2], 'AIMKILL_OFFSETS.kDefault.'+al2
    return None, None
def v7a_bone(name):
    if name in nv_bv: return nv_bv[name], 'NULL_V1'
    if name in off_bv: return off_bv[name], 'OFFSETS_DIR'
    if name in ob_bv: return ob_bv[name], 'DUMP_OB56'
    if int_bv.get(name): return int_bv[name], 'INTERNAL_OB56'
    return None, None

# --- FF_INDIA: AIMKILL_OFFSETS kFFIndia ---
india_aliases = {'m_IsAuxAiming':'IsAuxAiming', 'm_NeedLerpAuxAiming':'NeedLerpAuxAiming'}
def aim_field(name, aliases=india_aliases):
    if name in aim_india and name != 'packageName': return aim_india[name], 'AIMKILL_OFFSETS.kFFIndia'
    if name in aliases and aliases[name] in aim_india: return aim_india[aliases[name]], 'AIMKILL_OFFSETS.kFFIndia.'+aliases[name]
    return None, None
def aim_bone(name):
    if name in aim_india: return aim_india[name], 'AIMKILL_OFFSETS.kFFIndia'
    return None, None

targets = {}
# FF_V7A
t={'ns':'FF_V7A','label':'Free Fire v7a','sel':'Free Fire v7a','pkg':'com.dts.freefireth','arch':'armeabi-v7a','pattern':'ffv7a',
   'connect':True,'kernel':True,'pattern_only':False,
   'primary':P_NV1,
   'corr':[P_OFF,P_OB56,P_AIM],
   'main':{}, 'bones':{}, 'src_main':{}, 'src_bones':{}}
for k in cur_m:
    v,s=v7a_field(k); t['main'][k]=v; t['src_main'][k]=s
for k in cur_b:
    v,s=v7a_bone(k); t['bones'][k]=v; t['src_bones'][k]=s
targets['FF_V7A']=t
# Play Store
t={'ns':'FF_PLAYSTORE_V8A','label':'Free Fire Play Store','sel':'Free Fire Play Store','pkg':'com.dts.freefireth','arch':'arm64-v8a','pattern':'ffv8a',
   'connect':True,'kernel':False,'pattern_only':True,'primary':'NONE (no arm64-v8a dump in any of the four sources)','corr':[],
   'main':{k:None for k in cur_m}, 'bones':{k:None for k in cur_b}, 'src_main':{}, 'src_bones':{}}
targets['FF_PLAYSTORE_V8A']=t
# India
t={'ns':'FF_INDIA','label':'Free Fire India','sel':'Free Fire India','pkg':'com.garena.game.ffi','arch':'armeabi-v7a','pattern':'ffv7a',
   'connect':True,'kernel':True,'pattern_only':False,'primary':P_AIM,'corr':[P_OFF,P_OB56,P_NV1],
   'main':{}, 'bones':{}, 'src_main':{}, 'src_bones':{}}
for k in cur_m:
    v,s=aim_field(k); t['main'][k]=v; t['src_main'][k]=s
for k in cur_b:
    v,s=aim_bone(k); t['bones'][k]=v; t['src_bones'][k]=s
targets['FF_INDIA']=t
# FF MAX
t={'ns':'FF_MAX_V7A','label':'Free Fire MAX','sel':'Free Fire MAX (Coming Soon)','pkg':'com.dts.freefiremax','arch':'armeabi-v7a','pattern':'ffmv7a',
   'connect':False,'kernel':True,'pattern_only':False,'primary':P_CUR,'corr':[P_OFF,P_AIM],
   'main':dict(cur_mv), 'bones':dict(cur_bv), 'src_main':{k:'Aimkill.EspLines.Offsets (FF_MAX_V7A snapshot)' for k in cur_m}, 'src_bones':{k:'Aimkill.EspLines.Offsets (FF_MAX_V7A snapshot)' for k in cur_b}}
targets['FF_MAX_V7A']=t

def value_hex(v): return None if v is None else f"0x{v:X}"
def dump_counts(t):
    r=sum(1 for v in t['main'].values() if v is not None)+sum(1 for v in t['bones'].values() if v is not None)
    tot=len(t['main'])+len(t['bones'])
    return r,tot

lines=[]
A=lines.append
A("// AUTO-GENERATED by tools/gen_offsets_table.py - do not edit by hand.")
A("// Delete the generated marker if you edit manually; re-run the generator instead.")
A(f"// Generated: {datetime.date.today().isoformat()}")
A("//")
A("// MANDATORY SOURCES SCANNED (all four):")
A("//   1. NULL_V1         : " + P_NV1)
A("//   2. OFFSETS_DIR     : " + P_OFF)
A("//   3. DUMP_OB56       : " + P_OB56 + " (classes in dump.cs)")
A("//   4. AIMKILL_OFFSETS : " + P_AIM)
A("//   Extra v7a corroboration (post-18/12 OB56 1.135.1, anchor 0xA150120 / 0xA3E7334):")
A("//   5. INTERNAL_OB56   : " + P_INT)
A("//   6. KRIS_OB56       : " + P_KRIS)
A("//")
A("// Target sources:")
A("//   Free Fire v7a        : NULL_V1 primary (InitBase 0xA150120 / GameFacade 0xA3E7334, OB56 1.135.1); gaps filled")
A("//                          from OFFSETS_DIR global defaults and DUMP_OB56, whose anchors match (0xA150120).")
A("//                          AIMKILL_OFFSETS kDefault/kFFNormal is the fourth v7a source: it is the last-resort fill")
A("//                          for build-independent fields the anchored sources do not define. Its module-anchored")
A("//                          values are for a different build (InitBase 0x0A3E6EF4) and are never mixed into FF_V7A.")
A("//                          Conflicts vs NULL_V1 resolved only where 2+ independent OB56 sources agree (v7a_corrections):")
A("//                          TeamModeID 0x294, m_PlayerID/PlayerID 0x268, LocalPlayerAttributes 0x540,")
A("//                          Weapon_IsSighting 0x5CC, m_EAimAssit 0x4A4. GameVarDefTypeInfo stays MISSING (only a")
A("//                          module-RVA value exists in the other-build profile, 0x0 in KRIS).")
A("//   Free Fire Play Store : no arm64-v8a offsets exist in any of the four sources -> every kernel field MISSING.")
A("//                          Pattern aimbot only (AimHexAll.hpp CFG_V8A = 'ffv8a').")
A("//   Free Fire India      : AIMKILL_OFFSETS kFFIndia (com.garena.game.ffi; kDefault with India package).")
A("//                          OFFSETS_DIR has no India branch (ApplyProfile index 1 falls back to global).")
A("//   Free Fire MAX        : existing Aimkill EspLines/Offsets.hpp snapshot (18/12 OB56 v7a; InitBase 0xA278514,")
A("//                          GameFacade 0xA0A5BC344; byte-identical to aimax LINOX 18/12 and Downloads Offsets.cs anchor).")
A("//                          OFFSETS_DIR profile 3 uses 0xA27CC8C, AIMKILL kFFMax uses 0xA51995C; those builds'")
A("//                          values are NOT merged. Downloads Offsets.cs (29/12) reports different class-relative")
A("//                          values for the same 0xA278514 anchor; MAX is Coming Soon, so conflicts stay unmerged.")
A("//                          FF_MAX_V8A/X86 offset dumps are not present in any source (only AOB patterns 'ffmv8a' / 'ffmx86').")
A("//")
A("#pragma once")
A('#include "Offsets.hpp"')
A("#include <cstdint>")
A("#include <cstdio>")
A("#include <fstream>")
A("#include <string>")
A("#include <vector>")
A("")
A("namespace NullOffsets")
A("{")
A("    inline constexpr uintptr_t kMissing = ~static_cast<uintptr_t>(0);")
A("    inline bool IsResolved(uintptr_t v) { return v != kMissing; }")
A("")
A("    enum class TargetId : int")
A("    {")
A("        FF_V7A = 0,")
A("        FF_PLAYSTORE_V8A,")
A("        FF_INDIA,")
A("        FF_MAX_V7A,")
A("        Count")
A("    };")
A("")
A("    struct TargetInfo")
A("    {")
A("        TargetId id;")
A("        const char* label;")
A("        const char* selectorLabel;")
A("        const char* packageName;")
A("        const char* arch;")
A("        const char* aimbotPattern;")
A("        bool connectAvailable;")
A("        bool hasKernelOffsets;")
A("        bool patternAimbotOnly;")
A("        const char* primarySource;")
A("        int resolvedFields;")
A("        int totalFields;")
A("    };")
A("")
A("    namespace Detail")
A("    {")
A(f"        inline constexpr int kTotalFields = {len(cur_m)+len(cur_b)};")
for ns,t in targets.items():
    r,tot=dump_counts(t)
    A(f"        inline constexpr int {ns}_resolved = {r};")
A("    }")
A("")
# namespaces
for ns,t in targets.items():
    r,tot=dump_counts(t)
    A(f"    // =========================================================================")
    A(f"    // {t['label']}  ({t['arch']}, {t['pkg']})")
    A(f"    // Primary source: {t['primary']}")
    A(f"    // Resolved: {r}/{tot}")
    A(f"    // =========================================================================")
    A(f"    namespace {ns}")
    A("    {")
    A(f'        inline constexpr const char* kLabel = "{t["label"]}";')
    A(f'        inline constexpr const char* kSelectorLabel = "{t["sel"]}";')
    A(f'        inline constexpr const char* kPackage = "{t["pkg"]}";')
    A(f'        inline constexpr const char* kArch = "{t["arch"]}";')
    A(f'        inline constexpr const char* kAimbotPattern = "{t["pattern"]}";')
    A(f"        inline constexpr bool kConnectAvailable = {'true' if t['connect'] else 'false'};")
    A(f"        inline constexpr bool kHasKernelOffsets = {'true' if t['kernel'] else 'false'};")
    A(f"        inline constexpr bool kPatternAimbotOnly = {'true' if t['pattern_only'] else 'false'};")
    A(f'        inline constexpr const char* kPrimarySource = "{t["primary"].replace(chr(92), "/")}";')
    # values
    for k in cur_m:
        v=t['main'].get(k); s=t['src_main'].get(k)
        if v is None:
            A(f"        inline constexpr uintptr_t {k} = kMissing; // MISSING")
        else:
            A(f"        inline constexpr uintptr_t {k} = {value_hex(v)}; // [{s}]")
    A("        struct Bones")
    A("        {")
    for k in cur_b:
        v=t['bones'].get(k); s=t['src_bones'].get(k)
        if v is None:
            A(f"            static constexpr uintptr_t {k} = kMissing; // MISSING")
        else:
            A(f"            static constexpr uintptr_t {k} = {value_hex(v)}; // [{s}]")
    A("        };")
    # missing list
    miss=[]
    for k in cur_m:
        if t['main'].get(k) is None: miss.append(k)
    for k in cur_b:
        if t['bones'].get(k) is None: miss.append('Bones::'+k)
    A("        inline constexpr const char* kMissingFields[] = {")
    if miss:
        for i in range(0,len(miss),6):
            A("            " + ", ".join(f'"{x}"' for x in miss[i:i+6]) + ",")
    else:
        A('            ""')
    A("        };")
    A(f"        inline constexpr int kMissingCount = {len(miss)};")
    A("    }")
    A("")

# metadata table
A("    inline const TargetInfo& GetTargetInfo(TargetId id)")
A("    {")
A("        static const TargetInfo kInfo[] = {")
for ns,t in targets.items():
    r,tot=dump_counts(t)
    A(f'            {{ TargetId::{ns}, {ns}::kLabel, {ns}::kSelectorLabel, {ns}::kPackage, {ns}::kArch, {ns}::kAimbotPattern,')
    A(f'              {ns}::kConnectAvailable, {ns}::kHasKernelOffsets, {ns}::kPatternAimbotOnly, {ns}::kPrimarySource,')
    A(f'              Detail::{ns}_resolved, Detail::kTotalFields }},')
A("        };")
A("        const int i = static_cast<int>(id);")
A("        if (i < 0 || i >= static_cast<int>(TargetId::Count)) return kInfo[0];")
A("        return kInfo[i];")
A("    }")
A("")
A("    inline TargetId& ActiveTarget() { static TargetId t = TargetId::FF_V7A; return t; }")
A("    inline const TargetInfo& ActiveInfo() { return GetTargetInfo(ActiveTarget()); }")
A("")
# ApplyTarget
A("    // Copies the selected target's table into the active Offsets class. Missing fields are set to kMissing")
A("    // so a previous target's values can never leak into a new target.")
A("    inline void ApplyTarget(TargetId id)")
A("    {")
A("        switch (id)")
A("        {")
for ns,t in targets.items():
    A(f"        case TargetId::{ns}:")
    for k in cur_m:
        v=t['main'].get(k)
        A(f"            Offsets::{k} = {ns}::{k};" if v is not None else f"            Offsets::{k} = kMissing;")
    for k in cur_b:
        v=t['bones'].get(k)
        A(f"            Offsets::Bones::{k} = {ns}::Bones::{k};" if v is not None else f"            Offsets::Bones::{k} = kMissing;")
    A("            break;")
A("        default:")
A("            break;")
A("        }")
A("        ActiveTarget() = id;")
A("        Offsets::Il2Cpp = 0x0;")
A("    }")
A("")
# summary
A("    inline std::string BuildOffsetSummary(bool includeFields = false)")
A("    {")
A("        std::string out;")
A("        char buf[512];")
A("        for (int i = 0; i < static_cast<int>(TargetId::Count); ++i)")
A("        {")
A("            const TargetInfo& ti = GetTargetInfo(static_cast<TargetId>(i));")
A("            std::snprintf(buf, sizeof(buf), \"TARGET | %s | %s | %s | resolved %d/%d | source: %s\\n\",")
A("                          ti.label, ti.arch, ti.packageName, ti.resolvedFields, ti.totalFields, ti.primarySource);")
A("            out += buf;")
A("            for (int j = 0; j < ti.totalFields; ++j)")
A("            {")
A("                const char* missing = \"\";")
A("                switch (static_cast<TargetId>(i))")
A("                {")
for ns,t in targets.items():
    A(f"                case TargetId::{ns}: {{ static const char* const* m = {ns}::kMissingFields; if (j < {ns}::kMissingCount) missing = m[j]; break; }}")
A("                default: break;")
A("                }")
A("                if (missing && missing[0]) { out += \"  MISSING: \"; out += missing; out += \"\\n\"; }")
A("            }")
A("            if (includeFields)")
A("            {")
A("                out += \"  -- fields --\\n\";")
A("                switch (static_cast<TargetId>(i))")
A("                {")
for ns,t in targets.items():
    A(f"                case TargetId::{ns}:")
    for k in cur_m:
        v=t['main'].get(k)
        if v is None: A(f'                    out += "  {k} = MISSING\\n";')
        else: A(f'                    out += "  {k} = {value_hex(v)} [{t["src_main"].get(k)}]\\n";')
    for k in cur_b:
        v=t['bones'].get(k)
        if v is None: A(f'                    out += "  Bones::{k} = MISSING\\n";')
        else: A(f'                    out += "  Bones::{k} = {value_hex(v)} [{t["src_bones"].get(k)}]\\n";')
    A("                    break;")
A("                default: break;")
A("                }")
A("            }")
A("        }")
A('        out += "SOURCES SCANNED:\\n";')
for p in [P_NV1,P_OFF,P_OB56,P_AIM]:
    A(f'        out += "  {p.replace(chr(92), "/")}\\n";')
A("        return out;")
A("    }")
A("")
A("    inline void WriteOffsetSummaryLog(const char* path)")
A("    {")
A("        std::ofstream f(path, std::ios::binary | std::ios::trunc);")
A("        if (!f) return;")
A("        f << BuildOffsetSummary(true);")
A("    }")
A("")
A("} // namespace NullOffsets")

OUT.write_text("\n".join(lines)+"\n", encoding="utf-8")
print("wrote", OUT, "lines", len(lines))
for ns,t in targets.items():
    r,tot=dump_counts(t)
    miss=[k for k in cur_m if t['main'].get(k) is None]+['Bones::'+k for k in cur_b if t['bones'].get(k) is None]
    print(ns, f"{r}/{tot}", "missing:", miss if len(miss)<30 else str(len(miss))+" fields")



