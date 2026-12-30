#define IMGUI_DEFINE_MATH_OPERATORS
#include "main.h"
#include "Particles/AnimVector.h"
#include "ChamsPipe.h"
#include "SoundPLayer.h"
#include "multibytes.h"
#include "Memory/AimMem.h"
#include <windows.h>
#include "Memory/Smarty.h"
#include "Memory/DLLInject.h"
#include "Memory/SmartyMem.h"
#include <src/Overlay/Overlay.hpp>
#include <src/Globals.hpp>
#include <EspLines/Data/Data.hpp>
#include <EspLines/OffsetsTable.hpp>
#include <EspLines/Data/Aimbot.hpp>
#include <EspLines/Data/SniperAI.hpp>
#include <EspLines/Features/MarkTeamLand.hpp>
#include <EspLines/Data/SilentAimSafe.hpp>
#include <EspLines/Data/ForceAim.hpp>
#include <EspLines/Data/AimbotVisible.hpp>
#include <EspLines/Data/MarkTeleport.hpp>
#include <EspLines/Data/NoGravityFly.hpp>
#include <src/adb/InitBaseFiles.h>
#include <Portection/SmartyxdSecurity.h>
#include <Portection/FileDetector.h>
#include <src/Fonts/FontAwesome.hpp>
#include <icons.h>
#include <cfg.h>
#include <icons_defines.h>
#include <Memory/scope.h>
#include <Kernal/shared_data.h>
#include <Portection/antivm.hpp>
#include <Portection/hyperv.hpp>
#include <Memory/Extrafunc.h>
#include <Memory/SniperFunc.h>
#include <DiscordSDK/src/discord_rpc.h>
#include <EspLines/Data/JoinMatchRequestProbe.hpp>
#include <EspLines/Math/WordToScreen.hpp>
#include <Memory/AdvanceMem.h>
#include <EspLines/Memory/AimbotHex.h>
#include <gdiplus.h>
#include <Memory/AimHex.hpp>
#include "auth/CustomKeyAuth.hpp"
#include "src/apk_features.hpp"
#include "ui_new/null_theme.h"
#include "ui_new/null_audio.h"
#include "ui_new/null_texture.h"
#include "ui_new/null_widgets.h"
#include "ui_new/null_sim.h"
#include "ui_new/null_v1_ui.inl"

static bool NullFontExistsA(const char* path)
{
    DWORD attr = GetFileAttributesA(path);
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
}




PipeClient client;

std::string MemoryLogs;
AimMemory Aim;
SmartyMemory Memory;
AdvanceMemory Advance;
#include "src/external_aob.hpp"

using namespace KeyAuth;

std::string name = "NULL";
std::string ownerid = "null";
std::string version = "1.0.0";
std::string url = "";
std::string path = "";

KeyAuth::api AuthApp(name, ownerid, version, url, path);




namespace texture
{
    ID3D11ShaderResourceView* logo = nullptr;
}

void ApplySelectedBone(int target)
{
    static const char* bones[] = { "Neck", "LeftNeck", "RightNeck", "LeftShoulder", "RightShoulder" };
    if (target >= 0 && target < 5)
        Aim.EnableAimAdvance(bones[target]);
}

void ApplySelectedBone2(int target)
{
    static const char* bones[] = { "Neck", "LeftNeck", "RightNeck", "LeftShoulder", "RightShoulder" };
    if (target >= 0 && target < 5)
        Aim.EnableAim(bones[target]);
}



std::string tm_to_readable_time(tm ctx)
{
    char buffer[80];

    strftime(buffer, sizeof(buffer), "%a %m/%d/%Y", &ctx);

    return std::string(buffer);
}

static std::time_t string_to_timet(std::string timestamp)
{
    auto cv = strtol(timestamp.c_str(), NULL, 10); // long

    return (time_t)cv;
}

static std::tm timet_to_tm(time_t timestamp)
{
    std::tm context;

    localtime_s(&context, &timestamp);

    return context;
}





namespace
{
    std::mutex g_discordRpcMutex;
    bool g_discordRpcInitialized = false;

    std::chrono::steady_clock::time_point
        g_lastDiscordRpcUpdate{};

    constexpr auto kDiscordRpcUpdateInterval =
        std::chrono::seconds(1);

    constexpr const char* kClientID =
        "1467406548593807542";

    constexpr const char* kNullInviteUrl =
        "https://discord.gg/N7wDG3p3g";

    constexpr const char* kNullDev =
        "https://guns.lol/nullxaura";

    static uint64_t g_lastUID = 0;

    static int64_t g_rpcStartTimestamp = 0;

    static std::string regionName = "Unknown";

    std::string TwoDigit(int value)
    {
        return value < 10
            ? "0" + std::to_string(value)
            : std::to_string(value);
    }

    std::string BuildMatchElapsedText()
    {
        const auto& match =
            g_Globals.JoinMatch;

        if (!match.IsInMatch ||
            match.MatchStartTimestamp <= 0)
        {
            return "00:00";
        }

        const auto now =
            std::chrono::duration_cast
            <
            std::chrono::seconds
            >(
                std::chrono::system_clock::now()
                .time_since_epoch()
            ).count();

        int elapsed =
            static_cast<int>(
                now - match.MatchStartTimestamp);

        if (elapsed < 0)
            elapsed = 0;

        const int h = elapsed / 3600;
        const int m = (elapsed / 60) % 60;
        const int s = elapsed % 60;

        if (h > 0)
        {
            return std::to_string(h) +
                ":" +
                TwoDigit(m) +
                ":" +
                TwoDigit(s);
        }

        return TwoDigit(m) +
            ":" +
            TwoDigit(s);
    }

