#include "imgui.h"
#include "Legend.h"
#include "SignalEvent.h"

// Function declaration for the Toolbar
bool Toolbar(); 

struct Command {
    const char* command;
    const char* description;
};
