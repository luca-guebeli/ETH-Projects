#include "Timeline.h"
#include <cmath>
#include <unordered_map>
#include <map>
#include <vector>
#include <iostream>

// Function to determine DRAM bank from the address
// The DRAM bank is a combination of RANK (address[0]), BANK GROUP (address[1]), and BANK (address[2])
static size_t getDRAMBank(const SignalEvent& event) {
    return (event.address[0] << 16) | (event.address[1] << 8) | event.address[2];
}

// Helper function to calculate marker intervals (used for drawing grid lines)
static float calculateAlignedInterval(float range, int desiredMarkers) {
    float rawInterval = range / desiredMarkers;
    float powerOfTen = pow(10, floor(log10(rawInterval)));
    float scaledInterval = ceil(rawInterval / powerOfTen) * powerOfTen;
    return std::max(5.0f, scaledInterval); // This value sets the minimum spacing beetween time markers
}

// Function to check if a point (x, y) is within the bounds of an event box
static bool isPointInEventBox(float x, float y, float eventX, float eventY, float width, float height) {
    return (x >= eventX && x <= eventX + width && y >= eventY && y <= eventY + height);
}

static void updateActiveEvents(float visibleStart, float visibleEnd) {

    auto durationIt = instructionDurationMap.find(activeEvents[0].instruction);
    uint64_t lower_box_duration = (durationIt != instructionDurationMap.end()) ? durationIt->second : 1;

    // Adjust lowerBound to match visibleStart
    while (lowerBound < signalEvents.size() && signalEvents[lowerBound].timestamp + lower_box_duration < visibleStart) {
        ++lowerBound;
    }
    while (lowerBound > 0 && signalEvents[lowerBound - 1].timestamp + lower_box_duration >= visibleStart) {
        --lowerBound;
    }

    // Adjust upperBound to match visibleEnd
    while (upperBound < signalEvents.size() && signalEvents[upperBound].timestamp <= visibleEnd) {
        ++upperBound;
    }
    while (upperBound > 0 && signalEvents[upperBound - 1].timestamp > visibleEnd) {
        --upperBound;
    }

    // Ensure valid range (lowerBound must not exceed upperBound)
    if (lowerBound > upperBound) {
        activeEvents.clear();
        return;
    }

    // Update activeEvents with the relevant range
    activeEvents.assign(signalEvents.begin() + lowerBound, signalEvents.begin() + upperBound);
}

