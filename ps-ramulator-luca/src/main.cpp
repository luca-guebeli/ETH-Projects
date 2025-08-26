// Dear ImGui: standalone example application for DirectX 9

// Learn about Dear ImGui:
// - FAQ                  https://dearimgui.com/faq
// - Getting Started      https://dearimgui.com/getting-started
// - Documentation        https://dearimgui.com/docs (same as your local docs/ folder).
// - Introduction, links and more at the top of imgui.cpp

#include "imgui.h"
#include "imgui_impl_dx9.h"
#include "imgui_impl_win32.h"
#include <d3d9.h>
#include <tchar.h>
#include <algorithm>
#include <assert.h>
#include <commdlg.h>
#include "SignalVisualizer.h"
#include "DataLoader.h"
#include "Legend.h"

// Data
static LPDIRECT3D9              g_pD3D = nullptr;
static LPDIRECT3DDEVICE9        g_pd3dDevice = nullptr;
static bool                     g_DeviceLost = false;
static UINT                     g_ResizeWidth = 0, g_ResizeHeight = 0;
static D3DPRESENT_PARAMETERS    g_d3dpp = {};

// Forward declarations of helper functions
bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void ResetDevice();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <iostream>
#include <string>
#include <optional>

std::vector<SignalEvent> signalEvents;
std::vector<SignalEvent> activeEvents;
std::vector<SignalEvent> savedEvents1;
std::vector<SignalEvent> savedEvents2;
std::vector<SignalEvent> savedEvents3;
std::vector<std::vector<SignalEvent>> savedEventsList = {savedEvents1, savedEvents2, savedEvents3};
std::vector<std::string> savedTitles = { "", "", "" };
int savedEvents = 0;
int lowerBound;
int upperBound;
bool update;

#include <windows.h>

static std::string OpenFileDialog()
{
    wchar_t filename[MAX_PATH] = L""; // Use wide characters
    OPENFILENAMEW ofn;               // Use the wide version of OPENFILENAME
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = nullptr; // No specific window owner
    ofn.lpstrFile = filename;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = L"Trace Files\0*.trace\0All Files\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;

    if (GetOpenFileNameW(&ofn) == TRUE) {
        // Convert wide string (wchar_t*) to std::string
        char narrowFilename[MAX_PATH];
        WideCharToMultiByte(CP_UTF8, 0, filename, -1, narrowFilename, MAX_PATH, NULL, NULL);
        return std::string(narrowFilename);
    }
    return "";
}

static std::string GetExecutableDir()
{
    char buffer[MAX_PATH];
    GetModuleFileNameA(nullptr, buffer, MAX_PATH);
    std::string exePath = buffer;
    return exePath.substr(0, exePath.find_last_of("\\/"));
}

bool SaveTrace(const std::vector<SignalEvent>& signalEvents,
    std::vector<std::vector<SignalEvent>>& savedEventsList,
    std::vector<std::string>& savedTitles) {
    // Declare variables for user input
    static char title[128] = "";  // Input buffer for the title
    static int selectedSlot = -1;  // Slot selected for saving the trace

    ImGui::Text("Enter a title for the trace:");
    ImGui::InputText("##title", title, sizeof(title));

    // Display the slot selection
    ImGui::Text("Choose a slot to save the trace:");
    if (ImGui::RadioButton("Slot 1", &selectedSlot, 0)) {}
    ImGui::SameLine();
    if (ImGui::RadioButton("Slot 2", &selectedSlot, 1)) {}
    ImGui::SameLine();
    if (ImGui::RadioButton("Slot 3", &selectedSlot, 2)) {}

    // Show a button to save the trace
    if (ImGui::Button("Save Trace")) {
        if (selectedSlot == -1) {
            // If no slot is selected, show an error message
            ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "Please select a slot!");
        }
        else if (std::strlen(title) == 0) {
            // If title is empty, show an error message
            ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f), "Title cannot be empty!");
        }
        else {
            // Save the trace in the selected slot
            savedEventsList[selectedSlot] = signalEvents;
            savedTitles[selectedSlot] = title;
            ImGui::Text("Trace saved successfully to slot %d with title: %s", selectedSlot + 1, title);
            return true;
        }
    }
    return false;
}


