#pragma once

#include "imgui.h"
#include <string>
#include <vector>

namespace NullTheme
{
    // Slightly roomier than 880x520 so 6 crisp tabs + scrollable 2-col features breathe cleanly
    constexpr int   kWinWidth       = 900;
    constexpr int   kWinHeight      = 540;
    constexpr float kSplitLeftRatio = 0.59f; // Login left storm panel width ratio
    constexpr float kWindowRounding = 0.0f;  // Sharp angular aesthetic (login)
    constexpr float kMainRounding   = 22.0f; // Main dashboard window corner radius
    constexpr float kPanelRounding  = 12.0f; // Main dashboard cards / rows / sliders
    constexpr float kControlRounding = 10.0f; // Main dashboard tabs / buttons / subtabs
    constexpr float kSmallRounding  = 6.0f;  // Badges / swatches / inputs / scrollbar

    constexpr const char* kBrandText   = "NULL CHEATS";
    constexpr const char* kTagline     = "ESCAPELESS";
    constexpr const char* kVersionText = "Version : v1.0";

    // Fixed palette matching hex-cused-engine-ui
    inline ImVec4 BgMain()       { return ImVec4(0.039f, 0.035f, 0.039f, 1.00f); } // #0A090A
    inline ImVec4 BgLoginRight() { return ImVec4(0.043f, 0.043f, 0.047f, 1.00f); } // #0B0B0C
    inline ImVec4 BgCard()       { return ImVec4(0.055f, 0.052f, 0.058f, 1.00f); } // #0E0D0F
    inline ImVec4 BgCardHover()  { return ImVec4(0.086f, 0.080f, 0.090f, 1.00f); } // #161417
    inline ImVec4 BgInput()      { return ImVec4(0.106f, 0.106f, 0.114f, 1.00f); } // #1B1B1D
    inline ImVec4 BgButton()     { return ImVec4(0.133f, 0.133f, 0.149f, 1.00f); } // #222226
    inline ImVec4 BgButtonHov()  { return ImVec4(0.184f, 0.180f, 0.208f, 1.00f); } // #2F2E35

    inline ImVec4 BorderDim()    { return ImVec4(0.175f, 0.168f, 0.184f, 1.00f); } // #2D2B2F
    inline ImVec4 BorderHover()  { return ImVec4(0.300f, 0.285f, 0.310f, 1.00f); }
    inline ImVec4 TextBright()   { return ImVec4(0.950f, 0.945f, 0.955f, 1.00f); } // #F2F1F4
    inline ImVec4 TextMuted()    { return ImVec4(0.560f, 0.555f, 0.585f, 1.00f); } // #8F8E95
    inline ImVec4 TextSubtle()   { return ImVec4(0.390f, 0.388f, 0.415f, 1.00f); }
    inline ImVec4 ToggleOff()    { return ImVec4(0.540f, 0.535f, 0.560f, 1.00f); }
    inline ImVec4 SwatchOff()    { return ImVec4(0.450f, 0.445f, 0.465f, 1.00f); }

    inline ImU32 U32(const ImVec4& c, float alphaMul = 1.0f)
    {
        return IM_COL32(
            static_cast<int>(c.x * 255.0f),
            static_cast<int>(c.y * 255.0f),
            static_cast<int>(c.z * 255.0f),
            static_cast<int>(c.w * alphaMul * 255.0f));
    }

    inline ImU32 WithAlpha(const ImVec4& c, float a)
    {
        return IM_COL32(
            static_cast<int>(c.x * 255.0f),
            static_cast<int>(c.y * 255.0f),
            static_cast<int>(c.z * 255.0f),
            static_cast<int>(a * 255.0f));
    }
}

enum class NullScreen
{
    Login = 0,
    Waiting,
    ModeSelect,
    Dashboard
};

enum class NullDashTab
{
    Setup = 0,
    Combat,
    Vision,
    Brutal,
    Apk,
    Gear,
    // NULL V1 tabs (FF v7a target)
    Punteria,
    Exploits,
    Esp,
    Red,
    Cuenta,
    Ajustes,
    Interfaz,
    Teclas
};

struct NullRainDrop
{
    float x = 0.0f;
    float y = 0.0f;
    float len = 14.0f;
    float speed = 420.0f;
    float alpha = 0.25f;
};

struct NullPetal
{
    float x = 0.0f;
    float y = 0.0f;
    float size = 3.0f;
    float speedX = -15.0f;
    float speedY = 24.0f;
    float angle = 0.0f;
    float rotSpeed = 1.2f;
    float swayPhase = 0.0f;
    float alpha = 0.6f;
};

struct NullLightningBolt
{
    std::vector<ImVec2> mainPath;
    std::vector<std::vector<ImVec2>> branches;
    float life = 0.0f;
    float maxLife = 0.35f;
};

struct NullFonts
{
    ImFont* regular = nullptr;
    ImFont* bold    = nullptr;
    ImFont* heading = nullptr;
    ImFont* brand   = nullptr;
    ImFont* jpLarge = nullptr;
    ImFont* jpSmall = nullptr;
};

struct NullUIState
{
    NullScreen  screen = NullScreen::Login;
    NullDashTab tab    = NullDashTab::Punteria;
    int          apkSubTab = 0; // 0 = AIMKILL, 1 = MISC, 2 = LOOK
    int          language = 0;  // 0 = Espanol (default), 1 = English, 2 = Portugues, 3 = Hindi, 4 = Arabic
    int          apkTarget = 0; // Task 4 manual APK target index (0..3)
    bool         showPassword = false;
    bool         autoSave     = true;
    bool         registerMode = false;
    char         regKey[64]   = "";
    bool         confirmExit  = false;
    bool         authBusy     = false;

    std::string loginStatus = "Ready to sign in";
    float       loginStatusTimer = 0.0f;

    // Storm & Audio state (Login screen)
    bool  soundEnabled          = true;
    float thunderVolume         = 0.85f;
    float rainVolume            = 0.40f;
    float nextLightningTimer    = 0.65f;
    float flashIntensity        = 0.0f;
    float secondaryFlash        = 0.0f;
    float pendingThunderDelay   = -1.0f;
    int   pendingThunderVariant = 0;
    float screenShake           = 0.0f;
    NullLightningBolt bolt;
    std::vector<NullRainDrop> rain;

    // Waiting / Mode Select screen
    float shurikenAngle = 0.0f;
    std::vector<NullPetal> petals;

    // Animated tab underline
    float tabUnderlineX    = 0.0f;
    float tabUnderlineW    = 0.0f;
    bool  tabUnderlineInit = false;

    // Rebinding state for inline keybind badges
    int*        rebindingKeyPtr = nullptr;
    std::string rebindingLabel;
    bool        waitReleaseOnRebind = false;

    // Subtle toast at bottom-left
    std::string toastText;
    float       toastTimer = 0.0f;

    void ShowToast(const std::string& msg)
    {
        toastText  = msg;
        toastTimer = 2.6f;
    }

    void SetLoginStatus(const std::string& msg)
    {
        loginStatus      = msg;
        loginStatusTimer = 4.0f;
    }
};
