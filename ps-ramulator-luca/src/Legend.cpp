// Legend.cpp
#include "Legend.h"
#include <iostream>

// Define the array of LegendItems
// Format: Instruction, Color, Color Description, Instruction Cycles (default: 1)
LegendItem legendItems[] = {
    { "RD-1", ImVec4(0, 1, 0, 0.3), "Green", 2},
    { "WR-1", ImVec4(1, 0, 0, 0.3), "Red"},
    { "PRE", ImVec4(1, 1, 0, 0.3), "Yellow"},
    { "ACT-1", ImVec4(0.4, 0.4, 1, 0.3), "Blue"},
    { "REFRESH", ImVec4(1, 0, 1, 0.3), "Purple"}
};

// Define the size of the legendItems array
const int numLegendItems = sizeof(legendItems) / sizeof(legendItems[0]);

std::unordered_map<std::string, ImVec4> instructionColorMap;
std::unordered_map<std::string, uint64_t> instructionDurationMap;

void initializeLegendMap() {
    // Fill the unordered_map with legend items
    for (int i = 0; i < numLegendItems; ++i) {
        instructionColorMap[legendItems[i].name] = legendItems[i].color;
        instructionDurationMap[legendItems[i].name] = legendItems[i].duration;
    }
}
