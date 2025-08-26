#include <vector>
#include "imgui.h"
#include "SignalEvent.h"  // Include the header for SignalEvent structure
#include "SignalVisualizer.h"
#include "Legend.h"


// Declare the external vector of SignalEvent
extern std::vector<SignalEvent> signalEvents;

// Function declaration for the table rendering
void drawTable();
