// Overlay.cpp
#include "Overlay.hpp"
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>
#include <src/Fonts/Fonts.hpp>
#include <dwmapi.h>
#include <iostream>
#include <TlHelp32.h>
#include <src/Globals.hpp>
#include <chrono>
#include <vector>
#include <string>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dwmapi.lib")

// Static member definitions
HWND Overlay::hWnd = nullptr;
ID3D11Device* Overlay::device = nullptr;
ID3D11DeviceContext* Overlay::device_context = nullptr;
IDXGISwapChain* Overlay::swap_chain = nullptr;
ID3D11RenderTargetView* Overlay::render_target_view = nullptr;
HWND Overlay::target_hwnd = nullptr;
ImGuiContext* Overlay::overlay_context = nullptr;
std::atomic<bool> Overlay::Running{ false };

// ------------------------------------------------
// DX CLEAR
// ------------------------------------------------
void Overlay::dxRefresh()
{
    if (!device_context || !render_target_view) return;

    const float clear[4] = { 0.f, 0.f, 0.f, 0.f };
    device_context->OMSetRenderTargets(1, &render_target_view, nullptr);
    device_context->ClearRenderTargetView(render_target_view, clear);
}

// ------------------------------------------------
// TARGET FIND
// ------------------------------------------------
BOOL CALLBACK EnumChildProc(HWND hwnd, LPARAM lParam)
{
    char class_name[256] = {};
    GetClassNameA(hwnd, class_name, sizeof(class_name));

    char title[256] = {};
    GetWindowTextA(hwnd, title, sizeof(title));

    bool looks_like_game_view =
        strstr(class_name, "BlueStacks") ||
        strstr(class_name, "Qt5") ||
        strstr(class_name, "RenderWindow") ||
        strstr(class_name, "subWin") ||
        strstr(title, "BlueStacks") ||
        strstr(title, "MEmu") ||
        strstr(title, "LDPlayer") ||
        strstr(title, "Android");

    if (looks_like_game_view) {
        RECT r{};
        GetWindowRect(hwnd, &r);
        int w = r.right - r.left;
        int h = r.bottom - r.top;

        if (w >= 100 && h >= 100) {
            *((HWND*)lParam) = hwnd;
            return FALSE;
        }
    }
    return TRUE;
}

BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam)
{
    DWORD pid;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == (DWORD)lParam) {
        EnumChildWindows(hwnd, EnumChildProc, (LPARAM)&Overlay::target_hwnd);
        if (Overlay::target_hwnd) return FALSE;
    }
    return TRUE;
}

HWND Overlay::FindTarget()
{
    static DWORD cached_pid = 0;
    static std::chrono::steady_clock::time_point last_pid_check = std::chrono::steady_clock::now();
    const auto now = std::chrono::steady_clock::now();
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_pid_check);

    if (cached_pid == 0 || elapsed.count() > 2000) {
        cached_pid = 0;

        std::vector<std::wstring> targets =
        {
            L"HD-Player.exe",
            L"MEmu.exe",
            L"dnplayer.exe"
        };

        PROCESSENTRY32W entry{};
        entry.dwSize = sizeof(entry);

        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

        if (snapshot != INVALID_HANDLE_VALUE)
        {
            if (Process32FirstW(snapshot, &entry))
            {
                do
                {
                    for (const auto& name : targets)
                    {
                        if (_wcsicmp(entry.szExeFile, name.c_str()) == 0)
                        {
                            cached_pid = entry.th32ProcessID;
                            break;
                        }
                    }

                    if (cached_pid != 0)
                        break;

                } while (Process32NextW(snapshot, &entry));
            }

            CloseHandle(snapshot);
        }

        last_pid_check = now;
    }

    if (cached_pid != 0)
    {
        EnumWindows(EnumWindowsProc, (LPARAM)cached_pid);
    }

    return target_hwnd;
}

// ------------------------------------------------
// POSITION SYNC
// ------------------------------------------------
void Overlay::UpdatePosition()
{
    static std::chrono::steady_clock::time_point last_find_time = std::chrono::steady_clock::now();
    const auto now = std::chrono::steady_clock::now();
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_find_time);

    // Only try to find the target window every 500ms instead of every frame
    if ((!target_hwnd || !IsWindow(target_hwnd)) && elapsed.count() > 500) {
        target_hwnd = FindTarget();
        last_find_time = now;
    }

    if (target_hwnd && IsWindow(target_hwnd)) {
        RECT r;
        if (GetWindowRect(target_hwnd, &r)) {
            RECT current;
            GetWindowRect(hWnd, &current);
            if (current.left != r.left || current.top != r.top ||
                (current.right - current.left) != (r.right - r.left) ||
                (current.bottom - current.top) != (r.bottom - r.top))
            {
                MoveWindow(hWnd, r.left, r.top, r.right - r.left, r.bottom - r.top, TRUE);
            }
        }
    }
}

// ------------------------------------------------
// WNDPROC
// ------------------------------------------------
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT WINAPI Overlay::WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg) {
    case WM_SIZE:
        if (device != nullptr && wParam != SIZE_MINIMIZED) {
            CleanupRenderTarget();
            swap_chain->ResizeBuffers(0, (UINT)LOWORD(lParam), (UINT)HIWORD(lParam), DXGI_FORMAT_UNKNOWN, 0);
            CreateRenderTarget();
        }
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU)
            return 0;
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hWnd, msg, wParam, lParam);
}

