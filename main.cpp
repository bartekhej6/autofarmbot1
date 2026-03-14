// main.cpp - Updated with list loading and English comments
#include <windows.h>
#include <windowsx.h> // GET_X_LPARAM / GET_Y_LPARAM
#include <d3d9.h>
#include <tchar.h>

// ImGui
#include "imgui/imgui.h"
#include "imgui/backends/imgui_impl_win32.h"
#include "imgui/backends/imgui_impl_dx9.h"

// DWM (optional, guarded)
#include <dwmapi.h>
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifdef _MSC_VER
#pragma comment(lib, "dwmapi.lib")
#endif

#include "ui.h"
#include "theme.h"
#include "trove_control.h"
#include "list_manager.h"  // Added for list loading
#include <thread>
#include <chrono>

// =========================
// DirectX globals
// =========================
static LPDIRECT3D9              g_pD3D = nullptr;
static LPDIRECT3DDEVICE9        g_pd3dDevice = nullptr;
static UINT                     g_ResizeWidth = 0, g_ResizeHeight = 0;
static D3DPRESENT_PARAMETERS    g_d3dpp = {};

// Keep window handle globally for titlebar controls
static HWND g_MainHwnd = nullptr;

// =========================
// Forward declarations
// =========================
bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void ResetDevice();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// =========================
// Optional: native dark title bar (if you keep native chrome)
// =========================
static inline void EnableNativeDarkTitleBar(HWND hwnd, bool enable) {
    BOOL val = enable ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &val, sizeof(val));
}

// =========================
// Custom ImGui Title Bar (borderless window)
// =========================
static void RenderCustomTitleBar(bool interactive_overlay = true) {
    ImGuiViewport* vp = ImGui::GetMainViewport();

    // NOTE: use vp->Pos to cover full top (avoid white strip)
    const ImVec2 barPos  = vp->Pos;
    const ImVec2 barSize = ImVec2(vp->Size.x, 40.0f);

    // Background bar (non-interactive)
    ImGui::SetNextWindowPos(barPos);
    ImGui::SetNextWindowSize(barSize);

    ImGuiWindowFlags bgFlags = ImGuiWindowFlags_NoDecoration |
                               ImGuiWindowFlags_NoSavedSettings |
                               ImGuiWindowFlags_NoMove |
                               ImGuiWindowFlags_NoScrollbar |
                               ImGuiWindowFlags_NoScrollWithMouse |
                               ImGuiWindowFlags_NoInputs |
                               ImGuiWindowFlags_NoBringToFrontOnFocus;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10, 8));
    ImGui::Begin("##TitleBarBG", nullptr, bgFlags);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p0 = ImGui::GetWindowPos();
    ImVec2 p1 = ImVec2(p0.x + ImGui::GetWindowWidth(), p0.y + ImGui::GetWindowHeight());

    ImU32 bg = ImGui::GetColorU32(ImGuiCol_TitleBgActive);
    dl->AddRectFilled(p0, p1, bg);

    ImU32 txt = ImGui::GetColorU32(ImGuiCol_Text);
    const char* title = "AutoFarm by FAISAL32";
    ImVec2 ts = ImGui::CalcTextSize(title);
    float ty = p0.y + (barSize.y - ts.y) * 0.5f;
    dl->AddText(ImVec2(p0.x + 12.0f, ty), txt, title);
    ImGui::End();
    ImGui::PopStyleVar(2);

    if (!interactive_overlay) return;

    // Interactive overlay (drag + buttons), draw this LAST in the frame so it stays on top
    ImGui::SetNextWindowPos(barPos);
    ImGui::SetNextWindowSize(barSize);
    ImGuiWindowFlags overlayFlags = ImGuiWindowFlags_NoDecoration |
                                    ImGuiWindowFlags_NoSavedSettings |
                                    ImGuiWindowFlags_NoMove |
                                    ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("##TitleBarOverlay", nullptr, overlayFlags);

    float bw = 36.0f;
    float totalButtonsW = bw * 3.0f;
    float dragW = ImGui::GetWindowWidth() - totalButtonsW;

    // Drag area
    ImGui::SetCursorPos(ImVec2(0,0));
    ImGui::InvisibleButton("##drag", ImVec2(dragW, barSize.y));
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
        ReleaseCapture();
        SendMessage(g_MainHwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
    }

    // Buttons
    ImGui::SetCursorPos(ImVec2(dragW, 0));
    if (ImGui::Button("—", ImVec2(bw, barSize.y))) ShowWindow(g_MainHwnd, SW_MINIMIZE);
    ImGui::SameLine(0,0);
    if (ImGui::Button("□", ImVec2(bw, barSize.y))) {
        WINDOWPLACEMENT pl = { sizeof(WINDOWPLACEMENT) };
        GetWindowPlacement(g_MainHwnd, &pl);
        if (pl.showCmd == SW_SHOWMAXIMIZED) ShowWindow(g_MainHwnd, SW_RESTORE);
        else ShowWindow(g_MainHwnd, SW_MAXIMIZE);
    }
    ImGui::SameLine(0,0);
    if (ImGui::Button("×", ImVec2(bw, barSize.y))) PostMessage(g_MainHwnd, WM_CLOSE, 0, 0);

    ImGui::End();
}

