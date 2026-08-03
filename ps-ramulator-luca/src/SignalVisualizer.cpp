// SignalVisualizer.cpp
#include "SignalVisualizer.h"
#include "imgui.h"
#include "Legend.h"
#include "Timeline.h"
#include "Table.h"
#include "Toolbar.h"
#include <iostream>

bool showSignalVisualizerWindow = true;

bool showSignalVisualizer() {
    if (!showSignalVisualizerWindow) {
        showSignalVisualizerWindow = true;
        return false;
    }
    // Fullscreen window for the signal visualizer
    ImGui::Begin("Signal Visualizer", nullptr,
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoBringToFrontOnFocus);

    // Get the screen size for fullscreen window
    ImVec2 screenSize = ImGui::GetIO().DisplaySize;

    // Fix Windowing Issues if needed
    screenSize.x += -20;
    screenSize.y += -20;

    // Push style modifications for this specific window
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0)); // No padding
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);      // No border
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);        // No rounding

    // Toolbar at the top
    ImGui::BeginChild("Toolbar", ImVec2(screenSize.x, 38), true, ImGuiWindowFlags_NoBringToFrontOnFocus);

    // Toolbar rendering
    showSignalVisualizerWindow = Toolbar();

    ImGui::EndChild(); // End Toolbar area

    // Remaining screen space for timeline and legend/table
    float remainingHeight = screenSize.y - 38; // Subtract toolbar height

    // Push style modifications for this specific window
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0)); // No padding
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);      // No border
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);        // No rounding

    // Timeline Area (taking up 30% of the remaining screen height)
    ImGui::BeginChild("Timeline Area", ImVec2(screenSize.x, remainingHeight * 0.5f), true, ImGuiWindowFlags_NoBringToFrontOnFocus);

    // Timeline rendering (use the provided drawTimeline function)
    drawTimeline();

    ImGui::EndChild(); // End Timeline area

    // Legend & Table Area (taking up 70% of the remaining screen height)
    ImGui::BeginChild("Legend & Table Area", ImVec2(screenSize.x, remainingHeight * 0.5f), true, ImGuiWindowFlags_NoBringToFrontOnFocus);

    // Table rendering (use the provided drawTable function)
    drawTable();

    ImGui::EndChild(); // End Legend & Table area

    ImGui::PopStyleVar(3);    // Remove all 3 style modifications;

    ImGui::End(); // End the fullscreen window
}
