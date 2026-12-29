
#include "Visual.hpp"
#include <src/Globals.hpp>
#include <EspLines/Math/WordToScreen.hpp>
#include <EspLines/Math/Vector/Vector2.hpp>
#include <Windows.h>
#include <imgui.h>
#include <cmath>
#include <iostream>
#include <unordered_map>
#include <vector>
#include <algorithm>
#include <imgui_internal.h>
#include <src/Fonts/Fonts.hpp>
#include "EspLines\Math\Vector\Vector3.hpp"
#include "NameGun.h"
#include <EspLines/Memory/Memory.hpp>
#include <EspLines/Offsets.hpp>


struct HealthBarState {
    float AnimatedHealth = 1.0f;
    float LastUpdateTime = 0.0f;
};

static std::unordered_map<int, HealthBarState> healthBarStates;

inline ImVec2 operator*(const ImVec2& lhs, float rhs)
{
    return ImVec2(lhs.x * rhs, lhs.y * rhs);
}

void DrawHorizontalHealthBarTop(short CurrentHealth, short MaxHealth, float x, float y, float w, int GlowRadius = 10)
{
    ImDrawList* DrawList = ImGui::GetForegroundDrawList();
    if (MaxHealth <= 0) return;

    float HealthPercentage = static_cast<float>(CurrentHealth) / MaxHealth;
    float FilledBarWidth = w * HealthPercentage;
    float BarHeight = 2.5f;

    ImVec4 GreenColor = ImVec4(0.0f, 1.0f, 0.0f, 1.0f);
    ImVec4 YellowColor = ImVec4(1.0f, 1.0f, 0.0f, 1.0f);
    ImVec4 RedColor = ImVec4(1.0f, 0.0f, 0.0f, 1.0f);

    ImVec4 HealthColor = (HealthPercentage > 0.5f)
        ? ImLerp(GreenColor, YellowColor, (1.0f - HealthPercentage) * 2.0f)
        : ImLerp(YellowColor, RedColor, (0.5f - HealthPercentage) * 2.0f);

    ImVec4 GlowColor = (HealthPercentage > 0.5f) ? GreenColor :
        (HealthPercentage > 0.25f) ? YellowColor : RedColor;

    ImU32 BarColorU32 = ImGui::ColorConvertFloat4ToU32(HealthColor);

    // background
    DrawList->AddRectFilled(
        ImVec2(x, y),
        ImVec2(x + w, y + BarHeight),
        IM_COL32(0, 0, 0, 128)
    );

    // glow pass
    for (int i = GlowRadius; i > 0; --i) {
        float Alpha = 25.0f * (1.0f - ((float)i / GlowRadius));
        DrawList->AddRectFilled(
            ImVec2(x - i, y - i),
            ImVec2(x + FilledBarWidth + i, y + BarHeight + i),
            IM_COL32(
                int(GlowColor.x * 255),
                int(GlowColor.y * 255),
                int(GlowColor.z * 255),
                (int)Alpha
            )
        );
    }

    // filled bar
    DrawList->AddRectFilled(
        ImVec2(x, y),
        ImVec2(x + FilledBarWidth, y + BarHeight),
        BarColorU32
    );
}


void DrawVerticalHealthBar(short CurrentHealth, short MaxHealth, ImVec2 Position, float TotalHeight)
{
    ImDrawList* drawList = ImGui::GetForegroundDrawList();

    if (MaxHealth <= 0) return;
    float healthPercent = std::clamp((float)CurrentHealth / (float)MaxHealth, 0.0f, 1.0f);
    float filledHeight = TotalHeight * healthPercent;
    const float barWidth = 2.5f;

    ImVec4 green(0.f, 1.f, 0.f, 1.f);
    ImVec4 yellow(1.f, 1.f, 0.f, 1.f);
    ImVec4 red(1.f, 0.f, 0.f, 1.f);

    ImVec4 barColor =
        (healthPercent > 0.5f)
        ? ImLerp(green, yellow, (1.f - healthPercent) * 2.f)
        : ImLerp(yellow, red, (0.5f - healthPercent) * 2.f);

    ImU32 barColorU32 = ImGui::ColorConvertFloat4ToU32(barColor);

    float top = Position.y + (TotalHeight - filledHeight);

    // background
    drawList->AddRectFilled(
        ImVec2(Position.x, Position.y),
        ImVec2(Position.x + barWidth, Position.y + TotalHeight),
        IM_COL32(0, 0, 0, 120)
    );

    // health fill
    drawList->AddRectFilled(
        ImVec2(Position.x, top),
        ImVec2(Position.x + barWidth, Position.y + TotalHeight),
        barColorU32
    );
}