    std::string GetRemainingDays()
    {
        if (!AuthApp.response.success ||
            AuthApp.user_data.subscriptions.empty())
        {
            return "N/A";
        }

        const auto& sub =
            AuthApp.user_data.subscriptions.back();

        std::time_t expiry =
            string_to_timet(sub.expiry);

        std::time_t now =
            std::time(nullptr);

        int days =
            static_cast<int>(
                (expiry - now) / 86400);

        if (days < 0)
            days = 0;

        return std::to_string(days) + "D";
    }

    std::string BuildTopLine()
    {
        if (!AuthApp.response.success ||
            AuthApp.user_data.username.empty())
        {
            return
                "ðŸ‘¤ Username: Connecting";
        }

        return
            "ðŸ‘¤ Username: " +
            AuthApp.user_data.username +
            "  |  â³ Expiry: " +
            GetRemainingDays();
    }

    std::string BuildBottomLine()
    {
        const auto& match =
            g_Globals.JoinMatch;

        // REGION CACHE
        if (!FWork::Analyzer.RegionName.empty())
            regionName = FWork::Analyzer.RegionName;

        // UID CACHE
        if (match.UserId != 0)
            g_lastUID = match.UserId;

        std::string uid =
            (g_lastUID != 0)
            ? std::to_string(g_lastUID)
            : "Connecting";

        std::string region =
            regionName.empty()
            ? "Unknown"
            : regionName;

        // NO DATA
        if (!match.HasData ||
            !g_Globals.EspConfig.Matrix)
        {
            return
                "ðŸŒ Region: " + region +
                "  |  UID: " + uid;
        }

        // LOBBY
        if (!match.IsInMatch)
        {
            return
                "ðŸŒ " + region +
                "  |  UID: " + uid +
                "  |  ðŸŸ¢ Lobby";
        }

        // MATCH
        std::string mode =
            FWork::JoinMatchRequestProbe::ModeName(
                match.GameMode);

        std::string timer =
            BuildMatchElapsedText();

        return
            "ðŸŒ " + region +
            "  |  UID: " + uid +
            "  |  ðŸ”¥ " + mode +
            "  |  " + timer;
    }

    std::string BuildLargeText()
    {
        const auto& match =
            g_Globals.JoinMatch;

        if (!match.HasData)
        {
            return
                "NULL CHEATS | Connecting";
        }

        if (!match.IsInMatch)
        {
            return
                "NULL CHEATS | Lobby | " +
                regionName;
        }

        return
            "NULL CHEATS | " +
            std::string(
                FWork::JoinMatchRequestProbe::ModeName(
                    match.GameMode)) +
            " | " +
            regionName;
    }
}

void DcRPCExternal()
{
    std::lock_guard<std::mutex>
        lock(g_discordRpcMutex);

    const auto now =
        std::chrono::steady_clock::now();

    if (!g_discordRpcInitialized)
    {
        DiscordEventHandlers handlers{};

        Discord_Initialize(
            kClientID,
            &handlers,
            1,
            nullptr
        );

        g_discordRpcInitialized = true;

        g_lastDiscordRpcUpdate =
            now - kDiscordRpcUpdateInterval;
    }

    // RATE LIMIT
    if (now - g_lastDiscordRpcUpdate <
        kDiscordRpcUpdateInterval)
    {
        return;
    }

    g_lastDiscordRpcUpdate = now;

    static std::string topLine;
    static std::string bottomLine;
    static std::string largeText;

    topLine = BuildTopLine();
    bottomLine = BuildBottomLine();
    largeText = BuildLargeText();

    DiscordRichPresence rpc{};

    rpc.details =
        topLine.c_str();

    rpc.state =
        bottomLine.c_str();

    const auto& match =
        g_Globals.JoinMatch;

    // MATCH TIMER
    if (match.IsInMatch &&
        match.MatchStartTimestamp > 0)
    {
        if (g_rpcStartTimestamp == 0)
        {
            g_rpcStartTimestamp =
                match.MatchStartTimestamp;
        }

        rpc.startTimestamp =
            g_rpcStartTimestamp;
    }
    else
    {
        g_rpcStartTimestamp = 0;
    }

    // LARGE IMAGE
    rpc.largeImageKey =
        "";

    rpc.largeImageText =
        largeText.c_str();

    // SMALL IMAGE
    rpc.smallImageKey =
        "https://cdn3.emoji.gg/emojis/5863-verified-red-animated.gif";

    rpc.smallImageText =
        "NULL";

    // BUTTONS
    rpc.button1_label = "Buy Now";
    rpc.button1_url = kNullInviteUrl;

    rpc.button2_label = "Contact Dev";
    rpc.button2_url = kNullDev;

    Discord_UpdatePresence(&rpc);
}

