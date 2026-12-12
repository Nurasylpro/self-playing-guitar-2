#pragma once
#include <Arduino.h>
#include "motion_math.h"
#include "smooth_cruise.h"

namespace pulses {
constexpr int SLIDE_STEP = 32, SLIDE_DIR = 33, SLIDE_EN = 14;
constexpr int PRESS_STEP = 18, PRESS_DIR = 19, PRESS_EN = 23;
constexpr int HOME_PIN = 13;
enum Trigger { NONE, SWITCH_LOW, SWITCH_HIGH, GUARD_HOME };
struct Snapshot { int32_t slide, press; bool running, done, triggered; bool fault=false; };
// Observations of the software feeder, not shaft position or a certified
// peripheral commitment horizon. Durations use unsigned microsecond deltas.
struct Diagnostics {
  uint32_t feedCalls=0, maxServiceGapUs=0, maxFeedRuntimeUs=0;
  uint32_t elapsedMoveUs=0, acceptedThroughUs=0;
  uint32_t acceptedChunks=0, totalChunks=0;
  uint8_t queueEntries[2]={0,0};
  bool stopTimedOut=false;
};
Diagnostics diagnostics();
bool resetDiagnostics(); // Refuses while either axis or the shared plan runs.
bool begin();
Snapshot snapshot();
void setPosition(int32_t slide, int32_t press);
void start(int32_t slide, int32_t press, float seconds, bool slideReverse,
           bool pressReverse, Trigger trigger = GUARD_HOME, const motion::CruisePlan* curve = nullptr);
void stop();
void acknowledge();
const char* errorReason();
}  // namespace pulses
