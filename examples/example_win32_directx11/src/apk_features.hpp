#pragma once

#include "apk_bridge.h"

#include <unordered_map>
#include <utility>
#include <vector>

namespace apk {
    // AIM / MAXXKILL
    inline bool enableFunctions = false;   // 102
    inline bool aimkillSend = false;       // 1070
    inline bool aimkillSafe = false;       // 1072
    inline bool aimkillHitObject = false;  // 1073
    inline bool autoSwitch = false;        // 5680
    inline bool coverHit = false;          // 1307
    inline bool target360 = false;         // 59926

    // MISC / MOVEMENT
    inline bool riseUp = false;            // 111
    inline bool flyX80 = false;            // 88480
    inline bool tpAnywhere = false;        // 7701
    inline bool autoTeleport = false;      // 59910
    inline int autoTeleportType = 0;       // 59914 (0 = Map Mark, 1 = Enemy)
    inline bool speedBoost = false;        // 59911

    // LOOK CHANGER
    struct LookPresetUi { int id; const char* name; bool on; };
    inline LookPresetUi kLookPresetsUi[] = {
        { 99991,  "Dreamspace",      false },
        { 99992,  "Rampage",         false },
        { 99993,  "Itachi",          false },
        { 99994,  "Midnight Ace",    false },
        { 99995,  "Aurora",          false },
        { 99996,  "Naruto's Ascent", false },
        { 99997,  "Last Paradox",    false },
        { 99998,  "Frostfire",       false },
        { 99999,  "Scorpio",         false },
        { 999910, "Devil Trigger",   false },
        { 999911, "Cannibal Havoc",  false },
    };

    inline char bridgeHost[64] = "127.0.0.1";

    inline constexpr int kAutoTeleportTypeId = 59914;
    inline constexpr int kAutoTeleportId = 59910;

    // AimKill strength (1..3), driven by the red slider in AIMKILL.
    // 1 = Aimkill Send only, 2 = + Aimkill Safe, 3 = + Aimkill HitObject.
    inline int aimKillLevel = 1;

    struct FeatureEntry { int id; bool* flag; };
    inline FeatureEntry kFeatureEntries[] = {
        { 102,   &enableFunctions },
        { 1070,  &aimkillSend },
        { 1072,  &aimkillSafe },
        { 1073,  &aimkillHitObject },
        { 5680,  &autoSwitch },
        { 1307,  &coverHit },
        { 59926, &target360 },
        { 111,   &riseUp },
        { 88480, &flyX80 },
        { 7701,  &tpAnywhere },
        { 59910, &autoTeleport },
        { 59911, &speedBoost },
    };

    inline std::unordered_map<int, int> lastSent;

    inline void SendFeature(int id, int value) {
        ApkBridge_SetFeature(id, value);
        lastSent[id] = value;
    }

    // Applies the 1..3 AimKill strength to the verified AimKill feature ids.
    // Level 1 keeps Aimkill Send on, 2 adds Aimkill Safe, 3 adds Aimkill HitObject.
    inline void ApplyAimKillLevel(int level) {
        if (level < 1) level = 1;
        if (level > 3) level = 3;
        aimKillLevel = level;
        aimkillSend = true;
        aimkillSafe = (level >= 2);
        aimkillHitObject = (level >= 3);
        SendFeature(1070, 1);
        SendFeature(1072, aimkillSafe ? 1 : 0);
        SendFeature(1073, aimkillHitObject ? 1 : 0);
    }

    inline void PrimeFeatureState() {
        if (!lastSent.empty()) return;
        for (const auto& e : kFeatureEntries) {
            lastSent[e.id] = *e.flag ? 1 : 0;
        }
        lastSent[kAutoTeleportTypeId] = autoTeleportType;
        for (const auto& p : kLookPresetsUi) {
            lastSent[p.id] = p.on ? 1 : 0;
        }
    }
}

inline void SyncAllApkFeatures() {
    apk::PrimeFeatureState();

    std::vector<std::pair<int, int>> items;
    items.reserve(1 + IM_ARRAYSIZE(apk::kFeatureEntries) + IM_ARRAYSIZE(apk::kLookPresetsUi));

    items.emplace_back(apk::kAutoTeleportTypeId, apk::autoTeleportType);
    apk::lastSent[apk::kAutoTeleportTypeId] = apk::autoTeleportType;

    for (const auto& e : apk::kFeatureEntries) {
        const int value = *e.flag ? 1 : 0;
        items.emplace_back(e.id, value);
        apk::lastSent[e.id] = value;
    }
    for (const auto& p : apk::kLookPresetsUi) {
        const int value = p.on ? 1 : 0;
        items.emplace_back(p.id, value);
        apk::lastSent[p.id] = value;
    }

    ApkBridge_SyncAll(items);
}