void ShutdownRPC()
{
    std::lock_guard<std::mutex>
        lock(g_discordRpcMutex);

    if (g_discordRpcInitialized)
    {
        Discord_ClearPresence();

        Discord_Shutdown();

        g_discordRpcInitialized = false;
    }
}

static void StopAllFeaturesAndCleanup(MemoryEngine& memory)
{
    // Stop new feature work before tearing down the workers.
    g_espShutDown = true;
    done = true;

    // Detached monitor loops exit on their next flag check.
    running.store(false);
    running2.store(false);
    runningSniper = false;
    runningSniper1 = false;
    std::this_thread::sleep_for(std::chrono::milliseconds(20));

    AimRage::AimbotMode::StopAimbot();
    AimSniper::SniperMode::StopSniperAimbot();
    HeadOnly::HeadOnlyAim::Stop();
    SilentAim::Stop();
    Exploit::AimVis::Stop();
    Exploit::TpMark::Stop();
    Exploit::NoGravityFly::Stop();
    MarkTeamLand::Stop();
    g_ColliderAimbot.Stop();
    LagLogic::Stop();

    FWork::Data::Reset();

    // The connect task captures memory/maps by reference and must finish first.
    if (initFuture.valid())
        initFuture.wait();

    Overlay::Stop();

    MemoryUtils::BindBridge(nullptr);
    Mem.StopCacheCleaner();
    Mem.ClearCache();
    Mem.ClearEngineCaches();

    if (memory.IsInitialized())
        memory.Shutdown();

    ShutdownRPC();
    CustomAuth::Shutdown();
    ApkBridge_Shutdown();
}

void Security()
{
    /*std::string reason;

    if (VMDetect::IsVM(reason))
    {
        MessageBoxA(NULL, reason.c_str(), "VM Detected", MB_OK);
        ExitProcess(0);
    }*/

    FileDetector();


    /*if (DetectVM::HyperV::IsHyperV())
    {
        MessageBoxA(0, "VM Detected (Hyper-V or similar)", "Warning", MB_OK);
        ExitProcess(0);
    }*/
}





static bool ApkSubTabButton(const char* label, bool selected, float width)
{
    ImGui::PushFont(font::lexend_bold);
    const ImVec4 base = selected
        ? ImVec4(c::accent.x, c::accent.y, c::accent.z, 0.85f)
        : ImVec4(c::elements::background_widget.x, c::elements::background_widget.y, c::elements::background_widget.z, 0.65f);
    ImGui::PushStyleColor(ImGuiCol_Button, base);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(c::accent.x, c::accent.y, c::accent.z, 0.65f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(c::accent.x, c::accent.y, c::accent.z, 0.95f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4.0f, 4.0f));
    const bool pressed = ImGui::Button(label, ImVec2(width, 28.0f));
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(3);
    ImGui::PopFont();
    return pressed;
}

