#include "Toolbar.h"
#include "iostream"

extern bool showSignalVisualizerWindow;

static Command Commands[] = {
        { "Mouse Wheel Scroll","Zoom IN/OUT"},
        { "Left Click Drag","Move Timeline"},
        { "Right Click Drag","Select Timeline interval"},
        { "Left Click","Select/Deselect Box"},
        { "Esc","Deselect All"},
};

std::string selectedInstruction;
int newDuration = 1;

static std::vector<SignalEvent> getEventsInRange(float rangeStart, float rangeEnd)
{
    //Find the range of events using binary search
    auto lower = std::lower_bound(signalEvents.begin(), signalEvents.end(), rangeStart,
        [](const SignalEvent& event, float timestamp) {
            return event.timestamp < timestamp;
        });

    auto upper = std::upper_bound(signalEvents.begin(), signalEvents.end(), rangeEnd,
        [](float timestamp, const SignalEvent& event) {
            return timestamp < event.timestamp;
        });

    // Extract the events in the range [rangeStart, rangeEnd]
    std::vector<SignalEvent> eventsInRange(lower, upper);

    return eventsInRange;
}

static void InstructionColorMapWindow(bool& showInstructionColorMap) {
    ImGui::SetNextWindowSize(ImVec2(400, 200), ImGuiCond_FirstUseEver); // Adjust size as needed

    // Ensure the window floats over others
    if (ImGui::Begin("Instruction Color Map", &showInstructionColorMap, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar)) {
        float windowWidth = ImGui::GetContentRegionAvail().x; // Get the available width inside the window
        float colorBoxSize = 18.0f; // Size of the color box (adjust as needed)
        float padding = 0.0f; // Padding between instruction text and color box

        // Iterate through the map and display the instruction and color
        for (const auto& pair : instructionColorMap) {
            std::string instruction = pair.first;
            ImVec4 color = pair.second;

            // Display instruction text aligned to the left
            ImGui::Text("%s", instruction.c_str());

            // Place the color box on the same line (right-aligned)
            ImGui::SameLine(windowWidth - colorBoxSize - padding);

            // Draw the color box as a filled rectangle
            ImDrawList* drawList = ImGui::GetWindowDrawList();
            ImVec2 cursorPos = ImGui::GetCursorScreenPos(); // Get the position to place the box
            drawList->AddRectFilled(cursorPos, ImVec2(cursorPos.x + colorBoxSize, cursorPos.y + colorBoxSize), ImColor(color));

            // Add a separator that spans the entire window width
            ImGui::Spacing();  // Create space between items
            ImGui::Separator();  // Use ImGui's built-in separator to span the entire window width
        }
    }
    ImGui::End();
}



static void CommandsWindow(bool& showCommands) {
    ImGui::SetNextWindowSize(ImVec2(400, 155), ImGuiCond_FirstUseEver); // Adjust size as needed

    if (ImGui::Begin("Commands", &showCommands, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar)) {
        // Display the list of commands and their descriptions
        for (const auto& command : Commands) {
            // Display command and description
            ImGui::Text("%s: %s", command.command, command.description);

            // Add a separator for better readability
            ImGui::Separator();
        }
    }
    ImGui::End();
}

bool showInstructionColorMap = false;
bool showBoundsInput = false;
bool showBoundsWindow = false;
bool showCommands = false;
bool showDuration = false;
bool showCollisions = true;
bool showNewTrace = false;
int lowerValue;
int upperValue;