// =========================
// Entry Point
// =========================
int main(int, char**)
{
    // Register & create borderless window
    WNDCLASSEX wc = {
        sizeof(WNDCLASSEX), CS_CLASSDC, WndProc, 0L, 0L,
        GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr,
        _T("AutoFarm by FAISAL32"), nullptr
    };
    ::RegisterClassEx(&wc);

    DWORD style = WS_POPUP | WS_THICKFRAME;
    RECT r = { 0, 0, 1200, 800 };
    AdjustWindowRectEx(&r, style, FALSE, 0);
    HWND hwnd = ::CreateWindowEx(
        0,
        wc.lpszClassName, _T("AutoFarm by FAISAL32"),
        style,
        100, 100, r.right - r.left, r.bottom - r.top,
        nullptr, nullptr, wc.hInstance, nullptr
    );
    g_MainHwnd = hwnd;

    if (!CreateDeviceD3D(hwnd)) {
        CleanupDeviceD3D();
        ::UnregisterClass(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    ::ShowWindow(hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(hwnd);

    // ImGui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    // Disable imgui.ini permanently
    io.IniFilename = nullptr;

    // Theme
    SetupModernTheme();

    // Load saved lists on startup
    ListManager::LoadLists();

    // Backends
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX9_Init(g_pd3dDevice);

    bool done = false;
    while (!done)
    {
        MSG msg;
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                done = true;
        }
        if (done)
            break;

        if (g_ResizeWidth != 0 && g_ResizeHeight != 0)
        {
            g_d3dpp.BackBufferWidth = g_ResizeWidth;
            g_d3dpp.BackBufferHeight = g_ResizeHeight;
            g_ResizeWidth = g_ResizeHeight = 0;
            ResetDevice();
        }

        ImGui_ImplDX9_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        // Draw all app windows first
        DrawUI();
        // Then draw the title bar last so it's always on top & clickable
        RenderCustomTitleBar(true);

        ImGui::EndFrame();
        g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        g_pd3dDevice->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);

        D3DCOLOR clear_col_dx = D3DCOLOR_RGBA(0, 0, 0, 255);
        g_pd3dDevice->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, clear_col_dx, 1.0f, 0);

        if (g_pd3dDevice->BeginScene() >= 0)
        {
            ImGui::Render();
            ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
            g_pd3dDevice->EndScene();
        }

        HRESULT result = g_pd3dDevice->Present(nullptr, nullptr, nullptr, nullptr);
        if (result == D3DERR_DEVICELOST && g_pd3dDevice->TestCooperativeLevel() == D3DERR_DEVICENOTRESET)
            ResetDevice();
    }

    ImGui_ImplDX9_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    CleanupDeviceD3D();
    ::DestroyWindow(hwnd);
    ::UnregisterClass(wc.lpszClassName, wc.hInstance);

    return 0;
}

// DirectX helpers
bool CreateDeviceD3D(HWND hWnd)
{
    if ((g_pD3D = Direct3DCreate9(D3D_SDK_VERSION)) == nullptr)
        return false;

    ZeroMemory(&g_d3dpp, sizeof(g_d3dpp));
    g_d3dpp.Windowed = TRUE;
    g_d3dpp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    g_d3dpp.BackBufferFormat = D3DFMT_UNKNOWN;
    g_d3dpp.EnableAutoDepthStencil = TRUE;
    g_d3dpp.AutoDepthStencilFormat = D3DFMT_D16;
    g_d3dpp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;

    if (g_pD3D->CreateDevice(
        D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hWnd,
        D3DCREATE_HARDWARE_VERTEXPROCESSING, &g_d3dpp, &g_pd3dDevice) < 0)
        return false;

    return true;
}

void CleanupDeviceD3D()
{
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
    if (g_pD3D) { g_pD3D->Release(); g_pD3D = nullptr; }
}

void ResetDevice()
{
    ImGui_ImplDX9_InvalidateDeviceObjects();
    HRESULT hr = g_pd3dDevice->Reset(&g_d3dpp);
    if (hr == D3DERR_INVALIDCALL)
        IM_ASSERT(0);
    ImGui_ImplDX9_CreateDeviceObjects();
}

// WndProc
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg)
    {
    case WM_SIZE:
        if (wParam == SIZE_MINIMIZED)
            return 0;
        g_ResizeWidth = (UINT)LOWORD(lParam);
        g_ResizeHeight = (UINT)HIWORD(lParam);
        return 0;
    case WM_NCHITTEST:
        {
            // Border resize zones
            const LONG border = 6;
            POINT p = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            RECT rc; GetWindowRect(hWnd, &rc);

            bool left   = p.x < rc.left + border;
            bool right  = p.x >= rc.right - border;
            bool top    = p.y < rc.top + border;
            bool bottom = p.y >= rc.bottom - border;

            if (left && top)    return HTTOPLEFT;
            if (right && top)   return HTTOPRIGHT;
            if (left && bottom) return HTBOTTOMLEFT;
            if (right && bottom)return HTBOTTOMRIGHT;
            if (top)            return HTTOP;
            if (left)           return HTLEFT;
            if (right)          return HTRIGHT;
            if (bottom)         return HTBOTTOM;

            // Native drag on the custom title bar area (top 40px, excluding right button zone)
            int width = rc.right - rc.left;
            int height = rc.bottom - rc.top;
            (void)height;
            const int title_h = 40;
            const int button_w = 36 * 3;
            if (p.y < rc.top + title_h && p.x < rc.left + width - button_w)
                return HTCAPTION;

            return HTCLIENT;
        }
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU)
            return 0;
        break;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    }
    return ::DefWindowProc(hWnd, msg, wParam, lParam);
}