int APIENTRY WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    Security();

    // Consolidated per-target offset table: default target is Free Fire v7a.
    NullOffsets::ApplyTarget(NullOffsets::TargetId::FF_V7A);
    {
        char logPath[MAX_PATH]{};
        ::GetModuleFileNameA(nullptr, logPath, MAX_PATH);
        std::string lp(logPath);
        const std::size_t slash = lp.find_last_of("\\/");
        if (slash != std::string::npos) lp.resize(slash + 1); else lp.clear();
        lp += "offsets_summary.log";
        NullOffsets::WriteOffsetSummaryLog(lp.c_str());
        OutputDebugStringA(NullOffsets::BuildOffsetSummary(false).c_str());
    }

    Engine::Init();

    if (!Overlay::Initialize())
    {
        return 1;
    }

    // Start on the Login page and authenticate with AuthlyX.
    is_authorized = false;
    menu_state = 0;

    WNDCLASSEXW wc;
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = WndProc;
    wc.cbClsExtra = NULL;
    wc.cbWndExtra = NULL;
    wc.hInstance = ::GetModuleHandleW(nullptr);
    wc.hIcon = static_cast<HICON>(::LoadImageW(wc.hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR));
    wc.hCursor = LoadCursor(0, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszMenuName = L"Null";
    wc.lpszClassName = L"Null";
    wc.hIconSm = static_cast<HICON>(::LoadImageW(wc.hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));

    const char* dllPath8 = OBF("C:\\Windows\\SysWOW64\\ChamsController.dll");
    std::ofstream outFile8(dllPath8, std::ios::binary);
    outFile8.write(reinterpret_cast<const char*>(grej_bytes), sizeof(grej_bytes));
    outFile8.close();

    RegisterClassExW(&wc);
    c::accent = ImVec4(0.863f, 0.078f, 0.235f, 1.00f); // Default crimson #DC143C UI accent
    hwnd = CreateWindowExW(
        NULL,
        wc.lpszClassName,
        L"NULL CHEATS",
        WS_POPUP | WS_MINIMIZEBOX | WS_VISIBLE,
        (GetSystemMetrics(SM_CXSCREEN) / 2) - (NullTheme::kWinWidth / 2),
        (GetSystemMetrics(SM_CYSCREEN) / 2) - (NullTheme::kWinHeight / 2),
        NullTheme::kWinWidth,
        NullTheme::kWinHeight,
        0, 0, 0, 0);

    SetWindowLongA(hwnd, GWL_EXSTYLE, GetWindowLong(hwnd, GWL_EXSTYLE) | WS_EX_LAYERED);

    // No DWM extended frame here: it paints a square 1px frame around the
    // rectangular window, which pokes out of the rounded corners. The rounded
    // window region + drawn accent curve provide the clean curved silhouette.
    MARGINS margins = { 0, 0, 0, 0 };
    DwmExtendFrameIntoClientArea(hwnd, &margins);

    POINT mouse;
    rc = { 0 };
    GetWindowRect(hwnd, &rc);

    // Initialize Direct3D
    if (!CreateDeviceD3D(hwnd)) {
        CleanupDeviceD3D();
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    ::ShowWindow(hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(hwnd);
    bool isClickable = true;
    ToggleClickability(isClickable);
    IMGUI_CHECKVERSION();

    ImGuiContext* menu_context = ImGui::CreateContext();
    ImGui::SetCurrentContext(menu_context);

    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

    // ---- FONT CONFIG (must be before usage) ----
    ImFontConfig cfg;
    cfg.FontBuilderFlags = ImGuiFreeTypeBuilderFlags_ForceAutoHint |
        ImGuiFreeTypeBuilderFlags_LightHinting |
        ImGuiFreeTypeBuilderFlags_LoadColor;


    // ---- MAIN FONTS ----
    io.Fonts->AddFontFromMemoryTTF(inter_semibold, sizeof(inter_semibold), 17.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());

    static ImWchar icomoon_ranges[] = { 0x1, 0x10FFFD, 0 };

    static ImFontConfig icomoon_config;
    icomoon_config.OversampleH = icomoon_config.OversampleV = 1;
    icomoon_config.MergeMode = true;
    icomoon_config.GlyphOffset.y = 6.5f;
    icomoon_config.FontBuilderFlags |= ImGuiFreeTypeBuilderFlags_LoadColor;

    io.Fonts->AddFontFromMemoryCompressedBase85TTF(
        icomoon_compressed_data_base85,
        25.f,
        &icomoon_config,
        icomoon_ranges
    );


    // ---- FONT SETUP ----
    font::esp_font = io.Fonts->AddFontFromMemoryTTF(SFProDisplayRegular, sizeof(SFProDisplayRegular), 15.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::description_font = io.Fonts->AddFontFromMemoryTTF(InterMedium, sizeof(InterMedium), 16.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::regular_m = io.Fonts->AddFontFromMemoryTTF(SFProDisplayRegular, sizeof(SFProDisplayRegular), 21.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::regular_l = io.Fonts->AddFontFromMemoryTTF(SFProDisplayRegular, sizeof(SFProDisplayRegular), 41.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::s_inter_semibold = io.Fonts->AddFontFromMemoryTTF(inter_semibold, sizeof(inter_semibold), 17.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::inter_semibold = io.Fonts->AddFontFromMemoryTTF(inter_semibold, sizeof(inter_semibold), 29.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::small_font = io.Fonts->AddFontFromMemoryTTF(inter_semibold, sizeof(inter_semibold), 14.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::inter_medium = io.Fonts->AddFontFromMemoryTTF(InterMedium, sizeof(InterMedium), 17.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());

    font::icomoon_page = io.Fonts->AddFontFromMemoryTTF(icomoon_page, sizeof(icomoon_page), 28.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::icomoon_logo = io.Fonts->AddFontFromMemoryTTF(icomoon_page, sizeof(icomoon_page), 30.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::icon_notify = io.Fonts->AddFontFromMemoryTTF(icon_notify, sizeof(icon_notify), 17.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());


    // ---- POPPINS ----
    io.Fonts->AddFontFromMemoryTTF(&PoppinsRegular, sizeof(PoppinsRegular), 20, NULL, io.Fonts->GetGlyphRangesCyrillic());

    font::primary_font = io.Fonts->AddFontFromMemoryTTF(&PoppinsRegular, sizeof(PoppinsRegular), 20, NULL, io.Fonts->GetGlyphRangesCyrillic());
    font::second_font = io.Fonts->AddFontFromMemoryTTF(&PoppinsRegular, sizeof(PoppinsRegular), 18, NULL, io.Fonts->GetGlyphRangesCyrillic());


    // ---- ICONS ----
    font::icon_font = io.Fonts->AddFontFromMemoryTTF(&ico_moon, sizeof(ico_moon), 20, NULL, io.Fonts->GetGlyphRangesCyrillic());


    // ---- LEXEND ----
    font::lexend_general_bold = io.Fonts->AddFontFromMemoryTTF(lexend_bold, sizeof(lexend_bold), 18.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::lexend_general_bold2 = io.Fonts->AddFontFromMemoryTTF(lexend_bold2, sizeof(lexend_bold2), 30.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::lexend_bold = io.Fonts->AddFontFromMemoryTTF(lexend_regular, sizeof(lexend_regular), 17.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::lexend_regular = io.Fonts->AddFontFromMemoryTTF(lexend_regular, sizeof(lexend_regular), 14.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());


    // ---- EXTRA ----
    font::icomoon = io.Fonts->AddFontFromMemoryTTF(icomoon, sizeof(icomoon), 20.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::DARK = io.Fonts->AddFontFromMemoryTTF(DARK, sizeof(DARK), 20.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::Nevan = io.Fonts->AddFontFromMemoryTTF(Nevan, sizeof(Nevan), 20.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::Nev2 = io.Fonts->AddFontFromMemoryTTF(Nevan, sizeof(Nevan), 15.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());


    // ---- CONTINUUM ----
    font::ContiB = io.Fonts->AddFontFromMemoryTTF(continuum_bold, sizeof(continuum_bold), 32.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::ContiM = io.Fonts->AddFontFromMemoryTTF(continuum_medium, sizeof(continuum_medium), 45.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    ImFont* ContiM2 = io.Fonts->AddFontFromMemoryTTF(continuum_medium, sizeof(continuum_medium), 32.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::tab_font = io.Fonts->AddFontFromMemoryTTF(continuum_medium, sizeof(continuum_medium), 18.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());


    // ---- WIDGET ICONS ----
    font::icomoon_widget = io.Fonts->AddFontFromMemoryTTF(icomoon_widget, sizeof(icomoon_widget), 15.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::icomoon_widget2 = io.Fonts->AddFontFromMemoryTTF(icomoon, sizeof(icomoon), 16.f, &cfg, io.Fonts->GetGlyphRangesCyrillic());
    font::icon_font2 = io.Fonts->AddFontFromMemoryTTF(&icomoon2, sizeof(icomoon2), 35, NULL, io.Fonts->GetGlyphRangesCyrillic());

    D3DX11_IMAGE_LOAD_INFO info; ID3DX11ThreadPump* pump{ nullptr };
    if (texture::logo == nullptr) D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, logo, sizeof(logo), &info, pump, &texture::logo, 0);




    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    // Load crisp Windows system fonts for the Null UI theme
    NullFonts g_nullFonts;
    {
        const char* regPath   = "C:\\Windows\\Fonts\\segoeui.ttf";
        const char* boldPath  = "C:\\Windows\\Fonts\\segoeuib.ttf";
        const char* headPath  = "C:\\Windows\\Fonts\\bahnschrift.ttf";
        const char* brandPath = "C:\\Windows\\Fonts\\impact.ttf";
        const char* jpPath    = "C:\\Windows\\Fonts\\YuGothB.ttc";
        const char* jpSmPath  = "C:\\Windows\\Fonts\\YuGothM.ttc";

        g_nullFonts.regular = NullFontExistsA(regPath)   ? io.Fonts->AddFontFromFileTTF(regPath, 14.0f)  : io.Fonts->AddFontDefault();
        // Task 5: merge Devanagari (Hindi) and Arabic glyphs into the main UI font so the
        // language selector labels and the localized sidebar render instead of '?' boxes.
        // MergeMode appends glyphs to the font added immediately above (regular).
        {
            static ImWchar devanagariRanges[] = { 0x0900, 0x097F, 0 };
            static ImWchar arabicRanges[]     = { 0x0600, 0x06FF, 0x0750, 0x077F, 0 };
            const char* nirmalaPath = "C:\\Windows\\Fonts\\Nirmala.ttc";
            const char* arabicPath  = "C:\\Windows\\Fonts\\tahoma.ttf";
            if (NullFontExistsA(nirmalaPath)) {
                ImFontConfig mergeHi;
                mergeHi.MergeMode = true;
                io.Fonts->AddFontFromFileTTF(nirmalaPath, 14.0f, &mergeHi, devanagariRanges);
            }
            if (NullFontExistsA(arabicPath)) {
                ImFontConfig mergeAr;
                mergeAr.MergeMode = true;
                io.Fonts->AddFontFromFileTTF(arabicPath, 14.0f, &mergeAr, arabicRanges);
            }
        }
        g_nullFonts.bold    = NullFontExistsA(boldPath)  ? io.Fonts->AddFontFromFileTTF(boldPath, 14.0f) : g_nullFonts.regular;
        // The dashboard pushes bold for its whole content tree (including popups),
        // so merge Devanagari + Arabic glyphs into bold as well.
        {
            static ImWchar devanagariRangesB[] = { 0x0900, 0x097F, 0 };
            static ImWchar arabicRangesB[]     = { 0x0600, 0x06FF, 0x0750, 0x077F, 0 };
            const char* nirmalaPathB = "C:\\Windows\\Fonts\\Nirmala.ttc";
            const char* arabicPathB  = "C:\\Windows\\Fonts\\tahoma.ttf";
            if (NullFontExistsA(nirmalaPathB)) {
                ImFontConfig mergeHiB;
                mergeHiB.MergeMode = true;
                io.Fonts->AddFontFromFileTTF(nirmalaPathB, 14.0f, &mergeHiB, devanagariRangesB);
            }
            if (NullFontExistsA(arabicPathB)) {
                ImFontConfig mergeArB;
                mergeArB.MergeMode = true;
                io.Fonts->AddFontFromFileTTF(arabicPathB, 14.0f, &mergeArB, arabicRangesB);
            }
        }
        g_nullFonts.heading = NullFontExistsA(headPath)  ? io.Fonts->AddFontFromFileTTF(headPath, 26.0f) : g_nullFonts.bold;
        g_nullFonts.brand   = NullFontExistsA(brandPath) ? io.Fonts->AddFontFromFileTTF(brandPath, 42.0f) : g_nullFonts.heading;

        if (NullFontExistsA(jpPath))
            g_nullFonts.jpLarge = io.Fonts->AddFontFromFileTTF(jpPath, 62.0f, nullptr, io.Fonts->GetGlyphRangesJapanese());
        if (NullFontExistsA(jpSmPath))
            g_nullFonts.jpSmall = io.Fonts->AddFontFromFileTTF(jpSmPath, 13.0f, nullptr, io.Fonts->GetGlyphRangesJapanese());
    }

    // Load new UI textures (samurai login storm, torii gate, operator avatar)
    NullTextures g_nullTex;
    NullLoadTextureFromFileDX11(g_pd3dDevice, NullResolveAssetPath("login_samurai.jpg"), g_nullTex.samuraiLogin, NullAlphaMode::Preserve);
    NullLoadTextureFromFileDX11(g_pd3dDevice, NullResolveAssetPath("torii_gate.jpg"), g_nullTex.toriiGate, NullAlphaMode::BlackKeyScreen, 1.35f);
    NullLoadTextureFromFileDX11(g_pd3dDevice, NullResolveAssetPath("operator_avatar.jpg"), g_nullTex.operatorAvatar, NullAlphaMode::Preserve);

    // Initialize new UI state, load saved credentials, particles & storm audio
    NullUIState g_nullUI;
    if (LoadCredentials())
        g_nullUI.autoSave = true;
    g_nullUI.screen = (menu_state == 0) ? NullScreen::Login : NullScreen::Dashboard;
    g_nullUI.nextLightningTimer = 0.65f; // Opening lightning + thunder clap on launch
    NullSim::InitParticles(g_nullUI);
    StormAudio::Init();
    StormAudio::SetVolumes(g_nullUI.rainVolume, g_nullUI.thunderVolume);
    StormAudio::SetActive(g_nullUI.screen == NullScreen::Login);



    MemoryEngine memory;


    char buffer[64];
    sprintf_s(buffer, "0x%llX", memory.pvm());
    g_pvm_str = buffer;
    sprintf_s(buffer, "0x%llX", memory.pvcpu());
    g_pvcpu_str = buffer;
    sprintf_s(buffer, "%d", memory.auto_vm().cpu_count);
    g_cpu_count_str = buffer;

    MapsService maps(memory);
    const auto task = maps.FindTargetTask(NullOffsets::ActiveInfo().packageName, false);


    g_initializationComplete = true;
    g_initStartTime = std::chrono::steady_clock::now();

    ApkBridge_Init();

    /* if (!g_taskFound) {
         MessageBoxA(NULL, "Failed to find running game", "Error", MB_ICONERROR);
         return 1;
     }*/




    while (!done)
    {

        bool overlay_running = false;

        MSG msg;
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                done = true;
        }
        if (done) break;

        ApkBridge_Tick();

        if (g_ResizeWidth != 0 && g_ResizeHeight != 0)
        {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, g_ResizeWidth, g_ResizeHeight, DXGI_FORMAT_UNKNOWN, 0);
            g_ResizeWidth = g_ResizeHeight = 0;
            CreateRenderTarget();
        }
        try
        {
            FWork::JoinMatchRequestProbe::Update();
        }
        catch (...)
        {
        }
        if (is_authorized)
          /*  DcRPCExternal();*/

        overlay_running = Overlay::IsRunning();

        static bool last_overlay_visible = false;
        if (last_overlay_visible != overlay_running)
        {
            Overlay::SetVisible(overlay_running);
            last_overlay_visible = overlay_running;
        }

        if (overlay_running && Overlay::hWnd && IsWindow(Overlay::hWnd) && Overlay::device && Overlay::device_context && Overlay::swap_chain && Overlay::render_target_view)
        {
            Overlay::UpdatePosition();

            ImGui::SetCurrentContext(Overlay::overlay_context);

            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame();

            ImGuiIO& io = ImGui::GetIO();

            ImGui::SetNextWindowPos(ImVec2(0, 0));
            ImGui::SetNextWindowSize(io.DisplaySize);

            ImGui::Begin("##overlay", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings);


            g_Globals.EspConfig.Width = (int)io.DisplaySize.x;
            g_Globals.EspConfig.Height = (int)io.DisplaySize.y;


            if (Offsets::Il2Cpp != 0 && !g_espShutDown)
            {
                FWork::Data::Work();
            }

            if (g_Globals.Visuals.Enable)
            {

                ESP::Players();
            }

            ImVec2 center = ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);

            ImColor fovColor = ImColor(g_Globals.Misc.AimbotFovColor[0], g_Globals.Misc.AimbotFovColor[1], g_Globals.Misc.AimbotFovColor[2], g_Globals.Misc.AimbotFovColor[3]);

            auto draw = ImGui::GetBackgroundDrawList();

            if (g_Globals.Misc.ShowAimbotFov)
                draw->AddCircle(center, g_Globals.AimBot.LegitFov, fovColor, 360);

            if (g_Globals.Misc.ShowAimbotFov2)
                draw->AddCircle(center, g_Globals.AimBot.ExternalFov, fovColor, 360);

            if (g_Globals.Misc.ShowAimbotFov3)
                draw->AddCircle(center, g_Globals.AimBot.RageFov, fovColor, 360);

            if (g_Globals.Misc.ShowAimbotFov5)
                draw->AddCircle(center, g_Globals.Exploits.EnemyPullHeadV2Distance, fovColor, 360);

            // Cache text size; watermark string is constant and recomputing it
            // every overlay frame is wasted layout work.
            const char* watermarkLabel = "DEVELOP BY Null X GaGan";
            static float watermarkWidth = 0.f;
            if (watermarkWidth <= 0.f)
                watermarkWidth = ImGui::CalcTextSize(watermarkLabel).x;
            ImVec2 labelSize(watermarkWidth, 0.f);
            float topMargin = 75.0f; // ~1 inch from top
            ImVec2 labelPos = ImVec2((io.DisplaySize.x - labelSize.x) * 0.5f, topMargin);

            // Text shadow and main silver-grey metallic text (No background box)
            draw->AddText(ImVec2(labelPos.x + 1.f, labelPos.y + 1.f), ImColor(0, 0, 0, 240), watermarkLabel);
            draw->AddText(ImVec2(labelPos.x - 1.f, labelPos.y - 1.f), ImColor(0, 0, 0, 240), watermarkLabel);
            draw->AddText(labelPos, ImColor(225, 228, 238, 255), watermarkLabel);

            ImGui::End();

            static bool lastCapture = false;
            if (lastCapture != g_Globals.General.Capture)
            {
                if (Overlay::hWnd && IsWindow(Overlay::hWnd))
                {
                    SetWindowDisplayAffinity(Overlay::hWnd, g_Globals.General.Capture ? WDA_EXCLUDEFROMCAPTURE : WDA_NONE);
                }
                lastCapture = g_Globals.General.Capture;
            }

            ImGui::Render();

            const float clear[4] = { 0.f, 0.f, 0.f, 0.f };

            Overlay::device_context->OMSetRenderTargets(1, &Overlay::render_target_view, nullptr);
            Overlay::device_context->ClearRenderTargetView(Overlay::render_target_view, clear);

            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());


            HRESULT hr = Overlay::swap_chain->Present(1, 0);

            if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
            {

                Overlay::Stop();
                isConnecting.store(false);
                Offsets::Il2Cpp = 0;
            }
        }
        else if (overlay_running)
        {

            if (!Overlay::hWnd || !IsWindow(Overlay::hWnd))
            {
                Overlay::Stop();
                connect_btn = "Connect Lib";
                isConnecting.store(false);
            }
        }


        ImGui::SetCurrentContext(menu_context);



        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();


        static bool hide = false;
        static float opacity = 255.f;
        static int menu_key = VK_INSERT;

        if (!g_nullUI.rebindingKeyPtr && (GetAsyncKeyState(menu_key) & 1))
        {
            if (menu_state == 1)
            {
                hide = !hide;
            }
        }

        opacity = ImLerp(
            opacity,
            hide ? 0.f : 255.f,
            ImGui::GetIO().DeltaTime * 8.f
        );

        if (opacity < 0.f)
            opacity = 0.f;

        if (opacity > 255.f)
            opacity = 255.f;

        static float lastAppliedOpacity = -1.f;
        if (opacity != lastAppliedOpacity)
        {
            lastAppliedOpacity = opacity;
            SetLayeredWindowAttributes(
                hwnd,
                RGB(0, 0, 0),
                (BYTE)opacity,
                LWA_ALPHA
            );
        }


        static bool lastKey = false;

        if (g_Globals.AimBot.ExternalKey != 0)
        {
            bool pressed = (GetAsyncKeyState(g_Globals.AimBot.ExternalKey) & 0x8000);

            // Toggle once per press
            if (pressed && !lastKey)
            {
                g_Globals.AimBot.ExternalEnabled = !g_Globals.AimBot.ExternalEnabled;
            }

            lastKey = pressed;
        }
        else
        {
            lastKey = false;
        }



        static bool lastKey2 = false;

        if (g_Globals.AimBot.LegitKey != 0)
        {
            bool pressed2 = (GetAsyncKeyState(g_Globals.AimBot.LegitKey) & 0x8000);

            // Toggle once per press
            if (pressed2 && !lastKey2)
            {
                g_Globals.AimBot.LegitEnabled = !g_Globals.AimBot.LegitEnabled;
            }

            lastKey2 = pressed2;
        }
        else
        {
            lastKey2 = false;
        }

        static bool lastKey10 = false;

        if (g_Globals.Exploits.MarkTeamLandBind != 0)
        {
            bool pressedland = (GetAsyncKeyState(g_Globals.Exploits.MarkTeamLandBind) & 0x8000);

            // Toggle once per press
            if (pressedland && !lastKey10)
            {
                g_Globals.Exploits.MarkTeamLand = !g_Globals.Exploits.MarkTeamLand;
            }

            lastKey10 = pressedland;
        }
        else
        {
            lastKey10 = false;
        }

        // No Gravity Fly hotkey toggle
        static bool lastKeyNoGravityFly = false;
        if (g_Globals.Exploits.NoGravityFlyBind != 0)
        {
            bool pressedfly = (GetAsyncKeyState(g_Globals.Exploits.NoGravityFlyBind) & 0x8000);

            if (pressedfly && !lastKeyNoGravityFly)
            {
                g_Globals.Exploits.NoGravityFly = !g_Globals.Exploits.NoGravityFly;

                if (g_Globals.Exploits.NoGravityFly)
                    Exploit::NoGravityFly::Start();
                else
                    Exploit::NoGravityFly::Stop();
            }

            lastKeyNoGravityFly = pressedfly;
        }
        else
        {
            lastKeyNoGravityFly = false;
        }


        static int key2 = 0;
        if (GetAsyncKeyState(key2) & 0x1)
        {
            if (entityaimbot2 == 0)
            {
                std::thread([=]()
                    {
                        Aim.Restore();

                    }).detach();
                checkbox[2] = !checkbox[2];

                entityaimbot2 = 1;
            }
            else if (entityaimbot2 == 1)
            {

                std::thread([=]()
                    {
                        Aim.Reapply();

                    }).detach();

                checkbox[2] = !checkbox[2];
                entityaimbot2 = 0;
            }
        }



        static int KeyGlitchFire = 0;
        if (GetAsyncKeyState(KeyGlitchFire) & 0x1)
        {
            if (GlitchFire == 0)
            {
                std::thread([=]()
                    {
                        Advance.OnCameraLeft();

                    }).detach();

                GlitchFire = 1;
            }
            else if (GlitchFire == 1)
            {

                std::thread([=]()
                    {
                        Advance.OFFCameraLeft();

                    }).detach();
                GlitchFire = 0;
            }
        }


        static int KeyFastLanding = 0;
        if (GetAsyncKeyState(KeyFastLanding) & 0x1)
        {
            if (FastLanding == 0)
            {
                std::thread([=]()
                    {
                        Advance.OnFastLanding();

                    }).detach();

                FastLanding = 1;
            }
            else if (FastLanding == 1)
            {

                std::thread([=]()
                    {
                        Advance.OFFFastLanding();

                    }).detach();
                FastLanding = 0;
            }
        }

        if (GetAsyncKeyState(fakelag_key) & 1)
        {
            LagLogic::ToggleFreeze();
            notificationSystem.AddNotification("Notification",
                LagLogic::freeze_mode ? "Freeze On" : "Freeze Off",
                ImGui::GetColorU32(c::accent));
        }

        auto ApplyUIStreamerMode = [&](bool enabled, bool alsoHideEsp)
        {
            stream = enabled;
            if (alsoHideEsp)
            {
                g_Globals.General.Capture = enabled;
                g_Globals.Visuals.StreamerESP = enabled;
                if (Overlay::hWnd && IsWindow(Overlay::hWnd))
                    SetWindowDisplayAffinity(Overlay::hWnd, enabled ? WDA_EXCLUDEFROMCAPTURE : WDA_NONE);
            }

            SetWindowDisplayAffinity(hwnd, enabled ? WDA_EXCLUDEFROMCAPTURE : WDA_NONE);

            ITaskbarList* pTaskList = nullptr;
            CoInitialize(nullptr);
            if (SUCCEEDED(CoCreateInstance(CLSID_TaskbarList, nullptr, CLSCTX_INPROC_SERVER, IID_ITaskbarList, (LPVOID*)&pTaskList)))
            {
                if (enabled)
                    pTaskList->DeleteTab(hwnd);
                else
                    pTaskList->AddTab(hwnd);
                pTaskList->Release();
            }
            CoUninitialize();

            notificationSystem.AddNotification("Done", enabled ? "Stream Mode Enabled!" : "Stream Mode Disabled!", ImGui::GetColorU32(c::accent));
        };

        if (!g_nullUI.rebindingKeyPtr && (GetAsyncKeyState(streamer_mode) & 1))
        {
            streammode = !streammode;
            ApplyUIStreamerMode(streammode, true);
        }



        if (!g_nullUI.rebindingKeyPtr && (GetAsyncKeyState(VK_DELETE) & 1))
        {
            done = true;
        }

        static int key5 = 0;
        if (GetAsyncKeyState(key5) & 0x1)
        {
            if (entityaimbot2 == 0)
            {
                std::thread([=]()
                    {
                        Aim.Restore();

                    }).detach();
                checkbox[2] = true;

                entityaimbot2 = 1;
            }
            else if (entityaimbot2 == 1)
            {

                std::thread([=]()
                    {
                        Aim.Reapply();

                    }).detach();

                checkbox[2] = false;
                entityaimbot2 = 0;
            }
        }


        ImGui::NewFrame();
        #include "ui_new/null_ui_body.inl"

        ImGui:: Render();

        const float clear_color_with_alpha[4] = { 0.f };

        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color_with_alpha);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        g_pSwapChain->Present(1, 0);


    
    }


    // Hide window immediately so closing feels instant
    ::ShowWindow(hwnd, SW_HIDE);

    StormAudio::Shutdown();
    g_nullTex.ReleaseAll();

    StopAllFeaturesAndCleanup(memory);

    ImGui::SetCurrentContext(menu_context);
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext(menu_context);

    CleanupDeviceD3D();
    ::DestroyWindow(hwnd);
    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);



    Overlay::Cleanup();

    FreeConsole();
    ::ExitProcess(0);
    return 0;
}
