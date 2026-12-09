// Open this sketch in Arduino IDE: ESP32 Dev Module, USB serial at 115200.
// All implementation tabs must stay in this folder. Upload only when ready to test the guitar.
#include "controller.h"

// Bounded diagnostic formatting uses stack; reserve an explicit loop-task stack.
SET_LOOP_TASK_STACK_SIZE(16384);

void setup() { guitarSetup(); }
void loop() { guitarLoop(); }
