#pragma once

#include "SignalEvent.h"
#include <vector>
#include <string>

// Declaration of the function that loads signal data from a file
std::vector<SignalEvent> loadSignalData(const std::string& filename);
std::vector<SignalEvent> loadActiveData();

