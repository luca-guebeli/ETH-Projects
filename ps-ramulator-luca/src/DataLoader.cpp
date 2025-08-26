#include "DataLoader.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <vector>
#include <algorithm>  // For std::replace

std::vector<SignalEvent> loadSignalData(const std::string& filename) {
    std::vector<SignalEvent> events;
    std::ifstream file(filename);
    std::string line;

    if (!file.is_open()) {
        std::cerr << "Failed to open file: " << filename << std::endl;
        return events;
    }

    while (std::getline(file, line)) {
        std::cout << "Reading line: '" << line << "'" << std::endl;  // Debugging output

        // Remove any carriage return characters
        line.erase(std::remove(line.begin(), line.end(), '\r'), line.end());

        // Replace commas with spaces for easier parsing
        std::replace(line.begin(), line.end(), ',', ' ');

        std::istringstream iss(line);
        SignalEvent event;

        unsigned int field3, field4, field5;
        unsigned long long fieldTimestamp;

        // Try to parse the expected fields
        if (!(iss >> fieldTimestamp >> event.instruction >> field3 >> field4 >> field5)) {
            std::cout << "Malformed line skipped: '" << line << "'" << std::endl;
            continue;
        }

        // Clean up the instruction field
        if (event.instruction.back() == ',') {
            event.instruction = event.instruction.substr(0, event.instruction.length() - 1);
        }
        if (event.instruction.front() == '"' && event.instruction.back() == '"') {
            event.instruction = event.instruction.substr(1, event.instruction.length() - 2);
        }

        // Assign the parsed values
        event.timestamp = fieldTimestamp;

        // Populate the address vector with fields 3 to 6
        event.address = { field3, field4, field5};

        events.push_back(event);
    }

    return events;
}

std::vector<SignalEvent> loadActiveData() {
    std::vector<SignalEvent> events;

    if (signalEvents.empty()) {
        std::cerr << "No events to initialize active events." << std::endl;
        return events;
    }

    lowerBound = 0;

    // Start with the first event in signalEvents
    events.push_back(signalEvents[lowerBound]);

    // Get the timestamp of the first event
    uint64_t startTimestamp = signalEvents[0].timestamp;

    uint64_t timestampRange = 1000; // Set the range

    // Add events as long as the timestamp difference is within the allowed range
    for (size_t i = 1; i < signalEvents.size(); ++i) {
        if (signalEvents[i].timestamp <= startTimestamp + timestampRange) {
            events.push_back(signalEvents[i]);
        }
        else {
            upperBound = i - 1;
            break;  // Stop once the timestamp difference exceeds the range
        }
    }
    return events;
}

std::vector<SignalEvent> selectedEvents;