bool Toolbar() {
    float windowWidth = ImGui::GetContentRegionAvail().x;
    float buttonWidth = windowWidth / 6;

    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10, 10)); // Larger padding
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 5));   // Reduce spacing between items
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 2.0f);       // Add border size
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.1f, 0.5f, 0.9f, 1.0f)); // Blue border

    // Place the "Instruction Color Map" button
    if (ImGui::Button("Instruction Color Map", ImVec2(buttonWidth, 38))) {
        showInstructionColorMap = !showInstructionColorMap;
    }

    // Place the "Set Bounds" button
    ImGui::SameLine();
    if (ImGui::Button("Set Interval", ImVec2(buttonWidth, 38))) {
        showBoundsWindow = !showBoundsWindow;
    }

    // Place the "Commands" button
    ImGui::SameLine();
    if (ImGui::Button("Commands", ImVec2(buttonWidth, 38))) {
        showCommands = !showCommands;
    }

    // Place the "Change Instruction Cycles" button
    ImGui::SameLine();
    if (ImGui::Button("Change Instruction Cycles", ImVec2(buttonWidth, 38))) {
        showDuration = !showDuration;
    }

    ImGui::SameLine();
    if (ImGui::Button("Show Collisions On/Off", ImVec2(buttonWidth, 38))) {
        showCollisions = !showCollisions;
    }

    // Place the "New Trace" button
    ImGui::SameLine();
    if (ImGui::Button("New Trace", ImVec2(buttonWidth, 38))) {
        showNewTrace = !showNewTrace;
    }

    ImGui::PopStyleVar(6);    // Remove style modifications;
    ImGui::PopStyleColor(1);    // Remove color modifications;


    // Render the "Instruction Color Map" window if toggled
    if (showInstructionColorMap) {
        InstructionColorMapWindow(showInstructionColorMap);
    }

    // Render the "Set Bounds" window if toggled
    if (showBoundsWindow) {
        ImGui::SetNextWindowSize(ImVec2(400, 150), ImGuiCond_FirstUseEver); // Set window size
        if (ImGui::Begin("Set Bounds", &showBoundsWindow, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar)) {
            ImGui::Text("Set Upper and Lower Bounds:");

            // Input fields for lower and upper bounds (using integers)
            ImGui::InputInt("Lower Bound", &lowerValue, 0, 0, ImGuiInputTextFlags_CharsDecimal);
            ImGui::InputInt("Upper Bound", &upperValue, 0, 0, ImGuiInputTextFlags_CharsDecimal);

            // Ensure bounds are within the valid range of [0, 10000]
            if (lowerValue < 0) lowerValue = 0;
            if (lowerValue > signalEvents.back().timestamp) lowerValue = signalEvents.back().timestamp - 100;
            if (upperValue > signalEvents.back().timestamp) upperValue = signalEvents.back().timestamp;
            if (upperValue > lowerValue + 10000) upperValue = lowerValue + 10000;
            if (upperValue - 100 < lowerValue) upperValue = lowerValue + 100; // Ensure upper bound is not less than lower bound

            // Detect Enter key press in the bounds window
            if (ImGui::IsKeyPressed(ImGui::GetKeyIndex(ImGuiKey_Enter)) || ImGui::Button("Apply Bounds")) {
                // Apply bounds (same as when the Apply Bounds button is clicked)
                activeEvents = getEventsInRange(lowerValue, upperValue);
                update = true;
                showBoundsWindow = false; // Hide the bounds input window after applying
            }
        }ImGui::End();
    }
    if (showCommands) {
        CommandsWindow(showCommands);
    }

    if (showDuration) {
        ImGui::SetNextWindowSize(ImVec2(400, 200), ImGuiCond_FirstUseEver); 
        if (ImGui::Begin("Change Instruction Duration", &showDuration, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar)) {
            ImGui::Text("Select Instruction and Set New Duration:");

            // Create a vector of instructions to populate the combo box
            std::vector<const char*> instructions;
            for (int i = 0; i < numLegendItems; ++i) {
                instructions.push_back(legendItems[i].name.c_str()); 
            }

            // Dropdown to select an instruction dynamically from the legendItems
            static int selectedIndex = 0;
            if (ImGui::Combo("Instruction", &selectedIndex, instructions.data(), instructions.size())) {
                selectedInstruction = instructions[selectedIndex];
                newDuration = instructionDurationMap[selectedInstruction];
            }

            // Input field for new duration with validation
            ImGui::InputInt("New Duration", &newDuration);
            if (newDuration < 1) {
                newDuration = 1;
            }

            // Apply the new duration to the selected instruction
            if (ImGui::Button("Apply") || ImGui::IsKeyPressed(ImGui::GetKeyIndex(ImGuiKey_Enter))) {
                if (instructionDurationMap.find(selectedInstruction) != instructionDurationMap.end()) {
                    instructionDurationMap[selectedInstruction] = newDuration;
                    std::cout << "Updated duration for " << selectedInstruction << " to " << newDuration << std::endl;
                }
                else {
                    instructionDurationMap[instructions[0]] = newDuration;
                }
            }
        }ImGui::End();
    }
    if (showNewTrace){
        bool newTrace = true;
        ImGui::SetNextWindowSize(ImVec2(400, 150), ImGuiCond_FirstUseEver);
        if (ImGui::Begin("New Trace", &showNewTrace, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar)) {
            ImGui::Text("WARNING");
            ImGui::Text("It might take some time to load a new trace.");
            ImGui::Text("The current trace will be unloaded.");
            if (ImGui::Button("continue")) {
                showNewTrace = false;
                newTrace = false;
            }
        }ImGui::End();
        return newTrace;
    }
    return true;
}