int main(int, char**)
{
    ImVec4 clear_color = ImVec4(0.0f, 0.0f, 0.0f, 1.0f);
    // Create application window
    // Register the window class
    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L, GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr, L"ImGui Example", nullptr };
    ::RegisterClassExW(&wc);

    // Get the screen width and height for full-screen mode
    int screenWidth = GetSystemMetrics(SM_CXSCREEN);
    int screenHeight = GetSystemMetrics(SM_CYSCREEN);

    // 
    HWND hwnd = ::CreateWindowW(wc.lpszClassName, L"Trace Visualizer", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, 1080, 720, nullptr, nullptr, wc.hInstance, nullptr);

    // Adjust the ShowWindow call
    ::ShowWindow(hwnd, SW_SHOW);
    ::UpdateWindow(hwnd);

    // Initialize Direct3D
    if (!CreateDeviceD3D(hwnd))
    {
        CleanupDeviceD3D();
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    // Show the window maximized (optional, use full-screen mode instead if needed)
    ::ShowWindow(hwnd, SW_SHOWMAXIMIZED); // This maximizes the window
    ::UpdateWindow(hwnd);

    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls

    // Setup Dear ImGui style
    ImGui::StyleColorsDark();

    // Setup Platform/Renderer backends
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX9_Init(g_pd3dDevice);

    // Load the font
    std::string fontPath = GetExecutableDir() + "\\Fonts\\Roboto-Medium.ttf";
    std::cout << "Font Path: " << fontPath << std::endl;  // Debug print the font path

    // Check if the file exists
    if (std::ifstream(fontPath).good()) {
        io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 16.0f);
    }
    else {
        MessageBoxA(nullptr, "Font file not found!", "Error", MB_OK | MB_ICONERROR);
    }

    // Main loop
    bool done = false;

    // Flag to check if a file is loaded
    bool fileLoaded = false;
    bool saved = true;
    bool loadedTrace = false;
    std::string traceFilePath;

    while (!done)
    {
        // Poll and handle messages (inputs, window resize, etc.)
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

        

        // Handle lost D3D9 device
        if (g_DeviceLost)
        {
            HRESULT hr = g_pd3dDevice->TestCooperativeLevel();
            if (hr == D3DERR_DEVICELOST)
            {
                ::Sleep(10);
                continue;
            }
            if (hr == D3DERR_DEVICENOTRESET)
                ResetDevice();
            g_DeviceLost = false;
        }

        // Handle window resize
        if (g_ResizeWidth != 0 && g_ResizeHeight != 0)
        {
            g_d3dpp.BackBufferWidth = g_ResizeWidth;
            g_d3dpp.BackBufferHeight = g_ResizeHeight;
            g_ResizeWidth = g_ResizeHeight = 0;
            ResetDevice();
        }

        // Start the Dear ImGui frame
        ImGui_ImplDX9_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        // Set Signal Visualizer window size and position to occupy full available space
        ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);  // Top-left corner
        ImVec2 availableSize = ImGui::GetIO().DisplaySize;        // Get the screen/window size
        ImGui::SetNextWindowSize(availableSize, ImGuiCond_Always); // Use full screen size

        ImGui::Begin("Signal Visualizer", nullptr,
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
            ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus);

        ImGui::SetNextWindowSize(ImVec2(800, 200)); // Set window size
        if (!fileLoaded) {
            if (!saved) {
                if (ImGui::Begin("Save Trace", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize)) {
                    if (!signalEvents.empty()) {
                        saved = SaveTrace(signalEvents, savedEventsList, savedTitles);

                        // Reassign saved traces back to individual variables
                        savedEvents1 = savedEventsList[0];
                        savedEvents2 = savedEventsList[1];
                        savedEvents3 = savedEventsList[2];
                    }
                }
                ImGui::End();
            }
            else {
                if (ImGui::Begin("Load Trace", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize)) {
                    // Display some information
                    ImGui::Text("Version: 1.0.8");
                    ImGui::Text("Trace Format: 'Time: int', 'Instruction: string', 'Memory: 3*int'");
                    ImGui::Text("Trace Format Example: 19, ACT-1, 0, 0, 0, 46699, 24");
                    ImGui::Text("Author: Luca Guebeli");
                    ImGui::Text("This tool allows you to load and analyze trace data for Ramulator 2.0.");
                    ImGui::Separator(); // Optional separator for better readability


                    if (ImGui::Button("Load New Trace")) {
                        traceFilePath = OpenFileDialog(); // Open file dialog
                        if (!traceFilePath.empty()) {
                            try {
                                signalEvents = loadSignalData(traceFilePath); // Load the data
                                activeEvents = loadActiveData();
                                initializeLegendMap();
                                fileLoaded = true; // Mark file as loaded
                                loadedTrace = false;
                            }
                            catch (const std::exception& e) {
                                MessageBoxA(nullptr, e.what(), "Error Loading File", MB_OK | MB_ICONERROR);
                                fileLoaded = false; // Reset on error
                            }
                        }
                        else {
                            // Show a message for no valid file selected (optional)
                            std::cout << "No file selected." << std::endl;
                        }
                    }
                    // Button 2: Load Saved Trace with Dropdown
                    if (ImGui::Button("Load Saved Trace") &&
                        (!savedEvents1.empty() || !savedEvents2.empty() || !savedEvents3.empty())) {
                        ImGui::OpenPopup("Load Saved Trace Menu");
                    }

                    if (ImGui::BeginPopup("Load Saved Trace Menu")) {
                        if (!savedEvents1.empty() && ImGui::Selectable(savedTitles[0].c_str())) {
                            signalEvents = savedEvents1;
                            activeEvents = loadActiveData();
                            initializeLegendMap();
                            fileLoaded = true;
                            loadedTrace = true;
                        }
                        if (!savedEvents2.empty() && ImGui::Selectable(savedTitles[1].c_str())) {
                            signalEvents = savedEvents2;
                            activeEvents = loadActiveData();
                            initializeLegendMap();
                            fileLoaded = true;
                            loadedTrace = true;
                        }
                        if (!savedEvents3.empty() && ImGui::Selectable(savedTitles[2].c_str())) {
                            signalEvents = savedEvents3;
                            activeEvents = loadActiveData();
                            initializeLegendMap();
                            fileLoaded = true;
                            loadedTrace = true;
                        }
                        ImGui::EndPopup();
                    }

                    // Optional: Notify the user if no saved traces are available
                    if (ImGui::IsItemHovered() && savedEvents1.empty() && savedEvents2.empty() && savedEvents3.empty()) {
                        ImGui::SetTooltip("No saved traces available to load.");
                    }
                }
                ImGui::End();
            }
        }
        else {
            fileLoaded = showSignalVisualizer();
            if (!fileLoaded) {
                traceFilePath.clear();
                if (loadedTrace == false) {
                    saved = !saved;
                }
            }
        }
        ImGui::End();
        // Rendering
        ImGui::EndFrame();
        g_pd3dDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
        g_pd3dDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        g_pd3dDevice->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
        D3DCOLOR clear_col_dx = D3DCOLOR_RGBA((int)(clear_color.x * clear_color.w * 255.0f), (int)(clear_color.y * clear_color.w * 255.0f), (int)(clear_color.z * clear_color.w * 255.0f), (int)(clear_color.w * 255.0f));
        g_pd3dDevice->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, clear_col_dx, 1.0f, 0);
        if (g_pd3dDevice->BeginScene() >= 0)
        {
            ImGui::Render();
            ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
            g_pd3dDevice->EndScene();
        }
        HRESULT result = g_pd3dDevice->Present(nullptr, nullptr, nullptr, nullptr);
        if (result == D3DERR_DEVICELOST)
            g_DeviceLost = true;
    }

    // Cleanup
    ImGui_ImplDX9_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    CleanupDeviceD3D();
    ::DestroyWindow(hwnd);
    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);

    return 0;
}

