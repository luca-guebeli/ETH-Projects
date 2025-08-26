#pragma once
#include <string>
#include <vector>
#include <cstdint>  // For uint64_t

// Structure to store details of a signal event
struct SignalEvent {
    std::string instruction;  // The instruction associated with the event
    std::vector<uint64_t> address;  // Corrected to be a vector of uint64_t
    uint64_t timestamp;       // Timestamp field from the input data

    // Define equality operator for SignalEvent
    bool operator==(const SignalEvent& other) const {
        return timestamp == other.timestamp &&
            address == other.address &&
            instruction == other.instruction;
    }
};

// Declaration of the global vectors that stores all signal events and the active events
extern std::vector<SignalEvent> signalEvents;
extern std::vector<SignalEvent> activeEvents;
extern std::vector<SignalEvent> selectedEvents;
extern int lowerBound;
extern int upperBound;
extern bool update;