// ------------------------------------------------
// INIT
// ------------------------------------------------
bool Overlay::Initialize()
{
    SetProcessDPIAware();

    WNDCLASSEXA wc = {};
    wc.cbSize = sizeof(WNDCLASSEXA);
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.lpszClassName = "Overlay";
    RegisterClassExA(&wc);

    int screenWidth = GetSystemMetrics(SM_CXSCREEN);
    int screenHeight = GetSystemMetrics(SM_CYSCREEN);

    hWnd = CreateWindowExA(
        WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW,
        wc.lpszClassName,
        "XLIYO Overlay",
        WS_POPUP,
        0, 0, screenWidth, screenHeight,
        nullptr, nullptr, wc.hInstance, nullptr
    );

    if (!hWnd) {
        std::cerr << "[-] Failed to create overlay window." << std::endl;
        return false;
    }

    MARGINS margins = { -1 };
    DwmExtendFrameIntoClientArea(hWnd, &margins);
    SetLayeredWindowAttributes(hWnd, 0, 255, LWA_ALPHA);

    if (!CreateDeviceD3D(hWnd)) {
        std::cerr << "[-] Failed to initialize Direct3D device." << std::endl;
        Cleanup();
        return false;
    }

    ShowWindow(hWnd, SW_SHOWNOACTIVATE);
    UpdateWindow(hWnd);

    overlay_context = ImGui::CreateContext();
    ImGui::SetCurrentContext(overlay_context);

    FWork::Fonts::Initialize(device);

    ImGuiIO& io = ImGui::GetIO(); (void)io;
    ImGuiStyle& style = ImGui::GetStyle();
    style.AntiAliasedLines = true;
    style.AntiAliasedFill = true;
    ImGui::StyleColorsDark();

    ImGui_ImplWin32_Init(hWnd);
    ImGui_ImplDX11_Init(device, device_context);

    std::cout << "[+] Overlay Initialized (Hidden from Taskbar)" << std::endl;
    return true;
}

// ------------------------------------------------
// RENDER LOOP
// ------------------------------------------------
void Overlay::RenderLoop(void(*render_callback)())
{
    MSG msg{};
    bool done = false;

    Running = true;
    SetVisible(true);

    while (!done && Running)
    {
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);

            if (msg.message == WM_QUIT)
                done = true;
        }

        if (done || !Running) break;

        UpdatePosition();

        if (target_hwnd)
        {
            ImGui::SetCurrentContext(overlay_context);

            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame();

            render_callback();

            ImGui::Render();

            dxRefresh();

            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

            if (swap_chain)
            {
                swap_chain->Present(0, 0); // VSync off for lag-free performance
            }
        }
    }

    SetVisible(false);
    Running = false;
}

// ------------------------------------------------
// STATE CONTROL
// ------------------------------------------------
void Overlay::Start()
{
    if (Running) return;
    Running = true;
    SetVisible(true);
}

void Overlay::Stop()
{
    if (!Running) return;
    Running = false;
    SetVisible(false);
}

bool Overlay::IsRunning()
{
    return Running.load();
}

void Overlay::SetVisible(bool v)
{
    if (!hWnd) return;
    ShowWindow(hWnd, v ? SW_SHOWNOACTIVATE : SW_HIDE);
}

// ------------------------------------------------
// CLEANUP
// ------------------------------------------------
void Overlay::Cleanup()
{
    Running = false;

    if (overlay_context)
    {
        ImGui::SetCurrentContext(overlay_context);
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext(overlay_context);
        overlay_context = nullptr;
    }

    CleanupDeviceD3D();

    if (hWnd && IsWindow(hWnd))
    {
        DestroyWindow(hWnd);
        hWnd = nullptr;
    }

    UnregisterClassA("Overlay", GetModuleHandleA(nullptr));
}

// ------------------------------------------------
// D3D
// ------------------------------------------------
bool Overlay::CreateDeviceD3D(HWND hWnd)
{
    DXGI_SWAP_CHAIN_DESC sd{};
    ZeroMemory(&sd, sizeof(sd));

    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 0;  // Automatic refresh rate
    sd.BufferDesc.RefreshRate.Denominator = 0; // Automatic refresh rate
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;

    UINT createDeviceFlags = 0;
    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };

    HRESULT res = D3D11CreateDeviceAndSwapChain(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        createDeviceFlags,
        featureLevelArray,
        2,
        D3D11_SDK_VERSION,
        &sd,
        &swap_chain,
        &device,
        &featureLevel,
        &device_context
    );

    if (res != S_OK)
        return false;

    CreateRenderTarget();
    return true;
}

void Overlay::CreateRenderTarget()
{
    if (!swap_chain || !device) return;

    ID3D11Texture2D* pBackBuffer;
    swap_chain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    device->CreateRenderTargetView(pBackBuffer, nullptr, &render_target_view);
    pBackBuffer->Release();
}

void Overlay::CleanupRenderTarget()
{
    if (render_target_view) {
        render_target_view->Release();
        render_target_view = nullptr;
    }
}

void Overlay::CleanupDeviceD3D()
{
    CleanupRenderTarget();
    if (swap_chain) { swap_chain->Release(); swap_chain = nullptr; }
    if (device_context) { device_context->Release(); device_context = nullptr; }
    if (device) { device->Release(); device = nullptr; }
}