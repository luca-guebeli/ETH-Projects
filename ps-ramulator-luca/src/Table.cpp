#include "Table.h"
#include "SignalEvent.h"
#include <algorithm>

extern bool showCollisions;

void drawTable() {
    if (activeEvents.empty()) {
        ImGui::Text("No signal events available");
        return;
    }

    // Sort selectedEvents by timestamp
    std::sort(selectedEvents.begin(), selectedEvents.end(), [](const SignalEvent& a, const SignalEvent& b) {
        return a.timestamp < b.timestamp; // Compare based on timestamp
        });

    if (ImGui::BeginTable("Signal Table", 4)) {
        ImGui::TableSetupColumn("Instruction");
        ImGui::TableSetupColumn("Address");
        ImGui::TableSetupColumn("Timestamp");
        ImGui::TableSetupColumn("Cycles from previous instruction");
        ImGui::TableHeadersRow();

        const SignalEvent* prevEvent = nullptr;

        // Render selected events first
        if (!selectedEvents.empty()) {
            // Add a header for selected events
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::Text("SELECTED EVENTS");
            ImGui::TableNextRow(); // Move to the next row for data rendering

            // Iterate through selected events
            for (size_t i = 0; i < selectedEvents.size(); ++i) {
                ImGui::TableNextRow();

                // Retrieve the color for the instruction
                auto colorIt = instructionColorMap.find(selectedEvents[i].instruction);
                ImVec4 rowColor = (colorIt != instructionColorMap.end()) ? colorIt->second : ImVec4(0.4, 0.4, 1, 0.3); // Default to light blue if not found

                // Set the background color for selected events based on instruction color
                ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, ImColor(rowColor));

                // Instruction column (interactive row for removing selected events)
                ImGui::TableSetColumnIndex(0);
                std::string label = selectedEvents[i].instruction + "##selectedRow" + std::to_string(i);
                if (ImGui::Selectable(label.c_str(), false, ImGuiSelectableFlags_SpanAllColumns)) {
                    // Remove event from selectedEvents
                    selectedEvents.erase(selectedEvents.begin() + i);
                    --i; // Adjust index due to removal
                    continue;
                }

                // Address column
                ImGui::TableSetColumnIndex(1);
                std::string addressStr;
                for (size_t j = 0; j < selectedEvents[i].address.size(); ++j) {
                    if (j > 0) {
                        addressStr += ", ";
                    }
                    addressStr += std::to_string(selectedEvents[i].address[j]);
                }
                ImGui::Text("%s", addressStr.c_str());

                // Timestamp column
                ImGui::TableSetColumnIndex(2);
                ImGui::Text("%llu", selectedEvents[i].timestamp);

                // Difference column
                ImGui::TableSetColumnIndex(3);
                if (prevEvent) {
                    auto prevDurationIt = instructionDurationMap.find(prevEvent->instruction);
                    uint64_t prevDuration = (prevDurationIt != instructionDurationMap.end()) ? prevDurationIt->second : 1;

                    uint64_t timeDiff;
                    if (selectedEvents[i].timestamp < (prevEvent->timestamp + prevDuration)) {
                        ImGui::Text("N/A");
                    }
                    else {
                        timeDiff = selectedEvents[i].timestamp - (prevEvent->timestamp + prevDuration);
                        ImGui::Text("%llu", timeDiff);
                    }
                }
                prevEvent = &selectedEvents[i];
            }

            // Add spacing after the selected events section
            ImGui::TableNextRow(); // Empty row
        }

        // Render active events next
        if (!activeEvents.empty()) {
            // Add a header for active events
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::Text("EVENTS");
            ImGui::TableNextRow(); // Move to the next row for data rendering

            prevEvent = nullptr; // Reset for active events
            for (const auto& event : activeEvents) {
                ImGui::TableNextRow();

                // Check if this event is already in selectedEvents
                bool isSelected = std::find(selectedEvents.begin(), selectedEvents.end(), event) != selectedEvents.end();

                // Highlight selected rows
                if (isSelected) {
                    ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, IM_COL32(100, 100, 255, 70)); // Light blue
                }

                // Instruction column (interactive row for selecting/deselecting events)
                ImGui::TableSetColumnIndex(0);
                std::string label = event.instruction + "##activeRow" + std::to_string(event.timestamp);
                if (ImGui::Selectable(label.c_str(), isSelected, ImGuiSelectableFlags_SpanAllColumns)) {
                    if (isSelected) {
                        // Remove from selectedEvents
                        selectedEvents.erase(std::remove(selectedEvents.begin(), selectedEvents.end(), event), selectedEvents.end());
                    }
                    else {
                        // Add to selectedEvents
                        selectedEvents.push_back(event);
                    }
                }

                // Address column
                ImGui::TableSetColumnIndex(1);
                std::string addressStr;
                for (size_t j = 0; j < event.address.size(); ++j) {
                    if (j > 0) {
                        addressStr += ", ";
                    }
                    addressStr += std::to_string(event.address[j]);
                }
                ImGui::Text("%s", addressStr.c_str());

                // Timestamp column
                ImGui::TableSetColumnIndex(2);
                ImGui::Text("%llu", event.timestamp);

                // Difference column
                ImGui::TableSetColumnIndex(3);
                if (prevEvent) {
                    auto prevDurationIt = instructionDurationMap.find(prevEvent->instruction);
                    uint64_t prevDuration = (prevDurationIt != instructionDurationMap.end()) ? prevDurationIt->second : 1;

                    uint64_t timeDiff;
                    if (event.timestamp < (prevEvent->timestamp + prevDuration)) {
                        ImGui::Text("N/A");
                        if (showCollisions) {
                            ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, IM_COL32(255, 0, 0, 70)); // Red for collisions
                        }
                    }
                    else {
                        timeDiff = event.timestamp - (prevEvent->timestamp + prevDuration);
                        ImGui::Text("%llu", timeDiff);
                    }
                }
                prevEvent = &event;
            }
        }

        ImGui::EndTable();
    }
}







