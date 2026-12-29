#include "null_sim.h"
#include "null_audio.h"
#include "null_widgets.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace NullSim
{
    static std::mt19937 g_rng(0x7331CAFEu);

    static float RandRange(float a, float b)
    {
        std::uniform_real_distribution<float> dist(a, b);
        return dist(g_rng);
    }

    static void GenerateLightningBolt(NullLightningBolt& bolt, float panelW, float panelH)
    {
        bolt.mainPath.clear();
        bolt.branches.clear();

        float x = RandRange(panelW * 0.22f, panelW * 0.80f);
        float y = 0.0f;
        bolt.mainPath.emplace_back(x, y);

        const float targetY = panelH * RandRange(0.45f, 0.68f);
        while (y < targetY)
        {
            x += RandRange(-22.0f, 22.0f);
            x = std::clamp(x, 24.0f, panelW - 24.0f);
            y += RandRange(16.0f, 34.0f);
            bolt.mainPath.emplace_back(x, y);

            if (bolt.branches.size() < 3 && RandRange(0.0f, 1.0f) < 0.28f)
            {
                std::vector<ImVec2> br;
                float bx = x, by = y;
                float dir = (RandRange(0.0f, 1.0f) < 0.5f) ? -1.0f : 1.0f;
                br.emplace_back(bx, by);
                int steps = static_cast<int>(RandRange(3.0f, 6.0f));
                for (int s = 0; s < steps; ++s)
                {
                    bx += dir * RandRange(8.0f, 24.0f);
                    by += RandRange(12.0f, 26.0f);
                    br.emplace_back(bx, by);
                }
                bolt.branches.push_back(std::move(br));
            }
        }

        bolt.maxLife = RandRange(0.24f, 0.42f);
        bolt.life    = bolt.maxLife;
    }

    void InitParticles(NullUIState& state)
    {
        state.rain.clear();
        const float leftW = NullTheme::kWinWidth * NullTheme::kSplitLeftRatio;
        for (int i = 0; i < 68; ++i)
        {
            NullRainDrop d;
            d.x     = RandRange(0.0f, leftW);
            d.y     = RandRange(0.0f, static_cast<float>(NullTheme::kWinHeight));
            d.len   = RandRange(12.0f, 26.0f);
            d.speed = RandRange(380.0f, 640.0f);
            d.alpha = RandRange(0.10f, 0.30f);
            state.rain.push_back(d);
        }

        state.petals.clear();
        for (int i = 0; i < 52; ++i)
        {
            NullPetal p;
            p.x         = RandRange(0.0f, static_cast<float>(NullTheme::kWinWidth));
            p.y         = RandRange(0.0f, static_cast<float>(NullTheme::kWinHeight));
            p.size      = RandRange(2.4f, 4.8f);
            p.speedX    = RandRange(-18.0f, 12.0f);
            p.speedY    = RandRange(18.0f, 40.0f);
            p.angle     = RandRange(0.0f, 6.283f);
            p.rotSpeed  = RandRange(-2.2f, 2.2f);
            p.swayPhase = RandRange(0.0f, 6.283f);
            p.alpha     = RandRange(0.28f, 0.72f);
            state.petals.push_back(p);
        }
    }

    void UpdateSimulation(NullUIState& state, float dt)
    {
        dt = (std::min)(dt, 0.05f);

        if (state.toastTimer > 0.0f)
            state.toastTimer = (std::max)(0.0f, state.toastTimer - dt);

        if (state.loginStatusTimer > 0.0f)
        {
            state.loginStatusTimer -= dt;
            if (state.loginStatusTimer <= 0.0f && state.screen == NullScreen::Login)
                state.loginStatus = "Ready to sign in";
        }

        StormAudio::SetActive(state.screen == NullScreen::Login);

        if (state.screen == NullScreen::Login)
        {
            const float leftW = NullTheme::kWinWidth * NullTheme::kSplitLeftRatio;
            const float winH  = static_cast<float>(NullTheme::kWinHeight);

            for (auto& d : state.rain)
            {
                d.y += d.speed * dt;
                d.x -= 28.0f * dt;
                if (d.y > winH + d.len)
                {
                    d.y = -d.len;
                    d.x = RandRange(0.0f, leftW + 30.0f);
                }
                if (d.x < -10.0f)
                    d.x = leftW + 10.0f;
            }

            state.nextLightningTimer -= dt;
            if (state.nextLightningTimer <= 0.0f)
            {
                GenerateLightningBolt(state.bolt, leftW, winH);
                state.flashIntensity        = RandRange(0.68f, 0.96f);
                state.secondaryFlash        = RandRange(0.32f, 0.55f);
                state.screenShake           = RandRange(1.5f, 3.2f);
                state.pendingThunderVariant = (RandRange(0.0f, 1.0f) < 0.62f) ? 0 : 1;
                state.pendingThunderDelay   = (state.pendingThunderVariant == 0)
                    ? RandRange(0.06f, 0.16f)
                    : RandRange(0.18f, 0.35f);
                state.nextLightningTimer    = RandRange(6.2f, 11.2f);
            }

            if (state.pendingThunderDelay >= 0.0f)
            {
                state.pendingThunderDelay -= dt;
                if (state.pendingThunderDelay <= 0.0f)
                {
                    StormAudio::TriggerThunder(state.pendingThunderVariant);
                    state.pendingThunderDelay = -1.0f;
                }
            }

            if (state.bolt.life > 0.0f)
                state.bolt.life = (std::max)(0.0f, state.bolt.life - dt);

            state.flashIntensity = (std::max)(0.0f, state.flashIntensity - dt * 2.5f);
            if (state.flashIntensity < 0.25f && state.secondaryFlash > 0.0f)
            {
                state.flashIntensity = (std::max)(state.flashIntensity, state.secondaryFlash);
                state.secondaryFlash = 0.0f;
            }
            state.screenShake = (std::max)(0.0f, state.screenShake - dt * 10.0f);
        }
        else
        {
            const float winW = static_cast<float>(NullTheme::kWinWidth);
            const float winH = static_cast<float>(NullTheme::kWinHeight);
            for (auto& p : state.petals)
            {
                p.swayPhase += dt * 1.4f;
                p.x += (p.speedX + std::sin(p.swayPhase) * 18.0f) * dt;
                p.y += p.speedY * dt;
                p.angle += p.rotSpeed * dt;
                if (p.y > winH + 10.0f)
                {
                    p.y = -10.0f;
                    p.x = RandRange(0.0f, winW);
                }
                if (p.x < -10.0f) p.x = winW + 8.0f;
                if (p.x > winW + 10.0f) p.x = -8.0f;
            }
        }

        if (state.screen == NullScreen::Waiting)
            state.shurikenAngle += dt * 4.8f;
    }

    void DrawPetals(ImDrawList* dl, const NullUIState& state)
    {
        for (const auto& p : state.petals)
        {
            const float c = std::cos(p.angle);
            const float s = std::sin(p.angle);
            const float rx = p.size * 1.15f;
            const float ry = p.size * 0.52f;
            ImVec2 pts[4] = {
                ImVec2(p.x + c * rx, p.y + s * rx),
                ImVec2(p.x - s * ry, p.y + c * ry),
                ImVec2(p.x - c * rx, p.y - s * rx),
                ImVec2(p.x + s * ry, p.y - c * ry),
            };
            ImU32 col = IM_COL32(235, 198, 210, static_cast<int>(p.alpha * 255.0f));
            dl->AddQuadFilled(pts[0], pts[1], pts[2], pts[3], col);
        }
    }

    void DrawLoginStormBackdrop(ImDrawList* dl, NullUIState& state, const NullFonts& fonts, const NullTextures& textures)
    {
        const float winW  = static_cast<float>(NullTheme::kWinWidth);
        const float winH  = static_cast<float>(NullTheme::kWinHeight);
        const float leftW = std::floor(winW * NullTheme::kSplitLeftRatio);

        ImVec2 shake(0, 0);
        if (state.screenShake > 0.05f)
        {
            shake.x = RandRange(-state.screenShake, state.screenShake);
            shake.y = RandRange(-state.screenShake * 0.6f, state.screenShake * 0.6f);
        }

        dl->PushClipRect(ImVec2(0, 0), ImVec2(leftW, winH), true);
        dl->AddRectFilled(ImVec2(0, 0), ImVec2(leftW, winH), IM_COL32(10, 10, 12, 255));

        if (textures.samuraiLogin.IsValid())
        {
            float texRatio = static_cast<float>(textures.samuraiLogin.width) / static_cast<float>(textures.samuraiLogin.height);
            float panRatio = leftW / winH;
            ImVec2 uv0(0, 0), uv1(1, 1);
            if (texRatio > panRatio)
            {
                float crop = (1.0f - panRatio / texRatio) * 0.5f;
                uv0.x = crop;
                uv1.x = 1.0f - crop;
            }
            else
            {
                float crop = (1.0f - texRatio / panRatio) * 0.68f;
                uv0.y = crop;
                uv1.y = 1.0f;
            }
            dl->AddImage(reinterpret_cast<ImTextureID>(textures.samuraiLogin.srv),
                         ImVec2(-4.0f + shake.x, -4.0f + shake.y),
                         ImVec2(leftW + 4.0f + shake.x, winH + 4.0f + shake.y),
                         uv0, uv1);
        }

        for (const auto& d : state.rain)
        {
            ImU32 rCol = IM_COL32(225, 232, 244, static_cast<int>(d.alpha * 255.0f));
            dl->AddLine(ImVec2(d.x, d.y), ImVec2(d.x - d.len * 0.08f, d.y + d.len), rCol, 1.0f);
        }

        if (state.bolt.life > 0.0f && state.bolt.mainPath.size() >= 2)
        {
            float a = std::clamp(state.bolt.life / state.bolt.maxLife, 0.0f, 1.0f);
            ImU32 glowCol = IM_COL32(205, 220, 255, static_cast<int>(a * 110.0f));
            ImU32 coreCol = IM_COL32(250, 252, 255, static_cast<int>(a * 245.0f));
            dl->AddPolyline(state.bolt.mainPath.data(), static_cast<int>(state.bolt.mainPath.size()), glowCol, 0, 5.5f);
            dl->AddPolyline(state.bolt.mainPath.data(), static_cast<int>(state.bolt.mainPath.size()), coreCol, 0, 1.9f);
            for (const auto& br : state.bolt.branches)
            {
                if (br.size() >= 2)
                {
                    dl->AddPolyline(br.data(), static_cast<int>(br.size()), glowCol, 0, 3.0f);
                    dl->AddPolyline(br.data(), static_cast<int>(br.size()), coreCol, 0, 1.1f);
                }
            }
        }

        if (state.flashIntensity > 0.01f)
        {
            dl->AddRectFilled(ImVec2(0, 0), ImVec2(leftW, winH),
                              IM_COL32(230, 238, 255, static_cast<int>(state.flashIntensity * 88.0f)));
        }

        dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(leftW, 85.0f),
                                    IM_COL32(8, 8, 10, 140), IM_COL32(8, 8, 10, 140),
                                    IM_COL32(8, 8, 10, 0), IM_COL32(8, 8, 10, 0));

        if (fonts.jpLarge)
        {
            const char* kanji[] = { u8"\u4F8D", u8"\u5F71", u8"\u5FA9", u8"\u5203" };
            for (int i = 0; i < 4; ++i)
            {
                dl->AddText(fonts.jpLarge, 62.0f, ImVec2(14.0f, 70.0f + i * 76.0f),
                            IM_COL32(115, 118, 125, 86), kanji[i]);
            }
        }

        ImFont* bFont = fonts.brand ? fonts.brand : ImGui::GetFont();
        const float bSize = 41.0f;
        ImVec2 bSz = bFont->CalcTextSizeA(bSize, FLT_MAX, 0.0f, NullTheme::kBrandText);
        ImVec2 titlePos(std::floor((leftW - bSz.x) * 0.44f), 96.0f);
        NullWidgets::DrawBrandTitle(dl, titlePos, bSize, bFont, IM_COL32(252, 252, 255, 255), true);
        NullWidgets::DrawShuriken(dl, ImVec2(titlePos.x + bSz.x + 26.0f, titlePos.y + bSz.y * 0.50f),
                                   11.5f, 0.45f, IM_COL32(220, 224, 232, 210), false);

        ImFont* boldF = fonts.bold ? fonts.bold : ImGui::GetFont();
        ImVec2 tagSz = boldF->CalcTextSizeA(17.5f, FLT_MAX, 0.0f, NullTheme::kTagline);
        dl->AddText(boldF, 17.5f, ImVec2(titlePos.x + (bSz.x - tagSz.x) * 0.48f, titlePos.y + bSz.y + 14.0f),
                    IM_COL32(244, 244, 248, 255), NullTheme::kTagline);

        if (fonts.jpSmall)
        {
            const char* jpSub = u8"\u9ED2\u3044\u5F71  \u9759\u304B\u306A\u9580  \u6700\u5F8C\u306E\u8A93\u3044";
            ImVec2 jpSz = fonts.jpSmall->CalcTextSizeA(13.0f, FLT_MAX, 0.0f, jpSub);
            ImVec2 jpPos(titlePos.x + (bSz.x - jpSz.x) * 0.48f, titlePos.y + bSz.y + 42.0f);
            dl->AddText(fonts.jpSmall, 13.0f, ImVec2(jpPos.x + 1.0f, jpPos.y + 1.0f),
                        IM_COL32(0, 0, 0, 190), jpSub);
            dl->AddText(fonts.jpSmall, 13.0f, jpPos,
                        IM_COL32(215, 216, 224, 235), jpSub);
        }

        const float statY = winH - 58.0f;
        dl->AddRectFilled(ImVec2(50.0f, statY), ImVec2(52.0f, statY + 20.0f), IM_COL32(235, 235, 240, 230));
        ImFont* regF = fonts.regular ? fonts.regular : ImGui::GetFont();
        dl->AddText(regF, 13.5f, ImVec2(65.0f, statY + 4.0f), IM_COL32(0, 0, 0, 210), state.loginStatus.c_str());
        dl->AddText(regF, 13.5f, ImVec2(64.0f, statY + 3.0f), IM_COL32(240, 240, 245, 245), state.loginStatus.c_str());

        dl->PopClipRect();

        // Right panel fill
        dl->AddRectFilled(ImVec2(leftW, 0), ImVec2(winW, winH), NullTheme::U32(NullTheme::BgLoginRight()));
        dl->AddLine(ImVec2(leftW, 0), ImVec2(leftW, winH), IM_COL32(26, 26, 30, 255), 1.0f);
        dl->AddText(regF, 12.5f, ImVec2(leftW + 22.0f, 18.0f), NullTheme::U32(NullTheme::TextMuted()), NullTheme::kVersionText);
    }

    int DrawWaitingScreen(ImDrawList* dl, NullUIState& state, const NullFonts& fonts, const NullTextures& textures,
                          const ImVec4& accent, const char* statusText)
    {
        const float winW = static_cast<float>(NullTheme::kWinWidth);
        const float winH = static_cast<float>(NullTheme::kWinHeight);

        dl->AddRectFilled(ImVec2(0, 0), ImVec2(winW, winH), NullTheme::U32(NullTheme::BgMain()));
        DrawPetals(dl, state);

        NullWidgets::DrawBrandTitle(dl, ImVec2(40.0f, 20.0f), 32.0f, fonts.brand, IM_COL32(252, 252, 255, 255), false);
        int action = NullWidgets::DrawWindowControls(dl, ImVec2(winW, 0), 48.0f, false, state, accent);

        if (textures.toriiGate.IsValid())
        {
            const float targetW = 450.0f;
            float aspect = static_cast<float>(textures.toriiGate.height) / static_cast<float>(textures.toriiGate.width);
            float targetH = targetW * aspect;
            dl->AddImage(reinterpret_cast<ImTextureID>(textures.toriiGate.srv),
                         ImVec2(winW - targetW + 68.0f, winH - targetH + 40.0f),
                         ImVec2(winW + 68.0f, winH + 40.0f),
                         ImVec2(0, 0), ImVec2(1, 1),
                         IM_COL32(255, 220, 234, 240));
        }
        else
        {
            NullWidgets::DrawToriiGateBackdrop(dl, ImVec2(winW - 10.0f, winH - 12.0f), 1.15f,
                                                NullTheme::WithAlpha(accent, 0.72f));
        }

        ImVec2 center(winW * 0.5f, winH * 0.44f);
        NullWidgets::DrawShuriken(dl, center, 22.0f, state.shurikenAngle, IM_COL32(215, 218, 224, 240), true);
        NullWidgets::DrawShuriken(dl, center, 22.0f, state.shurikenAngle, IM_COL32(255, 255, 255, 200), false);

        ImFont* boldF = fonts.bold ? fonts.bold : ImGui::GetFont();
        const char* waitStr = (statusText && statusText[0] != '\0') ? statusText : "Waiting For Game...";
        ImVec2 wSz = boldF->CalcTextSizeA(15.0f, FLT_MAX, 0.0f, waitStr);
        dl->AddText(boldF, 15.0f, ImVec2(center.x - wSz.x * 0.5f, center.y + 40.0f),
                    NullTheme::U32(NullTheme::TextBright()), waitStr);

        ImFont* regF = fonts.regular ? fonts.regular : boldF;
        const char* hint = "Click anywhere to return to Dashboard";
        ImVec2 hSz = regF->CalcTextSizeA(12.0f, FLT_MAX, 0.0f, hint);
        dl->AddText(regF, 12.0f, ImVec2(center.x - hSz.x * 0.5f, center.y + 66.0f),
                    NullTheme::U32(NullTheme::TextSubtle()), hint);

        ImGui::SetCursorScreenPos(ImVec2(0, 56.0f));
        ImGui::InvisibleButton("##lx_skip_wait", ImVec2(winW, winH - 56.0f));
        if (ImGui::IsItemClicked())
            state.screen = NullScreen::Dashboard;

        const float barY = winH - 3.0f;
        const float barW = 54.0f;
        const float travelX = winW * (0.34f + 0.16f * std::sin(state.shurikenAngle * 0.5f));
        dl->AddRectFilled(ImVec2(0, barY), ImVec2(winW, winH), IM_COL32(30, 18, 24, 255));
        dl->AddRectFilled(ImVec2(travelX, barY), ImVec2(travelX + barW, winH), NullTheme::U32(accent));
        dl->AddRect(ImVec2(0, 0), ImVec2(winW, winH), NullTheme::WithAlpha(accent, 0.72f), 0.0f, 0, 1.4f);
        return action;
    }

    int DrawModeSelectScreen(ImDrawList* dl, NullUIState& state, const NullFonts& fonts, const ImVec4& accent,
                             const char* btn1Label, const char* btn2Label, const char* statusText, int& outWinAction)
    {
        const float winW = static_cast<float>(NullTheme::kWinWidth);
        const float winH = static_cast<float>(NullTheme::kWinHeight);

        dl->AddRectFilled(ImVec2(0, 0), ImVec2(winW, winH), NullTheme::U32(NullTheme::BgMain()));
        DrawPetals(dl, state);

        NullWidgets::DrawBrandTitle(dl, ImVec2(40.0f, 20.0f), 32.0f, fonts.brand, IM_COL32(252, 252, 255, 255), false);
        outWinAction = NullWidgets::DrawWindowControls(dl, ImVec2(winW, 0), 48.0f, false, state, accent);

        int clicked = 0;
        const ImVec2 btnSize(280.0f, 60.0f);
        const float bx = (winW - btnSize.x) * 0.5f;
        ImGui::PushFont(fonts.bold ? fonts.bold : ImGui::GetFont());

        ImGui::SetCursorScreenPos(ImVec2(bx, winH * 0.36f));
        if (NullWidgets::ActionButton("##lx_mode_1", btn1Label, accent, btnSize, true))
            clicked = 1;

        ImGui::SetCursorScreenPos(ImVec2(bx, winH * 0.36f + btnSize.y + 18.0f));
        if (NullWidgets::ActionButton("##lx_mode_2", btn2Label, accent, btnSize, false))
            clicked = 2;

        ImGui::PopFont();

        const float statY = winH - 58.0f;
        dl->AddRectFilled(ImVec2(66.0f, statY), ImVec2(68.0f, statY + 20.0f), IM_COL32(235, 235, 240, 230));
        ImFont* boldF = fonts.bold ? fonts.bold : ImGui::GetFont();
        dl->AddText(boldF, 13.5f, ImVec2(80.0f, statY + 3.0f), NullTheme::U32(NullTheme::TextBright()),
                    (statusText && statusText[0]) ? statusText : "Ready.");

        dl->AddRect(ImVec2(0, 0), ImVec2(winW, winH), NullTheme::WithAlpha(accent, 0.72f), 0.0f, 0, 1.4f);
        return clicked;
    }

    int DrawDashboardHeader(ImDrawList* dl, NullUIState& state, const NullFonts& fonts, const ImVec4& accent)
    {
        const float winW = static_cast<float>(NullTheme::kWinWidth);
        const float winH = static_cast<float>(NullTheme::kWinHeight);

        dl->AddRectFilled(ImVec2(0, 0), ImVec2(winW, winH), NullTheme::U32(NullTheme::BgMain()), NullTheme::kMainRounding);

        // Brand left
        NullWidgets::DrawBrandTitle(dl, ImVec2(32.0f, 20.0f), 30.0f, fonts.brand, IM_COL32(252, 252, 255, 255), false);

        // Window controls far right
        int action = NullWidgets::DrawWindowControls(dl, ImVec2(winW, 0), 40.0f, false, state, accent);

        struct TabDef { NullDashTab id; const char* label; float w; };
        const TabDef tabs[] = {
            { NullDashTab::Setup,  "Setup",  84.0f },
            { NullDashTab::Combat, "Combat", 94.0f },
            { NullDashTab::Vision, "Vision", 90.0f },
            { NullDashTab::Brutal, "Brutal", 88.0f },
            { NullDashTab::Apk,    "APK",    74.0f },
            { NullDashTab::Gear,   "Gear",   78.0f },
        };

        const float gap = 8.0f;
        float totalTabsW = 0.0f;
        for (int i = 0; i < 6; ++i) totalTabsW += tabs[i].w + (i < 5 ? gap : 0.0f);

        float tx = winW - 76.0f - totalTabsW;
        const float ty = 20.0f;
        const float th = 34.0f;

        float targetLineX = tx;
        float targetLineW = tabs[0].w;

        ImFont* boldF = fonts.bold ? fonts.bold : ImGui::GetFont();
        ImGui::PushFont(boldF);

        for (int i = 0; i < 6; ++i)
        {
            const auto& t = tabs[i];
            const bool active = (state.tab == t.id);
            ImVec2 tMin(tx, ty);
            ImVec2 tMax(tx + t.w, ty + th);

            ImGui::SetCursorScreenPos(tMin);
            ImGui::InvisibleButton((std::string("##lx_tab_") + t.label).c_str(), ImVec2(t.w, th));
            bool hov = ImGui::IsItemHovered();
            if (ImGui::IsItemClicked())
                state.tab = t.id;

            if (active)
            {
                dl->AddRectFilled(tMin, tMax, NullTheme::WithAlpha(accent, 0.07f), NullTheme::kControlRounding);
                dl->AddRect(tMin, tMax, NullTheme::U32(accent, 0.90f), NullTheme::kControlRounding, 0, 1.0f);
                targetLineX = tMin.x;
                targetLineW = t.w;
            }
            else if (hov)
            {
                dl->AddRectFilled(tMin, tMax, NullTheme::WithAlpha(accent, 0.03f), NullTheme::kControlRounding);
            }

            ImU32 col = active ? NullTheme::U32(accent)
                : (hov ? NullTheme::U32(NullTheme::TextBright()) : IM_COL32(215, 214, 220, 235));

            ImVec2 lblSz = ImGui::CalcTextSize(t.label);
            const float contentW = lblSz.x + 20.0f;
            const float cx = tMin.x + (t.w - contentW) * 0.5f;
            dl->AddText(ImVec2(cx, tMin.y + (th - lblSz.y) * 0.5f), col, t.label);

            ImVec2 ic(cx + lblSz.x + 13.0f, tMin.y + th * 0.5f);
            switch (t.id)
            {
            case NullDashTab::Setup:  NullWidgets::DrawSetupIcon(dl, ic, 11.5f, col); break;
            case NullDashTab::Combat: NullWidgets::DrawShuriken(dl, ic, 6.8f, 0.0f, col, false); break;
            case NullDashTab::Vision: NullWidgets::DrawEyeIcon(dl, ic, 6.8f, col); break;
            case NullDashTab::Brutal: NullWidgets::DrawToriiIcon(dl, ic, 12.0f, col); break;
            case NullDashTab::Apk:    NullWidgets::DrawHexIcon(dl, ic, 6.6f, col); break;
            case NullDashTab::Gear:   NullWidgets::DrawGearIcon(dl, ic, 6.4f, col); break;
            }

            tx += t.w + gap;
        }
        ImGui::PopFont();

        if (!state.tabUnderlineInit)
        {
            state.tabUnderlineX    = targetLineX;
            state.tabUnderlineW    = targetLineW;
            state.tabUnderlineInit = true;
        }
        else
        {
            float lerp = (std::min)(1.0f, ImGui::GetIO().DeltaTime * 14.0f);
            state.tabUnderlineX += (targetLineX - state.tabUnderlineX) * lerp;
            state.tabUnderlineW += (targetLineW - state.tabUnderlineW) * lerp;
        }

        const float divY = 68.0f;
        dl->AddLine(ImVec2(32.0f, divY), ImVec2(winW - 32.0f, divY), NullTheme::WithAlpha(accent, 0.25f), 1.0f);
        dl->AddRectFilled(ImVec2(state.tabUnderlineX, divY - 1.0f),
                          ImVec2(state.tabUnderlineX + state.tabUnderlineW, divY + 1.5f),
                          NullTheme::U32(accent), 2.5f);
        return action;
    }

    void DrawDashboardChrome(ImDrawList* dl, const NullUIState& state, const NullFonts& fonts, const ImVec4& accent)
    {
        const float winW = static_cast<float>(NullTheme::kWinWidth);
        const float winH = static_cast<float>(NullTheme::kWinHeight);
        ImFont* regF = fonts.regular ? fonts.regular : ImGui::GetFont();

        if (state.toastTimer > 0.0f && !state.toastText.empty())
        {
            float a = (std::min)(1.0f, state.toastTimer);
            dl->AddRectFilled(ImVec2(32.0f, winH - 32.0f), ImVec2(34.0f, winH - 16.0f), NullTheme::WithAlpha(accent, a));
            dl->AddText(regF, 12.5f, ImVec2(42.0f, winH - 31.0f),
                        IM_COL32(230, 230, 236, static_cast<int>(a * 235.0f)), state.toastText.c_str());
        }
        else
        {
            ImFont* boldF = fonts.bold ? fonts.bold : regF;
            dl->AddRectFilled(ImVec2(32.0f, winH - 30.0f), ImVec2(34.5f, winH - 16.0f), NullTheme::U32(accent));
            dl->AddText(boldF, 12.5f, ImVec2(42.0f, winH - 30.0f),
                        NullTheme::U32(accent),
                        "NULL");
        }

        // Thin accent outer border (curved to match the rounded main window)
        dl->AddRect(ImVec2(0, 0), ImVec2(winW, winH), NullTheme::WithAlpha(accent, 0.55f), NullTheme::kMainRounding, 0, 1.2f);

        // 360° orbiting accent border runner (smoothly wraps top -> right -> bottom -> left)
        const float cr       = NullTheme::kMainRounding;
        const float straightW = (std::max)(0.0f, winW - cr * 2.0f);
        const float straightH = (std::max)(0.0f, winH - cr * 2.0f);
        const float arc      = 0.5f * 3.1415926535f * cr;
        const float perim    = 2.0f * straightW + 2.0f * straightH + 4.0f * arc;
        const float speedPx  = 240.0f;
        const float head     = std::fmod(static_cast<float>(ImGui::GetTime()) * speedPx, perim);
        const float segLen   = 110.0f;
        const int   steps    = 44;
        const float thick    = 3.0f;

        auto PointOnPerimeter = [&](float d) -> ImVec2
        {
            d = std::fmod(d + perim, perim);
            if (d < straightW) return ImVec2(cr + d, 0.0f);
            d -= straightW;
            if (d < arc)
            {
                float a = -1.5707963f + (d / arc) * 1.5707963f;
                return ImVec2(winW - cr + std::cos(a) * cr, cr + std::sin(a) * cr);
            }
            d -= arc;
            if (d < straightH) return ImVec2(winW, cr + d);
            d -= straightH;
            if (d < arc)
            {
                float a = (d / arc) * 1.5707963f;
                return ImVec2(winW - cr + std::cos(a) * cr, winH - cr + std::sin(a) * cr);
            }
            d -= arc;
            if (d < straightW) return ImVec2(winW - cr - d, winH);
            d -= straightW;
            if (d < arc)
            {
                float a = 1.5707963f + (d / arc) * 1.5707963f;
                return ImVec2(cr + std::cos(a) * cr, winH - cr + std::sin(a) * cr);
            }
            d -= arc;
            if (d < straightH) return ImVec2(0.0f, winH - cr - d);
            d -= straightH;
            float a = 3.14159265f + (d / arc) * 1.5707963f;
            return ImVec2(cr + std::cos(a) * cr, cr + std::sin(a) * cr);
        };

        for (int i = 0; i < steps; ++i)
        {
            float t0 = static_cast<float>(i) / static_cast<float>(steps);
            float t1 = static_cast<float>(i + 1) / static_cast<float>(steps);
            ImVec2 p0 = PointOnPerimeter(head - segLen * (1.0f - t0));
            ImVec2 p1 = PointOnPerimeter(head - segLen * (1.0f - t1));
            float alpha = t1 * t1; // sleek bright head fading smoothly into tail
            dl->AddLine(p0, p1, NullTheme::WithAlpha(accent, alpha * 0.28f), 9.0f);
            dl->AddLine(p0, p1, NullTheme::WithAlpha(accent, alpha), thick);
        }
    }
}
