// Included directly inside WinMain frame loop in main.cpp so all original
// NULL backend state, threads, and lambdas are wired 1:1 with zero duplication.

{
    // Main dashboard gets a truly clipped curved outer window (SetWindowRgn round rect).
    // Login / waiting / mode-select screens keep the original sharp angular frame.
    {
        static bool s_lastRoundMain = false;
        static bool s_roundInit = false;
        const bool roundMain = (g_nullUI.screen == NullScreen::Dashboard);
        if (!s_roundInit || s_lastRoundMain != roundMain)
        {
            s_roundInit = true;
            s_lastRoundMain = roundMain;
            if (roundMain)
            {
                RECT rc{};
                ::GetWindowRect(hwnd, &rc);
                const int w = rc.right - rc.left;
                const int h = rc.bottom - rc.top;
                const int d = static_cast<int>(NullTheme::kMainRounding * 2.0f);
                HRGN rgn = ::CreateRoundRectRgn(0, 0, w + 1, h + 1, d, d);
                ::SetWindowRgn(hwnd, rgn, TRUE);
                int pref = 2; // DWMWCP_ROUND (Win11 shadow/nice corners where supported)
                ::DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &pref, sizeof(pref));
            }
            else
            {
                ::SetWindowRgn(hwnd, nullptr, TRUE);
                int pref = 1; // DWMWCP_DONOTROUND
                ::DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &pref, sizeof(pref));
            }
        }
    }

    // Sync active screen with live connection state
    if (menu_state == 0 && g_nullUI.screen != NullScreen::Login && !is_authorized)
        g_nullUI.screen = NullScreen::Login;

    // Hotkey screen navigation & login audio shortcuts
    if (!io.WantTextInput && g_nullUI.rebindingKeyPtr == nullptr)
    {
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F1, false))
        {
            g_nullUI.screen = NullScreen::Login;
            g_nullUI.nextLightningTimer = 0.15f;
        }
        if (is_authorized && io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F2, false))
            g_nullUI.screen = NullScreen::Waiting;
        if (is_authorized && io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F3, false))
            g_nullUI.screen = NullScreen::ModeSelect;
        if (is_authorized && io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F4, false))
            g_nullUI.screen = NullScreen::Dashboard;

        if (g_nullUI.screen == NullScreen::Login)
        {
            if (ImGui::IsKeyPressed(ImGuiKey_T, false))
            {
                g_nullUI.nextLightningTimer = 0.0f;
                g_nullUI.SetLoginStatus("Thunder strike!");
            }
            if (ImGui::IsKeyPressed(ImGuiKey_M, false))
            {
                g_nullUI.soundEnabled = !g_nullUI.soundEnabled;
                StormAudio::SetMuted(!g_nullUI.soundEnabled);
                g_nullUI.SetLoginStatus(g_nullUI.soundEnabled ? "Thunder audio enabled" : "Thunder audio muted");
            }
        }
    }

    // Keep per-frame combat background monitors running regardless of active tab
    if (is_authorized && !adv_enable_collider && adv_auto_female_detection)
    {
        auto now = std::chrono::steady_clock::now();
        if (std::chrono::duration_cast<std::chrono::milliseconds>(now - lastCheck).count() >= 250)
        {
            lastCheck = now;
            bool femaleNearby = false;
            for (const auto& entity : g_Globals.EspConfig.Entities)
            {
                const Player& player = entity.second;
                if (!player.Address || !player.IsFemale)
                    continue;
                if (player.Distance <= g_Globals.Visuals.FemaleDetectionDistance)
                {
                    femaleNearby = true;
                    break;
                }
            }
            if (femaleNearby && !colliderEnabled)
            {
                MemoryHex::aimcollider = true;
                colliderEnabled = true;
            }
            else if (!femaleNearby && colliderEnabled)
            {
                MemoryHex::aimcollider = false;
                colliderEnabled = false;
            }
        }
    }

    if (is_authorized && !adv_enable_collider && !adv_auto_female_detection && adv_scopexit)
    {
        if (g_Globals.EspConfig.LocalPlayer != 0)
        {
            auto now = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast<std::chrono::milliseconds>(now - ScopeLastCheck).count() >= 100)
            {
                ScopeLastCheck = now;
                const uint64_t weapon = Mem.ReadS<uint64_t>(g_Globals.EspConfig.LocalPlayer + Offsets::Weapon);
                if (weapon != 0)
                {
                    const bool isSighting = Mem.ReadS<bool>(weapon + Offsets::Weapon_IsSighting);
                    if (isSighting)
                    {
                        bool enemyFound = false;
                        for (auto& pair : g_Globals.EspConfig.Entities)
                        {
                            Player* entity = &pair.second;
                            if (!entity || entity->Address == 0)
                                continue;
                            if (entity->IsDead || (g_Globals.AimBot.IgnoreKnocked && entity->IsKnocked) || (g_Globals.AimBot.IgnoreBots && entity->IsBot))
                                continue;
                            if (entity->Distance > g_Globals.AimBot.ScopeAim)
                                continue;
                            enemyFound = true;
                            break;
                        }
                        if (enemyFound && !ScopeColliedEnabled)
                        {
                            MemoryHex::aimcollider = true;
                            ScopeColliedEnabled = true;
                        }
                        else if (!enemyFound && ScopeColliedEnabled)
                        {
                            MemoryHex::aimcollider = false;
                            ScopeColliedEnabled = false;
                        }
                    }
                    else if (ScopeColliedEnabled)
                    {
                        MemoryHex::aimcollider = false;
                        ScopeColliedEnabled = false;
                    }
                }
            }
        }
    }

    // Ensure AimVis & ColliderAimbot match toggle state
    if (g_Globals.Exploits.AimVisEnabled)
    {
        if (!Exploit::AimVis::Running()) Exploit::AimVis::Start();
    }
    else if (Exploit::AimVis::Running())
    {
        Exploit::AimVis::Stop();
    }

    // Task 1: NULL V1 AimLock / Sin Retroceso drive the same ColliderAimbot worker
    // as the Aimkill "Aimbot Hex" toggle, so they work without enabling that toggle.
    const bool wantHexWorker = g_ColliderAimbot.Enabled || g_Globals.AimBot.AimLock || g_Globals.AimBot.NoRecoil;
    if (wantHexWorker)
    {
        if (!g_ColliderAimbot.IsRunning()) g_ColliderAimbot.Start();
    }
    else if (g_ColliderAimbot.IsRunning())
    {
        g_ColliderAimbot.Stop();
    }

    // Update inline keybind capture & weather/petal simulations
    NullWidgets::UpdateRebind(g_nullUI, io.WantTextInput);
    NullSim::UpdateSimulation(g_nullUI, io.DeltaTime);

    // Style setup matching hex-cused-engine-ui
    ImGuiStyle* style = &ImGui::GetStyle();
    style->WindowPadding     = ImVec2(0.0f, 0.0f);
    style->ItemSpacing       = ImVec2(8.0f, 6.0f);
    style->WindowBorderSize  = 0.0f;
    style->WindowRounding    = 0.0f;
    style->ScrollbarSize     = 5.0f;
    style->ScrollbarRounding = 4.0f;

    // Crimson UI accent; enabled rows get their own small green highlight + click burst.
    const ImVec4 accent = c::accent;
    const float winW = static_cast<float>(NullTheme::kWinWidth);
    const float winH = static_cast<float>(NullTheme::kWinHeight);

    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(winW, winH));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, NullTheme::BgMain());
    ImGui::Begin("##NullMainHost", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                 ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
                 ImGuiWindowFlags_NoBringToFrontOnFocus);

    main_window = ImGui::GetCurrentWindow();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImFont* regF   = g_nullFonts.regular ? g_nullFonts.regular : ImGui::GetFont();
    ImFont* boldF  = g_nullFonts.bold    ? g_nullFonts.bold    : regF;
    ImFont* headF  = g_nullFonts.heading ? g_nullFonts.heading : boldF;

    int winAction = 0;

    // Helper: Connect Lib async launch (used by Setup tab & Mode Select)
    auto StartConnectLib = [&]()
    {
        if (!isConnecting.load() && !Overlay::IsRunning())
        {
            // Task 3: connection is bound to the selected target only (package + offsets).
            const NullOffsets::TargetInfo tinfo = NullOffsets::ActiveInfo();
            if (!tinfo.connectAvailable)
            {
                g_nullUI.ShowToast("Objetivo no disponible: Proximamente (Coming Soon)");
                return;
            }
            const std::string targetPkg = tinfo.packageName;
            const std::string targetPattern = tinfo.aimbotPattern;
            NullOffsets::ApplyTarget(tinfo.id);

            isConnecting = true;
            connect_btn = OBF("Initializing...");
            g_nullUI.screen = NullScreen::Waiting;

            initFuture = std::async(std::launch::async, [&memory, &maps, targetPkg, targetPattern]()
            {
                std::lock_guard<std::mutex> lock(initMutex);

                if (!memory.Initialize(true))
                {
                    connect_btn = OBF("Engine Init Failed");
                    isConnecting = false;
                    return;
                }

                char buffer[64];
                sprintf_s(buffer, "0x%llX", memory.pvm());
                std::string local_pvm = buffer;

                sprintf_s(buffer, "0x%llX", memory.pvcpu());
                std::string local_pvcpu = buffer;

                sprintf_s(buffer, "%d", memory.auto_vm().cpu_count);
                std::string local_cpu = buffer;

                connect_btn = OBF("Finding Game...");

                auto taskOpt = maps.FindTargetTask(targetPkg.c_str(), false);
                if (!taskOpt.has_value())
                {
                    connect_btn = OBF("Game Not Found");
                    isConnecting = false;
                    return;
                }

                const TaskSnapshot& task = *taskOpt;
                connect_btn = OBF("Getting CR3...");

                const auto task_cr3 = maps.GetTaskCr3(task, false);
                if (!task_cr3.has_value())
                {
                    connect_btn = OBF("CR3 Failed");
                    isConnecting = false;
                    return;
                }

                connect_btn = OBF("Getting Il2Cpp...");

                const auto il2cpp_maps = maps.GetTaskMaps(task, kDefaultGuestLibraryFilter, false);
                if (il2cpp_maps.empty())
                {
                    connect_btn = OBF("Il2Cpp Failed");
                    isConnecting = false;
                    return;
                }

                connect_btn = OBF("Binding Bridge...");

                static GvaMemoryBridge bridge;
                bridge.Attach(&memory, *task_cr3);
                bridge.ClearTranslationCaches();

                MemoryUtils::BindBridge(&bridge);
                Mem.Cache.clear();

                // Re-apply the selected target's table; only the selected package's
                // module base is accepted (resolved-target miss = fail, never fallback).
                NullOffsets::ApplyTarget(NullOffsets::ActiveTarget());
                if (NullOffsets::ActiveInfo().patternAimbotOnly)
                {
                    // Play Store (arm64-v8a): pattern aimbot is the only kernel function.
                    Smarty_AIMBOT_VERSION(targetPattern);
                }

                Offsets::Il2Cpp = (uintptr_t)il2cpp_maps.front().vm_start;

                g_pvm_str = local_pvm;
                g_pvcpu_str = local_pvcpu;
                g_cpu_count_str = local_cpu;

                connect_btn = OBF("Running...");
                g_espShutDown = false;
                Overlay::Start();

                g_modeSelected = true;
                isConnecting = false;
            });
        }
    };

    // Safely transition back to Dashboard on the UI thread when async connect finishes
    static bool s_wasConnecting = false;
    bool curConnecting = isConnecting.load();
    if (s_wasConnecting && !curConnecting)
    {
        if (g_modeSelected)
        {
            g_nullUI.screen = NullScreen::Dashboard;
            g_nullUI.ShowToast("Connected to game  |  ESP overlay started");
        }
        else if (g_nullUI.screen == NullScreen::Waiting)
        {
            g_nullUI.screen = NullScreen::Dashboard;
            g_nullUI.ShowToast(connect_btn);
        }
    }
    s_wasConnecting = curConnecting;

    // =========================================================================
    // SCREEN 1: LOGIN / REGISTER (Matches reference screenshot + live AuthlyX)
    // =========================================================================
    if (g_nullUI.screen == NullScreen::Login)
    {
        NullSim::DrawLoginStormBackdrop(dl, g_nullUI, g_nullFonts, g_nullTex);
        winAction = NullWidgets::DrawWindowControls(dl, ImVec2(winW, 0.0f), 48.0f, true, g_nullUI, accent);

        const float leftW = std::floor(winW * NullTheme::kSplitLeftRatio);
        const float formW = 248.0f;
        const float formX = leftW + (winW - leftW - formW) * 0.5f;

        // Poll async login/register result safely on the UI thread
        static std::atomic<bool> s_authBusy{ false };
        static std::atomic<int> s_loginResult{ 0 }; // 0=none, 1=ok, 2=fail
        static std::mutex s_loginMsgMutex;
        static std::string s_loginResultMsg;
        g_nullUI.authBusy = s_authBusy.load();
        int lr = s_loginResult.exchange(0);
        if (lr == 1)
        {
            std::string msg;
            { std::lock_guard<std::mutex> lk(s_loginMsgMutex); msg = s_loginResultMsg; }
            g_nullUI.SetLoginStatus(msg);
            g_nullUI.registerMode = false;
            g_nullUI.screen = NullScreen::Dashboard;
            StormAudio::SetActive(false);
        }
        else if (lr == 2)
        {
            std::string msg;
            { std::lock_guard<std::mutex> lk(s_loginMsgMutex); msg = s_loginResultMsg; }
            g_nullUI.SetLoginStatus(msg);
        }

        ImGui::PushFont(regF);
        if (!g_nullUI.registerMode)
        {
            const char* heading = "LOGIN";
            ImVec2 hSz = headF->CalcTextSizeA(26.0f, FLT_MAX, 0.0f, heading);
            dl->AddText(headF, 26.0f, ImVec2(leftW + (winW - leftW - hSz.x) * 0.5f, 96.0f),
                        NullTheme::U32(NullTheme::TextBright()), heading);

            const char* sub = "Operator Access";
            ImVec2 subSz = regF->CalcTextSizeA(13.5f, FLT_MAX, 0.0f, sub);
            dl->AddText(regF, 13.5f, ImVec2(leftW + (winW - leftW - subSz.x) * 0.5f, 138.0f),
                        NullTheme::U32(NullTheme::TextMuted()), sub);

            ImGui::PushStyleColor(ImGuiCol_FrameBg, NullTheme::BgInput());
            ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.135f, 0.135f, 0.148f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0.155f, 0.155f, 0.172f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_Text, NullTheme::TextBright());
            ImGui::PushStyleColor(ImGuiCol_TextDisabled, NullTheme::TextMuted());
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f, 10.0f));
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 1.0f);

            ImGui::SetCursorScreenPos(ImVec2(formX, 212.0f));
            ImGui::SetNextItemWidth(formW);
            bool enterUser = ImGui::InputTextWithHint("##lx_login_user", "Username", username, 64,
                                                      ImGuiInputTextFlags_EnterReturnsTrue);
            bool userActive = ImGui::IsItemActive();
            float userBotY = ImGui::GetItemRectMax().y;
            dl->AddLine(ImVec2(formX, userBotY), ImVec2(formX + formW, userBotY),
                        userActive ? IM_COL32(210, 210, 218, 220) : IM_COL32(48, 48, 54, 180), 1.0f);

            ImGui::SetCursorScreenPos(ImVec2(formX, 262.0f));
            ImGui::SetNextItemWidth(formW);
            bool enterPass = ImGui::InputTextWithHint("##lx_login_pass", "Password", password, 64,
                                                      ImGuiInputTextFlags_Password | ImGuiInputTextFlags_EnterReturnsTrue);
            bool passActive = ImGui::IsItemActive();
            float passBotY = ImGui::GetItemRectMax().y;
            dl->AddLine(ImVec2(formX, passBotY), ImVec2(formX + formW, passBotY),
                        passActive ? IM_COL32(210, 210, 218, 220) : IM_COL32(48, 48, 54, 180), 1.0f);

            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor(5);

            // Compact Auto Save checkbox in the gap between Password and ENTER
            static std::atomic<bool> s_autoSaveAtomic{ true };
            s_autoSaveAtomic.store(g_nullUI.autoSave);
            {
                const float rowY = passBotY + 12.0f;
                const float boxSz = 14.0f;
                ImVec2 rowMin(formX, rowY - 3.0f);
                ImVec2 rowSize(110.0f, 20.0f);
                ImGui::SetCursorScreenPos(rowMin);
                ImGui::InvisibleButton("##lx_auto_save", rowSize);
                bool asHov = ImGui::IsItemHovered();
                if (ImGui::IsItemClicked())
                {
                    g_nullUI.autoSave = !g_nullUI.autoSave;
                    s_autoSaveAtomic.store(g_nullUI.autoSave);
                    if (!g_nullUI.autoSave)
                    {
                        ClearCredentials();
                        g_nullUI.SetLoginStatus("Saved login cleared");
                    }
                    else
                    {
                        if (username[0] != '\0')
                            SaveCredentials(username, password);
                        g_nullUI.SetLoginStatus("Auto save enabled");
                    }
                }
                ImVec2 bMin(formX, rowY);
                ImVec2 bMax(formX + boxSz, rowY + boxSz);
                dl->AddRectFilled(bMin, bMax, g_nullUI.autoSave ? NullTheme::U32(accent) : NullTheme::U32(NullTheme::BgInput()), 2.0f);
                dl->AddRect(bMin, bMax, (g_nullUI.autoSave || asHov) ? NullTheme::U32(accent) : IM_COL32(72, 72, 82, 220), 2.0f, 0, 1.0f);
                if (g_nullUI.autoSave)
                {
                    dl->AddLine(ImVec2(bMin.x + 3.0f, bMin.y + 7.0f), ImVec2(bMin.x + 6.0f, bMin.y + 10.5f), IM_COL32(255, 255, 255, 255), 1.8f);
                    dl->AddLine(ImVec2(bMin.x + 6.0f, bMin.y + 10.5f), ImVec2(bMin.x + 11.2f, bMin.y + 3.6f), IM_COL32(255, 255, 255, 255), 1.8f);
                }
                dl->AddText(regF, 12.5f, ImVec2(bMax.x + 8.0f, rowY - 1.0f),
                            (g_nullUI.autoSave || asHov) ? NullTheme::U32(NullTheme::TextBright()) : NullTheme::U32(NullTheme::TextMuted()),
                            "Auto Save");
            }

            // ENTER button (real AuthlyX login)
            ImGui::SetCursorScreenPos(ImVec2(formX, 344.0f));
            const char* enterLabel = s_authBusy.load() ? "CONNECTING..." : "ENTER";
            bool clickedEnter = NullWidgets::LoginButton("##lx_btn_enter", enterLabel, accent, ImVec2(formW, 38.0f), false);
            if ((clickedEnter || enterUser || enterPass) && !s_authBusy.load())
            {
                std::string userCopy(username);
                std::string passCopy(password);
                bool saveCopy = s_autoSaveAtomic.load();
                s_authBusy.store(true);
                g_nullUI.authBusy = true;
                g_nullUI.SetLoginStatus("Connecting to database...");
                btn_txt = std::string(OBF("Logging in..."));

                std::thread([userCopy, passCopy, saveCopy]()
                {
                    // Task 5: no toast overlays (clean UI). Auth state is shown by the
                    // button label / status line on the login screen only.
                    std::string authMsg;
                    bool success = CustomAuth::Login(AuthApp, userCopy, passCopy, authMsg);

                    btn_txt = std::string(OBF("Login"));
                    s_authBusy.store(false);

                    if (success)
                    {
                        if (saveCopy)
                            SaveCredentials(userCopy.c_str(), passCopy.c_str());
                        else
                            ClearCredentials();
                        std::string welcomeMsg = std::string(OBF("Welcome (")) + AuthApp.user_data.username + std::string(OBF(")"));
                        { std::lock_guard<std::mutex> lk(s_loginMsgMutex); s_loginResultMsg = welcomeMsg; }
                        is_authorized = true;
                        menu_state = 1;
                        s_loginResult.store(1);
                    }
                    else
                    {
                        std::string failMsg = std::string(OBF("Login Failed: ")) + authMsg;
                        { std::lock_guard<std::mutex> lk(s_loginMsgMutex); s_loginResultMsg = failMsg; }
                        if (!is_authorized)
                            menu_state = 0;
                        s_loginResult.store(2);
                    }
                }).detach();
            }

            const char* regPrompt = "Have Registration Key?";
            ImVec2 rpSz = regF->CalcTextSizeA(12.5f, FLT_MAX, 0.0f, regPrompt);
            dl->AddText(regF, 12.5f, ImVec2(leftW + (winW - leftW - rpSz.x) * 0.5f, 404.0f),
                        NullTheme::U32(NullTheme::TextMuted()), regPrompt);

            ImGui::SetCursorScreenPos(ImVec2(formX, 430.0f));
            if (NullWidgets::LoginButton("##lx_btn_reg_new", "Register New", accent, ImVec2(formW, 38.0f), true))
            {
                g_nullUI.registerMode = true;
                g_nullUI.SetLoginStatus("Enter registration details");
            }
        }
        else
        {
            const char* heading = "REGISTER";
            ImVec2 hSz = headF->CalcTextSizeA(26.0f, FLT_MAX, 0.0f, heading);
            dl->AddText(headF, 26.0f, ImVec2(leftW + (winW - leftW - hSz.x) * 0.5f, 86.0f),
                        NullTheme::U32(NullTheme::TextBright()), heading);

            const char* sub = "Create Operator Key";
            ImVec2 subSz = regF->CalcTextSizeA(13.5f, FLT_MAX, 0.0f, sub);
            dl->AddText(regF, 13.5f, ImVec2(leftW + (winW - leftW - subSz.x) * 0.5f, 126.0f),
                        NullTheme::U32(NullTheme::TextMuted()), sub);

            ImGui::PushStyleColor(ImGuiCol_FrameBg, NullTheme::BgInput());
            ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.135f, 0.135f, 0.148f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0.155f, 0.155f, 0.172f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_Text, NullTheme::TextBright());
            ImGui::PushStyleColor(ImGuiCol_TextDisabled, NullTheme::TextMuted());
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f, 10.0f));
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 1.0f);

            ImGui::SetCursorScreenPos(ImVec2(formX, 184.0f));
            ImGui::SetNextItemWidth(formW);
            ImGui::InputTextWithHint("##lx_reg_user", "Username", username, 64);

            ImGui::SetCursorScreenPos(ImVec2(formX, 232.0f));
            ImGui::SetNextItemWidth(formW);
            ImGui::InputTextWithHint("##lx_reg_pass", "Password", password, 64, ImGuiInputTextFlags_Password);

            ImGui::SetCursorScreenPos(ImVec2(formX, 280.0f));
            ImGui::SetNextItemWidth(formW);
            bool enterKey = ImGui::InputTextWithHint("##lx_reg_key", "Registration Key", g_nullUI.regKey, 64,
                                                     ImGuiInputTextFlags_EnterReturnsTrue);

            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor(5);

            ImGui::SetCursorScreenPos(ImVec2(formX, 344.0f));
            const char* actLabel = s_authBusy.load() ? "ACTIVATING..." : "ACTIVATE";
            bool clickedAct = NullWidgets::LoginButton("##lx_btn_register", actLabel, accent, ImVec2(formW, 38.0f), false);
            if ((clickedAct || enterKey) && !s_authBusy.load())
            {
                std::string userCopy(username);
                std::string passCopy(password);
                std::string keyCopy(g_nullUI.regKey);
                s_authBusy.store(true);
                g_nullUI.authBusy = true;
                g_nullUI.SetLoginStatus("Registering account...");

                std::thread([userCopy, passCopy, keyCopy]()
                {
                    std::string authMsg;
                    bool success = CustomAuth::Register(AuthApp, userCopy, passCopy, keyCopy, authMsg);
                    s_authBusy.store(false);

                    if (success)
                    {
                        SaveCredentials(userCopy.c_str(), passCopy.c_str());
                        std::string welcomeMsg = std::string(OBF("Registered & Logged In (")) + AuthApp.user_data.username + std::string(OBF(")"));
                        { std::lock_guard<std::mutex> lk(s_loginMsgMutex); s_loginResultMsg = welcomeMsg; }
                        is_authorized = true;
                        menu_state = 1;
                        s_loginResult.store(1);
                    }
                    else
                    {
                        std::string failMsg = std::string(OBF("Register Failed: ")) + authMsg;
                        { std::lock_guard<std::mutex> lk(s_loginMsgMutex); s_loginResultMsg = failMsg; }
                        s_loginResult.store(2);
                    }
                }).detach();
            }

            ImGui::SetCursorScreenPos(ImVec2(formX, 404.0f));
            if (NullWidgets::LoginButton("##lx_btn_back", "Back to Login", accent, ImVec2(formW, 38.0f), true))
            {
                g_nullUI.registerMode = false;
                g_nullUI.SetLoginStatus("Ready to sign in");
            }
        }

        if (is_authorized && !g_nullUI.registerMode)
        {
            ImGui::SetCursorScreenPos(ImVec2(formX, 470.0f));
            if (NullWidgets::LoginButton("##lx_btn_back_dash", "Back to Dashboard", accent, ImVec2(formW, 34.0f), true))
            {
                g_nullUI.screen = NullScreen::Dashboard;
                StormAudio::SetActive(false);
            }
        }

        ImGui::PopFont();
        dl->AddRect(ImVec2(0.0f, 0.0f), ImVec2(winW, winH), IM_COL32(36, 36, 40, 255), 0.0f, 0, 1.0f);
    }
    // =========================================================================
    // SCREEN 2: WAITING (Torii Gate + Rose Petals + Live Connect Status)
    // =========================================================================
    else if (g_nullUI.screen == NullScreen::Waiting)
    {
        char waitBuf[160];
        std::snprintf(waitBuf, sizeof(waitBuf), "Waiting For %s", NullOffsets::ActiveInfo().label);
        const char* waitStatus = isConnecting.load() ? connect_btn.c_str()
            : (g_modeSelected ? "Connected  |  Click to open Dashboard" : waitBuf);
        winAction = NullSim::DrawWaitingScreen(dl, g_nullUI, g_nullFonts, g_nullTex, accent, waitStatus);
    }
    // =========================================================================
    // SCREEN 3: MODE SELECT (Centered Accent Buttons over Drifting Petals)
    // =========================================================================
    else if (g_nullUI.screen == NullScreen::ModeSelect)
    {
        const char* st = g_modeSelected ? "Engine Connected  |  Ready." : "Ready to Connect.";
        int pick = NullSim::DrawModeSelectScreen(dl, g_nullUI, g_nullFonts, accent,
                                                  g_modeSelected ? "Open Dashboard" : "Connect Lib & Start",
                                                  "Dashboard Only", st, winAction);
        if (pick == 1)
        {
            if (g_modeSelected)
                g_nullUI.screen = NullScreen::Dashboard;
            else
                StartConnectLib();
        }
        else if (pick == 2)
        {
            g_nullUI.screen = NullScreen::Dashboard;
        }
    }
    // =========================================================================
    // SCREEN 4: MAIN DASHBOARD (All 100% of NULL features in 6 crisp tabs)
    // =========================================================================
    else
    {
        // Live connection state: connected = manual connect succeeded AND overlay
        // still running. Emulator crash (Overlay::IsRunning() drops) unlocks the
        // pre-connect sidebar again.
        const bool connectedNow = g_modeSelected.load() && Overlay::IsRunning();
        if (!connectedNow && g_modeSelected.load() && !isConnecting.load())
        {
            g_modeSelected = false;
            connect_btn = OBF("Connect Lib");
        }
        g_nullUI.connectedNow = connectedNow;
        {
            static float s_reveal = 0.0f;
            const float rdt = (std::min)(0.05f, io.DeltaTime);
            s_reveal = connectedNow ? (std::min)(1.0f, s_reveal + rdt * 2.8f) : 0.0f;
            g_nullUI.tabReveal = s_reveal;
        }
        const bool v1Target = (NullOffsets::ActiveTarget() == NullOffsets::TargetId::FF_V7A);
        auto IsV1Tab = [](NullDashTab t)
        {
            return t == NullDashTab::Punteria || t == NullDashTab::Exploits || t == NullDashTab::Esp ||
                   t == NullDashTab::Brutal || t == NullDashTab::Red || t == NullDashTab::Teclas ||
                   t == NullDashTab::Cuenta || t == NullDashTab::Ajustes || t == NullDashTab::Interfaz;
        };
        auto IsExtTab = [](NullDashTab t)
        {
            return t == NullDashTab::Aim || t == NullDashTab::BrutalAim || t == NullDashTab::ExtAob;
        };
        if (!connectedNow)
        {
            // Pre-connect: only AIM / ESP (connect) / Brutal Aim exist.
            if (!IsExtTab(g_nullUI.tab) && g_nullUI.tab != NullDashTab::EspConnect)
                g_nullUI.tab = NullDashTab::EspConnect;
        }
        else
        {
            // Connected: ESP is replaced by the selected version's tab set.
            if (g_nullUI.tab == NullDashTab::EspConnect)
                g_nullUI.tab = v1Target ? NullDashTab::Punteria : NullDashTab::Setup;
            if (v1Target && (g_nullUI.tab == NullDashTab::Setup || g_nullUI.tab == NullDashTab::Combat ||
                             g_nullUI.tab == NullDashTab::Vision || g_nullUI.tab == NullDashTab::Gear))
                g_nullUI.tab = NullDashTab::Punteria;
            if (!v1Target && IsV1Tab(g_nullUI.tab))
                g_nullUI.tab = NullDashTab::Setup;
            if (!v1Target && NullOffsets::ActiveInfo().patternAimbotOnly && g_nullUI.tab == NullDashTab::Brutal)
                g_nullUI.tab = NullDashTab::Setup;
        }

        winAction = NullSim::DrawDashboardHeader(dl, g_nullUI, g_nullFonts, accent);

        // Task 5: content pane shifted right of the vertical sidebar (sidebar 16..188 + divider).
        const float padX   = 208.0f;
        const float colGap = 20.0f;
        const float bodyY  = 74.0f;
        const float bodyH  = winH - bodyY - 30.0f;
        const float bodyW  = winW - padX - 20.0f;

        // Task 4: manual APK target block (single dropdown + one Inject/Disconnect button).
        // NOTE: accent is captured by VALUE on purpose. With `[&]` the MSVC 17.14 x64
        // optimizer emitted the DropdownRow call below without writing the 6th
        // (const ImVec4& accent) stack argument, crashing on garbage. Capturing by
        // value keeps the argument materialized.
        auto DrawApkManualBlock = [&, accent](float bx, float by, float bw)
        {
            static const char* kApkTargets[] = { "Free Fire v7a", "Free Fire Play Store", "Free Fire India", "Free Fire MAX" };
            static const char* kApkPkgs[] = { "com.dts.freefireth", "com.dts.freefireth", "com.garena.game.ffi", "com.dts.freefiremax" };
            int idx = g_nullUI.apkTarget;
            if (idx < 0 || idx > 3) idx = 0;
            g_nullUI.apkTarget = idx;
            ApkBridge_SetTargetPackage(kApkPkgs[idx]);

            ImGui::SetCursorScreenPos(ImVec2(bx, by));
            NullWidgets::DropdownRow("##lx_apk_tgt", "Objetivo APK", kApkTargets, 4, &g_nullUI.apkTarget, accent, bw, false);

            float y2 = ImGui::GetCursorScreenPos().y + 4.0f;
            ImGui::SetCursorScreenPos(ImVec2(bx, y2));
            const bool apkConn = ApkBridge_IsConnected();
            const char* btnLabel = ApkBridge_IsInjecting() ? "INYECTANDO..." : (apkConn ? "Desconectar" : "Inyectar");
            if (NullWidgets::ActionButton("##lx_apk_inj", btnLabel, accent, ImVec2(220.0f, 36.0f), true))
            {
                if (apkConn)
                {
                    ApkBridge_Disconnect();
                    SyncAllApkFeatures();
                }
                else
                {
                    ApkBridge_SetTargetPackage(kApkPkgs[idx]);
                    ApkBridge_Inject(kApkPkgs[idx]);
                }
            }

            dl->AddText(ImVec2(bx + 232.0f, y2 + 9.0f), apkConn ? NullTheme::U32(accent) : NullTheme::U32(NullTheme::TextMuted()),
                        apkConn ? ApkBridge_StatusText() : "Desconectado");
            ImGui::SetCursorScreenPos(ImVec2(bx, y2 + 44.0f));
        };

        ImGui::PushFont(boldF);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, ImVec4(0.04f, 0.04f, 0.05f, 0.45f));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, NullTheme::WithAlpha(accent, 0.55f));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, NullTheme::WithAlpha(accent, 0.85f));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, accent);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, NullTheme::kSmallRounding);
        ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, NullTheme::kControlRounding);
        ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarRounding, 4.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, NullTheme::kPanelRounding);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, connectedNow ? (0.12f + 0.88f * g_nullUI.tabReveal) : 1.0f);

        ImGui::SetCursorScreenPos(ImVec2(padX, bodyY));
        ImGui::BeginChild("##lx_dash_scroll", ImVec2(bodyW, bodyH), false, ImGuiWindowFlags_AlwaysUseWindowPadding);
        {
            // Keep every tab / connect state transition pinned to the top of the
            // content pane (prevents carried-over or keyboard-nav auto-scroll).
            static NullDashTab s_prevTab = NullDashTab::EspConnect;
            static bool s_prevConnected = false;
            if (g_nullUI.tab != s_prevTab || connectedNow != s_prevConnected)
            {
                ImGui::SetScrollY(0.0f);
                s_prevTab = g_nullUI.tab;
                s_prevConnected = connectedNow;
            }
        }

        const float availW = ImGui::GetContentRegionAvail().x;
        const float colW   = (availW - colGap) * 0.5f;
        const float originX = ImGui::GetCursorScreenPos().x;
        const float originY = ImGui::GetCursorScreenPos().y;
        const float col1X   = originX;
        const float col2X   = originX + colW + colGap;
        ImDrawList* cdl     = ImGui::GetWindowDrawList();

        // -----------------------------------------------------------------
        // PRE-CONNECT ESP TAB: Connect Lib version selector + Connect only.
        // -----------------------------------------------------------------
        if (g_nullUI.tab == NullDashTab::EspConnect)
        {
            static const char* kTargetLabels[] = {
                "Free Fire v7a",
                "Free Fire Play Store",
                "Free Fire India",
                "Free Fire MAX (Coming Soon)"
            };
            int curTarget = static_cast<int>(NullOffsets::ActiveTarget());
            if (curTarget < 0 || curTarget > 3) curTarget = 0;
            const float cardW = 420.0f;
            const float cardX = originX + (availW - cardW) * 0.5f;
            const float cardY = originY + 92.0f;
            ImVec2 cMin(cardX, cardY), cMax(cardX + cardW, cardY + 190.0f);
            cdl->AddRect(ImVec2(cMin.x - 3.0f, cMin.y - 3.0f), ImVec2(cMax.x + 3.0f, cMax.y + 3.0f),
                         NullTheme::WithAlpha(accent, 0.12f), 19.0f, 0, 5.0f);
            cdl->AddRectFilled(cMin, cMax, IM_COL32(13, 32, 25, 178), 16.0f);
            cdl->AddRectFilledMultiColor(ImVec2(cMin.x + 12.0f, cMin.y + 1.0f), ImVec2(cMax.x - 12.0f, cMin.y + 30.0f),
                IM_COL32(220, 255, 235, 14), IM_COL32(220, 255, 235, 14), IM_COL32(220, 255, 235, 0), IM_COL32(220, 255, 235, 0));
            cdl->AddRect(cMin, cMax, IM_COL32(185, 255, 222, 44), 16.0f, 0, 1.0f);
            cdl->AddText(boldF, 13.0f, ImVec2(cardX + 22.0f, cardY + 20.0f), NullTheme::WithAlpha(accent, 0.92f), "CONNECT LIB");

            ImGui::SetCursorScreenPos(ImVec2(cardX + 22.0f, cardY + 48.0f));
            const int prevTarget = curTarget;
            NullWidgets::DropdownRow("##lx_conn_target", "", kTargetLabels, 4, &curTarget, accent, cardW - 44.0f, false);
            if (curTarget != prevTarget)
            {
                const NullOffsets::TargetId nid = static_cast<NullOffsets::TargetId>(curTarget);
                NullOffsets::ActiveTarget() = nid;
                NullOffsets::ApplyTarget(nid);
            }

            ImGui::SetCursorScreenPos(ImVec2(cardX + 22.0f, cardY + 104.0f));
            if (NullWidgets::ActionButton("##lx_conn_btn", connect_btn.c_str(), accent, ImVec2(cardW - 44.0f, 44.0f), true))
                StartConnectLib();

            ImGui::SetCursorScreenPos(ImVec2(originX, cardY + 230.0f));
            ImGui::Dummy(ImVec2(1.0f, 1.0f));
        }
        // -----------------------------------------------------------------
        // AOB EXTERNO TAB (pre-Connect-Lib): user-supplied OB56 v7a / Play Store v8a
        // AOB patterns applied directly to the emulator process memory.
        // -----------------------------------------------------------------
        else if (g_nullUI.tab == NullDashTab::ExtAob)
        {
            static int s_extTarget = 0;
            static const char* kExtTargets[] = { "Free Fire v7a (OB56)", "Free Fire Play Store (v8a)" };
            NullWidgets::SectionHeader(cdl, boldF, "AOB Externo (OB56)", "", ImVec2(col1X, originY + 4.0f), accent);
            ImGui::SetCursorScreenPos(ImVec2(col1X, originY + 34.0f));
            NullWidgets::DropdownRow("##lx_ext_target", "Objetivo AOB", kExtTargets, 2, &s_extTarget, accent, colW, false);

            int idxs[64];
            int n = 0;
            for (int ei = 0; ei < ExtAob::kEntryCount && n < 64; ++ei)
                if (ExtAob::kEntries[ei].target == s_extTarget) idxs[n++] = ei;
            const int half = (n + 1) / 2;
            const float baseY = ImGui::GetCursorScreenPos().y;
            for (int k = 0; k < n; ++k)
            {
                const int ei = idxs[k];
                const ExtAob::Entry& ee = ExtAob::kEntries[ei];
                const float cx = (k < half) ? col1X : col2X;
                const float cy = baseY + (k < half ? k : k - half) * 38.0f;
                ImGui::SetCursorScreenPos(ImVec2(cx, cy));
                bool on = ExtAob::g_state[ei].on.load();
                if (NullWidgets::CheckRow(ee.id, ee.name, &on, accent, colW, false, nullptr))
                {
                    if (on)
                    {
                        ExtAob::g_state[ei].on = true;
                        ExtAob::RequestRun(ei);
                    }
                    else
                    {
                        ExtAob::g_state[ei].on = false;
                    }
                }
            }
            float infoY = baseY + half * 38.0f + 10.0f;
            if (s_extTarget == 1)
            {
                cdl->AddText(ImVec2(col1X + 4.0f, infoY), NullTheme::U32(NullTheme::TextMuted()), "HEAD 0x6CC   HIPS 0x6C4");
                infoY += 22.0f;
            }
            const std::string emsg = ExtAob::GetMsg();
            if (!emsg.empty())
                cdl->AddText(ImVec2(col1X + 4.0f, infoY), NullTheme::U32(accent), emsg.c_str());
            ImGui::SetCursorScreenPos(ImVec2(col1X, infoY + 24.0f));
        }
        // -----------------------------------------------------------------
        // AIM TAB (external, no Connect Lib / ADB): AOB process-memory aimbot
        // (Smarty_AIMBOT_VERSION worker flags) + one-shot pattern patches
        // (SmartyMemory). Every control drives a real native consumer.
        // -----------------------------------------------------------------
        else if (g_nullUI.tab == NullDashTab::Aim)
        {
            const NullOffsets::TargetInfo& ti = NullOffsets::ActiveInfo();
            NullWidgets::SectionHeader(cdl, boldF, "Aimbot AOB", "", ImVec2(col1X, originY + 4.0f), accent);
            float ay = originY + 34.0f;

            static bool s_aobOn = false;
            s_aobOn = MemoryHex::universaltime;
            ImGui::SetCursorScreenPos(ImVec2(col1X, ay));
            if (NullWidgets::ToggleRow("##lx_aim_aob", "Aimbot AOB", &s_aobOn, accent, colW))
            {
                if (s_aobOn)
                {
                    const std::string pat = ti.aimbotPattern ? ti.aimbotPattern : "ffv7a";
                    std::thread([pat]() { Smarty_AIMBOT_VERSION(pat); }).detach();
                }
                else
                {
                    MemoryHex::universaltime = false;
                    MemoryHex::pauseaimbot = false;
                }
            }
            ay = ImGui::GetCursorScreenPos().y;

            static bool s_pauseAim = false;
            s_pauseAim = MemoryHex::pauseaimbot;
            ImGui::SetCursorScreenPos(ImVec2(col1X, ay));
            if (NullWidgets::ToggleRow("##lx_aim_pause", "Pausar Aimbot", &s_pauseAim, accent, colW))
                MemoryHex::pauseaimbot = s_pauseAim;
            ay = ImGui::GetCursorScreenPos().y;

            static bool s_dragMode = false;
            s_dragMode = MemoryHex::dragmode;
            ImGui::SetCursorScreenPos(ImVec2(col1X, ay));
            if (NullWidgets::ToggleRow("##lx_aim_drag", "Drag Mode", &s_dragMode, accent, colW))
                MemoryHex::dragmode = s_dragMode;
            ay = ImGui::GetCursorScreenPos().y;

            static bool s_aimCol = false;
            s_aimCol = MemoryHex::aimcollider;
            ImGui::SetCursorScreenPos(ImVec2(col1X, ay));
            if (NullWidgets::ToggleRow("##lx_aim_col", "Aim Collider", &s_aimCol, accent, colW))
                MemoryHex::aimcollider = s_aimCol;
            ay = ImGui::GetCursorScreenPos().y;

            static bool s_igBot = false;
            s_igBot = MemoryHex::igbot;
            ImGui::SetCursorScreenPos(ImVec2(col1X, ay));
            if (NullWidgets::ToggleRow("##lx_aim_igb", "Ignorar Bots", &s_igBot, accent, colW))
                MemoryHex::igbot = s_igBot;
            ay = ImGui::GetCursorScreenPos().y;

            static const char* kScanModes[] = { "Rapido", "Suave" };
            int scanIdx = MemoryHex::smoothinject ? 1 : 0;
            ImGui::SetCursorScreenPos(ImVec2(col1X, ay));
            if (NullWidgets::SelectorRow("##lx_aim_scan", "Escaneo", kScanModes, 2, &scanIdx, accent, colW, true))
            {
                MemoryHex::fastinject = (scanIdx == 0);
                MemoryHex::smoothinject = (scanIdx == 1);
            }
            ay = ImGui::GetCursorScreenPos().y;

            int smoothVal = MemoryHex::dragSmoothness;
            ImGui::SetCursorScreenPos(ImVec2(col1X, ay));
            if (NullWidgets::SliderCardI("##lx_aim_ds", "Drag Smoothness", &smoothVal, 1, 20, accent, colW, "%d"))
                Smarty_SetDragSmoothness(smoothVal);
            ay = ImGui::GetCursorScreenPos().y;

            int delayVal = MemoryHex::dragWriteDelay;
            ImGui::SetCursorScreenPos(ImVec2(col1X, ay));
            if (NullWidgets::SliderCardI("##lx_aim_dd", "Drag Write Delay", &delayVal, 10, 500, accent, colW, "%d ms"))
                Smarty_SetDragWriteDelay(delayVal);

            // Column 2: one-shot SmartyMemory pattern patches (emulator process, no bridge).
            NullWidgets::SectionHeader(cdl, boldF, "Memoria Directa", "", ImVec2(col2X, originY + 4.0f), accent);
            ImGui::SetCursorScreenPos(ImVec2(col2X, originY + 34.0f));
            struct PatchBtn { const char* id; const char* label; void (*fn)(); };
            static const PatchBtn kPatches[] = {
                { "##lx_p_norec",  "No Recoil",            []() { Memory.NoRecoil(); } },
                { "##lx_p_frel",   "Fast Reload",          []() { Memory.FastReload(); } },
                { "##lx_p_scope",  "Sniper Scope",         []() { Memory.SniperScope(); } },
                { "##lx_p_switch", "Sniper Switch",        []() { Memory.SniperSwitch(); } },
                { "##lx_p_saim",   "Sniper Aim",           []() { Memory.SniperAim(); } },
                { "##lx_p_strk",   "Sniper Scope Tracking", []() { Memory.SniperScopeTracking(); } },
                { "##lx_p_sdelay", "Sniper Delay Fix",     []() { Memory.SniperDelayFix(); } },
                { "##lx_p_hjump",  "High Jump",            []() { Memory.HighJump(); } },
                { "##lx_p_wall",   "WallHack Bypass",      []() { Memory.WallHackBypass(); } },
                { "##lx_p_frev",   "Fast Revive",          []() { Memory.FastRevive(); } },
                { "##lx_p_fmed",   "Fast Medkit",          []() { Memory.FastMedkit(); } },
            };
            static bool s_patchOn[sizeof(kPatches) / sizeof(kPatches[0])] = {};
            for (size_t pi = 0; pi < sizeof(kPatches) / sizeof(kPatches[0]); ++pi)
            {
                const PatchBtn& pb = kPatches[pi];
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                if (NullWidgets::CheckRow(pb.id, pb.label, &s_patchOn[pi], accent, colW, false, nullptr) && s_patchOn[pi])
                {
                    // One-shot memory patch: runs on the rising edge (re-toggle to re-apply).
                    void (*fn)() = pb.fn;
                    std::thread([fn]() { fn(); }).detach();
                }
            }
        }
        // -----------------------------------------------------------------
        // NULL V1 TABS (FF v7a target, post-connect): verbatim NULL V1 controls.
        // Unwired rows render unclickable with a red dot; wired rows drive globals.
        // -----------------------------------------------------------------
        int v1TabIdx = -1;
        if (v1Target && connectedNow)
        {
            switch (g_nullUI.tab)
            {
            case NullDashTab::Punteria: v1TabIdx = 0; break;
            case NullDashTab::Exploits: v1TabIdx = 1; break;
            case NullDashTab::Esp:      v1TabIdx = 2; break;
            case NullDashTab::Brutal:   v1TabIdx = 3; break;
            case NullDashTab::Red:      v1TabIdx = 4; break;
            case NullDashTab::Teclas:   v1TabIdx = 5; break;
            case NullDashTab::Cuenta:   v1TabIdx = 6; break;
            case NullDashTab::Ajustes:  v1TabIdx = 7; break;
            case NullDashTab::Interfaz: v1TabIdx = 8; break;
            default: break;
            }
        }
        if (v1TabIdx >= 0)
        {
            float vy = originY + 2.0f;
            NullV1::DrawTab(v1TabIdx, originX, vy, availW, accent, &g_nullUI.language);
        }
        // -----------------------------------------------------------------
        // TAB 0: SETUP (Connect Lib / Stop ESP, Refresh, Kill, Telemetry)
        // -----------------------------------------------------------------
        else if (g_nullUI.tab == NullDashTab::Setup)
        {
            auto& jm       = g_Globals.JoinMatch;
            auto& analyzer = FWork::Analyzer;
            auto type      = FWork::GetMatchType(jm.GameMode);
            const char* modeName = FWork::MatchTypeName(type);
            bool inMatch    = jm.IsInMatch;
            bool observer   = FWork::HasFlag(FWork::FLAG_OBSERVER);
            bool customRoom = FWork::HasFlag(FWork::FLAG_CUSTOM_ROOM);
            std::string server      = analyzer.RegionName.empty() ? "Unknown" : analyzer.RegionName;
            std::string gameServer  = analyzer.GameServer.empty() ? "Unknown" : analyzer.GameServer;
            std::string proxyServer = analyzer.ProxyServer.empty() ? "Unknown" : analyzer.ProxyServer;
            bool validMatch = jm.CurrentMatchGame != 0 && jm.MatchStartTimestamp != 0;
            static uint64_t lastUID = 0;
            if (jm.UserId != 0) lastUID = jm.UserId;
            std::string uid = lastUID ? std::to_string(lastUID) : "Connecting";

            const char* statusText = "Unknown";
            ImU32 statusCol = NullTheme::U32(NullTheme::TextBright());
            const char* phaseText = "Idle";
            int elapsed = 0;
            if (observer)
            {
                statusText = "Observer";
                statusCol  = NullTheme::U32(NullTheme::TextMuted());
                phaseText  = "Spectating";
            }
            else if (!inMatch && !validMatch)
            {
                statusText = "Lobby";
                statusCol  = NullTheme::U32(NullTheme::AuroraGreen());
                phaseText  = "Lobby";
            }
            else if (!inMatch && validMatch)
            {
                statusText = "Match Found";
                statusCol  = NullTheme::U32(NullTheme::AuroraTeal());
                phaseText  = "Queue";
            }
            else if (inMatch)
            {
                statusText = "In Match";
                statusCol  = NullTheme::U32(NullTheme::AuroraLime());
                if (jm.MatchStartTimestamp != 0)
                    elapsed = static_cast<int>(std::time(nullptr) - jm.MatchStartTimestamp);
                if (elapsed < 5)        phaseText = "Loading";
                else if (elapsed < 20)  phaseText = "Spawn";
                else if (elapsed < 600) phaseText = "Playing";
                else                    phaseText = "Late Game";
            }
            char timeBuffer[16] = "00:00";
            if (inMatch && jm.MatchStartTimestamp != 0)
                std::snprintf(timeBuffer, sizeof(timeBuffer), "%02d:%02d", elapsed / 60, elapsed % 60);

            // Column 1: Engine Controls
            NullWidgets::SectionHeader(cdl, boldF, "Engine Control", g_modeSelected ? "Connected" : "Idle", ImVec2(col1X, originY + 4.0f), accent);
            ImGui::SetCursorScreenPos(ImVec2(col1X, originY + 34.0f));

            if (!g_modeSelected)
            {
                if (NullWidgets::ActionButton("##lx_connect", connect_btn.c_str(), accent, ImVec2(colW, 44.0f), true))
                    StartConnectLib();
            }
            else
            {
                if (NullWidgets::ActionButton("##lx_stop_esp", "Stop ESP & Disconnect", accent, ImVec2(colW, 44.0f), true))
                {
                    g_espShutDown = true;
                    MemoryUtils::BindBridge(nullptr);
                    Mem.Cache.clear();
                    Offsets::Il2Cpp = 0;
                    Overlay::Stop();
                    g_modeSelected = false;
                    connect_btn = OBF("Connect Lib");
                    g_nullUI.ShowToast("ESP stopped & bridge disconnected");
                }
            }

            ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y + 4.0f));
            if (NullWidgets::ActionButton("##lx_refresh_esp", "Refresh ESP", accent, ImVec2(colW, 40.0f), false))
            {
                if (!g_Globals.EspConfig.Entities.empty())
                    g_Globals.EspConfig.Entities.clear();
                if (g_Globals.EspConfig.Matrix)
                {
                    g_Globals.EspConfig.Matrix = false;
                    g_Globals.EspConfig.ViewMatrix = Matrix4x4();
                }
                Mem.ClearCache();
                Mem.ClearEngineCaches();
                g_Globals.EspConfig.MainCamera = Vector3(0, 0, 0);
                g_nullUI.ShowToast("ESP entity & view matrix cache refreshed");
            }

            ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y + 4.0f));
            if (NullWidgets::ActionButton("##lx_kill_emu", "Kill Emulator", accent, ImVec2(colW, 40.0f), false))
            {
                std::thread([]()
                {
                    std::vector<std::wstring> targets = {
                        L"HD-ADB.exe", L"HD-Player.exe", L"BstkSVC.exe",
                        L"MEmu.exe", L"MEmuHeadless.exe", L"MEmuSVC.exe"
                    };
                    for (const auto& proc : targets)
                        KillProcessByName(proc);
                }).detach();
                g_nullUI.ShowToast("Terminating emulator processes...");
            }

            // VM Address Card
            float vmCardY = ImGui::GetCursorScreenPos().y + 14.0f;
            ImVec2 vmMin(col1X, vmCardY), vmMax(col1X + colW, vmCardY + 122.0f);
            cdl->AddRectFilled(vmMin, vmMax, NullTheme::U32(NullTheme::BgCard()), NullTheme::kPanelRounding);
            cdl->AddRect(vmMin, vmMax, NullTheme::WithAlpha(accent, g_modeSelected ? 0.72f : 0.30f), NullTheme::kPanelRounding, 0, 1.0f);
            cdl->AddText(boldF, 13.0f, ImVec2(vmMin.x + 14.0f, vmMin.y + 12.0f), NullTheme::U32(accent), "KERNEL BRIDGE");
            cdl->AddLine(ImVec2(vmMin.x + 14.0f, vmMin.y + 34.0f), ImVec2(vmMax.x - 14.0f, vmMin.y + 34.0f), NullTheme::WithAlpha(accent, 0.25f), 1.0f);
            NullWidgets::TelemetryLine(cdl, regF, "pVM", g_pvm_str.c_str(), NullTheme::U32(NullTheme::TextBright()), ImVec2(vmMin.x + 14.0f, vmMin.y + 44.0f), colW - 28.0f);
            NullWidgets::TelemetryLine(cdl, regF, "pVCpu", g_pvcpu_str.c_str(), NullTheme::U32(NullTheme::TextBright()), ImVec2(vmMin.x + 14.0f, vmMin.y + 68.0f), colW - 28.0f);
            NullWidgets::TelemetryLine(cdl, regF, "CPU Count", g_cpu_count_str.c_str(), NullTheme::U32(NullTheme::TextBright()), ImVec2(vmMin.x + 14.0f, vmMin.y + 92.0f), colW - 28.0f);

            // Column 2: Live Match Telemetry Card
            NullWidgets::SectionHeader(cdl, boldF, "Live Match Telemetry", customRoom ? "CUSTOM" : (observer ? "OBSERVER" : ""), ImVec2(col2X, originY + 4.0f), accent);
            ImVec2 tMin(col2X, originY + 34.0f), tMax(col2X + colW, originY + 324.0f);
            cdl->AddRectFilled(tMin, tMax, NullTheme::U32(NullTheme::BgCard()), NullTheme::kPanelRounding);
            cdl->AddRect(tMin, tMax, NullTheme::WithAlpha(accent, 0.55f), NullTheme::kPanelRounding, 0, 1.0f);

            float ty = tMin.y + 18.0f;
            const float step = 28.0f;
            const float innerW = colW - 28.0f;
            NullWidgets::TelemetryLine(cdl, regF, "Status", statusText, statusCol, ImVec2(tMin.x + 14.0f, ty), innerW); ty += step;
            NullWidgets::TelemetryLine(cdl, regF, "Mode", modeName, NullTheme::U32(NullTheme::TextBright()), ImVec2(tMin.x + 14.0f, ty), innerW); ty += step;
            NullWidgets::TelemetryLine(cdl, regF, "Phase", phaseText, NullTheme::U32(NullTheme::AuroraTeal()), ImVec2(tMin.x + 14.0f, ty), innerW); ty += step;
            NullWidgets::TelemetryLine(cdl, regF, "Match Time", timeBuffer, NullTheme::U32(NullTheme::TextBright()), ImVec2(tMin.x + 14.0f, ty), innerW); ty += step;
            cdl->AddLine(ImVec2(tMin.x + 14.0f, ty + 2.0f), ImVec2(tMax.x - 14.0f, ty + 2.0f), NullTheme::WithAlpha(accent, 0.22f), 1.0f); ty += 12.0f;
            NullWidgets::TelemetryLine(cdl, regF, "UID", uid.c_str(), NullTheme::U32(NullTheme::AuroraLime()), ImVec2(tMin.x + 14.0f, ty), innerW); ty += step;
            NullWidgets::TelemetryLine(cdl, regF, "Region", server.c_str(), NullTheme::U32(NullTheme::AuroraTeal()), ImVec2(tMin.x + 14.0f, ty), innerW); ty += step;
            NullWidgets::TelemetryLine(cdl, regF, "Game Server", gameServer.c_str(), NullTheme::U32(NullTheme::AuroraLime()), ImVec2(tMin.x + 14.0f, ty), innerW); ty += step;
            NullWidgets::TelemetryLine(cdl, regF, "Proxy Server", proxyServer.c_str(), NullTheme::U32(NullTheme::TextMuted()), ImVec2(tMin.x + 14.0f, ty), innerW); ty += step;
            std::string netInfo = std::string(analyzer.IsPCClient ? "PC" : "Mobile") + " / " + (analyzer.IsMUDP ? "MUDP" : "TCP");
            NullWidgets::TelemetryLine(cdl, regF, "Platform / Net", netInfo.c_str(), NullTheme::U32(NullTheme::TextBright()), ImVec2(tMin.x + 14.0f, ty), innerW);
        }
        // -----------------------------------------------------------------
        // TAB 1: COMBAT (100% of original Aimbot tab)
        // -----------------------------------------------------------------
        else if (g_nullUI.tab == NullDashTab::Combat)
        {
            NullWidgets::SectionHeader(cdl, boldF, "Aimbot Core", "", ImVec2(col1X, originY + 4.0f), accent);
            ImGui::SetCursorScreenPos(ImVec2(col1X, originY + 32.0f));

            NullWidgets::SelectorRow("##lx_inj_spd", "Inject Speed", scanner3, IM_ARRAYSIZE(scanner3), &priority3, accent, colW, true);
            if (priority3 == 0) { MemoryHex::fastinject = false; MemoryHex::smoothinject = true; }
            else if (priority3 == 1) { MemoryHex::fastinject = true; MemoryHex::smoothinject = false; }

            ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
            NullWidgets::SelectorRow("##lx_apply_mode", "Match Detection", applyModes, IM_ARRAYSIZE(applyModes), &applyMode, accent, colW, applyMode == 1);

            if (applyMode == 1)
            {
                ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SliderCardI("##lx_dbr", "BR Delay", &delayBR, 0, 30, accent, colW, "%d sec");
                ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SliderCardI("##lx_dcs", "CS & CS Rank Delay", &delayCS, 0, 25, accent, colW, "%d sec");
                ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SliderCardI("##lx_dlw", "LW Delay", &delayLW, 0, 20, accent, colW, "%d sec");
                ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SliderCardI("##lx_dtr", "Training Delay", &delayTraining, 0, 15, accent, colW, "%d sec");

                ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
                if (NullWidgets::ToggleRow("##lx_auto_aim", "Auto Aimbot", &adv_aimbot_auto, accent, colW))
                {
                    if (adv_aimbot_auto && !aim_thread_running)
                    {
                        aim_thread_running = true;
                        int boneIdx = selectedBoneIndex;
                        const char* boneName = aimbot_variables[boneIdx];
                        std::thread([boneIdx, boneName]()
                        {
                            while (adv_aimbot_auto)
                            {
                                auto& jm = g_Globals.JoinMatch;
                                bool inMatch = jm.IsInMatch;
                                bool validMatch = jm.CurrentMatchGame != 0 && jm.MatchStartTimestamp != 0;
                                if (!inMatch || !validMatch)
                                {
                                    last_applied_match = 0;
                                    aim_applied_match = false;
                                    std::this_thread::sleep_for(std::chrono::milliseconds(500));
                                    continue;
                                }
                                uint32_t currentMatch = jm.CurrentMatchGame;
                                auto type = FWork::GetMatchType(jm.GameMode);
                                if (currentMatch != last_applied_match)
                                {
                                    int delay = aimbotMatchDelay;
                                    switch (type)
                                    {
                                    case FWork::MATCH_BR:       delay = delayBR; break;
                                    case FWork::MATCH_CS:       delay = delayCS; break;
                                    case FWork::MATCH_CS_RANK:  delay = delayCS; break;
                                    case FWork::MATCH_LW:       delay = delayLW; break;
                                    case FWork::MATCH_TRAINING: delay = delayTraining; break;
                                    default:                    delay = aimbotMatchDelay; break;
                                    }
                                    while (adv_aimbot_auto && jm.IsInMatch)
                                    {
                                        if (jm.CurrentMatchGame != currentMatch || jm.MatchStartTimestamp == 0) break;
                                        int elapsed = static_cast<int>(std::time(nullptr) - jm.MatchStartTimestamp);
                                        if (elapsed >= delay) break;
                                        std::this_thread::sleep_for(std::chrono::milliseconds(150));
                                    }
                                    if (adv_aimbot_auto && jm.IsInMatch && jm.CurrentMatchGame == currentMatch && jm.MatchStartTimestamp != 0)
                                    {
                                        // Task 3: aimbot pattern follows the selected target
                                        // (ffv7a / ffv8a / ffmv7a) instead of being hard-coded.
                                        Smarty_AIMBOT_VERSION(NullOffsets::ActiveInfo().aimbotPattern);
                                        last_applied_match = currentMatch;
                                        aim_applied_match = true;
                                    }
                                }
                                std::this_thread::sleep_for(std::chrono::milliseconds(200));
                            }
                            aim_thread_running = false;
                        }).detach();
                    }
                    else if (!adv_aimbot_auto && aim_thread_running)
                    {
                        aim_thread_running = false;
                        MemoryHex::universaltime = 0;
                    }
                }

                ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
                NullWidgets::ToggleRow("##lx_auto_fem", "Auto Female Detection", &adv_auto_female_detection, accent, colW);
                ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SliderCardI("##lx_fem_dist", "Female Detect Distance", &g_Globals.Visuals.FemaleDetectionDistance, 0, 130, accent, colW, "%d m");
                ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
                NullWidgets::ToggleRow("##lx_scopexit_m", "Scope Xit Mode", &adv_scopexit, accent, colW);
            }

            ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
            if (NullWidgets::ToggleRow("##lx_aimx", "AIM X", &g_Globals.AimBot.AimXEnabled, accent, colW, nullptr, nullptr, false, &g_nullUI, &g_Globals.AimBot.AimXKey, true))
            {
                if (g_Globals.AimBot.AimXEnabled)
                {
                    adv_scopexit = false;
                    adv_auto_female_detection = false;
                }
            }
            ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
            NullWidgets::ToggleRow("##lx_rage", "Aimbot Rage", &g_Globals.AimBot.RageEnabled, accent, colW);
            if (g_Globals.AimBot.RageEnabled)
            {
                ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SliderCardI("##lx_rage_d", "Rage Distance", &g_Globals.AimBot.RageDistance, 10, 500, accent, colW, "%d m");
            }
            ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
            NullWidgets::ToggleRow("##lx_aimvis", "Aimbot Visible", &g_Globals.Exploits.AimVisEnabled, accent, colW);
            if (g_Globals.Exploits.AimVisEnabled)
            {
                ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SliderCardF("##lx_aimvis_fov", "Aimbot Visible FOV", &g_Globals.Exploits.AimVisFov, 1.0f, 100.0f, accent, colW, "%.0f");
            }
            ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
            NullWidgets::KeybindRow("##lx_ai_key", "Aimbot AI Key", &g_Globals.AimBot.LegitKey, accent, colW, g_nullUI);

            float col1EndY = ImGui::GetCursorScreenPos().y;

            // Column 2: External & Hex Aimbot
            NullWidgets::SectionHeader(cdl, boldF, "External & Hex", "", ImVec2(col2X, originY + 4.0f), accent);
            ImGui::SetCursorScreenPos(ImVec2(col2X, originY + 32.0f));

            NullWidgets::ToggleRow("##lx_ext", "Aimbot External", &g_Globals.AimBot.ExternalEnabled, accent, colW, nullptr, nullptr, false, &g_nullUI, &g_Globals.AimBot.ExternalKey, true);
            if (g_Globals.AimBot.ExternalEnabled)
            {
                const char* ExternalBones[] = {
                    OBF("Head"), OBF("Neck"), OBF("Chest"), OBF("LeftNeck"),
                    OBF("RightNeck"), OBF("LeftShoulder"), OBF("RightShoulder"),
                    OBF("LeftChest"), OBF("RightChest")
                };
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SelectorRow("##lx_ext_bone", "External Bone", ExternalBones, IM_ARRAYSIZE(ExternalBones), &g_Globals.AimBot.ExternalBone, accent, colW, true);
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                NullWidgets::ToggleRow("##lx_ext_drag", "Drag Mode", &g_Globals.AimBot.DragAimEnabled, accent, colW);
                if (g_Globals.AimBot.DragAimEnabled)
                {
                    ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                    NullWidgets::SliderCardF("##lx_drag_s", "Drag Sensitivity", &g_Globals.AimBot.DragSensitivity, 0.1f, 2.0f, accent, colW, "%.2f");
                    ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                    NullWidgets::SliderCardF("##lx_drag_t", "Drag Threshold", &g_Globals.AimBot.DragThreshold, 0.1f, 20.0f, accent, colW, "%.2f");
                }
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                NullWidgets::ToggleRow("##lx_ext_scope", "Write In Scope", &g_Globals.AimBot.ScopeWrite, accent, colW);
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                NullWidgets::ToggleRow("##lx_ext_snip", "Write In Sniper", &g_Globals.AimBot.SniperWrite, accent, colW);
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                NullWidgets::ToggleRow("##lx_ext_fov_c", "Show FOV Circle", &g_Globals.Misc.ShowAimbotFov2, accent, colW);
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SliderCardF("##lx_ext_fov", "External FOV", &g_Globals.AimBot.ExternalFov, 10.0f, 1000.0f, accent, colW, "%.0f");
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SliderCardI("##lx_ext_dst", "External Distance", &g_Globals.AimBot.ExternalDistance, 0, 150, accent, colW, "%d m");
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                NullWidgets::ToggleRow("##lx_ext_ik", "Ignore Knocked", &g_Globals.AimBot.ExternalIgnoreKnocked, accent, colW);
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                NullWidgets::ToggleRow("##lx_ext_ib", "Ignore Bots", &g_Globals.AimBot.IgnoreTrainingBots, accent, colW);
            }

            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            NullWidgets::ToggleRow("##lx_hex", "Aimbot Hex", &g_ColliderAimbot.Enabled, accent, colW);
            if (g_ColliderAimbot.Enabled)
            {
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                NullWidgets::ToggleRow("##lx_hex_ik", "Ignore Knocked", &g_ColliderAimbot.IgnoreKnocked, accent, colW);
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                NullWidgets::ToggleRow("##lx_hex_al", "Aim Lock", &g_Globals.AimBot.AimLock, accent, colW);
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                NullWidgets::ToggleRow("##lx_hex_nr", "No Recoil", &g_Globals.AimBot.NoRecoil, accent, colW);
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SliderCardF("##lx_hex_fov", "Hex FOV", &g_ColliderAimbot.FOV, 10.0f, 500.0f, accent, colW, "%.0f");
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SliderCardF("##lx_hex_dst", "Max Distance", &g_ColliderAimbot.MaxDistance, 10.0f, 500.0f, accent, colW, "%.0f m");
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SliderCardF("##lx_hex_sm", "Smooth", &g_ColliderAimbot.Smooth, 1.0f, 20.0f, accent, colW, "%.1f");
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SliderCardF("##lx_hex_dl", "Delay", &g_ColliderAimbot.Delay, 0.0f, 200.0f, accent, colW, "%.0f ms");
            }

            float endY = (std::max)(col1EndY, ImGui::GetCursorScreenPos().y);
            ImGui::SetCursorScreenPos(ImVec2(col1X, endY + 12.0f));
            ImGui::Dummy(ImVec2(1.0f, 1.0f));
        }
        // -----------------------------------------------------------------
        // TAB 2: VISION (100% of original ESP + Chams tabs)
        // -----------------------------------------------------------------
        else if (g_nullUI.tab == NullDashTab::Vision)
        {
            NullWidgets::SectionHeader(cdl, boldF, "ESP Visuals", "", ImVec2(col1X, originY + 4.0f), accent);
            ImGui::SetCursorScreenPos(ImVec2(col1X, originY + 32.0f));

            NullWidgets::ToggleRow("##lx_esp_en", "Enable ESP Mode", &g_Globals.Visuals.Enable, accent, colW);
            ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
            NullWidgets::ToggleRow("##lx_esp_str", "Enable Streamer ESP", &g_Globals.General.Capture, accent, colW);
            ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
            if (NullWidgets::ToggleRow("##lx_ui_str", "UI Streamer Mode", &streammode, accent, colW))
                ApplyUIStreamerMode(streammode, false);
            ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
            NullWidgets::ToggleRow("##lx_esp_wk", "ESP Wukong", &g_Globals.Visuals.Wukong, accent, colW);
            ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
            NullWidgets::ToggleRow("##lx_esp_cnt", "Count Enemy", &g_Globals.Visuals.ShowNearEnemyCount, accent, colW);
            ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
            NullWidgets::SliderCardI("##lx_esp_dst", "Distance ESP", &g_Globals.Visuals.DistanceEsp, 0, 500, accent, colW, "%d m");
            ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
            NullWidgets::ToggleRow("##lx_esp_ln", "ESP Line", &g_Globals.Visuals.Lines, accent, colW, nullptr, g_Globals.Visuals.LinesColor);
            if (g_Globals.Visuals.Lines)
            {
                ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
                NullWidgets::ToggleRow("##lx_esp_rb", "Rainbow Lines", &g_Globals.Visuals.RainbowLines, accent, colW);
                ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
                NullWidgets::ToggleRow("##lx_esp_gl", "Glow Lines", &g_Globals.Visuals.GlowLines, accent, colW);
            }
            ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
            NullWidgets::ToggleRow("##lx_esp_bx", "ESP Box", &g_Globals.Visuals.Box, accent, colW, nullptr, g_Globals.Visuals.BoxColor);
            if (g_Globals.Visuals.Box)
            {
                static const char* boxTypes[] = { "None", "Full Box", "Corner Box" };
                ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SelectorRow("##lx_bx_type", "Box Type", boxTypes, IM_ARRAYSIZE(boxTypes), &g_Globals.Visuals.players_box, accent, colW, true);
                ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
                NullWidgets::ToggleRow("##lx_bx_fill", "ESP Fill Box", &g_Globals.Visuals.FillColorBox, accent, colW);
            }
            float col1EndY = ImGui::GetCursorScreenPos().y;

            // Column 2: Extra ESP + Chams
            NullWidgets::SectionHeader(cdl, boldF, "Player Info & Chams", "", ImVec2(col2X, originY + 4.0f), accent);
            ImGui::SetCursorScreenPos(ImVec2(col2X, originY + 32.0f));

            NullWidgets::ToggleRow("##lx_esp_moco", "ESP Moco", &g_Globals.Visuals.moco, accent, colW);
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            NullWidgets::ToggleRow("##lx_esp_name", "ESP Name", &g_Globals.Visuals.Name, accent, colW);
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            NullWidgets::ToggleRow("##lx_esp_pdst", "ESP Distance", &g_Globals.Visuals.Distance, accent, colW);
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            NullWidgets::ToggleRow("##lx_esp_lvl", "ESP Level", &g_Globals.Visuals.Level, accent, colW);
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            NullWidgets::ToggleRow("##lx_esp_hp", "ESP Health Bar", &g_Globals.Visuals.HealthBar, accent, colW);
            if (g_Globals.Visuals.HealthBar)
            {
                static const char* healthBarTypes[] = { "None", "Left", "Right", "Bottom", "Text" };
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SelectorRow("##lx_hp_t", "Health Bar Type", healthBarTypes, IM_ARRAYSIZE(healthBarTypes), &g_Globals.Visuals.players_healthbar, accent, colW, true);
            }
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            NullWidgets::ToggleRow("##lx_esp_sk", "ESP Skeleton", &g_Globals.Visuals.Skeleton, accent, colW);
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            NullWidgets::ToggleRow("##lx_esp_rgb", "ESP RGB", &g_Globals.Visuals.RGB, accent, colW);
            static bool weaponName = false;
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            if (NullWidgets::ToggleRow("##lx_esp_wpn", "ESP Weapon Name", &weaponName, accent, colW))
            {
                g_Globals.Visuals.esparmas  = weaponName;
                g_Globals.Visuals.ESPWeapon = weaponName;
            }
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            NullWidgets::ToggleRow("##lx_esp_ico", "Show Gun Icons", &g_Globals.Visuals.showIcons, accent, colW, nullptr, g_Globals.Visuals.GunColor);

            float chamsHdrY = ImGui::GetCursorScreenPos().y + 10.0f;
            NullWidgets::SectionHeader(cdl, boldF, "Chams", "", ImVec2(col2X, chamsHdrY), accent);
            ImGui::SetCursorScreenPos(ImVec2(col2X, chamsHdrY + 28.0f));

            if (NullWidgets::ToggleRow("##lx_ch_conn", "Connect Chams", &connectchams, accent, colW))
            {
                std::thread([]() { ChamsController(connectchams); }).detach();
            }
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            if (NullWidgets::ToggleRow("##lx_ch_3d", "Chams 3D", &Chamsespbox, accent, colW))
            {
                bool on = Chamsespbox;
                std::thread([on]()
                {
                    (void)on;
                    client.SendCommand("chams3d");
                }).detach();
            }
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            if (NullWidgets::ToggleRow("##lx_ch_wk", "Wukong Chams", &var::TWODCHAMS, accent, colW))
            {
                std::thread([]() { client.SendCommand("wokungex"); }).detach();
            }
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            if (NullWidgets::ToggleRow("##lx_ch_menu", "Chams Menu", &ChamsMenuDl, accent, colW))
            {
                if (ChamsMenuDl)
                {
                    std::thread([]()
                    {
                        Sleep(2000);
                        ChamsMenu();
                    }).detach();
                }
            }

            float endY = (std::max)(col1EndY, ImGui::GetCursorScreenPos().y);
            ImGui::SetCursorScreenPos(ImVec2(col1X, endY + 12.0f));
            ImGui::Dummy(ImVec2(1.0f, 1.0f));
        }
        // -----------------------------------------------------------------
        // TAB 3: BRUTAL (100% of original External + Sniper/Misc tabs)
        // -----------------------------------------------------------------
        else if (g_nullUI.tab == NullDashTab::Brutal)
        {
            NullWidgets::SectionHeader(cdl, boldF, "External Exploits", "", ImVec2(col1X, originY + 4.0f), accent);
            ImGui::SetCursorScreenPos(ImVec2(col1X, originY + 32.0f));

            NullWidgets::ToggleRow("##lx_al_wpn", "AimLock Weapon", &g_Globals.AimBot.AimLock2, accent, colW);
            ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
            NullWidgets::ToggleRow("##lx_scopex", "Scope Xit", &g_Globals.Misc.ScopeXit, accent, colW);
            ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
            NullWidgets::ToggleRow("##lx_red_dmg", "Unlock Red Damage", &g_Globals.Exploits.RedDamage, accent, colW);
            ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
            if (NullWidgets::ToggleRow("##lx_tp_mark", "Mark Teleport", &g_Globals.Exploits.TpMark, accent, colW))
            {
                if (g_Globals.Exploits.TpMark) Exploit::TpMark::Start();
                else Exploit::TpMark::Stop();
            }
            ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
            if (NullWidgets::ToggleRow("##lx_ng_fly", "No Gravity Fly", &g_Globals.Exploits.NoGravityFly, accent, colW, nullptr, nullptr, false, &g_nullUI, &g_Globals.Exploits.NoGravityFlyBind, true))
            {
                if (g_Globals.Exploits.NoGravityFly) Exploit::NoGravityFly::Start();
                else Exploit::NoGravityFly::Stop();
            }
            if (g_Globals.Exploits.NoGravityFly)
            {
                ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SliderCardF("##lx_fly_s", "Fly Speed", &g_Globals.Exploits.NoGravityFlySpeed, 1.0f, 30.0f, accent, colW, "%.1f");
                ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SliderCardF("##lx_fly_ud", "Fly Up/Down Speed", &g_Globals.Exploits.NoGravityFlyUpSpeed, 1.0f, 30.0f, accent, colW, "%.1f");
                ImGui::SetCursorScreenPos(ImVec2(col1X, ImGui::GetCursorScreenPos().y));
                NullWidgets::SliderCardF("##lx_fly_mh", "Fly Max Height", &g_Globals.Exploits.NoGravityFlyMaxHeight, 10.0f, 3000.0f, accent, colW, "%.0f m");
            }
            float col1EndY = ImGui::GetCursorScreenPos().y;

            // Column 2: Sniper & Misc
            NullWidgets::SectionHeader(cdl, boldF, "Sniper & Misc", "", ImVec2(col2X, originY + 4.0f), accent);
            ImGui::SetCursorScreenPos(ImVec2(col2X, originY + 32.0f));

            if (NullWidgets::SelectorRow("##lx_adv_spd", "Advance AI Speed", scanner2, IM_ARRAYSIZE(scanner2), &priority2, accent, colW, true))
            {
                if (priority2 == 0) { MemoryHex::fastinject = false; MemoryHex::smoothinject = true; fastinject2 = false; }
                else if (priority2 == 1) { MemoryHex::fastinject = true; MemoryHex::smoothinject = false; fastinject2 = true; }
            }
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            if (NullWidgets::ToggleRow("##lx_sn_glb", "Sniper Scope Global", &checkbox[43], accent, colW))
            {
                if (checkbox[43])
                    std::thread([]() { SniperScope(); }).detach();
            }
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            if (NullWidgets::ToggleRow("##lx_sn_mac", "Sniper Macro", &checkbox[433], accent, colW, nullptr, nullptr, false, &g_nullUI, &ScopeKey3, true))
            {
                if (checkbox[433])
                {
                    std::thread([]()
                    {
                        runningSniper1 = true;
                        running.store(true);
                        std::thread HotKey(HotKeyboard);
                        HotKey.detach();
                    }).detach();
                }
                else
                {
                    runningSniper1 = false;
                    running.store(false);
                }
            }
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            NullWidgets::SliderCardI("##lx_sn_dly", "Keyboard Delay", &sniperDelayKeyboard, 0, 100, accent, colW, "%d ms");
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            if (NullWidgets::ToggleRow("##lx_sn_sw", "Sniper Switch", &checkbox[10], accent, colW))
            {
                if (checkbox[10])
                    std::thread([]() { Memory.SniperSwitch(); }).detach();
            }

            float endY = (std::max)(col1EndY, ImGui::GetCursorScreenPos().y);
            ImGui::SetCursorScreenPos(ImVec2(col1X, endY + 12.0f));
            ImGui::Dummy(ImVec2(1.0f, 1.0f));
        }
        // -----------------------------------------------------------------
        // BRUTAL AIM (safe option): manual APK bridge block with its own target
        // dropdown + Inject/Disconnect, followed by the APK features
        // (AIMKILL / MISC / LOOK). Works without Connect Lib.
        // -----------------------------------------------------------------
        else if (g_nullUI.tab == NullDashTab::BrutalAim)
        {
            const float subGap = 8.0f;
            const float subW   = (availW - subGap * 2.0f) / 3.0f;

            DrawApkManualBlock(originX, originY + 2.0f, availW);
            const float subY = ImGui::GetCursorScreenPos().y + 4.0f;
            ImGui::SetCursorScreenPos(ImVec2(originX, subY));
            if (NullWidgets::SubTabButton("##lx_apk_0", "AIMKILL", g_nullUI.apkSubTab == 0, accent, ImVec2(subW, 32.0f)))
                g_nullUI.apkSubTab = 0;
            ImGui::SetCursorScreenPos(ImVec2(originX + subW + subGap, subY));
            if (NullWidgets::SubTabButton("##lx_apk_1", "MISC", g_nullUI.apkSubTab == 1, accent, ImVec2(subW, 32.0f)))
                g_nullUI.apkSubTab = 1;
            ImGui::SetCursorScreenPos(ImVec2(originX + (subW + subGap) * 2.0f, subY));
            if (NullWidgets::SubTabButton("##lx_apk_2", "LOOK", g_nullUI.apkSubTab == 2, accent, ImVec2(subW, 32.0f)))
                g_nullUI.apkSubTab = 2;

            const float startY = subY + 44.0f;

            auto DrawApkToggleNew = [&](const char* id, const char* label, bool* v, int featId, float x, float w)
            {
                ImGui::SetCursorScreenPos(ImVec2(x, ImGui::GetCursorScreenPos().y));
                if (NullWidgets::ToggleRow(id, label, v, accent, w))
                {
                    if (featId == apk::kAutoTeleportId && *v)
                        apk::SendFeature(apk::kAutoTeleportTypeId, apk::autoTeleportType ? 1 : 0);
                    apk::SendFeature(featId, *v ? 1 : 0);
                }
            };

            if (g_nullUI.apkSubTab == 0)
            {
                // Bridge bar
                bool apkConn = ApkBridge_IsConnected();
                ImU32 apkCol = apkConn ? NullTheme::U32(accent) : NullTheme::U32(NullTheme::TextMuted());
                cdl->AddText(boldF, 13.0f, ImVec2(col1X, startY), apkCol,
                             (std::string("APK Lib: ") + ApkBridge_StatusText()).c_str());

                ImGui::PushStyleColor(ImGuiCol_FrameBg, NullTheme::BgInput());
                ImGui::PushStyleColor(ImGuiCol_Text, NullTheme::TextBright());
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10.0f, 8.0f));
                ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, NullTheme::kSmallRounding);
                ImGui::SetCursorScreenPos(ImVec2(col1X, startY + 22.0f));
                ImGui::SetNextItemWidth(availW - 132.0f);
                ImGui::InputText("##lx_apk_host", apk::bridgeHost, static_cast<int>(sizeof(apk::bridgeHost)));
                ImGui::PopStyleVar(2);
                ImGui::PopStyleColor(2);

                ImGui::SetCursorScreenPos(ImVec2(col1X + availW - 122.0f, startY + 22.0f));
                if (NullWidgets::ActionButton("##lx_apk_rec", "Reconnect", accent, ImVec2(122.0f, 32.0f), true))
                {
                    ApkBridge_SetHost(apk::bridgeHost);
                    ApkBridge_Reconnect();
                    SyncAllApkFeatures();
                    g_nullUI.ShowToast("Reconnecting APK bridge...");
                }

                float rowY = startY + 64.0f;
                ImGui::SetCursorScreenPos(ImVec2(col1X, rowY));
                DrawApkToggleNew("##lx_a_en",   "Enable Functions",   &apk::enableFunctions,  102,   col1X, colW);
                DrawApkToggleNew("##lx_a_send", "Aimkill Send",       &apk::aimkillSend,      1070,  col1X, colW);
                DrawApkToggleNew("##lx_a_safe", "Aimkill Safe",       &apk::aimkillSafe,      1072,  col1X, colW);
                DrawApkToggleNew("##lx_a_ho",   "Aimkill HitObject",  &apk::aimkillHitObject, 1073,  col1X, colW);

                ImGui::SetCursorScreenPos(ImVec2(col1X, rowY + 4.0f * 40.0f));
                if (NullWidgets::SliderRowI("##lx_a_lvl", "AimKill Strength", &apk::aimKillLevel, 1, 3, accent, colW, "%d", " / 3", false, nullptr))
                    apk::ApplyAimKillLevel(apk::aimKillLevel);

                ImGui::SetCursorScreenPos(ImVec2(col2X, rowY));
                DrawApkToggleNew("##lx_a_sw",   "Auto Switch",        &apk::autoSwitch,       5680,  col2X, colW);
                DrawApkToggleNew("##lx_a_cov",  "Cover Hit",          &apk::coverHit,         1307,  col2X, colW);
                DrawApkToggleNew("##lx_a_360",  "Target 360*",        &apk::target360,        59926, col2X, colW);
            }
            else if (g_nullUI.apkSubTab == 1)
            {
                ImGui::SetCursorScreenPos(ImVec2(col1X, startY));
                DrawApkToggleNew("##lx_m_rise", "Rise Up",            &apk::riseUp,           111,   col1X, colW);
                DrawApkToggleNew("##lx_m_fly",  "Fly x80",            &apk::flyX80,           88480, col1X, colW);
                DrawApkToggleNew("##lx_m_tp",   "Tp Anywhere",        &apk::tpAnywhere,       7701,  col1X, colW);

                ImGui::SetCursorScreenPos(ImVec2(col2X, startY));
                DrawApkToggleNew("##lx_m_atp",  "Auto Teleport",      &apk::autoTeleport,     59910, col2X, colW);
                static const char* tpTargets[] = { "Map Mark", "Enemy" };
                ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
                if (NullWidgets::SelectorRow("##lx_m_tpt", "Auto TP Target", tpTargets, IM_ARRAYSIZE(tpTargets), &apk::autoTeleportType, accent, colW, true))
                    apk::SendFeature(apk::kAutoTeleportTypeId, apk::autoTeleportType ? 1 : 0);
                DrawApkToggleNew("##lx_m_spd",  "Speed Boost",        &apk::speedBoost,       59911, col2X, colW);
            }
            else
            {
                const int total = static_cast<int>(IM_ARRAYSIZE(apk::kLookPresetsUi));
                const int half  = (total + 1) / 2;
                for (int i = 0; i < total; ++i)
                {
                    bool rightCol = (i >= half);
                    int row = rightCol ? (i - half) : i;
                    float x = rightCol ? col2X : col1X;
                    float y = startY + row * 44.0f;
                    auto& preset = apk::kLookPresetsUi[i];
                    ImGui::SetCursorScreenPos(ImVec2(x, y));
                    char idBuf[32];
                    std::snprintf(idBuf, sizeof(idBuf), "##lx_look_%d", i);
                    if (NullWidgets::ToggleRow(idBuf, preset.name, &preset.on, accent, colW))
                    {
                        if (preset.on)
                        {
                            for (int j = 0; j < total; ++j)
                            {
                                if (j == i) continue;
                                auto& other = apk::kLookPresetsUi[j];
                                if (other.on)
                                {
                                    other.on = false;
                                    apk::SendFeature(other.id, 0);
                                }
                            }
                        }
                        apk::SendFeature(preset.id, preset.on ? 1 : 0);
                    }
                }
            }
        }
        // -----------------------------------------------------------------
        // TAB 5: GEAR (Profile Card + Settings + Exit Confirmation)
        // -----------------------------------------------------------------
        else if (g_nullUI.tab == NullDashTab::Gear)
        {
            NullWidgets::SectionHeader(cdl, boldF, "Profile", "", ImVec2(col1X, originY + 4.0f), accent);

            // Compact Profile card (avatar + username + accent swatch)
            ImVec2 cardMin(col1X, originY + 34.0f);
            ImVec2 cardMax(col1X + colW, originY + 154.0f);
            cdl->AddRectFilled(cardMin, cardMax, NullTheme::U32(NullTheme::BgCard()), NullTheme::kPanelRounding);
            cdl->AddRect(cardMin, cardMax, NullTheme::WithAlpha(accent, 0.85f), NullTheme::kPanelRounding, 0, 1.0f);

            ImVec2 avMin(cardMin.x + 18.0f, cardMin.y + 18.0f);
            ImVec2 avMax(avMin.x + 84.0f, avMin.y + 84.0f);
            cdl->AddRectFilled(avMin, avMax, IM_COL32(4, 4, 6, 255), NullTheme::kSmallRounding);
            if (g_nullTex.operatorAvatar.IsValid())
            {
                // Center-crop to square so portrait photos never stretch
                float tw = static_cast<float>(g_nullTex.operatorAvatar.width);
                float th = static_cast<float>(g_nullTex.operatorAvatar.height);
                ImVec2 uv0(0.0f, 0.0f), uv1(1.0f, 1.0f);
                if (tw > th && th > 0.0f)
                {
                    float crop = (1.0f - th / tw) * 0.5f;
                    uv0.x = crop;
                    uv1.x = 1.0f - crop;
                }
                else if (th > tw && tw > 0.0f)
                {
                    float crop = (1.0f - tw / th);
                    uv0.y = crop * 0.55f; // keep sky + silhouette balanced
                    uv1.y = 1.0f - crop * 0.45f;
                }
                cdl->AddImage(reinterpret_cast<ImTextureID>(g_nullTex.operatorAvatar.srv), avMin, avMax, uv0, uv1);
            }
            else
            {
                ImVec2 ac((avMin.x + avMax.x) * 0.5f, (avMin.y + avMax.y) * 0.5f);
                cdl->AddTriangleFilled(ImVec2(ac.x, ac.y - 28), ImVec2(ac.x - 22, ac.y + 22), ImVec2(ac.x + 22, ac.y + 22), IM_COL32(225, 225, 230, 235));
                cdl->AddCircleFilled(ImVec2(ac.x, ac.y - 6), 10.0f, IM_COL32(12, 12, 14, 255), 16);
            }
            cdl->AddRect(avMin, avMax, NullTheme::WithAlpha(accent, 0.72f), NullTheme::kSmallRounding, 0, 1.0f);

            const char* opName = "NULL";
            const float infoX = avMax.x + 16.0f;
            const float maxInfoW = (cardMax.x - 14.0f) - infoX;
            float nameSz = 15.0f;
            ImVec2 nMeasured = boldF->CalcTextSizeA(nameSz, FLT_MAX, 0.0f, opName);
            if (nMeasured.x > maxInfoW && nMeasured.x > 0.0f)
                nameSz = (std::max)(11.0f, nameSz * (maxInfoW / nMeasured.x));
            cdl->AddText(boldF, nameSz, ImVec2(infoX, avMin.y + 18.0f), NullTheme::U32(accent), opName);

            cdl->AddText(boldF, 14.0f, ImVec2(infoX, avMin.y + 52.0f), NullTheme::U32(accent), "Color :");
            ImVec2 cpMin(infoX + 58.0f, avMin.y + 50.0f);
            ImVec2 cpMax(cpMin.x + 22.0f, cpMin.y + 22.0f);
            ImGui::SetCursorScreenPos(cpMin);
            ImGui::InvisibleButton("##lx_prof_accent", ImVec2(22.0f, 22.0f));
            if (ImGui::IsItemClicked())
                ImGui::OpenPopup("##lx_prof_accent_pop");
            cdl->AddRectFilled(cpMin, cpMax, NullTheme::U32(accent), 4.0f);
            cdl->AddRect(cpMin, cpMax, IM_COL32(255, 255, 255, 210), 4.0f, 0, 1.0f);
            if (ImGui::BeginPopup("##lx_prof_accent_pop"))
            {
                ImGui::ColorPicker4("##lx_accent_cp", &c::accent.x, ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoAlpha);
                ImGui::EndPopup();
            }

            // Clean Exit control below profile card
            ImGui::SetCursorScreenPos(ImVec2(col1X, cardMax.y + 18.0f));
            if (!g_nullUI.confirmExit)
            {
                if (NullWidgets::ActionButton("##lx_exit_btn", "Exit Application", accent, ImVec2(colW, 42.0f), false))
                    g_nullUI.confirmExit = true;
            }
            else
            {
                const float halfW = (colW - 10.0f) * 0.5f;
                if (NullWidgets::ActionButton("##lx_exit_yes", "Yes, Exit Now", accent, ImVec2(halfW, 42.0f), true))
                    done = true;
                ImGui::SetCursorScreenPos(ImVec2(col1X + halfW + 10.0f, cardMax.y + 18.0f));
                if (NullWidgets::ActionButton("##lx_exit_no", "Cancel", accent, ImVec2(halfW, 42.0f), false))
                    g_nullUI.confirmExit = false;
            }

            // Column 2: Configuration (all Settings tab controls)
            NullWidgets::SectionHeader(cdl, boldF, "Configuration", "", ImVec2(col2X, originY + 4.0f), accent);
            ImGui::SetCursorScreenPos(ImVec2(col2X, originY + 34.0f));

            NullWidgets::ColorRow("##lx_cfg_col", "Accent Color", &c::accent.x, accent, colW, false);
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            if (NullWidgets::ToggleRow("##lx_cfg_top", "Pin To Top", &checkbox[67], accent, colW))
            {
                bool pin = checkbox[67];
                std::thread([pin]() { SetWindowPos(hwnd, pin ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }).detach();
            }
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            if (NullWidgets::ToggleRow("##lx_cfg_str", "Streamer Mode", &streammode, accent, colW, nullptr, nullptr, false, &g_nullUI, &streamer_mode, true))
                ApplyUIStreamerMode(streammode, true);
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            NullWidgets::KeybindRow("##lx_cfg_hmk", "Hide Menu Key", &menu_key, accent, colW, g_nullUI);

            // Task 5: language selector (default Spanish)
            static const char* kLangsCfg[] = { "Espa\303\261ol", "English", "Portugu\303\252s", "\340\244\271\340\244\277\340\244\250\340\245\215\340\244\246\340\245\200", "\330\247\331\204\330\271\330\261\330\250\331\212\330\251" };
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            NullWidgets::DropdownRow("##lx_cfg_lang", "Idioma", kLangsCfg, 5, &g_nullUI.language, accent, colW, false);

            // Task 3: active target summary
            ImGui::SetCursorScreenPos(ImVec2(col2X, ImGui::GetCursorScreenPos().y));
            {
                const auto& ti = NullOffsets::ActiveInfo();
                float ty = ImGui::GetCursorScreenPos().y + 4.0f;
                cdl->AddText(boldF, 13.0f, ImVec2(col2X, ty), NullTheme::U32(NullTheme::TextMuted()), "Objetivo");
                cdl->AddText(boldF, 13.0f, ImVec2(col2X + 90.0f, ty), NullTheme::U32(accent), ti.label);
                ty += 20.0f;
                cdl->AddText(boldF, 13.0f, ImVec2(col2X, ty), NullTheme::U32(NullTheme::TextMuted()), "Paquete");
                cdl->AddText(boldF, 13.0f, ImVec2(col2X + 90.0f, ty), NullTheme::U32(NullTheme::TextBright()), ti.packageName);
                ty += 20.0f;
                char offBuf[64];
                std::snprintf(offBuf, sizeof(offBuf), "%d / %d", ti.resolvedFields, ti.totalFields);
                cdl->AddText(boldF, 13.0f, ImVec2(col2X, ty), NullTheme::U32(NullTheme::TextMuted()), "Offsets");
                cdl->AddText(boldF, 13.0f, ImVec2(col2X + 90.0f, ty), ti.patternAimbotOnly ? NullTheme::U32(NullTheme::MissingRed()) : NullTheme::U32(NullTheme::TextBright()), offBuf);
            }
        }

        if (connectedNow && g_nullUI.tabReveal < 1.0f)
        {
            const int va = static_cast<int>((1.0f - g_nullUI.tabReveal) * 255.0f);
            cdl->AddRectFilled(ImVec2(padX, bodyY), ImVec2(padX + bodyW, bodyY + bodyH),
                               IM_COL32(5, 11, 9, va), 12.0f);
        }

        ImGui::EndChild();
        ImGui::PopStyleVar(5);
        ImGui::PopStyleColor(5);
        ImGui::PopFont();

        NullSim::DrawDashboardChrome(dl, g_nullUI, g_nullFonts, accent);
    }

    // Handle top-right window controls (- and X)
    if (winAction == 1)
        ::ShowWindow(hwnd, SW_MINIMIZE);
    else if (winAction == 2)
        done = true;

    // Smooth borderless window dragging from header strip when not interacting with any widget
    static bool s_dragging = false;
    static POINT s_dragStartCursor = {};
    static POINT s_dragStartWin = {};
    const float dragZoneH = (g_nullUI.screen == NullScreen::Dashboard) ? 68.0f : 48.0f;
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsAnyItemHovered() && !ImGui::IsAnyItemActive() &&
        io.MousePos.y >= 0.0f && io.MousePos.y <= dragZoneH)
    {
        s_dragging = true;
        ::GetCursorPos(&s_dragStartCursor);
        RECT wr{};
        ::GetWindowRect(hwnd, &wr);
        s_dragStartWin.x = wr.left;
        s_dragStartWin.y = wr.top;
    }
    if (s_dragging)
    {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            POINT cur{};
            ::GetCursorPos(&cur);
            ::SetWindowPos(hwnd, nullptr,
                           s_dragStartWin.x + (cur.x - s_dragStartCursor.x),
                           s_dragStartWin.y + (cur.y - s_dragStartCursor.y),
                           0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        else
        {
            s_dragging = false;
        }
    }

    // Update notification (v0.11+): async version check at startup, popup when newer.
    {
        using namespace NullUpdate;
        static bool s_updateChecked = false;
        if (!s_updateChecked)
        {
            s_updateChecked = true;
            CheckAsync();
        }
        State& us = S();
        if (us.available.load() && !us.dismissed.load())
        {
            if (!us.popupOpened.exchange(true))
                ImGui::OpenPopup("##null_update_popup");
            const ImVec2 disp = ImGui::GetIO().DisplaySize;
            ImGui::SetNextWindowPos(ImVec2(disp.x * 0.5f, disp.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
            ImGui::SetNextWindowSize(ImVec2(420.0f, 0.0f), ImGuiCond_Always);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(20.0f, 18.0f));
            ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32(9, 22, 17, 250));
            ImGui::PushStyleColor(ImGuiCol_Border, NullTheme::U32(accent, 0.65f));
            ImGui::PushStyleColor(ImGuiCol_Text, NullTheme::U32(NullTheme::TextBright()));
            if (ImGui::BeginPopupModal("##null_update_popup", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove))
            {
                const std::string latest = LatestLabel();
                ImGui::PushStyleColor(ImGuiCol_Text, NullTheme::U32(accent));
                ImGui::TextUnformatted("ACTUALIZACION DISPONIBLE");
                ImGui::PopStyleColor();
                ImGui::Spacing();
                ImGui::Text("Nueva version %s lista (actual v%s).", latest.empty() ? "?" : latest.c_str(), kAppVersion);
                ImGui::TextUnformatted("Actualiza para recibir las ultimas funciones y offsets.");
                ImGui::Spacing();
                ImGui::Spacing();
                if (ImGui::Button("Actualizar", ImVec2(180.0f, 34.0f)))
                {
                    ::ShellExecuteA(nullptr, "open", kUpdateLink, nullptr, nullptr, SW_SHOWNORMAL);
                    us.dismissed = true;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("Despues", ImVec2(180.0f, 34.0f)))
                {
                    us.dismissed = true;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
            ImGui::PopStyleColor(3);
            ImGui::PopStyleVar(2);
        }
    }

    NullWidgets::DrawClickBursts(dl);
    notificationSystem.DrawNotifications();

    ImGui::End();
    ImGui::PopStyleColor();
}
