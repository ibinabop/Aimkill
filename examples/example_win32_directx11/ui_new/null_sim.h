#pragma once

#include "null_theme.h"
#include "null_texture.h"

namespace NullSim
{
    void InitParticles(NullUIState& state);
    void UpdateSimulation(NullUIState& state, float dt);

    // Draws the split samurai rainstorm left panel for Login screen
    void DrawLoginStormBackdrop(ImDrawList* dl, NullUIState& state, const NullFonts& fonts, const NullTextures& textures);

    // Draws drifting rose petals
    void DrawPetals(ImDrawList* dl, const NullUIState& state);

    // Draws the Waiting screen (torii gate + spinning shuriken + live status + loading bar)
    // Returns window control action: 0 = none, 1 = minimize, 2 = close
    int DrawWaitingScreen(ImDrawList* dl, NullUIState& state, const NullFonts& fonts, const NullTextures& textures,
                          const ImVec4& accent, const char* statusText);

    // Draws the Mode Select screen (centered buttons over petals + bottom-left status)
    // Returns: 0 = none, 1 = primary button clicked, 2 = secondary button clicked
    int DrawModeSelectScreen(ImDrawList* dl, NullUIState& state, const NullFonts& fonts, const ImVec4& accent,
                             const char* btn1Label, const char* btn2Label, const char* statusText, int& outWinAction);

    // Draws Dashboard header with slanted brand + 6 vector-icon tabs + animated sliding underline
    // Returns window control action: 0 = none, 1 = minimize, 2 = close
    int DrawDashboardHeader(ImDrawList* dl, NullUIState& state, const NullFonts& fonts, const ImVec4& accent);

    // Draws subtle bottom-left toast & right-edge accent strip + outer border
    void DrawDashboardChrome(ImDrawList* dl, const NullUIState& state, const NullFonts& fonts, const ImVec4& accent);
}
