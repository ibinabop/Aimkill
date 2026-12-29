// Overlay.hpp
#pragma once
#include <Windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <imgui.h>
#include <atomic>

// 🔥 Fix undefined error (safe fallback)
#ifndef DXGI_PRESENT_DO_NOT_WAIT
#define DXGI_PRESENT_DO_NOT_WAIT 0x00000001
#endif

class Overlay {
public:
    // Core
    static std::atomic<bool> Running;

    static void Start();
    static void Stop();
    static bool IsRunning();
    static void SetVisible(bool visible);

    static bool Initialize();
    static void Cleanup();
    static void RenderLoop(void(*render_callback)());

    // Target Window
    static HWND target_hwnd;
    static HWND FindTarget();
    static void UpdatePosition();

    // 🔥 Render Clear (your new system)
    static void dxRefresh();

    // Window + DX
    static HWND hWnd;
    static ID3D11Device* device;
    static ID3D11DeviceContext* device_context;
    static IDXGISwapChain* swap_chain;
    static ID3D11RenderTargetView* render_target_view;

    // ImGui
    static ImGuiContext* overlay_context;
    static ImGuiContext* GetContext() { return overlay_context; }

private:
    // DX Setup
    static bool CreateDeviceD3D(HWND hWnd);
    static void CleanupDeviceD3D();
    static void CreateRenderTarget();
    static void CleanupRenderTarget();

    // WinProc
    static LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
};