void drawTimeline() {

    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        selectedEvents.clear();
    }

    // Get the size and position of the current content region
    ImVec2 timelineSize = ImGui::GetContentRegionAvail();
    ImVec2 timelineStartPos = ImGui::GetCursorScreenPos();
    ImVec2 timelineEndPos = ImVec2(timelineStartPos.x + timelineSize.x, timelineStartPos.y + timelineSize.y);

    ImDrawList* drawList = ImGui::GetWindowDrawList();

    // Reserve space for timestamps
    float timestampHeight = 20.0f; // Height reserved for timestamps and markers
    ImVec2 eventAreaStart = ImVec2(timelineStartPos.x, timelineStartPos.y + timestampHeight);
    ImVec2 eventAreaEnd = timelineEndPos;


    // Visible range variables
    uint64_t value = 1000;
    static float visibleStart = 0.0f;
    static float visibleEnd = std::min(value, activeEvents.back().timestamp);
    static float zoomFactor = 1.0f;

    // Right-Mouse Dragging variables
    static bool isDragging = false;
    static ImVec2 dragStartPos;
    static ImVec2 dragEndPos;

    static float lastVisibleStart = visibleStart;
    static float lastVisibleEnd = visibleEnd;
    static int lastUpperbound = upperBound;
    static int lastLowerbound = lowerBound;
    int dataEnd = signalEvents.back().timestamp;

    if (ImGui::IsWindowHovered() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
        float dragAmount = ImGui::GetIO().MouseDelta.x / timelineSize.x * (visibleEnd - visibleStart);
        visibleStart -= dragAmount;
        visibleEnd -= dragAmount;

        // Clamp to ensure the range stays within the data bounds
        if (visibleStart < 0.0f) {
            visibleEnd -= (visibleStart - 0.0f); // Adjust visibleEnd to preserve range
            visibleStart = 0.0f;
        }
        if (visibleEnd > dataEnd) {
            visibleStart -= (visibleEnd - dataEnd); // Adjust visibleStart to preserve range
            visibleEnd = dataEnd;
        }
    }

    if (ImGui::IsWindowHovered() && ImGui::GetIO().MouseWheel != 0.0f) {
        float zoomDelta = ImGui::GetIO().MouseWheel;

        // Calculate pointer time based on mouse position
        float mouseX = ImGui::GetMousePos().x;
        float pointerTime = visibleStart + (mouseX - timelineStartPos.x) / timelineSize.x * (visibleEnd - visibleStart);

        // Calculate zoom factor
        zoomFactor = (zoomDelta > 0) ? 1.5f : 0.75f;
        float newRange = (visibleEnd - visibleStart) / zoomFactor;

        // Clamp new range to minimum and maximum values
        newRange = std::max(newRange, 10.0f);
        newRange = std::min(newRange, 10000.0f);

        // Only adjust visible range if not already at maximum zoom-out level
        if ((visibleEnd - visibleStart) < 10000.0f || newRange < 10000.0f) {
            visibleStart = pointerTime - (pointerTime - visibleStart) / zoomFactor;
            visibleEnd = visibleStart + newRange;

            // Clamp visibleStart and visibleEnd to ensure they stay within data bounds
            if (visibleStart < 0.0f) {
                visibleEnd -= (visibleStart - 0.0f); // Adjust visibleEnd to preserve range
                visibleStart = 0.0f;
            }
            if (visibleEnd > dataEnd) {
                visibleStart -= (visibleEnd - dataEnd); // Adjust visibleStart to preserve range
                visibleEnd = dataEnd;
            }
        }
    }


    if (visibleStart != lastVisibleStart || visibleEnd != lastVisibleEnd) {
        updateActiveEvents(visibleStart, visibleEnd);
        lastVisibleStart = visibleStart;
        lastVisibleEnd = visibleEnd;
    }
    if(update){
        visibleStart = activeEvents[0].timestamp;
        visibleEnd = activeEvents.back().timestamp;
        update = false;
    }

    // Manage overlapping events by bank
    std::map<size_t, std::vector<const SignalEvent*>> bankToEvents;
    for (const auto& event : activeEvents) {
        size_t bank = getDRAMBank(event); // Get the bank based on the event address
        bankToEvents[bank].push_back(&event); // Group events by their bank
    }

    // Row height and spacing for bank rows
    float rowHeight = 30.0f; // Height of each row
    float eventPadding = 0.0f; // Padding between rows
    float bankLabelWidth = 60.0f; // Width reserved for the bank annotations

    // Draw the timeline background with subtle gradient
    drawList->AddRectFilled(timelineStartPos, timelineEndPos, IM_COL32(50, 50, 50, 255));

    // Draw markers and labels
    float markerInterval = calculateAlignedInterval(visibleEnd - visibleStart, 15); // This value adjust the amount of time markers
    float minorTickInterval = markerInterval / 10;
    if (minorTickInterval < 1) {
        minorTickInterval = 1;
    }

    for (float t = floor(visibleStart / markerInterval) * markerInterval; t <= visibleEnd; t += markerInterval) {
        float xPos = timelineStartPos.x + (t - visibleStart) / (visibleEnd - visibleStart) * timelineSize.x;
        drawList->AddLine(ImVec2(xPos, timelineStartPos.y), ImVec2(xPos, timelineEndPos.y), IM_COL32(255, 255, 255, 100));

        char label[64];
        snprintf(label, sizeof(label), "%.0f", t);
        drawList->AddText(ImVec2(xPos + 2, timelineStartPos.y + 2), IM_COL32(255, 255, 255, 255), label);

        // Draw minor ticks between major ticks
        for (float minorT = t + minorTickInterval; minorT < t + markerInterval; minorT += minorTickInterval) {
            if (minorT > visibleStart && minorT < visibleEnd) {
                float minorXPos = timelineStartPos.x + (minorT - visibleStart) / (visibleEnd - visibleStart) * timelineSize.x;
                drawList->AddLine(ImVec2(minorXPos, timelineStartPos.y + timestampHeight * 0.6f),
                    ImVec2(minorXPos, timelineStartPos.y + timestampHeight),
                    IM_COL32(200, 200, 200, 100));
            }
        }
    }

    // Iterate over each bank to draw rows and events
    float yOffset = eventAreaStart.y; // Start drawing rows from this vertical position
    for (const auto& [bank, events] : bankToEvents) {
        // Draw the bank annotation on the left of the row
        char bankLabel[64];
        snprintf(bankLabel, sizeof(bankLabel), "Bank 0x%zx", bank); // Display the bank as a hexadecimal value
        drawList->AddText(ImVec2(timelineStartPos.x + 5, yOffset + 5), IM_COL32(255, 255, 255, 255), bankLabel);

        // Draw horizontal line to divide rows (light grid lines)
        drawList->AddLine(ImVec2(timelineStartPos.x, yOffset + rowHeight), ImVec2(timelineEndPos.x, yOffset + rowHeight), IM_COL32(255, 255, 255, 20)); // Light line after each row

        // Draw events in the current bank
        for (const auto* event : events) {
            auto durationIt = instructionDurationMap.find(event->instruction);
            uint64_t duration = (durationIt != instructionDurationMap.end()) ? durationIt->second : 1;

            if (event->timestamp < visibleEnd && (event->timestamp + duration) > visibleStart) {
                float xPos = timelineStartPos.x + (event->timestamp - visibleStart) / (visibleEnd - visibleStart) * timelineSize.x;
                float boxWidth = (duration / (visibleEnd - visibleStart)) * timelineSize.x;

                // Draw the event box with a border and subtle shadow effect
                auto colorIt = instructionColorMap.find(event->instruction);
                ImVec4 color = (colorIt != instructionColorMap.end()) ? colorIt->second : ImVec4(1, 1, 1, 1);

                drawList->AddRectFilled(ImVec2(xPos, yOffset), ImVec2(xPos + boxWidth, yOffset + rowHeight), ImColor(color), 5.0f); // Rounded corners with shadow
                drawList->AddRect(ImVec2(xPos, yOffset), ImVec2(xPos + boxWidth, yOffset + rowHeight), IM_COL32(0, 0, 0, 255), 5.0f, ImDrawFlags_RoundCornersAll); // Border with rounded corners

                if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                    ImVec2 mousePos = ImGui::GetMousePos();
                    if (isPointInEventBox(mousePos.x, mousePos.y, xPos, yOffset, boxWidth, rowHeight)) {
                        auto it = std::find_if(selectedEvents.begin(), selectedEvents.end(),
                            [event](const SignalEvent& selected) { return selected == *event; });

                        if (it != selectedEvents.end()) {
                            selectedEvents.erase(it); // Deselect if already selected
                        }
                        else {
                            selectedEvents.push_back(*event); // Select the event
                        }
                    }
                }

                bool isSelected = std::find_if(selectedEvents.begin(), selectedEvents.end(),
                    [event](const SignalEvent& selected) { return selected == *event; }) != selectedEvents.end();

                if (isSelected) {
                    // Highlight the clicked boxes
                    drawList->AddRect(ImVec2(xPos, yOffset), ImVec2(xPos + boxWidth, yOffset + rowHeight), IM_COL32(0, 128, 255, 255), 5.0f);
                    drawList->AddRectFilled(ImVec2(xPos, yOffset), ImVec2(xPos + boxWidth, yOffset + rowHeight), IM_COL32(0, 128, 255, 100), 5.0f);
                }

                // Measure text size and draw the instruction inside the event box if it fits
                ImVec2 textSize = ImGui::CalcTextSize(event->instruction.c_str());
                if (textSize.x + 10.0f < boxWidth) { // Add padding (e.g., 10 pixels)
                    drawList->AddText(ImVec2(xPos + 5, yOffset + 5), IM_COL32(0, 0, 0, 255), event->instruction.c_str());
                }
            }
        }


        // Move the offset down to the next row
        yOffset += rowHeight + eventPadding;
    }

    if (ImGui::IsMouseDragging(ImGuiMouseButton_Right) && ImGui::IsWindowHovered()) {
        if (!isDragging) {
            isDragging = true;
            dragStartPos = ImGui::GetMousePos();
        }

        dragEndPos = ImGui::GetMousePos(); // Continuously update the drag end position

        // Highlight the drag range
        ImVec2 highlightStart = ImVec2(
            std::min(dragStartPos.x, dragEndPos.x),
            timelineStartPos.y
        );
        ImVec2 highlightEnd = ImVec2(
            std::max(dragStartPos.x, dragEndPos.x),
            timelineEndPos.y
        );

        drawList->AddRectFilled(highlightStart, highlightEnd, IM_COL32(255, 255, 255, 50));  // Light fill for the highlight
        drawList->AddRect(highlightStart, highlightEnd, IM_COL32(255, 255, 255, 100));  // Border for the highlight
    }

    if (ImGui::IsMouseReleased(ImGuiMouseButton_Right)) {
        if (isDragging) {
            isDragging = false;

            float dragStartTime = visibleStart + (std::min(dragStartPos.x, dragEndPos.x) - timelineStartPos.x) / timelineSize.x * (visibleEnd - visibleStart);
            float dragEndTime = visibleStart + (std::max(dragStartPos.x, dragEndPos.x) - timelineStartPos.x) / timelineSize.x * (visibleEnd - visibleStart);

            if (dragEndTime > dragStartTime + 1.0f) { // Ensure a valid zoom range
                visibleStart = dragStartTime;
                visibleEnd = dragEndTime;
            }
        }
    }
}

