// Helper functions

bool CreateDeviceD3D(HWND hWnd)
{
    if ((g_pD3D = Direct3DCreate9(D3D_SDK_VERSION)) == nullptr)
        return false;

    // Create the D3DDevice
    ZeroMemory(&g_d3dpp, sizeof(g_d3dpp));
    g_d3dpp.Windowed = TRUE;
    g_d3dpp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    g_d3dpp.BackBufferFormat = D3DFMT_UNKNOWN; // Need to use an explicit format with alpha if needing per-pixel alpha composition.
    g_d3dpp.EnableAutoDepthStencil = TRUE;
    g_d3dpp.AutoDepthStencilFormat = D3DFMT_D16;
    g_d3dpp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;           // Present with vsync
    //g_d3dpp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;   // Present without vsync, maximum unthrottled framerate
    if (g_pD3D->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hWnd, D3DCREATE_HARDWARE_VERTEXPROCESSING, &g_d3dpp, &g_pd3dDevice) < 0)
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

// Forward declare message handler from imgui_impl_win32.cpp
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Win32 message handler
// You can read the io.WantCaptureMouse, io.WantCaptureKeyboard flags to tell if dear imgui wants to use your inputs.
// - When io.WantCaptureMouse is true, do not dispatch mouse input data to your main application, or clear/overwrite your copy of the mouse data.
// - When io.WantCaptureKeyboard is true, do not dispatch keyboard input data to your main application, or clear/overwrite your copy of the keyboard data.
// Generally you may always pass all inputs to dear imgui, and hide them from your application based on those two flags.
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg)
    {
    case WM_SIZE:
        if (wParam == SIZE_MINIMIZED)
            return 0;
        g_ResizeWidth = (UINT)LOWORD(lParam); // Queue resize
        g_ResizeHeight = (UINT)HIWORD(lParam);
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU) // Disable ALT application menu
            return 0;
        break;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}