void DrawHealthBarBelowFullBox(short CurrentHealth, short MaxHealth, float x, float y, float w, float h) {
    ImDrawList* DrawList = ImGui::GetForegroundDrawList();

    // Prevent divide-by-zero
    if (MaxHealth <= 0) return;

    float HealthPercentage = static_cast<float>(CurrentHealth) / MaxHealth;
    float FilledBarWidth = w * HealthPercentage;
    float BarHeight = 2.5f;
    float offsetY = 5.0f;

    // Gradient colors
    ImVec4 GreenColor = ImVec4(0.0f, 1.0f, 0.0f, 1.0f);
    ImVec4 YellowColor = ImVec4(1.0f, 1.0f, 0.0f, 1.0f);
    ImVec4 RedColor = ImVec4(1.0f, 0.0f, 0.0f, 1.0f);

    ImVec4 HealthBarColor = (HealthPercentage > 0.5f)
        ? ImLerp(GreenColor, YellowColor, (1.0f - HealthPercentage) * 2.0f)
        : ImLerp(YellowColor, RedColor, (0.5f - HealthPercentage) * 2.0f);

    ImU32 BarColorU32 = ImGui::ColorConvertFloat4ToU32(HealthBarColor);

    // Background bar
    DrawList->AddRectFilled(
        ImVec2(x, y + h + offsetY),
        ImVec2(x + w, y + h + offsetY + BarHeight),
        IM_COL32(0, 0, 0, 128)
    );

    // Filled portion of the health bar
    DrawList->AddRectFilled(
        ImVec2(x, y + h + offsetY),
        ImVec2(x + FilledBarWidth, y + h + offsetY + BarHeight),
        BarColorU32
    );

    // Draw health text (e.g., "135 HP")
    char healthText[12];
    snprintf(healthText, sizeof(healthText), "%d HP", CurrentHealth);

    ImVec2 textSize = ImGui::CalcTextSize(healthText);
    ImVec2 textPos = ImVec2(x + (w / 2.0f) - (textSize.x / 2.0f), y + h + offsetY + BarHeight + 2.0f); // Below the bar

    // Optional: Change text color based on health
    ImU32 textColor = IM_COL32(255, 255, 255, 230); // default white
    if (HealthPercentage <= 0.25f)
        textColor = IM_COL32(255, 60, 60, 230); // red-ish
    else if (HealthPercentage <= 0.5f)
        textColor = IM_COL32(255, 215, 0, 230); // yellow

    DrawList->AddText(textPos, textColor, healthText);
}


void DrawPlayerHealthBar(
    int entityId,
    short CurrentHealth,
    short MaxHealth,
    const ImVec2& headPos,
    float boxWidth,
    float boxHeight,
    int positionType)
{
    if (MaxHealth <= 0 || positionType == 0) return;

    float x = headPos.x - (boxWidth / 2.0f);
    float y = headPos.y;
    float w = boxWidth;
    float h = boxHeight;

    switch (positionType)
    {
    case 1: // Left
    {
        ImVec2 barPos(x - 8.0f, y);
        DrawVerticalHealthBar(CurrentHealth, MaxHealth, barPos, h);
        break;
    }

    case 2: // Right
    {
        ImVec2 barPos(x + w + 4.0f, y);
        DrawVerticalHealthBar(CurrentHealth, MaxHealth, barPos, h);
        break;
    }

    case 3: // Top
    {
        float barWidth = w;
        float barHeight = 4.0f;
        ImVec2 barPos(x, y - (barHeight + 6.0f));

        DrawHorizontalHealthBarTop(CurrentHealth, MaxHealth, barPos.x, barPos.y, barWidth);
        break;
    }

    case 4: // Bottom
    {
        DrawHealthBarBelowFullBox(CurrentHealth, MaxHealth, x, y, w, h);
        break;
    }
    }
}

void DrawCorneredBox(float x, float y, float w, float h, ImColor color, float thickness, bool fillEnabled)
{
    ImDrawList* drawList = ImGui::GetForegroundDrawList();

    // Keep the same height adjustment as your original
    float newWidth = w;
    float newHeight = h * 1.15f;
    float newY = y - (newHeight - h);

    // Fill (if enabled)
    if (fillEnabled)
    {
        drawList->AddRectFilled(
            ImVec2(x, newY),
            ImVec2(x + newWidth, newY + newHeight),
            ImColor(
                g_Globals.Visuals.FillColor[0],
                g_Globals.Visuals.FillColor[1],
                g_Globals.Visuals.FillColor[2],
                g_Globals.Visuals.FillColor[3]
            )
        );
    }

    // Corner size
    float w6 = newWidth / 6.0f;
    float h6 = newHeight / 6.0f;

    // Top Left Corner
    drawList->AddLine(ImVec2(x, newY), ImVec2(x + w6, newY), color, thickness);
    drawList->AddLine(ImVec2(x, newY), ImVec2(x, newY + h6), color, thickness);

    // Top Right Corner
    drawList->AddLine(ImVec2(x + newWidth, newY), ImVec2(x + newWidth - w6, newY), color, thickness);
    drawList->AddLine(ImVec2(x + newWidth, newY), ImVec2(x + newWidth, newY + h6), color, thickness);

    // Bottom Left Corner
    drawList->AddLine(ImVec2(x, newY + newHeight), ImVec2(x + w6, newY + newHeight), color, thickness);
    drawList->AddLine(ImVec2(x, newY + newHeight), ImVec2(x, newY + newHeight - h6), color, thickness);

    // Bottom Right Corner
    drawList->AddLine(ImVec2(x + newWidth, newY + newHeight), ImVec2(x + newWidth - w6, newY + newHeight), color, thickness);
    drawList->AddLine(ImVec2(x + newWidth, newY + newHeight), ImVec2(x + newWidth, newY + newHeight - h6), color, thickness);
}
void DrawFullBox(float x, float y, float w, float h, ImColor color, float thickness) {
    auto drawList = ImGui::GetForegroundDrawList();

    float newWidth = w * 0.95f;
    float newHeight = h * 1.15f;
    float newX = x + (w - newWidth) / 2.0f;
    float newY = y - (newHeight - h);

    if (g_Globals.Visuals.FillColorBox) {
        drawList->AddRectFilled(
            ImVec2(newX, newY),
            ImVec2(newX + newWidth, newY + newHeight),
            ImColor(
                g_Globals.Visuals.FillColor[0],
                g_Globals.Visuals.FillColor[1],
                g_Globals.Visuals.FillColor[2],
                g_Globals.Visuals.FillColor[3]
            )
        );
    }

    drawList->AddRect(
        ImVec2(newX, newY),
        ImVec2(newX + newWidth, newY + newHeight),
        color,
        1.0f,
        ImDrawFlags_None,
        thickness * 0.5f
    );
}

