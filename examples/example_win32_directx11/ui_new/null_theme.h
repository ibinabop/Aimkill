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
    constexpr float kWindowRounding = 0.0f;  // Sharp angular aesthetic (all screens)
    constexpr float kMainRounding   = 0.0f;  // Sharp square outer dashboard frame
    constexpr float kPanelRounding  = 16.0f; // Curved panels / rows / sliders
    constexpr float kControlRounding = 12.0f; // Curved tabs / buttons / subtabs
    constexpr float kSmallRounding  = 6.0f;  // Curved badges / swatches / inputs

    constexpr const char* kBrandText   = "NULL CHEATS";
    constexpr const char* kTagline     = "ESCAPELESS";
    constexpr const char* kVersionText = "Version : v1.0";

    // Black glass palette with crimson accent + subtle red bottom glow
    inline ImVec4 BgMain()       { return ImVec4(0.025f, 0.026f, 0.032f, 1.00f); } // near-black #060709
    inline ImVec4 BgLoginRight() { return ImVec4(0.040f, 0.042f, 0.050f, 1.00f); }
    inline ImVec4 BgCard()       { return ImVec4(0.070f, 0.074f, 0.086f, 0.78f); } // dark glass card
    inline ImVec4 BgCardHover()  { return ImVec4(0.105f, 0.110f, 0.130f, 0.88f); }
    inline ImVec4 BgInput()      { return ImVec4(0.100f, 0.104f, 0.120f, 0.95f); }
    inline ImVec4 BgButton()     { return ImVec4(0.085f, 0.089f, 0.105f, 0.92f); }
    inline ImVec4 BgButtonHov()  { return ImVec4(0.135f, 0.140f, 0.165f, 0.95f); }

    inline ImVec4 BorderDim()    { return ImVec4(1.000f, 1.000f, 1.000f, 0.10f); } // thin glass border
    inline ImVec4 BorderHover()  { return ImVec4(1.000f, 1.000f, 1.000f, 0.22f); }
    inline ImVec4 TextBright()   { return ImVec4(0.940f, 0.950f, 0.970f, 1.00f); }
    inline ImVec4 TextMuted()    { return ImVec4(0.620f, 0.640f, 0.700f, 1.00f); }
    inline ImVec4 TextSubtle()   { return ImVec4(0.420f, 0.440f, 0.500f, 1.00f); }
    inline ImVec4 ToggleOff()    { return ImVec4(0.200f, 0.210f, 0.250f, 0.95f); }
    inline ImVec4 SwatchOff()    { return ImVec4(0.300f, 0.320f, 0.370f, 1.00f); }

    // Aurora accents (green-only theme)
    inline ImVec4 AuroraGreen()  { return ImVec4(0.235f, 0.925f, 0.610f, 1.00f); }
    inline ImVec4 AuroraTeal()   { return ImVec4(0.110f, 0.780f, 0.690f, 1.00f); }
    inline ImVec4 AuroraLime()   { return ImVec4(0.560f, 0.980f, 0.620f, 1.00f); }
    inline ImVec4 MissingRed()   { return ImVec4(1.000f, 0.330f, 0.360f, 1.00f); } // missing dot / errors only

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
    // Pre-connect sidebar (AIM / ESP / Brutal Aim). Aim and BrutalAim stay
    // available after connecting; EspConnect is replaced by the version tabs.
    Aim = 0,
    EspConnect,
    BrutalAim,
    // NULL V1 version tabs (FF v7a target, shown after connecting)
    Punteria,
    Exploits,
    Esp,
    Brutal,
    Red,
    Teclas,
    Cuenta,
    Ajustes,
    Interfaz,
    // Aimkill GENERAL tabs (non-v7a targets, shown after connecting)
    Setup,
    Combat,
    Vision,
    Gear,
    Apk,
    // External pre-Connect-Lib AOB codes tab (process memory, no bridge needed).
    ExtAob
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
    NullDashTab tab    = NullDashTab::Aim;
    // Live Connect Lib state mirrored from g_modeSelected && Overlay::IsRunning().
    // While false the sidebar shows AIM / ESP / Brutal Aim; once true the
    // selected version's tab set fades in and the selector stays hidden.
    bool        connectedNow = false;
    float       tabReveal    = 0.0f;
    int          apkSubTab = 0; // 0 = AIMKILL, 1 = MISC, 2 = LOOK
    int          language = 1;  // 1 = English (default), 0 = Espanol, 2 = Portugues, 3 = Hindi, 4 = Arabic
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
