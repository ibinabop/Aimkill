#include "null_widgets.h"
#include "null_audio.h"

#include "imgui_internal.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace NullWidgets
{
    // Callers pass ids like "##lx_x"; ImGui treats a label beginning with "##" as
    // hidden, but "####..." would leak visible text. Normalize to exactly one "##".
    static std::string HiddenId(const char* id)
    {
        std::string s = id ? id : "";
        while (s.size() >= 2 && s[0] == '#' && s[1] == '#') s.erase(0, 2);
        return std::string("##") + s;
    }

    const char* VkToLabel(int vk)
    {
        if (vk <= 0) return "NONE";
        if (vk >= 'A' && vk <= 'Z')
        {
            static char chBuf[2];
            chBuf[0] = static_cast<char>(vk);
            chBuf[1] = '\0';
            return chBuf;
        }
        if (vk >= '0' && vk <= '9')
        {
            static char numBuf[2];
            numBuf[0] = static_cast<char>(vk);
            numBuf[1] = '\0';
            return numBuf;
        }
        if (vk >= VK_F1 && vk <= VK_F12)
        {
            static char fBuf[4];
            std::snprintf(fBuf, sizeof(fBuf), "F%d", (vk - VK_F1) + 1);
            return fBuf;
        }
        if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9)
        {
            static char npBuf[6];
            std::snprintf(npBuf, sizeof(npBuf), "NP%d", vk - VK_NUMPAD0);
            return npBuf;
        }

        switch (vk)
        {
        case VK_LBUTTON:   return "M1";
        case VK_RBUTTON:   return "M2";
        case VK_MBUTTON:   return "M3";
        case VK_XBUTTON1:  return "M4";
        case VK_XBUTTON2:  return "M5";
        case VK_SPACE:     return "SPC";
        case VK_TAB:       return "TAB";
        case VK_CAPITAL:   return "CAPS";
        case VK_SHIFT:
        case VK_LSHIFT:    return "LSHF";
        case VK_RSHIFT:    return "RSHF";
        case VK_CONTROL:
        case VK_LCONTROL:  return "LCTL";
        case VK_RCONTROL:  return "RCTL";
        case VK_MENU:
        case VK_LMENU:     return "LALT";
        case VK_RMENU:     return "RALT";
        case VK_INSERT:    return "INS";
        case VK_DELETE:    return "DEL";
        case VK_HOME:      return "HOME";
        case VK_END:       return "END";
        case VK_PRIOR:     return "PGUP";
        case VK_NEXT:      return "PGDN";
        case VK_LEFT:      return "LEFT";
        case VK_RIGHT:     return "RGHT";
        case VK_UP:        return "UP";
        case VK_DOWN:      return "DOWN";
        case VK_OEM_3:     return "`";
        case VK_OEM_MINUS: return "-";
        case VK_OEM_PLUS:  return "=";
        case VK_OEM_4:     return "[";
        case VK_OEM_6:     return "]";
        case VK_OEM_1:     return ";";
        case VK_OEM_7:     return "'";
        case VK_OEM_COMMA: return ",";
        case VK_OEM_PERIOD:return ".";
        case VK_OEM_2:     return "/";
        case VK_RETURN:    return "ENT";
        default:
        {
            static char hexBuf[8];
            std::snprintf(hexBuf, sizeof(hexBuf), "0x%02X", vk);
            return hexBuf;
        }
        }
    }

    void StartRebind(NullUIState& state, int* keySlot, const char* label)
    {
        if (!keySlot) return;
        state.rebindingKeyPtr     = keySlot;
        state.rebindingLabel      = label ? label : "Key";
        state.waitReleaseOnRebind = true;
        state.ShowToast("Press a key for " + state.rebindingLabel + " (ESC cancel, Backspace clear)");
    }

    void UpdateRebind(NullUIState& state, bool wantTextInput)
    {
        if (!state.rebindingKeyPtr || wantTextInput)
            return;

        if (state.waitReleaseOnRebind)
        {
            if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0 &&
                (GetAsyncKeyState(VK_RBUTTON) & 0x8000) == 0)
            {
                state.waitReleaseOnRebind = false;
            }
            return;
        }

        if (GetAsyncKeyState(VK_ESCAPE) & 0x8000)
        {
            state.rebindingKeyPtr = nullptr;
            state.ShowToast("Rebind cancelled");
            return;
        }

        if ((GetAsyncKeyState(VK_BACK) & 0x8000) || (GetAsyncKeyState(VK_DELETE) & 0x8000))
        {
            *state.rebindingKeyPtr = 0;
            state.rebindingKeyPtr  = nullptr;
            state.ShowToast(state.rebindingLabel + " key cleared");
            return;
        }

        for (int vk = 0x04; vk <= 0xDE; ++vk)
        {
            if (vk == VK_ESCAPE || vk == VK_BACK || vk == VK_DELETE) continue;
            if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU) continue;
            if (GetAsyncKeyState(vk) & 0x8000)
            {
                *state.rebindingKeyPtr = vk;
                state.rebindingKeyPtr  = nullptr;
                state.ShowToast(state.rebindingLabel + " bound to [" + VkToLabel(vk) + "]");
                return;
            }
        }
    }

    void DrawShuriken(ImDrawList* dl, ImVec2 c, float r, float angle, ImU32 col, bool solid)
    {
        constexpr int kPoints = 8;
        ImVec2 pts[kPoints];
        for (int i = 0; i < kPoints; ++i)
        {
            float a = angle + i * (3.14159265f / 4.0f);
            float rad = (i % 2 == 0) ? r : r * 0.28f;
            pts[i] = ImVec2(c.x + std::cos(a) * rad, c.y + std::sin(a) * rad);
        }

        if (solid)
        {
            for (int i = 0; i < 4; ++i)
            {
                ImVec2 tip  = pts[i * 2];
                ImVec2 prev = pts[(i * 2 + 7) % 8];
                ImVec2 next = pts[(i * 2 + 1) % 8];
                dl->AddTriangleFilled(tip, prev, c, col);
                dl->AddTriangleFilled(tip, c, next, col);
            }
            dl->AddCircleFilled(c, r * 0.16f, IM_COL32(12, 11, 13, 255), 12);
        }
        else
        {
            dl->AddPolyline(pts, kPoints, col, ImDrawFlags_Closed, (std::max)(1.2f, r * 0.11f));
            dl->AddCircle(c, r * 0.18f, col, 12, (std::max)(1.0f, r * 0.09f));
        }
    }

    void DrawEyeIcon(ImDrawList* dl, ImVec2 c, float r, ImU32 col)
    {
        const float w = r * 1.15f;
        const float h = r * 0.62f;
        dl->AddBezierCubic(
            ImVec2(c.x - w, c.y),
            ImVec2(c.x - w * 0.45f, c.y - h * 1.25f),
            ImVec2(c.x + w * 0.45f, c.y - h * 1.25f),
            ImVec2(c.x + w, c.y), col, 1.6f, 16);
        dl->AddBezierCubic(
            ImVec2(c.x - w, c.y),
            ImVec2(c.x - w * 0.45f, c.y + h * 1.25f),
            ImVec2(c.x + w * 0.45f, c.y + h * 1.25f),
            ImVec2(c.x + w, c.y), col, 1.6f, 16);
        dl->AddCircleFilled(c, r * 0.30f, col, 14);
    }

    void DrawToriiIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 col)
    {
        float t = (std::max)(1.4f, s * 0.10f);
        dl->AddLine(ImVec2(c.x - s * 0.62f, c.y - s * 0.45f), ImVec2(c.x + s * 0.62f, c.y - s * 0.45f), col, t * 1.2f);
        dl->AddLine(ImVec2(c.x - s * 0.70f, c.y - s * 0.56f), ImVec2(c.x - s * 0.56f, c.y - s * 0.44f), col, t);
        dl->AddLine(ImVec2(c.x + s * 0.70f, c.y - s * 0.56f), ImVec2(c.x + s * 0.56f, c.y - s * 0.44f), col, t);
        dl->AddLine(ImVec2(c.x - s * 0.48f, c.y - s * 0.18f), ImVec2(c.x + s * 0.48f, c.y - s * 0.18f), col, t * 0.9f);
        dl->AddLine(ImVec2(c.x - s * 0.32f, c.y - s * 0.44f), ImVec2(c.x - s * 0.36f, c.y + s * 0.54f), col, t);
        dl->AddLine(ImVec2(c.x + s * 0.32f, c.y - s * 0.44f), ImVec2(c.x + s * 0.36f, c.y + s * 0.54f), col, t);
        dl->AddRectFilled(ImVec2(c.x - s * 0.08f, c.y - s * 0.42f), ImVec2(c.x + s * 0.08f, c.y - s * 0.18f), col);
    }

    void DrawGearIcon(ImDrawList* dl, ImVec2 c, float r, ImU32 col)
    {
        constexpr int kTeeth = 8;
        float innerR = r * 0.66f;
        float outerR = r * 0.96f;
        for (int i = 0; i < kTeeth; ++i)
        {
            float a = i * (6.2831853f / kTeeth);
            float da = 0.22f;
            ImVec2 p0(c.x + std::cos(a - da) * innerR, c.y + std::sin(a - da) * innerR);
            ImVec2 p1(c.x + std::cos(a - da * 0.7f) * outerR, c.y + std::sin(a - da * 0.7f) * outerR);
            ImVec2 p2(c.x + std::cos(a + da * 0.7f) * outerR, c.y + std::sin(a + da * 0.7f) * outerR);
            ImVec2 p3(c.x + std::cos(a + da) * innerR, c.y + std::sin(a + da) * innerR);
            dl->AddQuadFilled(p0, p1, p2, p3, col);
        }
        dl->AddCircleFilled(c, innerR * 1.06f, col, 16);
        dl->AddCircleFilled(c, r * 0.34f, IM_COL32(10, 9, 10, 255), 14);
    }

    void DrawSetupIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 col)
    {
        float w = s * 0.56f;
        float h = s * 0.36f;
        dl->AddRect(ImVec2(c.x - w, c.y - h - 1.5f), ImVec2(c.x + w, c.y + h - 1.5f), col, 1.0f, 0, 1.4f);
        dl->AddLine(ImVec2(c.x, c.y + h - 1.5f), ImVec2(c.x, c.y + h + 2.5f), col, 1.4f);
        dl->AddLine(ImVec2(c.x - w * 0.55f, c.y + h + 2.5f), ImVec2(c.x + w * 0.55f, c.y + h + 2.5f), col, 1.5f);
    }

    void DrawHexIcon(ImDrawList* dl, ImVec2 c, float r, ImU32 col)
    {
        ImVec2 pts[6];
        for (int i = 0; i < 6; ++i)
        {
            float a = -1.5707963f + i * (6.2831853f / 6.0f);
            pts[i] = ImVec2(c.x + std::cos(a) * r, c.y + std::sin(a) * r);
        }
        dl->AddPolyline(pts, 6, col, ImDrawFlags_Closed, 1.4f);
        dl->AddCircleFilled(c, r * 0.32f, col, 10);
    }

    void DrawKeyIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 col)
    {
        ImVec2 head(c.x - s * 0.26f, c.y + s * 0.22f);
        dl->AddCircle(head, s * 0.24f, col, 14, 1.8f);
        ImVec2 tip(c.x + s * 0.42f, c.y - s * 0.36f);
        dl->AddLine(ImVec2(head.x + s * 0.16f, head.y - s * 0.14f), tip, col, 1.8f);
        dl->AddLine(ImVec2(tip.x - s * 0.10f, tip.y + s * 0.08f), ImVec2(tip.x + s * 0.03f, tip.y + s * 0.20f), col, 1.6f);
        dl->AddLine(ImVec2(tip.x - s * 0.22f, tip.y + s * 0.18f), ImVec2(tip.x - s * 0.10f, tip.y + s * 0.30f), col, 1.6f);
    }

    void DrawSpeakerIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 col, bool muted)
    {
        ImVec2 boxMin(c.x - s * 0.50f, c.y - s * 0.22f);
        ImVec2 boxMax(c.x - s * 0.18f, c.y + s * 0.22f);
        dl->AddRectFilled(boxMin, boxMax, col);
        dl->AddTriangleFilled(
            ImVec2(c.x - s * 0.20f, c.y - s * 0.20f),
            ImVec2(c.x + s * 0.14f, c.y - s * 0.48f),
            ImVec2(c.x + s * 0.14f, c.y + s * 0.48f), col);
        dl->AddTriangleFilled(
            ImVec2(c.x - s * 0.20f, c.y - s * 0.20f),
            ImVec2(c.x + s * 0.14f, c.y + s * 0.48f),
            ImVec2(c.x - s * 0.20f, c.y + s * 0.20f), col);

        if (muted)
        {
            dl->AddLine(ImVec2(c.x + s * 0.26f, c.y - s * 0.24f), ImVec2(c.x + s * 0.58f, c.y + s * 0.24f), col, 1.6f);
            dl->AddLine(ImVec2(c.x + s * 0.58f, c.y - s * 0.24f), ImVec2(c.x + s * 0.26f, c.y + s * 0.24f), col, 1.6f);
        }
        else
        {
            dl->PathArcTo(ImVec2(c.x + s * 0.12f, c.y), s * 0.28f, -0.75f, 0.75f, 10);
            dl->PathStroke(col, 0, 1.4f);
            dl->PathArcTo(ImVec2(c.x + s * 0.12f, c.y), s * 0.46f, -0.72f, 0.72f, 12);
            dl->PathStroke(col, 0, 1.3f);
        }
    }

    void DrawBoltIcon(ImDrawList* dl, ImVec2 c, float s, ImU32 col)
    {
        ImVec2 pts[] = {
            ImVec2(c.x + s * 0.08f, c.y - s * 0.55f),
            ImVec2(c.x - s * 0.34f, c.y + s * 0.06f),
            ImVec2(c.x + s * 0.02f, c.y + s * 0.06f),
            ImVec2(c.x - s * 0.12f, c.y + s * 0.55f),
            ImVec2(c.x + s * 0.34f, c.y - s * 0.08f),
            ImVec2(c.x - s * 0.02f, c.y - s * 0.08f),
        };
        dl->AddConvexPolyFilled(pts, 3, col);
        dl->AddTriangleFilled(pts[2], pts[3], pts[4], col);
        dl->AddTriangleFilled(pts[0], pts[2], pts[4], col);
    }

    void DrawBrandTitle(ImDrawList* dl, ImVec2 pos, float fontSize, ImFont* font, ImU32 col, bool showAccentSlash)
    {
        if (!font)
            font = ImGui::GetFont();

        const char* text = NullTheme::kBrandText;
        const int vtxStart = dl->VtxBuffer.Size;
        dl->AddText(font, fontSize, pos, col, text);
        const int vtxEnd = dl->VtxBuffer.Size;

        const float midY = pos.y + fontSize * 0.55f;
        for (int i = vtxStart; i < vtxEnd; ++i)
        {
            ImVec2& p = dl->VtxBuffer[i].pos;
            p.x += (midY - p.y) * 0.24f;
        }

        if (showAccentSlash)
        {
            ImVec2 sz = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, text);
            dl->AddLine(
                ImVec2(pos.x + sz.x * 0.14f, pos.y + fontSize * 0.88f),
                ImVec2(pos.x + sz.x * 0.22f, pos.y + fontSize * 0.12f),
                IM_COL32(10, 10, 12, 165), 1.6f);
            dl->AddLine(
                ImVec2(pos.x + sz.x * 0.72f, pos.y + fontSize * 0.86f),
                ImVec2(pos.x + sz.x * 0.80f, pos.y + fontSize * 0.16f),
                IM_COL32(10, 10, 12, 150), 1.4f);
        }
    }

    void DrawToriiGateBackdrop(ImDrawList* dl, ImVec2 br, float scale, ImU32 col)
    {
        ImVec2 c(br.x - 105.0f * scale, br.y - 90.0f * scale);
        float t = 2.2f * scale;
        dl->AddLine(ImVec2(c.x - 75 * scale, c.y - 58 * scale), ImVec2(c.x + 75 * scale, c.y - 58 * scale), col, t * 1.4f);
        dl->AddLine(ImVec2(c.x - 62 * scale, c.y - 46 * scale), ImVec2(c.x + 62 * scale, c.y - 46 * scale), col, t);
        dl->AddLine(ImVec2(c.x - 54 * scale, c.y - 24 * scale), ImVec2(c.x + 54 * scale, c.y - 24 * scale), col, t * 1.1f);
        dl->AddLine(ImVec2(c.x - 38 * scale, c.y - 46 * scale), ImVec2(c.x - 42 * scale, c.y + 72 * scale), col, t * 1.3f);
        dl->AddLine(ImVec2(c.x + 38 * scale, c.y - 46 * scale), ImVec2(c.x + 42 * scale, c.y + 72 * scale), col, t * 1.3f);
        dl->AddRect(ImVec2(c.x - 9 * scale, c.y - 46 * scale), ImVec2(c.x + 9 * scale, c.y - 24 * scale), col, 0.0f, 0, t);
    }

    int DrawWindowControls(ImDrawList* dl, ImVec2 topRight, float height, bool showSoundControls, NullUIState& state, const ImVec4& accent)
    {
        int action = 0;
        const float btnW = 28.0f;
        const float btnH = 24.0f;
        const float y = topRight.y + (height - btnH) * 0.5f;

        // Close (X)
        ImVec2 closePos(topRight.x - btnW - 8.0f, y);
        ImGui::SetCursorScreenPos(closePos);
        ImGui::InvisibleButton("##lx_win_close", ImVec2(btnW, btnH));
        bool closeHov = ImGui::IsItemHovered();
        if (ImGui::IsItemClicked()) action = 2;

        ImU32 closeCol = closeHov ? NullTheme::U32(accent) : NullTheme::U32(NullTheme::TextBright());
        ImVec2 cc(closePos.x + btnW * 0.5f, closePos.y + btnH * 0.5f);
        dl->AddLine(ImVec2(cc.x - 5.0f, cc.y - 5.0f), ImVec2(cc.x + 5.0f, cc.y + 5.0f), closeCol, 2.0f);
        dl->AddLine(ImVec2(cc.x + 5.0f, cc.y - 5.0f), ImVec2(cc.x - 5.0f, cc.y + 5.0f), closeCol, 2.0f);

        // Minimize (-)
        ImVec2 minPos(closePos.x - btnW - 4.0f, y);
        ImGui::SetCursorScreenPos(minPos);
        ImGui::InvisibleButton("##lx_win_min", ImVec2(btnW, btnH));
        bool minHov = ImGui::IsItemHovered();
        if (ImGui::IsItemClicked()) action = 1;

        ImU32 minCol = minHov ? NullTheme::U32(NullTheme::TextBright()) : NullTheme::U32(NullTheme::TextMuted());
        ImVec2 mc(minPos.x + btnW * 0.5f, minPos.y + btnH * 0.5f + 1.0f);
        dl->AddLine(ImVec2(mc.x - 5.2f, mc.y), ImVec2(mc.x + 5.2f, mc.y), minCol, 2.0f);

        if (showSoundControls)
        {
            ImVec2 sndPos(minPos.x - btnW - 6.0f, y);
            ImGui::SetCursorScreenPos(sndPos);
            ImGui::InvisibleButton("##lx_storm_mute", ImVec2(btnW, btnH));
            bool sndHov = ImGui::IsItemHovered();
            if (ImGui::IsItemClicked())
            {
                state.soundEnabled = !state.soundEnabled;
                StormAudio::SetMuted(!state.soundEnabled);
                state.SetLoginStatus(state.soundEnabled ? "Thunder audio enabled" : "Thunder audio muted");
            }
            if (sndHov)
                ImGui::SetTooltip(state.soundEnabled ? "Mute storm sound (M)" : "Unmute storm sound (M)");

            ImU32 sndCol = state.soundEnabled
                ? (sndHov ? NullTheme::U32(NullTheme::TextBright()) : NullTheme::U32(NullTheme::TextMuted()))
                : IM_COL32(180, 75, 95, 220);
            DrawSpeakerIcon(dl, ImVec2(sndPos.x + btnW * 0.5f, sndPos.y + btnH * 0.5f), 12.5f, sndCol, !state.soundEnabled);

            ImVec2 boltPos(sndPos.x - btnW - 2.0f, y);
            ImGui::SetCursorScreenPos(boltPos);
            ImGui::InvisibleButton("##lx_storm_bolt", ImVec2(btnW, btnH));
            bool boltHov = ImGui::IsItemHovered();
            if (ImGui::IsItemClicked())
            {
                state.nextLightningTimer = 0.0f;
                state.SetLoginStatus("Thunder strike!");
            }
            if (boltHov)
                ImGui::SetTooltip("Trigger lightning & thunder (T)");

            ImU32 boltCol = boltHov ? IM_COL32(255, 240, 190, 255) : NullTheme::U32(NullTheme::TextSubtle());
            DrawBoltIcon(dl, ImVec2(boltPos.x + btnW * 0.5f, boltPos.y + btnH * 0.5f), 12.0f, boltCol);
        }

        return action;
    }

    static void DrawPinToggle(ImDrawList* dl, ImVec2 rightAnchor, float height, bool active, const ImVec4& accent)
    {
        const float trackW = 28.0f;
        const float cy = rightAnchor.y + height * 0.5f;
        const float x0 = rightAnchor.x - trackW;
        const float x1 = rightAnchor.x;

        ImU32 railCol = active ? NullTheme::U32(accent) : NullTheme::U32(NullTheme::ToggleOff());
        ImU32 knobCol = active ? NullTheme::U32(accent) : IM_COL32(155, 154, 162, 255);

        if (active)
        {
            dl->AddRectFilled(
                ImVec2(x1 - 9.0f, cy - 9.0f),
                ImVec2(x1 + 3.0f, cy + 9.0f),
                NullTheme::WithAlpha(accent, 0.22f), 6.0f);
        }

        dl->AddRectFilled(ImVec2(x0, cy - 1.5f), ImVec2(x1, cy + 1.5f), railCol, 1.5f);
        const float kx = active ? (x1 - 6.0f) : (x0 + 2.0f);
        dl->AddRectFilled(ImVec2(kx, cy - 6.5f), ImVec2(kx + 7.5f, cy + 6.5f), knobCol, 2.5f);
    }

    bool ToggleRow(const char* id, const char* label, bool* value, const ImVec4& accent,
                   float width, const char* badgeText, float* color4, bool forceActiveBorder,
                   NullUIState* state, int* keybindSlot, bool alwaysShowKeyBadge)
    {
        const float h = 38.0f;
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImVec2 maxPos(pos.x + width, pos.y + h);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        const bool isRebinding = (state && keybindSlot && state->rebindingKeyPtr == keybindSlot);
        const char* activeBadge = badgeText;
        if (isRebinding)
            activeBadge = "...";
        else if (keybindSlot && (*keybindSlot > 0 || alwaysShowKeyBadge))
            activeBadge = VkToLabel(*keybindSlot);

        float swatchRight = maxPos.x - 54.0f;
        ImVec2 swatchMin(swatchRight - 16.0f, pos.y + (h - 16.0f) * 0.5f);
        ImVec2 swatchMax(swatchRight, pos.y + (h + 16.0f) * 0.5f);

        bool badgeClicked = false;
        bool badgeHovered = false;
        ImVec2 badgeMin(0, 0), badgeMax(0, 0);
        if (state && keybindSlot && activeBadge && activeBadge[0] != '\0')
        {
            ImVec2 bSz = ImGui::CalcTextSize(activeBadge);
            float rightX = color4 ? (swatchMin.x - 16.0f) : (maxPos.x - 52.0f);
            float bx0 = rightX - (std::max)(bSz.x, 26.0f) - 6.0f;
            badgeMin = ImVec2(bx0, pos.y + 7.0f);
            badgeMax = ImVec2(rightX + 4.0f, maxPos.y - 7.0f);

            std::string bId = std::string(id) + "_key";
            ImGui::SetCursorScreenPos(badgeMin);
            ImGui::InvisibleButton(bId.c_str(), ImVec2(badgeMax.x - badgeMin.x, badgeMax.y - badgeMin.y));
            badgeHovered = ImGui::IsItemHovered();
            if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
            {
                StartRebind(*state, keybindSlot, label);
                badgeClicked = true;
            }
            if (badgeHovered)
                ImGui::SetTooltip(isRebinding ? "Press any key (ESC cancel, Backspace clear)" : "Click to bind/change key");
        }

        bool swatchClicked = false;
        if (color4)
        {
            std::string swatchId = std::string(id) + "_swatch";
            ImGui::SetCursorScreenPos(swatchMin);
            ImGui::InvisibleButton(swatchId.c_str(), ImVec2(16.0f, 16.0f));
            if (ImGui::IsItemClicked())
            {
                ImGui::OpenPopup((std::string(id) + "_picker").c_str());
                swatchClicked = true;
            }
        }

        ImGui::SetCursorScreenPos(pos);
        ImGui::InvisibleButton(id, ImVec2(width, h));
        bool hovered = ImGui::IsItemHovered();
        bool changed = false;
        if (ImGui::IsItemClicked(ImGuiMouseButton_Left) && !swatchClicked && !badgeClicked)
        {
            *value = !(*value);
            changed = true;
        }
        if (state && keybindSlot && (ImGui::IsItemClicked(ImGuiMouseButton_Right) || (badgeHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right))))
        {
            StartRebind(*state, keybindSlot, label);
        }

        const bool active = *value || forceActiveBorder || isRebinding;
        ImU32 bgCol = hovered ? NullTheme::U32(NullTheme::BgCardHover()) : NullTheme::U32(NullTheme::BgCard());
        ImU32 borderCol = active
            ? NullTheme::U32(accent, (*value || isRebinding) ? 0.92f : 0.72f)
            : (hovered ? NullTheme::U32(NullTheme::BorderHover()) : NullTheme::U32(NullTheme::BorderDim()));

        dl->AddRectFilled(pos, maxPos, bgCol, NullTheme::kPanelRounding);
        dl->AddRect(pos, maxPos, borderCol, NullTheme::kPanelRounding, 0, 1.0f);

        ImU32 textCol = (*value || forceActiveBorder || isRebinding) ? NullTheme::U32(accent) : NullTheme::U32(NullTheme::TextBright());
        ImVec2 textSz = ImGui::CalcTextSize(label);
        dl->AddText(ImVec2(pos.x + 14.0f, pos.y + (h - textSz.y) * 0.5f), textCol, label);

        if (activeBadge && activeBadge[0] != '\0')
        {
            ImVec2 bSz = ImGui::CalcTextSize(activeBadge);
            float rightX = color4 ? (swatchMin.x - 18.0f) : (maxPos.x - 54.0f);
            if (isRebinding || badgeHovered)
            {
                dl->AddRectFilled(badgeMin, badgeMax, NullTheme::WithAlpha(accent, isRebinding ? 0.24f : 0.12f), NullTheme::kSmallRounding);
                dl->AddRect(badgeMin, badgeMax, NullTheme::WithAlpha(accent, isRebinding ? 0.95f : 0.60f), NullTheme::kSmallRounding, 0, 1.0f);
            }
            ImU32 badgeCol = (isRebinding || *value || badgeHovered) ? NullTheme::U32(accent) : NullTheme::U32(NullTheme::TextMuted());
            dl->AddText(ImVec2(rightX - bSz.x, pos.y + (h - bSz.y) * 0.5f), badgeCol, activeBadge);
        }

        if (color4)
        {
            ImVec4 displayCol = *value ? ImVec4(color4[0], color4[1], color4[2], color4[3]) : NullTheme::SwatchOff();
            dl->AddRectFilled(swatchMin, swatchMax, NullTheme::U32(displayCol), 4.0f);
            dl->AddRect(swatchMin, swatchMax, IM_COL32(255, 255, 255, 80), 4.0f, 0, 1.0f);
            if (ImGui::BeginPopup((std::string(id) + "_picker").c_str()))
            {
                ImGui::ColorPicker4("##cp", color4, ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_AlphaBar);
                ImGui::EndPopup();
            }
        }

        DrawPinToggle(dl, ImVec2(maxPos.x - 14.0f, pos.y), h, *value, accent);

        ImGui::SetCursorScreenPos(ImVec2(pos.x, maxPos.y + 6.0f));
        return changed;
    }

    bool SelectorRow(const char* id, const char* label, const char* const* options, int optionCount,
                     int* currentIndex, const ImVec4& accent, float width, bool highlightActive)
    {
        const float h = 38.0f;
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImVec2 maxPos(pos.x + width, pos.y + h);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        ImGui::SetCursorScreenPos(pos);
        ImGui::InvisibleButton(id, ImVec2(width, h));
        bool hovered = ImGui::IsItemHovered();
        bool changed = false;
        if (ImGui::IsItemClicked(ImGuiMouseButton_Left) && optionCount > 0)
        {
            *currentIndex = (*currentIndex + 1) % optionCount;
            changed = true;
        }
        else if (ImGui::IsItemClicked(ImGuiMouseButton_Right) && optionCount > 0)
        {
            *currentIndex = (*currentIndex - 1 + optionCount) % optionCount;
            changed = true;
        }

        ImU32 bgCol = hovered ? NullTheme::U32(NullTheme::BgCardHover()) : NullTheme::U32(NullTheme::BgCard());
        ImU32 borderCol = highlightActive
            ? NullTheme::U32(accent, 0.88f)
            : (hovered ? NullTheme::U32(NullTheme::BorderHover()) : NullTheme::U32(NullTheme::BorderDim()));

        dl->AddRectFilled(pos, maxPos, bgCol, NullTheme::kPanelRounding);
        dl->AddRect(pos, maxPos, borderCol, NullTheme::kPanelRounding, 0, 1.0f);

        ImU32 labelCol = highlightActive ? NullTheme::U32(accent) : NullTheme::U32(NullTheme::TextBright());
        ImVec2 labelSz = ImGui::CalcTextSize(label);
        dl->AddText(ImVec2(pos.x + 14.0f, pos.y + (h - labelSz.y) * 0.5f), labelCol, label);

        const char* valStr = (optionCount > 0 && *currentIndex >= 0 && *currentIndex < optionCount)
            ? options[*currentIndex] : "";
        ImVec2 valSz = ImGui::CalcTextSize(valStr);
        dl->AddText(ImVec2(maxPos.x - 16.0f - valSz.x, pos.y + (h - valSz.y) * 0.5f),
                    highlightActive ? NullTheme::U32(accent) : NullTheme::U32(NullTheme::TextBright()), valStr);

        ImGui::SetCursorScreenPos(ImVec2(pos.x, maxPos.y + 6.0f));
        return changed;
    }

    bool KeybindRow(const char* id, const char* label, int* keySlot, const ImVec4& accent,
                    float width, NullUIState& state)
    {
        const float h = 38.0f;
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImVec2 maxPos(pos.x + width, pos.y + h);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        const bool isRebinding = (state.rebindingKeyPtr == keySlot);
        const char* keyLabel = isRebinding ? "..." : VkToLabel(keySlot ? *keySlot : 0);

        ImGui::SetCursorScreenPos(pos);
        ImGui::InvisibleButton(id, ImVec2(width, h));
        bool hovered = ImGui::IsItemHovered();
        bool clicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);
        if (clicked && keySlot)
            StartRebind(state, keySlot, label);
        if (hovered)
            ImGui::SetTooltip(isRebinding ? "Press any key (ESC cancel, Backspace clear)" : "Click to rebind key");

        ImU32 bgCol = hovered ? NullTheme::U32(NullTheme::BgCardHover()) : NullTheme::U32(NullTheme::BgCard());
        ImU32 borderCol = isRebinding
            ? NullTheme::U32(accent, 0.95f)
            : (hovered ? NullTheme::U32(NullTheme::BorderHover()) : NullTheme::U32(NullTheme::BorderDim()));
        dl->AddRectFilled(pos, maxPos, bgCol, NullTheme::kPanelRounding);
        dl->AddRect(pos, maxPos, borderCol, NullTheme::kPanelRounding, 0, 1.0f);

        ImVec2 lSz = ImGui::CalcTextSize(label);
        dl->AddText(ImVec2(pos.x + 14.0f, pos.y + (h - lSz.y) * 0.5f),
                    isRebinding ? NullTheme::U32(accent) : NullTheme::U32(NullTheme::TextBright()), label);

        ImVec2 kSz = ImGui::CalcTextSize(keyLabel);
        const float bw = (std::max)(kSz.x + 14.0f, 44.0f);
        ImVec2 bMin(maxPos.x - 14.0f - bw, pos.y + 7.0f);
        ImVec2 bMax(maxPos.x - 14.0f, maxPos.y - 7.0f);
        dl->AddRectFilled(bMin, bMax, isRebinding ? NullTheme::WithAlpha(accent, 0.24f) : NullTheme::U32(NullTheme::BgInput()), NullTheme::kSmallRounding);
        dl->AddRect(bMin, bMax, isRebinding ? NullTheme::U32(accent) : NullTheme::U32(NullTheme::BorderDim()), NullTheme::kSmallRounding, 0, 1.0f);
        dl->AddText(ImVec2(bMin.x + (bw - kSz.x) * 0.5f, bMin.y + ((bMax.y - bMin.y) - kSz.y) * 0.5f),
                    (isRebinding || (keySlot && *keySlot > 0)) ? NullTheme::U32(accent) : NullTheme::U32(NullTheme::TextMuted()),
                    keyLabel);

        ImGui::SetCursorScreenPos(ImVec2(pos.x, maxPos.y + 6.0f));
        return clicked;
    }

    bool ColorRow(const char* id, const char* label, float color4[4], const ImVec4& accent,
                  float width, bool showAlpha)
    {
        const float h = 38.0f;
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImVec2 maxPos(pos.x + width, pos.y + h);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        ImGui::SetCursorScreenPos(pos);
        ImGui::InvisibleButton(id, ImVec2(width, h));
        bool hovered = ImGui::IsItemHovered();
        if (ImGui::IsItemClicked())
            ImGui::OpenPopup((std::string(id) + "_cp_pop").c_str());

        ImU32 bgCol = hovered ? NullTheme::U32(NullTheme::BgCardHover()) : NullTheme::U32(NullTheme::BgCard());
        ImU32 borderCol = hovered ? NullTheme::U32(NullTheme::BorderHover()) : NullTheme::U32(NullTheme::BorderDim());
        dl->AddRectFilled(pos, maxPos, bgCol, NullTheme::kPanelRounding);
        dl->AddRect(pos, maxPos, borderCol, NullTheme::kPanelRounding, 0, 1.0f);

        ImVec2 lSz = ImGui::CalcTextSize(label);
        dl->AddText(ImVec2(pos.x + 14.0f, pos.y + (h - lSz.y) * 0.5f), NullTheme::U32(NullTheme::TextBright()), label);

        ImVec2 swMin(maxPos.x - 36.0f, pos.y + (h - 20.0f) * 0.5f);
        ImVec2 swMax(maxPos.x - 14.0f, pos.y + (h + 20.0f) * 0.5f);
        ImVec4 c(color4[0], color4[1], color4[2], 1.0f);
        dl->AddRectFilled(swMin, swMax, NullTheme::U32(c), 4.0f);
        dl->AddRect(swMin, swMax, NullTheme::WithAlpha(accent, hovered ? 0.90f : 0.45f), 4.0f, 0, 1.0f);

        bool changed = false;
        if (ImGui::BeginPopup((std::string(id) + "_cp_pop").c_str()))
        {
            ImGuiColorEditFlags flags = ImGuiColorEditFlags_NoSidePreview | (showAlpha ? ImGuiColorEditFlags_AlphaBar : ImGuiColorEditFlags_NoAlpha);
            changed = ImGui::ColorPicker4("##cp_val", color4, flags);
            ImGui::EndPopup();
        }

        ImGui::SetCursorScreenPos(ImVec2(pos.x, maxPos.y + 6.0f));
        return changed;
    }

    bool SliderCardF(const char* id, const char* label, float* value, float minV, float maxV,
                     const ImVec4& accent, float width, const char* fmt)
    {
        const float h = 42.0f;
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImVec2 maxPos(pos.x + width, pos.y + h);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        const float padX = 14.0f;
        const float trackX0 = pos.x + padX;
        const float trackX1 = maxPos.x - padX;
        const float trackY  = pos.y + h - 10.0f;

        ImGui::SetCursorScreenPos(pos);
        ImGui::InvisibleButton(id, ImVec2(width, h));
        bool hovered = ImGui::IsItemHovered();
        bool active  = ImGui::IsItemActive();
        bool changed = false;

        if (active && maxV > minV)
        {
            float t = std::clamp((ImGui::GetIO().MousePos.x - trackX0) / (trackX1 - trackX0), 0.0f, 1.0f);
            float next = minV + t * (maxV - minV);
            if (std::fabs(next - *value) > 1e-4f)
            {
                *value = next;
                changed = true;
            }
        }

        ImU32 bgCol = (hovered || active) ? NullTheme::U32(NullTheme::BgCardHover()) : NullTheme::U32(NullTheme::BgCard());
        ImU32 borderCol = active ? NullTheme::U32(accent, 0.88f)
            : (hovered ? NullTheme::U32(NullTheme::BorderHover()) : NullTheme::U32(NullTheme::BorderDim()));
        dl->AddRectFilled(pos, maxPos, bgCol, NullTheme::kPanelRounding);
        dl->AddRect(pos, maxPos, borderCol, NullTheme::kPanelRounding, 0, 1.0f);

        dl->AddText(ImVec2(pos.x + padX, pos.y + 6.0f), NullTheme::U32(NullTheme::TextBright()), label);

        char buf[48];
        std::snprintf(buf, sizeof(buf), fmt ? fmt : "%.1f", *value);
        ImVec2 valSz = ImGui::CalcTextSize(buf);
        dl->AddText(ImVec2(maxPos.x - padX - valSz.x, pos.y + 6.0f), NullTheme::U32(accent), buf);

        float t = (maxV > minV) ? std::clamp((*value - minV) / (maxV - minV), 0.0f, 1.0f) : 0.0f;
        float fillX = trackX0 + (trackX1 - trackX0) * t;
        dl->AddRectFilled(ImVec2(trackX0, trackY - 1.5f), ImVec2(trackX1, trackY + 1.5f), IM_COL32(48, 46, 52, 255), 2.0f);
        dl->AddRectFilled(ImVec2(trackX0, trackY - 1.8f), ImVec2(fillX, trackY + 1.8f), NullTheme::U32(accent), 2.0f);
        dl->AddRectFilled(ImVec2(fillX - 4.0f, trackY - 6.5f), ImVec2(fillX + 4.0f, trackY + 6.5f), NullTheme::WithAlpha(accent, 0.25f), 4.0f);
        dl->AddRectFilled(ImVec2(fillX - 3.0f, trackY - 5.8f), ImVec2(fillX + 3.0f, trackY + 5.8f), NullTheme::U32(accent), 3.0f);

        ImGui::SetCursorScreenPos(ImVec2(pos.x, maxPos.y + 6.0f));
        return changed;
    }

    bool SliderCardI(const char* id, const char* label, int* value, int minV, int maxV,
                     const ImVec4& accent, float width, const char* fmt)
    {
        const float h = 42.0f;
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImVec2 maxPos(pos.x + width, pos.y + h);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        const float padX = 14.0f;
        const float trackX0 = pos.x + padX;
        const float trackX1 = maxPos.x - padX;
        const float trackY  = pos.y + h - 10.0f;

        ImGui::SetCursorScreenPos(pos);
        ImGui::InvisibleButton(id, ImVec2(width, h));
        bool hovered = ImGui::IsItemHovered();
        bool active  = ImGui::IsItemActive();
        bool changed = false;

        if (active && maxV > minV)
        {
            float t = std::clamp((ImGui::GetIO().MousePos.x - trackX0) / (trackX1 - trackX0), 0.0f, 1.0f);
            int next = minV + static_cast<int>(std::round(t * static_cast<float>(maxV - minV)));
            if (next != *value)
            {
                *value = next;
                changed = true;
            }
        }

        ImU32 bgCol = (hovered || active) ? NullTheme::U32(NullTheme::BgCardHover()) : NullTheme::U32(NullTheme::BgCard());
        ImU32 borderCol = active ? NullTheme::U32(accent, 0.88f)
            : (hovered ? NullTheme::U32(NullTheme::BorderHover()) : NullTheme::U32(NullTheme::BorderDim()));
        dl->AddRectFilled(pos, maxPos, bgCol, NullTheme::kPanelRounding);
        dl->AddRect(pos, maxPos, borderCol, NullTheme::kPanelRounding, 0, 1.0f);

        dl->AddText(ImVec2(pos.x + padX, pos.y + 6.0f), NullTheme::U32(NullTheme::TextBright()), label);

        char buf[48];
        std::snprintf(buf, sizeof(buf), fmt ? fmt : "%d", *value);
        ImVec2 valSz = ImGui::CalcTextSize(buf);
        dl->AddText(ImVec2(maxPos.x - padX - valSz.x, pos.y + 6.0f), NullTheme::U32(accent), buf);

        float t = (maxV > minV) ? std::clamp(static_cast<float>(*value - minV) / static_cast<float>(maxV - minV), 0.0f, 1.0f) : 0.0f;
        float fillX = trackX0 + (trackX1 - trackX0) * t;
        dl->AddRectFilled(ImVec2(trackX0, trackY - 1.5f), ImVec2(trackX1, trackY + 1.5f), IM_COL32(48, 46, 52, 255), 2.0f);
        dl->AddRectFilled(ImVec2(trackX0, trackY - 1.8f), ImVec2(fillX, trackY + 1.8f), NullTheme::U32(accent), 2.0f);
        dl->AddRectFilled(ImVec2(fillX - 4.0f, trackY - 6.5f), ImVec2(fillX + 4.0f, trackY + 6.5f), NullTheme::WithAlpha(accent, 0.25f), 4.0f);
        dl->AddRectFilled(ImVec2(fillX - 3.0f, trackY - 5.8f), ImVec2(fillX + 3.0f, trackY + 5.8f), NullTheme::U32(accent), 3.0f);

        ImGui::SetCursorScreenPos(ImVec2(pos.x, maxPos.y + 6.0f));
        return changed;
    }

    bool ActionButton(const char* id, const char* label, const ImVec4& accent, ImVec2 size, bool highlight)
    {
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImVec2 maxPos(pos.x + size.x, pos.y + size.y);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        ImGui::SetCursorScreenPos(pos);
        ImGui::InvisibleButton(id, size);
        bool hovered = ImGui::IsItemHovered();
        bool held    = ImGui::IsItemActive();
        bool clicked = ImGui::IsItemClicked();

        ImU32 bgCol = held
            ? NullTheme::WithAlpha(accent, 0.26f)
            : (hovered ? NullTheme::WithAlpha(accent, 0.14f) : (highlight ? NullTheme::WithAlpha(accent, 0.08f) : IM_COL32(16, 15, 18, 240)));
        ImU32 borderCol = (hovered || highlight) ? NullTheme::U32(accent, 0.95f) : NullTheme::WithAlpha(accent, 0.45f);

        dl->AddRectFilled(pos, maxPos, bgCol, NullTheme::kControlRounding);
        dl->AddRect(pos, maxPos, borderCol, NullTheme::kControlRounding, 0, hovered ? 1.4f : 1.0f);

        ImVec2 textSz = ImGui::CalcTextSize(label);
        dl->AddText(ImVec2(pos.x + (size.x - textSz.x) * 0.5f, pos.y + (size.y - textSz.y) * 0.5f),
                    highlight ? NullTheme::U32(accent) : NullTheme::U32(NullTheme::TextBright()), label);

        ImGui::SetCursorScreenPos(ImVec2(pos.x, maxPos.y + 6.0f));
        return clicked;
    }

    bool LoginButton(const char* id, const char* label, const ImVec4& accent, ImVec2 size, bool subtle)
    {
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImVec2 maxPos(pos.x + size.x, pos.y + size.y);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        ImGui::SetCursorScreenPos(pos);
        ImGui::InvisibleButton(id, size);
        bool hovered = ImGui::IsItemHovered();
        bool held    = ImGui::IsItemActive();
        bool clicked = ImGui::IsItemClicked();

        ImVec4 bgBase = subtle ? ImVec4(0.105f, 0.105f, 0.122f, 1.0f) : NullTheme::BgButton();
        ImVec4 bgHov  = subtle ? ImVec4(0.155f, 0.155f, 0.180f, 1.0f) : NullTheme::BgButtonHov();
        ImU32 bgCol   = held ? NullTheme::U32(bgBase) : (hovered ? NullTheme::U32(bgHov) : NullTheme::U32(bgBase));

        dl->AddRectFilled(pos, maxPos, bgCol, 2.0f);
        if (hovered)
            dl->AddRect(pos, maxPos, NullTheme::WithAlpha(accent, 0.55f), 2.0f, 0, 1.0f);

        ImVec2 textSz = ImGui::CalcTextSize(label);
        dl->AddText(ImVec2(pos.x + (size.x - textSz.x) * 0.5f, pos.y + (size.y - textSz.y) * 0.5f),
                    NullTheme::U32(NullTheme::TextBright()), label);
        return clicked;
    }

    bool SubTabButton(const char* id, const char* label, bool active, const ImVec4& accent, ImVec2 size)
    {
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImVec2 maxPos(pos.x + size.x, pos.y + size.y);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        ImGui::SetCursorScreenPos(pos);
        ImGui::InvisibleButton(id, size);
        bool hovered = ImGui::IsItemHovered();
        bool clicked = ImGui::IsItemClicked();

        ImU32 bgCol = active ? NullTheme::WithAlpha(accent, 0.14f) : (hovered ? NullTheme::U32(NullTheme::BgCardHover()) : NullTheme::U32(NullTheme::BgCard()));
        ImU32 borderCol = active ? NullTheme::U32(accent, 0.92f) : (hovered ? NullTheme::U32(NullTheme::BorderHover()) : NullTheme::U32(NullTheme::BorderDim()));
        dl->AddRectFilled(pos, maxPos, bgCol, NullTheme::kControlRounding);
        dl->AddRect(pos, maxPos, borderCol, NullTheme::kControlRounding, 0, 1.0f);

        ImVec2 sz = ImGui::CalcTextSize(label);
        dl->AddText(ImVec2(pos.x + (size.x - sz.x) * 0.5f, pos.y + (size.y - sz.y) * 0.5f),
                    active ? NullTheme::U32(accent) : NullTheme::U32(NullTheme::TextBright()), label);
        return clicked;
    }

    void SectionHeader(ImDrawList* dl, ImFont* font, const char* title, const char* tag, ImVec2 pos, const ImVec4& accent)
    {
        ImFont* f = font ? font : ImGui::GetFont();
        dl->AddRectFilled(ImVec2(pos.x, pos.y + 2.0f), ImVec2(pos.x + 2.5f, pos.y + 15.0f), NullTheme::U32(accent), 1.25f);
        dl->AddText(f, 14.5f, ImVec2(pos.x + 10.0f, pos.y), NullTheme::U32(NullTheme::TextBright()), title);
        if (tag && tag[0] != '\0')
        {
            ImVec2 tSz = f->CalcTextSizeA(14.5f, FLT_MAX, 0.0f, title);
            dl->AddText(f, 12.0f, ImVec2(pos.x + 18.0f + tSz.x, pos.y + 2.0f), NullTheme::U32(accent), tag);
        }
    }

    void TelemetryLine(ImDrawList* dl, ImFont* font, const char* key, const char* val, ImU32 valCol, ImVec2 pos, float width)
    {
        ImFont* f = font ? font : ImGui::GetFont();
        dl->AddText(f, 13.0f, pos, NullTheme::U32(NullTheme::TextMuted()), key);
        ImVec2 vSz = f->CalcTextSizeA(13.0f, FLT_MAX, 0.0f, val);
        dl->AddText(f, 13.0f, ImVec2(pos.x + width - vSz.x, pos.y), valCol, val);
    }

    static void DrawDisabledTag(ImDrawList* dl, const char* tag, ImVec2 pos, ImVec2 maxPos, float rightInset = 14.0f)
    {
        if (!tag || !tag[0]) return;
        ImVec2 sz = ImGui::CalcTextSize(tag);
        dl->AddText(ImVec2(maxPos.x - rightInset - sz.x, pos.y + ((maxPos.y - pos.y) - sz.y) * 0.5f),
                    IM_COL32(190, 90, 90, 210), tag);
    }

    bool CheckRow(const char* id, const char* label, bool* value, const ImVec4& accent, float width,
                  bool disabled, const char* disabledTag)
    {
        const float h = 38.0f;
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImVec2 maxPos(pos.x + width, pos.y + h);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        // Pure visual hover test (does NOT claim ImGui hover), so the real Checkbox
        // and the label hit-button below stay the first interactive items.
        const bool rowHov = !disabled && ImGui::IsMouseHoveringRect(pos, maxPos, false) &&
                            ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
        const bool active = !disabled && value && *value;
        dl->AddRectFilled(pos, maxPos, rowHov ? NullTheme::U32(NullTheme::BgCardHover()) : NullTheme::U32(NullTheme::BgCard()), NullTheme::kPanelRounding);
        dl->AddRect(pos, maxPos, active ? NullTheme::U32(accent, 0.92f)
                                        : (rowHov ? NullTheme::U32(NullTheme::BorderHover()) : NullTheme::U32(NullTheme::BorderDim())),
                    NullTheme::kPanelRounding, 0, 1.0f);

        dl->AddText(ImVec2(pos.x + 42.0f, pos.y + (h - ImGui::GetTextLineHeight()) * 0.5f),
                    disabled ? NullTheme::U32(NullTheme::TextSubtle())
                             : (active ? NullTheme::U32(accent) : NullTheme::U32(NullTheme::TextBright())), label);
        if (disabled) DrawDisabledTag(dl, disabledTag, pos, maxPos);

        // 1) Real ImGui::Checkbox at the left of the row (first interactive item).
        ImGui::SetCursorScreenPos(ImVec2(pos.x + 12.0f, pos.y + (h - 18.0f) * 0.5f));
        if (disabled) ImGui::BeginDisabled();
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(2.0f, 2.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, NullTheme::U32(NullTheme::BgInput()));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, NullTheme::U32(NullTheme::BgButtonHov()));
        ImGui::PushStyleColor(ImGuiCol_FrameBgActive, NullTheme::U32(NullTheme::BgButtonHov()));
        ImGui::PushStyleColor(ImGuiCol_CheckMark, NullTheme::U32(accent));
        ImGui::PushStyleColor(ImGuiCol_Border, NullTheme::U32(NullTheme::BorderHover()));
        bool changed = value ? ImGui::Checkbox(HiddenId(id).c_str(), value) : false;
        ImGui::PopStyleColor(5);
        ImGui::PopStyleVar(2);
        if (disabled) ImGui::EndDisabled();

        // 2) Clicking the label area toggles the same value (non-overlapping rect).
        if (!disabled && value)
        {
            std::string lid = HiddenId(id);
            lid.erase(0, 2);
            ImGui::SetCursorScreenPos(ImVec2(pos.x + 36.0f, pos.y));
            ImGui::InvisibleButton((std::string("##lbl_") + lid).c_str(), ImVec2((std::max)(1.0f, width - 40.0f), h));
            if (ImGui::IsItemClicked())
            {
                *value = !*value;
                changed = true;
            }
        }

        ImGui::SetCursorScreenPos(ImVec2(pos.x, maxPos.y + 6.0f));
        return changed && !disabled;
    }

    static bool SliderRowImpl(const char* id, const char* label, bool isInt, float* fval, int* ival,
                              float minV, float maxV, const ImVec4& accent, float width,
                              const char* fmt, const char* suffix, bool disabled, const char* disabledTag)
    {
        const float h = 46.0f;
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImVec2 maxPos(pos.x + width, pos.y + h);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        dl->AddRectFilled(pos, maxPos, NullTheme::U32(NullTheme::BgCard()), NullTheme::kPanelRounding);
        dl->AddRect(pos, maxPos, disabled ? NullTheme::U32(NullTheme::BorderDim()) : NullTheme::U32(NullTheme::BorderDim()),
                    NullTheme::kPanelRounding, 0, 1.0f);

        dl->AddText(ImVec2(pos.x + 14.0f, pos.y + 5.0f),
                    disabled ? NullTheme::U32(NullTheme::TextSubtle()) : NullTheme::U32(NullTheme::TextBright()), label);

        char valBuf[64];
        if (isInt) std::snprintf(valBuf, sizeof(valBuf), fmt ? fmt : "%d", ival ? *ival : 0);
        else       std::snprintf(valBuf, sizeof(valBuf), fmt ? fmt : "%.1f", fval ? *fval : 0.0f);
        if (suffix && suffix[0]) {
            const size_t n = strlen(valBuf);
            strncat_s(valBuf, sizeof(valBuf), suffix, _TRUNCATE);
            (void)n;
        }
        ImVec2 vSz = ImGui::CalcTextSize(valBuf);
        dl->AddText(ImVec2(maxPos.x - 14.0f - vSz.x, pos.y + 5.0f),
                    disabled ? NullTheme::U32(NullTheme::TextSubtle()) : NullTheme::U32(accent), valBuf);
        if (disabled) DrawDisabledTag(dl, disabledTag, pos, maxPos, 14.0f + vSz.x + 10.0f);

        ImGui::SetCursorScreenPos(ImVec2(pos.x + 12.0f, pos.y + 22.0f));
        ImGui::SetNextItemWidth(width - 24.0f);
        bool changed = false;
        if (disabled) ImGui::BeginDisabled();
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f, 1.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_GrabRounding, 3.0f);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(48, 46, 52, 255));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32(62, 60, 68, 255));
        ImGui::PushStyleColor(ImGuiCol_FrameBgActive, IM_COL32(70, 68, 78, 255));
        ImGui::PushStyleColor(ImGuiCol_SliderGrab, NullTheme::U32(accent));
        ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, NullTheme::U32(accent, 1.0f));
        const std::string sid = HiddenId(id);
        if (isInt) changed = ImGui::SliderInt(sid.c_str(), ival, static_cast<int>(minV), static_cast<int>(maxV), fmt ? fmt : "%d", ImGuiSliderFlags_AlwaysClamp);
        else       changed = ImGui::SliderFloat(sid.c_str(), fval, minV, maxV, fmt ? fmt : "%.1f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::PopStyleColor(5);
        ImGui::PopStyleVar(3);
        if (disabled) ImGui::EndDisabled();

        ImGui::SetCursorScreenPos(ImVec2(pos.x, maxPos.y + 6.0f));
        return changed && !disabled;
    }

    bool SliderRowF(const char* id, const char* label, float* value, float minV, float maxV,
                    const ImVec4& accent, float width, const char* fmt, const char* suffix,
                    bool disabled, const char* disabledTag)
    {
        return SliderRowImpl(id, label, false, value, nullptr, minV, maxV, accent, width, fmt, suffix, disabled, disabledTag);
    }

    bool SliderRowI(const char* id, const char* label, int* value, int minV, int maxV,
                    const ImVec4& accent, float width, const char* fmt, const char* suffix,
                    bool disabled, const char* disabledTag)
    {
        return SliderRowImpl(id, label, true, nullptr, value, static_cast<float>(minV), static_cast<float>(maxV), accent, width, fmt, suffix, disabled, disabledTag);
    }

    bool DropdownRow(const char* id, const char* label, const char* const* options, int optionCount,
                     int* currentIndex, const ImVec4& accent, float width, bool disabled)
    {
        // NOTE: this project's ImGui has a customized, display-only BeginCombo (it
        // never opens a popup), so DropdownRow is implemented with a real clickable
        // row + ImGui popup/Selectable list. Works for the sidebar target selector,
        // the APK target selector, the language selector and the V1 combo rows.
        const float h = 38.0f;
        ImVec2 pos = ImGui::GetCursorScreenPos();
        ImVec2 maxPos(pos.x + width, pos.y + h);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        std::string clean = HiddenId(id);
        clean.erase(0, 2);
        const std::string btnId = std::string("##ddbtn_") + clean;
        const std::string popId = std::string("##ddpop_") + clean;

        ImGui::SetCursorScreenPos(pos);
        if (disabled) ImGui::BeginDisabled();
        ImGui::InvisibleButton(btnId.c_str(), ImVec2(width, h));
        const bool hovered = !disabled && ImGui::IsItemHovered();
        const bool clicked = !disabled && ImGui::IsItemClicked();
        if (disabled) ImGui::EndDisabled();

        const bool open = !disabled && ImGui::IsPopupOpen(popId.c_str());

        dl->AddRectFilled(pos, maxPos, hovered ? NullTheme::U32(NullTheme::BgCardHover()) : NullTheme::U32(NullTheme::BgCard()), NullTheme::kPanelRounding);
        dl->AddRect(pos, maxPos,
                    open ? NullTheme::WithAlpha(accent, 0.9f)
                         : (hovered ? NullTheme::U32(NullTheme::BorderHover()) : NullTheme::U32(NullTheme::BorderDim())),
                    NullTheme::kPanelRounding, 0, 1.0f);
        const bool hasLabel = (label && label[0] != '\0');
        if (hasLabel)
        {
            dl->AddText(ImVec2(pos.x + 14.0f, pos.y + (h - ImGui::GetTextLineHeight()) * 0.5f),
                        disabled ? NullTheme::U32(NullTheme::TextSubtle()) : NullTheme::U32(NullTheme::TextBright()), label);
        }

        const char* cur = (optionCount > 0 && currentIndex && *currentIndex >= 0 && *currentIndex < optionCount)
            ? options[*currentIndex] : "";
        const float boxW = hasLabel ? (std::min)(width * 0.55f, 240.0f) : (width - 8.0f);
        const float boxX = hasLabel ? (maxPos.x - boxW - 8.0f) : (pos.x + 4.0f);
        ImVec2 bMin(boxX, pos.y + 5.0f), bMax(boxX + boxW, pos.y + h - 5.0f);

        dl->AddRectFilled(bMin, bMax, NullTheme::U32(NullTheme::BgInput()), NullTheme::kSmallRounding);
        dl->AddRect(bMin, bMax, hovered ? NullTheme::WithAlpha(accent, 0.75f) : NullTheme::U32(NullTheme::BorderHover()),
                    NullTheme::kSmallRounding, 0, 1.0f);

        const ImVec2 tSz = ImGui::CalcTextSize(cur);
        const float textAvail = (bMax.x - 24.0f) - (bMin.x + 10.0f);
        const float fontSz = (tSz.x > textAvail && textAvail > 8.0f) ? (std::max)(10.0f, ImGui::GetFontSize() * (textAvail / tSz.x)) : 0.0f;
        ImFont* df = ImGui::GetFont();
        const float tH = fontSz > 0.0f ? df->CalcTextSizeA(fontSz, FLT_MAX, 0.0f, cur).y : tSz.y;
        dl->PushClipRect(ImVec2(bMin.x + 10.0f, bMin.y), ImVec2(bMax.x - 24.0f, bMax.y), true);
        if (fontSz > 0.0f)
            dl->AddText(df, fontSz, ImVec2(bMin.x + 10.0f, bMin.y + ((bMax.y - bMin.y) - tH) * 0.5f),
                        disabled ? NullTheme::U32(NullTheme::TextSubtle()) : NullTheme::U32(NullTheme::TextBright()), cur);
        else
            dl->AddText(ImVec2(bMin.x + 10.0f, bMin.y + ((bMax.y - bMin.y) - tSz.y) * 0.5f),
                        disabled ? NullTheme::U32(NullTheme::TextSubtle()) : NullTheme::U32(NullTheme::TextBright()), cur);
        dl->PopClipRect();

        const ImU32 chCol = disabled ? NullTheme::U32(NullTheme::TextSubtle()) : NullTheme::U32(NullTheme::TextMuted());
        const float cx = bMax.x - 14.0f, cy = (bMin.y + bMax.y) * 0.5f;
        dl->AddLine(ImVec2(cx - 4.0f, cy - 2.0f), ImVec2(cx, cy + 2.0f), chCol, 1.4f);
        dl->AddLine(ImVec2(cx, cy + 2.0f), ImVec2(cx + 4.0f, cy - 2.0f), chCol, 1.4f);

        bool changed = false;
        if (clicked) ImGui::OpenPopup(popId.c_str());
        if (open)
        {
            // Size the popup to the widest option (long labels such as
            // "Free Fire MAX (Coming Soon)" must never clip), clamped to the window.
            float maxOptW = 0.0f;
            for (int i = 0; i < optionCount; ++i)
                maxOptW = (std::max)(maxOptW, ImGui::CalcTextSize(options[i]).x);
            const float listW = (std::max)(boxW, (std::min)(maxOptW + 48.0f, ImGui::GetIO().DisplaySize.x - 24.0f));
            const float listH = (std::min)(static_cast<float>(optionCount) * 27.0f + 16.0f, 236.0f);
            float popY = bMin.y - listH - 6.0f;
            if (popY < 8.0f) popY = (std::min)(bMax.y + 4.0f, ImGui::GetIO().DisplaySize.y - listH - 8.0f);
            float popX = bMin.x;
            if (popX + listW > ImGui::GetIO().DisplaySize.x - 8.0f) popX = ImGui::GetIO().DisplaySize.x - listW - 8.0f;
            if (popX < 8.0f) popX = 8.0f;
            ImGui::SetNextWindowPos(ImVec2(popX, popY), ImGuiCond_Always);
            ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 1.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f, 6.0f));
            ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32(14, 13, 16, 255));
            ImGui::PushStyleColor(ImGuiCol_Border, NullTheme::WithAlpha(accent, 0.45f));
            if (ImGui::BeginPopup(popId.c_str()))
            {
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 4.0f));
                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.0f, 2.0f));
                ImGui::PushStyleColor(ImGuiCol_Text, NullTheme::U32(NullTheme::TextBright()));
                ImGui::PushStyleColor(ImGuiCol_Header, NullTheme::WithAlpha(accent, 0.18f));
                ImGui::PushStyleColor(ImGuiCol_HeaderHovered, NullTheme::WithAlpha(accent, 0.28f));
                ImGui::PushStyleColor(ImGuiCol_HeaderActive, NullTheme::WithAlpha(accent, 0.34f));
                ImGui::BeginChild((std::string("##ddlist_") + clean).c_str(), ImVec2(listW - 12.0f, listH - 12.0f), false);
                for (int i = 0; i < optionCount; ++i)
                {
                    const bool sel = (i == *currentIndex);
                    if (ImGui::Selectable(options[i], sel))
                    {
                        if (!sel && currentIndex) { *currentIndex = i; changed = true; }
                        ImGui::CloseCurrentPopup();
                    }
                    if (sel) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndChild();
                ImGui::PopStyleColor(4);
                ImGui::PopStyleVar(2);
                ImGui::EndPopup();
            }
            ImGui::PopStyleColor(2);
            ImGui::PopStyleVar(2);
        }

        ImGui::SetCursorScreenPos(ImVec2(pos.x, maxPos.y + 6.0f));
        return changed && !disabled;
    }
}