void DrawGlowLine(const ImVec2& start, const ImVec2& end, ImU32 color, float thickness, float glowRadius, float feather)
{
    ImDrawList* drawList = ImGui::GetBackgroundDrawList();

    ImVec4 colorVec = ImGui::ColorConvertU32ToFloat4(color);

    int glowLayers = (int)(glowRadius / feather);
    if (glowLayers > 4) glowLayers = 4; // limit layers to prevent lag

    for (int i = glowLayers; i > 0; --i)
    {
        float scale = (float)i / glowLayers;
        float alpha = colorVec.w * scale * 0.15f;

        ImU32 glowColor = ImGui::ColorConvertFloat4ToU32(
            ImVec4(colorVec.x, colorVec.y, colorVec.z, alpha)
        );

        drawList->AddLine(start, end, glowColor, thickness + (i * feather));
    }

    // main line
    drawList->AddLine(start, end, color, thickness);
}

ImVec4 HSVtoRGB(float h, float s, float v)
{
    float r, g, b;

    int i = static_cast<int>(h * 6);
    float f = h * 6 - i;
    float p = v * (1 - s);
    float q = v * (1 - f * s);
    float t = v * (1 - (1 - f) * s);

    switch (i % 6) {
    case 0: r = v, g = t, b = p; break;
    case 1: r = q, g = v, b = p; break;
    case 2: r = p, g = v, b = t; break;
    case 3: r = p, g = q, b = v; break;
    case 4: r = t, g = p, b = v; break;
    case 5: r = v, g = p, b = q; break;
    default: r = g = b = 0; break;
    }

    return ImVec4(r, g, b, 1.0f);
}


void DrawGlowLineGradient(const ImVec2& start, const ImVec2& end, float thickness, float glowRadius, float feather)
{
    ImDrawList* drawList = ImGui::GetBackgroundDrawList();

    const int segments = 24; // reduced from 60

    ImVec2 diff(
        (end.x - start.x) / segments,
        (end.y - start.y) / segments
    );

    float time = (float)ImGui::GetTime();
    float speed = 0.3f;

    int glowLayers = (int)(glowRadius / feather);
    if (glowLayers > 3) glowLayers = 3; // clamp to prevent lag

    for (int i = 0; i < segments; i++)
    {
        ImVec2 segStart(start.x + diff.x * i, start.y + diff.y * i);
        ImVec2 segEnd(start.x + diff.x * (i + 1), start.y + diff.y * (i + 1));

        float t = (float)i / segments;
        float hue = fmodf(t + time * speed, 1.0f);

        ImVec4 colorVec = HSVtoRGB(hue, 1.f, 1.f);

        for (int g = glowLayers; g > 0; g--)
        {
            float alpha = (float)g / glowLayers * 0.12f;

            ImU32 glowColor = ImGui::ColorConvertFloat4ToU32(
                ImVec4(colorVec.x, colorVec.y, colorVec.z, alpha)
            );

            drawList->AddLine(segStart, segEnd, glowColor, thickness + g);
        }

        ImU32 mainColor = ImGui::ColorConvertFloat4ToU32(colorVec);
        drawList->AddLine(segStart, segEnd, mainColor, thickness);
    }
}

