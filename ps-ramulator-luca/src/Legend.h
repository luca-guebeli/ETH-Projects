#pragma once
// Legend.h
#include <unordered_map>
#include <string>
#include "imgui.h"

// Define the structure for LegendItem
struct LegendItem {
    std::string name;
    ImVec4 color = ImVec4(1,1,1,1);
    std::string colorName;
    uint64_t duration = 1; 
};

extern LegendItem legendItems[];
extern const int numLegendItems; 

extern std::unordered_map<std::string, ImVec4> instructionColorMap;
extern std::unordered_map<std::string, uint64_t> instructionDurationMap;

void initializeLegendMap();