inline void ApkToggle(const char* label, const char* description, bool* v, int featId) {
    if (edited::Checkbox2Compact(label, description, v, 40.0f)) {
        if (featId == apk::kAutoTeleportId && *v) {
            apk::SendFeature(apk::kAutoTeleportTypeId, apk::autoTeleportType ? 1 : 0);
        }
        apk::SendFeature(featId, *v ? 1 : 0);
    }
}

inline void ApkLookToggle(int index) {
    auto& preset = apk::kLookPresetsUi[index];
    if (!edited::Checkbox2Compact(preset.name, nullptr, &preset.on, 32.0f)) return;

    if (preset.on) {
        for (int j = 0; j < (int)IM_ARRAYSIZE(apk::kLookPresetsUi); ++j) {
            if (j == index) continue;
            auto& other = apk::kLookPresetsUi[j];
            if (other.on) {
                other.on = false;
                apk::SendFeature(other.id, 0);
            }
        }
    }
    apk::SendFeature(preset.id, preset.on ? 1 : 0);
}

inline void SyncApkHotkeys() {
    apk::PrimeFeatureState();

    for (const auto& e : apk::kFeatureEntries) {
        const int want = *e.flag ? 1 : 0;
        auto it = apk::lastSent.find(e.id);
        if (it != apk::lastSent.end() && it->second == want) continue;

        if (e.id == apk::kAutoTeleportId && want == 1) {
            apk::SendFeature(apk::kAutoTeleportTypeId, apk::autoTeleportType ? 1 : 0);
        }
        apk::SendFeature(e.id, want);
    }

    auto typeIt = apk::lastSent.find(apk::kAutoTeleportTypeId);
    if (typeIt == apk::lastSent.end() || typeIt->second != apk::autoTeleportType) {
        apk::SendFeature(apk::kAutoTeleportTypeId, apk::autoTeleportType);
    }

    for (int i = 0; i < (int)IM_ARRAYSIZE(apk::kLookPresetsUi); ++i) {
        auto& preset = apk::kLookPresetsUi[i];
        const int want = preset.on ? 1 : 0;
        auto it = apk::lastSent.find(preset.id);
        if (it != apk::lastSent.end() && it->second == want) continue;

        if (want == 1) {
            for (int j = 0; j < (int)IM_ARRAYSIZE(apk::kLookPresetsUi); ++j) {
                if (j == i) continue;
                auto& other = apk::kLookPresetsUi[j];
                if (other.on) {
                    other.on = false;
                    apk::SendFeature(other.id, 0);
                }
            }
        }
        apk::SendFeature(preset.id, want);
    }
}

inline void ApkBridge_Tick() {
    static bool wasConnected = false;
    static bool wasSessionActive = false;

    const bool connected = ApkBridge_IsConnected();
    const bool sessionActive = ApkBridge_IsSessionActive();

    if (connected && sessionActive && (!wasConnected || !wasSessionActive)) {
        SyncAllApkFeatures();
    }

    wasConnected = connected;
    wasSessionActive = sessionActive;

    SyncApkHotkeys();
}

inline void RenderApkBridgeControls() {
    const ImVec4 statusColor = ApkBridge_IsConnected()
        ? ImVec4(0.30f, 0.90f, 0.45f, 1.0f)
        : ImVec4(0.95f, 0.65f, 0.20f, 1.0f);

    ImGui::TextColored(statusColor, "APK Lib: %s", ApkBridge_StatusText());

    const float host_width = ImGui::GetContentRegionAvail().x - 96.0f;
    ImGui::InputTextEx("##apk_host", NULL, apk::bridgeHost, (int)sizeof(apk::bridgeHost), ImVec2(host_width, 32.0f), 0, NULL, NULL);
    ImGui::SameLine();
    if (ImGui::Button("Reconnect", ImVec2(88.0f, 32.0f))) {
        ApkBridge_SetHost(apk::bridgeHost);
        ApkBridge_Reconnect();
        SyncAllApkFeatures();
    }
}