void ESP::Players()
{
    if (!g_Globals.EspConfig.Matrix) return;


    for (auto& [entityID, player] : g_Globals.EspConfig.Entities)
    {
        // Skip dead or unknown entities (only render real, known entities - NO unknown objects)
        if (player.IsDead || !player.IsKnown) {
            continue;
        }

        if (player.Address == g_Globals.EspConfig.LocalPlayer) {
            continue;  // Don't draw yourself
        }

        // Skip bots if configured
        if (player.Name.find("BOT") != std::string::npos && player.IsBot) {
            continue;
        }

        // Visibility check
        if (!g_Globals.Visuals.Wukong && !player.IsVisible) {
            continue;
        }

        // Distance check BEFORE expensive W2S calculations
        float dist = player.Distance;
        if (dist > g_Globals.Visuals.DistanceEsp) {
            continue;
        }


        ImVec2 headPosition = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, player.Head, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height); // Cabeça
        ImVec2 neckPosition = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, player.Neck, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height); // Pescoço
        ImVec2 leftShoulderPosition = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, player.LeftShoulder, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height); // Ombro Esquerdo
        ImVec2 rightShoulderPosition = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, player.RightShoulder, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height); // Ombro Direito
        ImVec2 leftElbowPosition = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, player.LeftElbow, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height); // Cotovelo Esquerdo
        ImVec2 rightElbowPosition = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, player.RightElbow, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height); // Cotovelo Direito
        ImVec2 leftWristPosition = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, player.LeftWrist, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height); // Pulso Esquerdo
        ImVec2 rightWristPosition = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, player.RightWrist, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height); // Pulso Direito
        ImVec2 leftHandPosition = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, player.LeftHand, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height); // Mão Esquerda
        ImVec2 rightHandPosition = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, player.RightHand, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height); // Mão Direita

        ImVec2 hipPosition = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, player.Hip, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height); // Quadril
        ImVec2 groinPosition = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, player.Groin, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height); // Virilha

        ImVec2 leftAnklePosition = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, player.LeftAnkle, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height); // Tornozelo Esquerdo
        ImVec2 rightAnklePosition = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, player.RightAnkle, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height); // Tornozelo Direito
        ImVec2 leftFootPosition = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, player.LeftFoot, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height); // Pé Esquerdo
        ImVec2 rightFootPosition = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, player.RightFoot, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height); // Pé Direito

        ImVec2 rootPosition = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, player.Root, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height); // Raiz do Corpo
        ImVec2 rootBonePosition = W2S::WorldToScreenImVec2(g_Globals.EspConfig.ViewMatrix, player.RootBone, g_Globals.EspConfig.Width, g_Globals.EspConfig.Height); // Osso Raiz

        const ImVec2 screenPositions[18] = {
            headPosition, neckPosition, leftShoulderPosition, rightShoulderPosition,
            leftElbowPosition, rightElbowPosition, leftWristPosition, rightWristPosition,
            leftHandPosition, rightHandPosition, hipPosition, groinPosition, leftAnklePosition,
            rightAnklePosition, leftFootPosition, rightFootPosition, rootPosition, rootBonePosition
        };

        bool invalidPosition = std::any_of(std::begin(screenPositions), std::end(screenPositions), [](const ImVec2& pos) {
            return pos.x < 1 || pos.y < 1;
            });

        if (invalidPosition) continue;

        float boxHeight = fabsf(headPosition.y - rootBonePosition.y);
        float boxWidth = boxHeight * 0.65f;
        const float scaledBoxHeight = boxHeight * 1.15f;
        const float boxTopY = headPosition.y - (scaledBoxHeight - boxHeight);

        if (player.Name.empty()) {
            player.Name = "BOT";
        }

        ImFont* nameFont = FWork::Fonts::NotoSansRegular ? FWork::Fonts::NotoSansRegular :
            (FWork::Fonts::NotoSansSymbolsRegular ? FWork::Fonts::NotoSansSymbolsRegular :
                (FWork::Fonts::NotoEmojiRegular ? FWork::Fonts::NotoEmojiRegular :
                    (FWork::Fonts::LexendRegular ? FWork::Fonts::LexendRegular :
                        (FWork::Fonts::ArialUnicode ? FWork::Fonts::ArialUnicode : FWork::Fonts::InterRegular))));

        const float nameFontSize = nameFont->FontSize * 0.80f;
        const float distFontSize = FWork::Fonts::InterBold->FontSize * 0.70f;
        const float levelFontSize = FWork::Fonts::InterBold->FontSize * 0.75f;
        ImVec2 nameTextSize = nameFont->CalcTextSizeA(nameFontSize, FLT_MAX, 0.0f, player.Name.c_str());
        const float textBlockHeight =
            (g_Globals.Visuals.Name ? nameTextSize.y : 0.0f) +
            (g_Globals.Visuals.Distance ? (distFontSize + 2.0f) : 0.0f) +
            ((g_Globals.Visuals.Name || g_Globals.Visuals.Distance) ? 4.0f : 0.0f);
        const float textTopY = boxTopY - textBlockHeight;



        if (g_Globals.Visuals.Lines)
        {
            auto drawList = ImGui::GetBackgroundDrawList();


            // ================= COLORS =================
            const ImColor realColor(
                g_Globals.Visuals.LinesColor[0],
                g_Globals.Visuals.LinesColor[1],
                g_Globals.Visuals.LinesColor[2],
                g_Globals.Visuals.LinesColor[3]
            );

            constexpr ImColor botColor(0.3f, 0.7f, 1.0f, 1.0f);
            constexpr ImColor femaleColor(1.0f, 0.3f, 0.7f, 1.0f);
            constexpr ImColor wukongColor(0.6f, 0.0f, 1.0f, 1.0f);

            // ================= COLOR SELECTION =================
            ImColor baseColor = realColor;

            if (g_Globals.Visuals.RainbowLines)
            {
                float hue = fmodf(ImGui::GetTime() * 0.30f, 1.0f);
                baseColor = ImColor(HSVtoRGB(hue, 1.f, 1.f));
            }
            else if (g_Globals.Visuals.Wukong)
            {
                baseColor = wukongColor;
            }
            else if (player.IsBot)
            {
                baseColor = botColor;
            }
            else if (player.IsFemale)
            {
                baseColor = femaleColor;
            }

            // ================= KNOCKED EFFECT =================
            ImColor finalColor = baseColor;
            if (player.Pose == XPose::Knocked)
            {
                float pulse = (sinf(ImGui::GetTime() * 5.0f) + 1.0f) * 0.5f;
                finalColor = ImColor(1.f, 0.f, 0.f, 0.5f + pulse * 0.5f);
            }

            // ================= SCREEN POINTS =================
            const float screenCenterX = g_Globals.EspConfig.Width * 0.5f;
            const ImVec2 screenTop(screenCenterX, 0.f);
            const ImVec2 screenBottom(screenCenterX, (float)g_Globals.EspConfig.Height);

            // ================= BOX CALC =================
            const float boxW = boxHeight * 0.65f;
            const float boxX = headPosition.x - boxW * 0.5f;

            const float newW = boxW * 0.95f;
            const float newH = boxHeight * 1.15f;
            const float newX = boxX + (boxW - newW) * 0.5f;
            const float newY = headPosition.y - (newH - boxHeight);

            const int lineMode = g_Globals.Visuals.EspLines;
            if (lineMode != 0)
            {
                ImVec2 attachPoint(
                    headPosition.x,
                    (lineMode == 1) ? headPosition.y : (boxTopY + scaledBoxHeight)
                );

                const ImVec2& lineEnd = (lineMode == 1) ? screenTop : screenBottom;
                const bool glow = g_Globals.Visuals.GlowLines;
                const float thickness = g_Globals.Visuals.LineThickness;

                if (glow)
                {
                    if (player.Pose == XPose::Knocked)
                    {
                        DrawGlowLine(attachPoint, lineEnd,
                            ImGui::GetColorU32(ImVec4(1.f, 0.f, 0.f, finalColor.Value.w)),
                            thickness, g_Globals.Visuals.GlowRadius, g_Globals.Visuals.GlowFeather);
                    }
                    else if (g_Globals.Visuals.RainbowLines)
                    {
                        DrawGlowLineGradient(attachPoint, lineEnd,
                            thickness, g_Globals.Visuals.GlowRadius, g_Globals.Visuals.GlowFeather);
                    }
                    else
                    {
                        DrawGlowLine(attachPoint, lineEnd, finalColor,
                            thickness, g_Globals.Visuals.GlowRadius, g_Globals.Visuals.GlowFeather);
                    }
                }
                else
                {
                    drawList->AddLine(attachPoint, lineEnd, finalColor, thickness);
                }
            }
        }

        if (g_Globals.Visuals.ShowNearEnemyCount)
        {
            static int realCount = 0, botCount = 0, femaleCount = 0;
            static int aliveCount = 0, knockedCount = 0;
            static float lastUpdate = 0.0f;

            const float now = ImGui::GetTime();

            // ================= UPDATE (THROTTLED) =================
            if (now - lastUpdate > 1.0f)
            {
                realCount = botCount = femaleCount = 0;
                aliveCount = knockedCount = 0;

                for (const auto& [id, e] : g_Globals.EspConfig.Entities)
                {
                    if (!e.IsKnown || e.IsDead) continue;

                    // State
                    if (e.IsKnocked)
                        knockedCount++;
                    else
                        aliveCount++;

                    // Type
                    if (e.IsBot)
                        botCount++;
                    else
                        realCount++;

                    if (e.IsFemale)
                        femaleCount++;
                }

                lastUpdate = now;
            }

            // ================= DRAW =================
            const float fontScale = g_Globals.Visuals.TextSize * (1.0f / 15.0f);

            char statsText[128];
            snprintf(statsText, sizeof(statsText),
                "Alive: %d | Knocked: %d\nPlayers: %d | Bots: %d | Females: %d",
                aliveCount, knockedCount, realCount, botCount, femaleCount
            );

            const char* titleText = "NULL CHEATS";

            ImFont* font = FWork::Fonts::InterSemiBold ?
                FWork::Fonts::InterSemiBold :
                ImGui::GetFont();

            ImGui::PushFont(font);
            ImDrawList* draw = ImGui::GetForegroundDrawList();

            const float fontSize = ImGui::GetFontSize() * fontScale;
            const float centerX = g_Globals.EspConfig.Width * 0.5f;
            const float baseY = g_Globals.EspConfig.Height * 0.10f;

            // Title
            ImVec2 titleSize = ImGui::CalcTextSize(titleText) * fontScale;
            ImVec2 titlePos(centerX - titleSize.x * 0.5f, baseY);

            // Stats
            ImVec2 statsSize = ImGui::CalcTextSize(statsText) * fontScale;
            ImVec2 statsPos(centerX - statsSize.x * 0.5f, baseY + titleSize.y + 5.0f);

            constexpr ImU32 textColor = IM_COL32(255, 255, 255, 255);
            constexpr ImU32 shadowColor = IM_COL32(0, 0, 0, 180);

            // Draw title with shadow
            draw->AddText(font, fontSize, ImVec2(titlePos.x + 1, titlePos.y + 1), shadowColor, titleText);
            draw->AddText(font, fontSize, titlePos, textColor, titleText);

            // Draw stats with shadow
            draw->AddText(font, fontSize, ImVec2(statsPos.x + 1, statsPos.y + 1), shadowColor, statsText);
            draw->AddText(font, fontSize, statsPos, textColor, statsText);

            ImGui::PopFont();
        }





        if (g_Globals.Visuals.Skeleton) {
            auto drawList = ImGui::GetForegroundDrawList();
            float baseCircleSize = 2.f;
            float distanceFactor = std::clamp(100.0f / dist, 0.5f, 1.5f);
            float circleSize = baseCircleSize * distanceFactor;

            ImColor skeletonColor = ImColor(
                g_Globals.Visuals.SkeletonColor[0],
                g_Globals.Visuals.SkeletonColor[1],
                g_Globals.Visuals.SkeletonColor[2],
                g_Globals.Visuals.SkeletonColor[3]
            );

            auto DrawBone = [&](const ImVec2& from, const ImVec2& to) {
                drawList->AddLine(from, to, skeletonColor, g_Globals.Visuals.SkeletonThickness);
                };

            drawList->AddCircle(headPosition, circleSize, skeletonColor, 0, 0.5f);
            DrawBone(headPosition, neckPosition);
            DrawBone(neckPosition, leftShoulderPosition);
            DrawBone(neckPosition, rightShoulderPosition);
            DrawBone(leftShoulderPosition, leftElbowPosition);
            DrawBone(rightShoulderPosition, rightElbowPosition);
            DrawBone(leftElbowPosition, leftWristPosition);
            DrawBone(rightElbowPosition, rightWristPosition);
            DrawBone(leftWristPosition, leftHandPosition);
            DrawBone(rightWristPosition, rightHandPosition);
            DrawBone(neckPosition, hipPosition);
            DrawBone(hipPosition, leftAnklePosition);
            DrawBone(hipPosition, rightAnklePosition);
            DrawBone(leftAnklePosition, leftFootPosition);
            DrawBone(rightAnklePosition, rightFootPosition);
        }


        if (g_Globals.Visuals.ESPWeapon) {
            auto drawList = ImGui::GetForegroundDrawList();
            Namegun::Init();
            std::string gunName = Namegun::GetGunName(player.WeaponID);

            ImColor gunNameColor = ImColor(
                g_Globals.Visuals.NameColor[0],
                g_Globals.Visuals.NameColor[1],
                g_Globals.Visuals.NameColor[2],
                g_Globals.Visuals.NameColor[3]
            );

            ImVec2 textSize = ImGui::CalcTextSize(gunName.c_str());
            ImVec2 textPos(rootPosition.x - (textSize.x / 2), rootPosition.y + 32);

            auto outlineColor = ImColor(0, 0, 0, 180);
            float outlineSize = 1.0f;

            ImGui::PushFont(FWork::Fonts::InterBold);

            float fontScale = 0.85f;
            float fontSize = ImGui::GetFontSize() * fontScale;

            for (float xOffset = -outlineSize; xOffset <= outlineSize; xOffset += outlineSize)
                for (float yOffset = -outlineSize; yOffset <= outlineSize; yOffset += outlineSize)
                    if (xOffset != 0.0f || yOffset != 0.0f)
                        drawList->AddText(ImGui::GetFont(), fontSize,
                            ImVec2(textPos.x + xOffset, textPos.y + yOffset),
                            outlineColor, gunName.c_str());

            drawList->AddText(ImGui::GetFont(), fontSize, textPos, gunNameColor, gunName.c_str());

            ImGui::PopFont();
        }


        if (g_Globals.Visuals.showIcons) {
            ImColor GunColor = ImColor(255, 255, 255, 255);

            if (g_Globals.Visuals.RGB) {
                float time = ImGui::GetTime();
                float speedMultiplier = 2.0f;

                float hue1 = fmod(time * speedMultiplier, 1.0f);

                GunColor = ImColor::HSV(hue1, 1.0f, 1.0f);
            }
            else {
                GunColor = ImColor(
                    g_Globals.Visuals.GunColor[0],
                    g_Globals.Visuals.GunColor[1],
                    g_Globals.Visuals.GunColor[2],
                    g_Globals.Visuals.GunColor[3]
                );
            }

            auto drawList = ImGui::GetForegroundDrawList();
            Namegun::Init();

            std::string TextAndIcon;
            bool isIcon = false;
            bool hasLevel = false;
            std::string suffix;
            std::string baseIcon;

            baseIcon = Namegun::GetGunIcon(player.WeaponID);

            std::string fullName = Namegun::GetGunName(player.WeaponID);
            std::string baseName = Namegun::GetBaseName(fullName);

            if (baseName != fullName) {
                suffix = fullName.substr(baseName.length());
                hasLevel = true;
            }

            if (hasLevel) {
                size_t iconSuffixPos = baseIcon.find(suffix);
                if (iconSuffixPos != std::string::npos) {
                    baseIcon = baseIcon.substr(0, iconSuffixPos);
                }
            }

            TextAndIcon = baseIcon;
            isIcon = true;

            ImVec2 iconSize = ImGui::CalcTextSize(TextAndIcon.c_str());

            ImVec2 iconPos(rootPosition.x - iconSize.x * 2.7f, rootPosition.y + 25);

            ImFont* BestFont = isIcon ? FWork::Fonts::IconWeapon : FWork::Fonts::InterBold;
            ImGui::PushFont(BestFont);

            auto outlineColor = ImColor(0, 0, 0, 255);

            float outlineSize = 1.0f;

            for (float xOffset = -outlineSize; xOffset <= outlineSize; xOffset += outlineSize) {
                for (float yOffset = -outlineSize; yOffset <= outlineSize; yOffset += outlineSize) {
                    if (xOffset != 0.0f || yOffset != 0.0f) {
                        drawList->AddText(ImVec2(iconPos.x + xOffset, iconPos.y + yOffset), outlineColor, TextAndIcon.c_str());
                    }
                }
            }

            ImU32 iconColor = GunColor;
            drawList->AddText(iconPos, iconColor, TextAndIcon.c_str());

            ImGui::PopFont();
        }


        if (g_Globals.Visuals.HealthBar)
        {
            float scaledBoxHeight = boxHeight * 1.15f;
            float boxTopY = headPosition.y - (scaledBoxHeight - boxHeight);
            float boxLeftX = headPosition.x - (boxWidth / 2);
            ImDrawList* DrawList = ImGui::GetForegroundDrawList();

            ImFont* font = FWork::Fonts::InterSemiBold;
            float fontSize = font->FontSize * 0.75f;

            switch (g_Globals.Visuals.players_healthbar) {
            case 0:
                break;

            case 1: // Left vertical bar
            {
                DrawVerticalHealthBar(player.Health, 200, ImVec2(boxLeftX - 5, boxTopY), scaledBoxHeight);

                char healthText[12];
                snprintf(healthText, sizeof(healthText), "%d", player.Health);
                ImVec2 textPos = ImVec2(boxLeftX - 0.5f, boxTopY + scaledBoxHeight + 1.0f);

                float hpPercent = (float)player.Health / 200;
                ImU32 textColor = IM_COL32(255, 255, 255, 200);
                if (hpPercent <= 0.25f) textColor = IM_COL32(255, 60, 60, 220);
                else if (hpPercent <= 0.5f) textColor = IM_COL32(255, 215, 0, 220);

                DrawList->AddText(font, fontSize, textPos, textColor, healthText);
            }
            break;

            case 2: // Right vertical bar
            {
                DrawVerticalHealthBar(player.Health, 200, ImVec2(boxLeftX + boxWidth + 5, boxTopY), scaledBoxHeight);

                char healthText[11];
                snprintf(healthText, sizeof(healthText), "%d", player.Health);
                ImVec2 textPos = ImVec2(boxLeftX + boxWidth + 9.5f, boxTopY + scaledBoxHeight + 1.0f);

                float hpPercent = (float)player.Health / 200;
                ImU32 textColor = IM_COL32(255, 255, 255, 200);
                if (hpPercent <= 0.25f) textColor = IM_COL32(255, 60, 60, 220);
                else if (hpPercent <= 0.5f) textColor = IM_COL32(255, 215, 0, 220);

                DrawList->AddText(font, fontSize, textPos, textColor, healthText);
            }
            break;

            case 3: // Full box bottom bar
                DrawHealthBarBelowFullBox(player.Health, 200, headPosition.x - (boxWidth / 2), headPosition.y, boxWidth, boxHeight);
                break;

            case 4: // Small health text only at right side of box (no bar)
            {
                char healthText[10];
                snprintf(healthText, sizeof(healthText), "%d HP", player.Health);

                ImVec2 textPos(boxLeftX + boxWidth + 7.0f, boxTopY + scaledBoxHeight + 1.0f);

                // Helper lambda for health color
                auto getHealthColor = [](float hpPercent) -> ImU32 {
                    if (hpPercent <= 0.25f) return IM_COL32(255, 60, 60, 250);       // Red (low health)
                    else if (hpPercent <= 0.5f) return IM_COL32(255, 215, 0, 250);   // Yellow (medium health)
                    else return IM_COL32(3, 252, 32, 250);                           // Green (high health)
                    };

                ImU32 mainColor = getHealthColor((float)player.Health / 200.0f);
                DrawList->AddText(font, fontSize, textPos, mainColor, healthText);
            }
            break;
            }
        }



        if (g_Globals.Visuals.FilledBox) {
            float padding = 1.0f;
            ImColor fillColor = ImColor(
                g_Globals.Visuals.Filledboxcolor[0],
                g_Globals.Visuals.Filledboxcolor[1],
                g_Globals.Visuals.Filledboxcolor[2],
                g_Globals.Visuals.Filledboxcolor[3]
            );

            float filledBoxX = headPosition.x - (boxWidth / 2) + padding;
            float filledBoxY = headPosition.y + padding;
            float filledBoxWidth = boxWidth - (2 * padding);
            float filledBoxHeight = boxHeight - (2 * padding);

            ImGui::GetBackgroundDrawList()->AddRectFilled(
                ImVec2(filledBoxX, filledBoxY),
                ImVec2(filledBoxX + filledBoxWidth, filledBoxY + filledBoxHeight),
                fillColor);
        }

        if (g_Globals.Visuals.Box) {

            ImColor boxColor;

            if (player.IsVisible) {
                boxColor = ImColor(g_Globals.Visuals.BoxColor[0],
                    g_Globals.Visuals.BoxColor[1],
                    g_Globals.Visuals.BoxColor[2],
                    g_Globals.Visuals.BoxColor[3]);
            }
            else {
                boxColor = ImColor(0.6f, 0.0f, 1.0f, 1.0f);
            }

            float glowRadius = 12.0f;
            float feather = 2.0f;

            switch (g_Globals.Visuals.players_box) {
            case 0:
                break;
            case 1:
                DrawFullBox(headPosition.x - (boxWidth / 2), headPosition.y - 1.0f, boxWidth, boxHeight, boxColor, 0.5f);
                break;
            case 2:
                DrawCorneredBox(
                    headPosition.x - (boxWidth / 2),
                    headPosition.y,
                    boxWidth,
                    boxHeight,
                    boxColor,
                    0.5f,      // thickness
                    false      // fillEnabled
                );
                break;
            }
        }

        if (g_Globals.Visuals.Name || g_Globals.Visuals.Distance || g_Globals.Visuals.Level || g_Globals.Visuals.ID || g_Globals.Visuals.moco)
        {
            ImDrawList* drawList = ImGui::GetForegroundDrawList();

            // ===== COLOR CONFIGURATION =====
            auto CreateColor = [](const float color[4]) -> ImColor {
                return ImColor(color[0], color[1], color[2], color[3]);
                };

            ImColor nameColor = CreateColor(g_Globals.Visuals.NameColor);
            ImColor distColor = CreateColor(g_Globals.Visuals.DistColor);
            ImColor idColor = ImColor(255, 255, 255, 255);
            const ImColor outlineColor = ImColor(0, 0, 0, 180);
            const float outlineSize = 1.0f;

            // RGB Effect
            if (g_Globals.Visuals.RGB) {
                float time = ImGui::GetTime();
                nameColor = ImColor::HSV(fmod(time * 2.0f, 1.0f), 1.0f, 1.0f);
                distColor = ImColor::HSV(fmod(time * 2.0f + 0.33f, 1.0f), 1.0f, 1.0f);
                idColor = ImColor::HSV(fmod(time * 2.0f + 0.66f, 1.0f), 1.0f, 1.0f);
            }

            // ===== TEXT POSITIONING =====
            ImVec2 textSize = nameTextSize;
            ImVec2 textPos(headPosition.x - (textSize.x / 2.0f), textTopY);

            // ===== DRAWING UTILITIES =====
            auto DrawTextWithOutline = [&](ImFont* font, float fontSize, ImVec2 position, ImColor color, const char* text) {
                const ImVec2 outlineOffsets[] = {
                    {-outlineSize, 0}, {outlineSize, 0},
                    {0, -outlineSize}, {0, outlineSize}
                };

                // Draw outline
                for (const auto& offset : outlineOffsets) {
                    drawList->AddText(font, fontSize,
                        ImVec2(position.x + offset.x, position.y + offset.y),
                        outlineColor, text);
                }

                // Draw main text
                drawList->AddText(font, fontSize, position, color, text);
                };

            auto GetLevelColor = [](int level) -> ImColor {
                if (level <= 10)      return ImColor(15, 200, 210, 255);
                else if (level <= 20) return ImColor(100, 200, 50, 255);
                else if (level <= 30) return ImColor(240, 180, 20, 255);
                else if (level <= 40) return ImColor(230, 140, 20, 255);
                else if (level <= 50) return ImColor(230, 90, 20, 255);
                else if (level <= 60) return ImColor(210, 70, 30, 255);
                else if (level <= 70) return ImColor(220, 30, 30, 255);
                else if (level <= 80) return ImColor(180, 20, 20, 255);
                else if (level <= 90) return ImColor(140, 10, 10, 255);
                else                  return ImColor(100, 0, 0, 255);
                };

            // ===== VISUAL ELEMENTS =====

            // Player Name
            if (g_Globals.Visuals.Name) {
                DrawTextWithOutline(nameFont, nameFontSize, textPos, nameColor, player.Name.c_str());
            }

            // Distance Text
            ImVec2 mocoBasePos;
            if (g_Globals.Visuals.Distance) {
                std::string distanceText = std::to_string(static_cast<int>(std::round(dist))) + "m";
                ImVec2 distSize = FWork::Fonts::InterBold->CalcTextSizeA(distFontSize, FLT_MAX, 0.0f, distanceText.c_str());
                ImVec2 distPos(textPos.x + (textSize.x - distSize.x) / 2.0f, textPos.y + textSize.y + 1.0f);

                DrawTextWithOutline(FWork::Fonts::InterBold, distFontSize, distPos, distColor, distanceText.c_str());
                mocoBasePos = ImVec2(distPos.x + distSize.x / 2.0f, distPos.y + distSize.y);
            }
            else {
                mocoBasePos = ImVec2(textPos.x + textSize.x / 2.0f, textPos.y + textSize.y + 5.0f);
            }

            // MOCO Triangle Indicator
            if (g_Globals.Visuals.moco) {
                const float triangleHeight = 6.0f;
                const float triangleBase = 10.0f;
                ImVec2 triangleCenter(mocoBasePos.x, mocoBasePos.y + 8.0f);

                ImVec2 trianglePoints[] = {
                    ImVec2(triangleCenter.x - triangleBase / 2.0f, triangleCenter.y),
                    ImVec2(triangleCenter.x + triangleBase / 2.0f, triangleCenter.y),
                    ImVec2(triangleCenter.x, triangleCenter.y + triangleHeight)
                };

                drawList->AddTriangleFilled(trianglePoints[0], trianglePoints[1], trianglePoints[2], IM_COL32(15, 252, 3, 255));
            }

            // Player Level Badge
// Player Level Badge
            if (g_Globals.Visuals.Level) {
                std::string levelText = std::to_string(player.Level);
                ImVec2 levelTextSize = FWork::Fonts::InterBold->CalcTextSizeA(levelFontSize, FLT_MAX, 0.0f, levelText.c_str());

                const float paddingX = 6.0f;
                const float paddingY = 2.0f;
                const float spacing = 8.0f;

                ImVec2 boxSize(levelTextSize.x + 2 * paddingX, levelTextSize.y + 2 * paddingY);
                ImVec2 levelPos(textPos.x - boxSize.x - spacing, textPos.y - paddingY);

                auto GetLevelColor = [](int level) -> ImColor {
                    if (level <= 10)      return ImColor(15, 200, 210, 255);
                    else if (level <= 20) return ImColor(100, 200, 50, 255);
                    else if (level <= 30) return ImColor(240, 180, 20, 255);
                    else if (level <= 40) return ImColor(230, 140, 20, 255);
                    else if (level <= 50) return ImColor(230, 90, 20, 255);
                    else if (level <= 60) return ImColor(210, 70, 30, 255);
                    else if (level <= 70) return ImColor(220, 30, 30, 255);
                    else if (level <= 80) return ImColor(180, 20, 20, 255);
                    else if (level <= 90) return ImColor(140, 10, 10, 255);
                    else                  return ImColor(100, 0, 0, 255);
                    };

                ImColor lvlColor = GetLevelColor(player.Level);

                // ✅ Slight curve (perfect balance)
                drawList->AddRectFilled(
                    levelPos,
                    ImVec2(levelPos.x + boxSize.x, levelPos.y + boxSize.y),
                    lvlColor,
                    2.5f // 🔥 smooth but not rounded
                );

                // Text
                drawList->AddText(FWork::Fonts::InterBold, levelFontSize,
                    ImVec2(levelPos.x + paddingX, levelPos.y + paddingY),
                    IM_COL32(255, 255, 255, 255), levelText.c_str());
            }


            // Player ID
            if (g_Globals.Visuals.ID) {
                std::string idText = "ID: " + std::to_string(player.ID);
                ImVec2 idSize = FWork::Fonts::InterBold->CalcTextSizeA(nameFontSize, FLT_MAX, 0.0f, idText.c_str());
                ImVec2 idPos(textPos.x + (textSize.x - idSize.x) / 2.0f, textPos.y - idSize.y - 5.0f);

                DrawTextWithOutline(FWork::Fonts::InterBold, nameFontSize, idPos, idColor, idText.c_str());
            }
        }

        if (g_Globals.Visuals.HeadDot)
        {
            ImDrawList* drawList = ImGui::GetForegroundDrawList();

            ImColor headDotColor = ImColor(
                g_Globals.Visuals.HeadDotColor[0],
                g_Globals.Visuals.HeadDotColor[1],
                g_Globals.Visuals.HeadDotColor[2],
                g_Globals.Visuals.HeadDotColor[3]
            );

            // Example: headPosition is your 2D screen pos of head bone
            drawList->AddCircleFilled(
                headPosition,
                g_Globals.Visuals.HeadDotSize,
                headDotColor,
                32 // segments for smooth circle
            );
        }

    };
}
