#pragma once

#include "imgui.h"
#include "null_theme.h"

namespace NullWidgets
{
    const char* VkToLabel(int vk);
    // True when at least one toggle/check row is currently ON.
    bool AnyEnabledItem();
    // Small green click burst spawned when a toggle is switched ON.
    void DrawClickBursts(ImDrawList* dl);
    void StartRebind(NullUIState& state, int* keySlot, const char* label);
    void UpdateRebind(NullUIState& state, bool wantTextInput);

    // Custom vector icons matching hex-cused-engine-ui
    void DrawShuriken(ImDrawList* dl, ImVec2 center, float radius, float angle, ImU32 col, bool solid = false);
    void DrawEyeIcon(ImDrawList* dl, ImVec2 center, float radius, ImU32 col);
    void DrawToriiIcon(ImDrawList* dl, ImVec2 center, float size, ImU32 col);
    void DrawGearIcon(ImDrawList* dl, ImVec2 center, float radius, ImU32 col);
    void DrawKeyIcon(ImDrawList* dl, ImVec2 center, float size, ImU32 col);
    void DrawSpeakerIcon(ImDrawList* dl, ImVec2 center, float size, ImU32 col, bool muted);
    void DrawBoltIcon(ImDrawList* dl, ImVec2 center, float size, ImU32 col);
    void DrawSetupIcon(ImDrawList* dl, ImVec2 center, float size, ImU32 col);
    void DrawHexIcon(ImDrawList* dl, ImVec2 center, float radius, ImU32 col);

    // Stylized brush-slanted "NULL CHEATS" wordmark
    void DrawBrandTitle(ImDrawList* dl, ImVec2 pos, float fontSize, ImFont* font, ImU32 col, bool showAccentSlash = true);

    // Vector fallback for torii gate
    void DrawToriiGateBackdrop(ImDrawList* dl, ImVec2 bottomRight, float scale, ImU32 col);

    // Top-right window controls (- and X, optional thunder/mute)
    // Returns: 0 = none, 1 = minimize, 2 = close
    int DrawWindowControls(ImDrawList* dl, ImVec2 topRight, float height, bool showSoundControls, NullUIState& state, const ImVec4& accent);

    // Signature pin-bar toggle row (supports optional inline keybind + color swatch)
    bool ToggleRow(const char* id, const char* label, bool* value, const ImVec4& accent,
                   float width, const char* badgeText = nullptr,
                   float* color4 = nullptr, bool forceActiveBorder = false,
                   NullUIState* state = nullptr, int* keybindSlot = nullptr,
                   bool alwaysShowKeyBadge = false);

    // Cycling selector row
    bool SelectorRow(const char* id, const char* label, const char* const* options, int optionCount,
                     int* currentIndex, const ImVec4& accent, float width,
                     bool highlightActive = true);

    // Standalone clickable keybind row
    bool KeybindRow(const char* id, const char* label, int* keySlot, const ImVec4& accent,
                    float width, NullUIState& state);

    // Color picker row
    bool ColorRow(const char* id, const char* label, float color4[4], const ImVec4& accent,
                  float width, bool showAlpha = true);

    // Float slider card matching hex-cused-engine-ui
    bool SliderCardF(const char* id, const char* label, float* value, float minV, float maxV,
                     const ImVec4& accent, float width, const char* fmt = "%.1f");

    // Int slider card matching hex-cused-engine-ui
    bool SliderCardI(const char* id, const char* label, int* value, int minV, int maxV,
                     const ImVec4& accent, float width, const char* fmt = "%d");

    // Outlined accent button (ModeButton / ActionButton)
    bool ActionButton(const char* id, const char* label, const ImVec4& accent, ImVec2 size, bool highlight = false);

    // Login button style
    bool LoginButton(const char* id, const char* label, const ImVec4& accent, ImVec2 size, bool subtle = false);

    // Compact horizontal sub-tab pill button
    bool SubTabButton(const char* id, const char* label, bool active, const ImVec4& accent, ImVec2 size);

    // Section heading with accent bar
    void SectionHeader(ImDrawList* dl, ImFont* font, const char* title, const char* tag, ImVec2 pos, const ImVec4& accent);

    // Small red dot used to mark missing / unfinished functions (unclickable rows).
    void DrawMissingDot(ImDrawList* dl, ImVec2 center);

    // Key-value telemetry card row
    void TelemetryLine(ImDrawList* dl, ImFont* font, const char* key, const char* val, ImU32 valCol, ImVec2 pos, float width);

    // Task 5: real ImGui Checkbox / SliderFloat / SliderInt based rows (styled cards)
    bool CheckRow(const char* id, const char* label, bool* value, const ImVec4& accent, float width,
                  bool disabled = false, const char* disabledTag = nullptr);
    // NULL V1 style toggle row: label on the left, pill switch on the right.
    // Enabled rows/track highlight green; the rest of the UI keeps the accent.
    bool V1ToggleRow(const char* id, const char* label, bool* value, const ImVec4& accent, float width);
    bool SliderRowF(const char* id, const char* label, float* value, float minV, float maxV,
                    const ImVec4& accent, float width, const char* fmt = "%.0f", const char* suffix = nullptr,
                    bool disabled = false, const char* disabledTag = nullptr);
    bool SliderRowI(const char* id, const char* label, int* value, int minV, int maxV,
                    const ImVec4& accent, float width, const char* fmt = "%d", const char* suffix = nullptr,
                    bool disabled = false, const char* disabledTag = nullptr);

    // Task 3/4/5: ImGui::BeginCombo dropdown row. Returns true when selection changed.
    bool DropdownRow(const char* id, const char* label, const char* const* options, int optionCount,
                     int* currentIndex, const ImVec4& accent, float width, bool disabled = false);
}
