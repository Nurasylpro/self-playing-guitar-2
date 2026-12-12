// USB command controller. No microphone, probing, pitch estimation, or automatic calibration.
#include <Arduino.h>
#include <Preferences.h>
#include <Wire.h>
#include <stdlib.h>
#include <ctype.h>
#include <limits.h>
#include "controller.h"
#include "pulse_engine.h"
#include "pick_servo.h"
#include "songs.h"
#include "bench_platform.h"
#include "bench_as5600.h"
#include "bench_io.h"
#ifndef DIAGNOSTIC_NATIVE
#include <nvs.h>
#endif
#define Serial benchSerial

namespace guitar {
constexpr int MAX_FRET = 12, QUEUE_CAP = 40, BATCH_CAP = MAX_FRET + 4;
constexpr float MIN_DEPTH = -3600, MAX_DEPTH = 3600;
struct Param { const char *key, *group, *label; float val, lo, hi; bool integer; };
enum {
  MM_REV, MAX_TRAVEL, HOME_SPEED, SLIDE_SPEED, SPOOL, PRESS_DEG, PRESS_SPEED, SETTLE,
  SERVO_RANGE, PICK1, PICK2, PICK_SPEED, BPM, SLIDE_REV, PRESS_REV, SLIDE_PPR,
  PRESS_PPR, HOME_BACKOFF, FOLLOW, TOUCH_DEG, SLIDE_ACCEL, PRESS_ACCEL, PICK_FAST, SONG_SPEED, SONG_HOLD,
  SONG_SPACING,SONG_GATE,SONG_PROFILE,SONG_RAMP,ENC_MOVE_DEG,ENC_MOVE_MS,FOLLOW_SPEED,FOLLOW_ACCEL,SLIDE_ENCODER_TOL,PARAM_COUNT
};
Param params[] = {
  {"mmPerRev", "Slide", "Slide mm per motor turn (GT2 20 teeth = 40 mm)", 40, 1, 500, false},
  {"maxTravelMm", "Slide", "Far travel limit (mm from home)", 330, 10, 3000, false},
  {"homeSpeed", "Slide", "Homing top speed (mm/s)", 20, 1, 100, false},
  {"slideSpeed", "Slide", "Slide top speed (mm/s)", 1000, 1, 5000, false},
  {"spoolMm", "Press", "Press spool diameter (converts Wind/Unwind mm to motor turns)", 15.8, 5, 300, false},
  {"pressDeg", "Press", "Press depth beyond neutral, used at every fret (deg)", 0, MIN_DEPTH, MAX_DEPTH, false},
  {"pressSpeed", "Press", "Press stroke top speed (deg/s)", 864, 1, 10000, false},
  {"settleMs", "Press", "Wait after pressing before plucking (ms)", 80, 0, 2000, false},
  {"servoRange", "Pick", "Servo full swing (MG996R = 180 deg)", 180, 90, 360, false},
  {"pickPos1", "Pick", "Pick side 1 (servo deg)", 80, 0, 360, false},
  {"pickPos2", "Pick", "Pick side 2 (servo deg)", 100, 0, 360, false},
  {"pickSpeed", "Pick", "Pick swing speed when maximum-speed mode is off (deg/s)", 2000, 1, 5000, false},
  {"bpm", "Song", "Song tempo (beats/min)", 100, 10, 600, false},
  // Retain the older direction keys and their polarity: pressRev=1 means HIGH winds.
  {"slideRev", "Hardware", "Reverse slide direction (0 or 1)", 0, 0, 1, true},
  {"pressRev", "Hardware", "Press direction (1 = current HIGH winds; 0 = reverse)", 1, 0, 1, true},
  {"slidePPR", "Hardware", "Slide pulses/revolution (MS1/MS2 GND = 1600)", 1600, 200, 51200, true},
  {"pressPPR", "Hardware", "Press pulses/revolution (MS1/MS2 GND = 1600)", 1600, 200, 51200, true},
  {"homeBackoffMm", "Slide", "Home reference beyond switch release (mm)", 3, 0.5f, 50, false},
  {"ropeFollowPct", "Press", "Bowden: slide compensation disabled", 0, 0, 0, false},
  {"touchDeg", "Press", "Touch: rest lightly on string without fretting (deg)", 0, MIN_DEPTH, MAX_DEPTH, false},
  {"slideAccel", "Slide", "Slide peak acceleration limit (mm/s2)", 5712.2, 10, 100000, false},
  {"pressAccel", "Press", "Press peak acceleration limit (deg/s2)", 2000, 10, 200000, false},
  {"pickFast", "Pick", "MG996R maximum-speed pluck (1 = on; 0 = use pickSpeed)", 1, 0, 1, true},
  {"songSpeedPct", "Song", "Song slide/press speed (% of saved limits, 200 = twice as fast)", 100, 50, 200, false},
  {"songHoldMs", "Song", "Audible hold target floor (ms), shortened for short written notes", 120, 20, 5000, false},
  {"songSpacing", "Song", "Spacing (1 = adaptive local gaps, 0 = strict score rhythm)", 1, 0, 1, true},
  {"songGatePct", "Song", "Fretted note hold (%; 100 = connected, 50 = detached)", 100, 10, 100, false},
  {"songProfile", "Song", "Motion shape (1 = smooth cruise, 0 = original quintic)", 1, 0, 1, true},
  {"songRampMs", "Song", "Smooth-cruise acceleration ramp (ms)", 80, 20, 250, false},
  {"encMoveDeg", "Encoder", "Song shaft error limit while moving (deg; settled checks stay 10/20)", 60, 20, 90, false},
  {"encMoveMs", "Encoder", "Moving error must exceed the limit for this long (ms)", 100, 20, 500, true},
  {"followSpeed", "Press", "Rope following speed cap (deg/s; limited by pressSpeed)", 864, 1, 20000, false},
  {"followAccel", "Press", "Rope following acceleration cap (deg/s2; limited by pressAccel)", 2000, 10, 1000000, false},
  {"slideEncTolMm", "Encoder", "Stopped slide shaft error limit (mm)", 1.0f, .1f, 10, false}
};
static_assert(sizeof(params) / sizeof(params[0]) == PARAM_COUNT, "parameter table");
BenchPreferences prefs;
#include "bench_storage.h"
void benchReadPress();
void benchInit();
void benchPeriodic();
void benchOnHome();
void benchOnHomeStart();
bool benchReady();
bool benchAllowSlideCompletion();
void benchOnStop();
extern bool benchMoveHasSlide,benchStorageOk,benchFault,benchManualPick;
extern const char* benchFaultReason;
void benchPressReferenceChanged();
float fretMm[MAX_FRET + 1], fretPress[MAX_FRET + 1], fretTrim[MAX_FRET + 1];
bool homed = false, neutral = false, motorOn[3] = {true, true, true}, engineOk = false, pickOk = false;
PickServo pick(26);

constexpr int MOTION_KEYS=7;
const int motionKeys[MOTION_KEYS]={SLIDE_SPEED,SLIDE_ACCEL,PRESS_SPEED,PRESS_ACCEL,FOLLOW_SPEED,FOLLOW_ACCEL,SONG_SPEED};
bool motionTrialActive=false,motionTrialFaulted=false,motionTrialWasBusy=false;
int motionTrialKind=0,motionPassed=0;uint32_t motionTrialAt=0,motionTrialStarted=0,motionTrialLastMs=0,motionCandidateKey=0;
float motionBefore[MOTION_KEYS],motionCandidate[MOTION_KEYS],motionTrialPeak=0,motionTrialHomeError=NAN;

float cfg(int i) { return params[i].val; }
float slideStepsPerMm() { return cfg(SLIDE_PPR) / cfg(MM_REV); }
float pressStepsPerDeg() { return cfg(PRESS_PPR) / 360.0f; }
float degPerRopeMm() { return 360.0f / (PI * cfg(SPOOL)); }
float slideMm() { return pulses::snapshot().slide / slideStepsPerMm(); }
void ok(const String& s) { Serial.println("OK " + s); }
void err(const String& s) { Serial.println("ERR " + s); }
bool validParam(int i, float v) {
  return isfinite(v) && v >= params[i].lo && v <= params[i].hi && (!params[i].integer || v == roundf(v));
}

int32_t ropeSteps(float mm, float off) {
  // Bowden outer sheath is fixed at both ends: slide travel must never drive the spool.
  (void)mm;
  float deg = off;
  return lroundf(deg * pressStepsPerDeg());
}

float offsetDeg() {
  auto s = pulses::snapshot();
  return (s.press - ropeSteps(s.slide / slideStepsPerMm(), 0)) / pressStepsPerDeg();
}
// Bowden: the sheath carries carriage travel, so one press depth serves every fret.
// Older per-fret depths stay in storage but are no longer used.
float pressAt(int) { return cfg(PRESS_DEG); }
int fretHere() {
  for (int n = 1; n <= MAX_FRET; ++n)
    if (isfinite(fretMm[n]) && fabsf(fretMm[n] - slideMm()) < 0.5f) return n;
  return 0;
}

void saveFloat(const char* space, int n, float value) {
  prefs.begin(space, false);
  // A stored NaN is a tombstone: clearing a modern fret never resurrects old steps.
  prefs.putFloat(String(n).c_str(), value);
  prefs.end();
}

void saveParam(int i) {
  prefs.begin("guitar", false); prefs.putFloat(params[i].key, cfg(i)); prefs.end();
}

void loadSettings() {
  prefs.begin("guitar", true);
  for (int i = 0; i < PARAM_COUNT; ++i) {
    float value = prefs.getFloat(params[i].key, cfg(i));
    if (validParam(i, value)) params[i].val = value;
    else Serial.printf("WARN invalid stored setting %s: using default; stored value kept\n", params[i].key);
  }
  prefs.end();
  bool anyModernKey = false;
  prefs.begin("fretmm", true);
  for (int n = 1; n <= MAX_FRET; ++n) {
    anyModernKey |= prefs.isKey(String(n).c_str());
    fretMm[n] = prefs.getFloat(String(n).c_str(), NAN);
    if (!isfinite(fretMm[n]) || fretMm[n] < 0 || fretMm[n] > 3000) fretMm[n] = NAN;
  }
  prefs.end();
  if (!anyModernKey) {
    prefs.begin("frets", true);
    for (int n = 1; n <= MAX_FRET; ++n) {
      int32_t steps = prefs.getLong(String(n).c_str(), INT32_MAX);
      if (steps != INT32_MAX) {
        float mm = fabsf(steps / slideStepsPerMm());
        if (isfinite(mm) && mm <= 3000) fretMm[n] = mm;
      }
    }
    prefs.end();
    for (int n = 1; n <= MAX_FRET; ++n) saveFloat("fretmm", n, fretMm[n]);
  }
  prefs.begin("fdepth", true);
  for (int n = 1; n <= MAX_FRET; ++n) {
    fretPress[n] = prefs.getFloat(String(n).c_str(), NAN);
    if (!isfinite(fretPress[n]) || fretPress[n] < MIN_DEPTH || fretPress[n] > MAX_DEPTH) fretPress[n] = NAN;
  }
  prefs.end();
  prefs.begin("trim", true);
  for (int n = 1; n <= MAX_FRET; ++n) {
    fretTrim[n] = prefs.getFloat(String(n).c_str(), NAN);
    if (!isfinite(fretTrim[n]) || fabsf(fretTrim[n]) > MAX_DEPTH) fretTrim[n] = NAN;
  }
  prefs.end();
  fretMm[0] = fretPress[0] = fretTrim[0] = NAN;
}

// One-time, restart-safe requested origin migration: preserve physical fret spots.
// The pending marker is committed only after the complete old-position snapshot.
bool migrateBackoffToSix(){
  BenchPreferences journal;
  if(!journal.begin("origin6",false))return false;
  auto fail=[&](){journal.end();return false;};
  if(journal.getFloat("done",0)==1){journal.end();return true;}
  if(journal.getFloat("pending",0)!=1){
    float old=cfg(HOME_BACKOFF);
    for(int n=1;n<=MAX_FRET;++n){float shifted=fretMm[n]+old-6;
      if(isfinite(fretMm[n])&&(!isfinite(shifted)||shifted<0||shifted>cfg(MAX_TRAVEL)))return fail();}
    if(journal.putFloat("old",old)!=sizeof(float)||journal.putFloat("new",6)!=sizeof(float))return fail();
    for(int n=1;n<=MAX_FRET;++n)if(journal.putFloat(String(n).c_str(),fretMm[n])!=sizeof(float))return fail();
    if(journal.putFloat("pending",1)!=sizeof(float))return fail();
  }
  float old=journal.getFloat("old",NAN),target=journal.getFloat("new",NAN),shifted[MAX_FRET+1];
  if(!isfinite(old)||old<.5f||old>50||target!=6)return fail();
  for(int n=1;n<=MAX_FRET;++n){
    if(!journal.isKey(String(n).c_str()))return fail();
    float original=journal.getFloat(String(n).c_str(),NAN);shifted[n]=isfinite(original)?original+old-target:NAN;
    if(isfinite(shifted[n])&&(shifted[n]<0||shifted[n]>cfg(MAX_TRAVEL)))return fail();
  }
  if(!prefs.begin("fretmm",false))return fail();
  for(int n=1;n<=MAX_FRET;++n)if(prefs.putFloat(String(n).c_str(),shifted[n])!=sizeof(float)){prefs.end();return fail();}
  prefs.end();
  if(!prefs.begin("guitar",false))return fail();
  bool saved=prefs.putFloat("homeBackoffMm",target)==sizeof(float);prefs.end();if(!saved)return fail();
  if(journal.putFloat("done",1)!=sizeof(float))return fail();
  journal.end();params[HOME_BACKOFF].val=target;
  for(int n=1;n<=MAX_FRET;++n)fretMm[n]=shifted[n];
  ok("Home backoff = 6 mm; saved fret coordinates shifted by "+String(old-target,1)+" mm once");
  return true;
}

// Encoder values are session references. Lost I2C samples during motion invalidate unwrapping;
// they never modify fret depths, trims, or any persistent setting.
float encTotal = 0, encLast = -1, encZero = 0;
// Press command (steps) at the moment of the newest encoder sample. Comparing a
// sample with the command of that same moment, not with "now", removes the
// read-age lag (up to ~4 ms), which at fast press speeds looked like real error.
int32_t encCmdSteps = 0;
int encSign = 0;
bool encOk = false, encValid = false;
uint32_t encAt = 0, moveEnd = 0;

float encRaw() {
  Wire.beginTransmission(0x36); Wire.write(0x0C);
  if (Wire.endTransmission(false)) return -1;
  if (Wire.requestFrom(uint8_t(0x36), size_t(2)) != 2) return -1;
  int hi = Wire.read(), lo = Wire.read();
  return (((hi & 15) << 8) | lo) * (360.0f / 4096);
}

void encUpdate() { benchReadPress(); }

float encDeg() { return encSign * (encTotal - encZero); }
float encError() { return encCmdSteps / pressStepsPerDeg() - encDeg(); }

enum MoveKind { ABSOLUTE, TENSION, CORRECTION };
struct Move { int32_t slide, press; MoveKind kind; };
Move queue[QUEUE_CAP], activeMove{};
int qHead = 0, qCount = 0;
bool active = false;
int32_t activePressStart = 0;

bool busy() { return active || qCount; }
Move planned() {
  if (qCount) return queue[(qHead + qCount - 1) % QUEUE_CAP];
  if (active) return {activeMove.slide, activeMove.kind == ABSOLUTE ? activeMove.press : activePressStart, ABSOLUTE};
  auto s = pulses::snapshot(); return {s.slide, s.press, ABSOLUTE};
}

bool enqueue(const Move* moves, int count) {
  if (count + qCount > QUEUE_CAP) { err("motion queue full: wait or STOP"); return false; }
  for (int i = 0; i < count; ++i) { queue[(qHead + qCount) % QUEUE_CAP] = moves[i]; ++qCount; }
  return true;
}

struct AxisLimits { float slideSpeed, pressSpeed, slideAccel, pressAccel; };
AxisLimits limitsFor(const Move& from,const Move& to,bool home=false,float scale=1){
  // FOLLOW_* may restrict a rope-following move, but cannot raise the measured
  // press-shaft limits. Both movements use the actual axis deltas below, so
  // spool geometry, follower percentage and saved trim slopes are included.
  bool follows=false; // Bowden has no slide-following spool motion.
  float pv=cfg(PRESS_SPEED),pa=cfg(PRESS_ACCEL);
  if(follows){pv=std::min(pv,cfg(FOLLOW_SPEED));pa=std::min(pa,cfg(FOLLOW_ACCEL));}
  return {home?cfg(HOME_SPEED):std::min(cfg(SLIDE_SPEED)*scale,params[SLIDE_SPEED].hi),
    std::min(pv*scale,params[PRESS_SPEED].hi),
    std::min(cfg(SLIDE_ACCEL)*scale*scale,params[SLIDE_ACCEL].hi),
    std::min(pa*scale*scale,params[PRESS_ACCEL].hi)};
}
motion::CruisePlan cruiseFor(const Move& from,const Move& to,float scale){
  auto l=limitsFor(from,to,false,scale);
  return motion::cruise(to.slide-from.slide,to.press-from.press,slideStepsPerMm(),pressStepsPerDeg(),
    l.slideSpeed,l.pressSpeed,l.slideAccel,l.pressAccel,cfg(SONG_RAMP));
}
// A press stroke (slide stays put) always takes the fastest trapezoid at the
// press's own limits; the slide settings and the S-curve ramp never apply to it.
motion::CruisePlan planFor(const Move& from,const Move& to,float scale,bool shaped){
  if(to.slide==from.slide&&to.press!=from.press){
    auto l=limitsFor(from,to,false,scale);
    return motion::trapezoid(to.press-from.press,pressStepsPerDeg(),l.pressSpeed,l.pressAccel);
  }
  return shaped?cruiseFor(from,to,scale):motion::CruisePlan{};
}
float moveTime(const Move& from,const Move& to,bool home=false,float scale=1,bool cruiseShape=false){
  if(!home){auto curve=planFor(from,to,scale,cruiseShape);if(curve.count)return curve.seconds;}
  auto l=limitsFor(from,to,home,scale);
  return motion::duration(to.slide-from.slide,to.press-from.press,slideStepsPerMm(),pressStepsPerDeg(),
    l.slideSpeed,l.pressSpeed,l.slideAccel,l.pressAccel);
}

// Bowden: the sheath rides with the carriage, so travel never changes cable
// length. Every slide is one uninterrupted move after the finger lifts.
// rest: finger depth while sliding (0 = up; songs use Touch between fretted notes).
int planGoto(Move from, float mm, Move* moves, float rest = 0) {
  int count = 0;
  moves[count++] = {from.slide, ropeSteps(0, rest), ABSOLUTE}; // finger up (or to Touch) before any travel
  int32_t target = std::min(int32_t(lroundf(mm * slideStepsPerMm())), int32_t(floorf(cfg(MAX_TRAVEL) * slideStepsPerMm())));
  moves[count++] = {target, ropeSteps(0, rest), ABSOLUTE};
  return count;
}

bool enqueueGoto(float mm, float depth = NAN, float rest = 0) {
  Move moves[BATCH_CAP]; int n = planGoto(planned(), mm, moves, rest);
  if (isfinite(depth)) {
    Move press = moves[n - 1]; press.press = ropeSteps(press.slide / slideStepsPerMm(), depth);
    moves[n++] = press;
  }
  return enqueue(moves, n);
}
bool fingerTo(float off) {
  Move m = planned(); m.press = ropeSteps(m.slide / slideStepsPerMm(), off); m.kind = ABSOLUTE;
  return enqueue(&m, 1);
}

enum HomeState { H_IDLE, H_PREP, H_SEEK, H_LEAVE, H_FINE_SEEK, H_FINE_LEAVE, H_BACK };
HomeState homeState = H_IDLE;
bool homeFollow = false;
int32_t homeEnd = 0;
uint32_t switchSince = 0;
bool switchTiming = false;
enum NeutralState { Z_IDLE, Z_FORWARD, Z_FORWARD_WAIT, Z_RETURN, Z_RETURN_WAIT };
NeutralState neutralState = Z_IDLE;
uint32_t neutralAt = 0;
float neutralStart = 0, neutralMoved = 0;
bool neutralSamplesGood = true;
enum SongState { SG_IDLE, SG_WAIT, SG_MOVE, SG_SLIDE, SG_PRESS_WAIT, SG_PRESS, SG_SETTLE, SG_READY, SG_END, SG_MUTE, SG_RELEASE };
float songRest = 0; // finger depth between the release and the next press (0 or Touch)
// Two strings, one board each. D4 jumper: open = string 1, to GND = string 2.
// D25 is the shared start wire: string 1 drives it, string 2 listens. A synced
// song (ARM) waits, first note ready, for one pulse; both boards start their beat
// clock SYNC_LEAD_MS after that same edge.
constexpr int STRING_ID_PIN = 4, SYNC_PIN = 25;
constexpr uint32_t SYNC_PULSE_MS = 50, SYNC_LEAD_MS = 300, SYNC_WAIT_MS = 30000;
int stringId = 1;
bool songSync = false, syncReady = false, syncStarted = false, songStrict = false;
uint32_t syncReadyAt = 0, syncStartMs = 0, syncPulseEnd = 0;
volatile bool syncEdge = false;
volatile uint32_t syncEdgeMs = 0;
float songLeadMs = 0; // rest before this string's first note
SongState songState = SG_IDLE;
const Note* song = nullptr;
int songIdx = 0, songLen = 0, heldFret = -1, songNum = 0;
float songBpm = 100;
uint32_t tNext = 0, tPrep = 0, tSettle = 0;
bool beatStarted = false;
int32_t lateLast = 0, lateMax = 0;
uint32_t songEpoch = 0, lastPluckAt = 0, releaseAt = 0;
double songBeats = 0;
double songElapsedMs=0;
float requestedBpm = 100, limitBpm = 0, songEncoderPeak = 0, noteEncoderPeak = 0, encoderAlertError = 0;
int limitingNote = -1, backgroundFret = 0, encoderBand = 0;
float limitingPrepMs = 0;
bool backgroundPending = false, backgroundMoving = false, releaseObserved = false;
bool scheduleTooLong=false;
uint32_t encoderBandSince = 0;
int encoderCandidate = 0;
bool encoderFaultValid=false;
float encoderFaultError=0,encoderFaultCommand=0,encoderFaultMeasured=0;
const char* songPhase = "idle";
constexpr int MAX_SONG_NOTES=128;
float songSlots[MAX_SONG_NOTES],songNominalSlots[MAX_SONG_NOTES];
uint32_t songAddedMs=0,songTotalMs=0;
int songGapCount=0;
uint32_t finalReleaseAt=0;

// Pending wrong-direction check for the last press move (see pressCheckFinish).
struct PressCheck { bool pending = false, ended = false; float startEnc = 0, commandDeg = 0, windMm = NAN; uint32_t endMs = 0; };
PressCheck pressCheck;
float pendingWindMm = NAN;
void stopAll() {
  benchOnStop();
  pressCheck.pending = false; pendingWindMm = NAN;
  if(motionTrialActive)motionTrialFaulted=true;
  pulses::stop();
  auto s = pulses::snapshot();
  if (active && activeMove.kind != ABSOLUTE) {
    int32_t delta = s.press - activePressStart;
    pulses::setPosition(s.slide, activePressStart); encCmdSteps -= delta;
    if (activeMove.kind == TENSION && encValid) encZero += encSign * delta / pressStepsPerDeg();
  }
  if (homeState != H_IDLE) homed = false; // Bowden: the press reference is unaffected
  if (neutralState != Z_IDLE) neutral = encValid = false;
  active = false; qHead = qCount = 0;
  homeState = H_IDLE; neutralState = Z_IDLE; songState = SG_IDLE;
  backgroundPending = backgroundMoving = false; songPhase = "idle";
  pick.stop(); motorOn[2] = pick.enabled(); heldFret = -1;
}

// Wrong-direction check. After every press move of 3 deg or more, the press
// encoder must show the shaft turned the commanded way. A floating or noisy DIR
// line, a driver fault or a blocked finger stops both motors here.
void pressCheckStart(int32_t fromSteps, int32_t toSteps) {
  pressCheck = PressCheck{};
  pressCheck.pending = encOk; pressCheck.startEnc = encTotal;
  pressCheck.commandDeg = (toSteps - fromSteps) / pressStepsPerDeg();
  pressCheck.windMm = pendingWindMm; pendingWindMm = NAN;
}
// Returns false when it stopped the machine.
bool pressCheckFinish() {
  if (!pressCheck.pending) return true;
  PressCheck c = pressCheck; pressCheck.pending = false;
  if (!encOk) return true; // the encoder fault itself is reported elsewhere
  float shaft = encTotal - c.startEnc, along = encSign * shaft;
  if (isfinite(c.windMm)) {
    if (encSign) Serial.printf("INFO %s %+.2f mm: commanded %+.1f deg, shaft %+.1f deg\n", c.windMm >= 0 ? "Wind" : "Unwind", c.windMm, c.commandDeg, along);
    else Serial.printf("INFO %s %+.2f mm: commanded %+.1f deg, shaft moved %.1f deg (direction is checked after Set neutral)\n", c.windMm >= 0 ? "Wind" : "Unwind", c.windMm, c.commandDeg, fabsf(shaft));
  }
  if (!encSign || fabsf(c.commandDeg) < 3) return true;
  float progress = c.commandDeg > 0 ? along : -along;
  if (progress >= 0.25f * fabsf(c.commandDeg)) return true;
  bool wrongWay = progress < -1.5f;
  stopAll(); neutral = encValid = false; encSign = 0; // the next Set neutral re-learns the encoder direction
  char text[220];
  snprintf(text, sizeof(text), wrongWay ?
    "press motor turned the wrong way: commanded %+.1f deg, shaft %+.1f deg; check DIR (GPIO 19), ground and the driver, then Set neutral" :
    "press motor did not turn: commanded %+.1f deg, shaft %+.1f deg; check the motor wires, driver and that the finger is not blocked, then Set neutral",
    c.commandDeg, along);
  err(text);
  return false;
}
void pressCheckTick() {
  if (pressCheck.pending && pressCheck.ended && millis() - pressCheck.endMs >= 30) pressCheckFinish();
}

void motionTick() {
  auto s = pulses::snapshot();
  static bool pulseFaultReported=false;
  if(s.fault){if(!pulseFaultReported){String reason=pulses::errorReason();benchFault=true;benchFaultReason=pulses::errorReason();stopAll();homed=neutral=encValid=false;err("FastAccelStepper trajectory stopped: "+reason+"; Home and Set neutral again");pulseFaultReported=true;}return;}
  pulseFaultReported=false;
  if (active && s.done) {
    if(!s.triggered&&!benchAllowSlideCompletion())return;
    if (s.triggered) {
      stopAll(); homed = false;
      err("unexpected home switch: stopped both motors; Home again");
      return;
    }
    if (activeMove.kind != ABSOLUTE) {
      pulses::setPosition(s.slide, activePressStart); encCmdSteps -= s.press - activePressStart;
      if (activeMove.kind == TENSION && encValid)
        encZero += encSign * (s.press - activePressStart) / pressStepsPerDeg();
    }
    active = false; pulses::acknowledge(); moveEnd = millis();
    if (pressCheck.pending && !pressCheck.ended) { pressCheck.ended = true; pressCheck.endMs = millis(); }
  }
  if (active || (homeState != H_IDLE && homeState != H_PREP)) return;
  // Discard zero-distance moves without adding artificial delays to repeated notes.
  while (qCount) {
    Move m = queue[qHead]; qHead = (qHead + 1) % QUEUE_CAP; --qCount;
    s = pulses::snapshot(); Move from{s.slide, s.press, ABSOLUTE};
    bool shaped=cfg(SONG_PROFILE);
    float scale=songState==SG_IDLE?1:cfg(SONG_SPEED)/100;
    auto curve=planFor(from,m,scale,shaped);
    float duration = curve.count?curve.seconds:moveTime(from,m,false,scale);
    if (!duration) continue;
    if (m.press != s.press) { if (!pressCheckFinish()) return; pressCheckStart(s.press, m.press); }
    activeMove = m; activePressStart = s.press; active = true;benchMoveHasSlide=m.slide!=s.slide;
    pulses::start(m.slide, m.press, duration, cfg(SLIDE_REV), !cfg(PRESS_REV),pulses::GUARD_HOME,curve.count?&curve:nullptr);
    return;
  }
}

bool exclusiveIdle() { return !busy() && homeState == H_IDLE && neutralState == Z_IDLE && songState == SG_IDLE; }
bool needReady(bool needNeutral, bool allowQueue = true) {
  if(!benchReady())return false;
  if (!engineOk || !motorOn[0] || !motorOn[1]) { err("slide and press motors must be on"); return false; }
  if (!homed) { err("home first"); return false; }
  if (needNeutral && (!neutral || !encValid)) { err("set the rope tension and Set neutral with a valid encoder reference first"); return false; }
  if (homeState != H_IDLE || neutralState != Z_IDLE || songState != SG_IDLE || (!allowQueue && busy())) {
    err("busy: wait or STOP first"); return false;
  }
  return true;
}

bool stableSwitch(bool expected) {
  if ((digitalRead(pulses::HOME_PIN) == LOW) != expected) { switchTiming = false; return false; }
  if (!switchTiming) { switchSince = millis(); switchTiming = true; }
  return millis() - switchSince >= 5;
}

void homeMoveTo(int32_t target, pulses::Trigger trigger) {
  auto s = pulses::snapshot();
  int32_t press = s.press; // Home never moves the press motor
  Move from{s.slide, s.press, ABSOLUTE}, to{target, press, ABSOLUTE};
  auto limits=limitsFor(from,to,true);
  limits.slideAccel=std::min(limits.slideAccel,1000.0f);
  if(homeState==H_FINE_SEEK||homeState==H_FINE_LEAVE)limits.slideSpeed=std::min(limits.slideSpeed,2.0f);
  float duration=motion::duration(to.slide-from.slide,to.press-from.press,slideStepsPerMm(),pressStepsPerDeg(),limits.slideSpeed,limits.pressSpeed,limits.slideAccel,limits.pressAccel);
  pulses::start(target, press, duration, cfg(SLIDE_REV), !cfg(PRESS_REV), trigger);
}

void homeFail(const String& why) { stopAll(); homed = false; err(why); }

void homeTick() {
  if (homeState == H_IDLE) return;
  auto s = pulses::snapshot();
  if (homeState == H_PREP) {
    if (busy()) return;
    homed = false;
    homeEnd = s.slide - lroundf((cfg(MAX_TRAVEL) + 50) * slideStepsPerMm());
    homeState = H_SEEK; switchTiming = false;
    homeMoveTo(homeEnd, pulses::SWITCH_LOW);
    return;
  }
  if (s.running) return;
  if (homeState == H_SEEK || homeState == H_LEAVE || homeState == H_FINE_SEEK || homeState == H_FINE_LEAVE) {
    bool wanted = homeState == H_SEEK || homeState == H_FINE_SEEK;
    if (!s.triggered) { homeFail(wanted ? "no home switch found within travel limit" : "home switch stays pressed"); return; }
    if ((digitalRead(pulses::HOME_PIN) == LOW) != wanted) {
      // Bounce: continue toward the original, bounded endpoint.
      switchTiming = false;
      if (s.slide == homeEnd) { homeFail("unstable home switch at travel limit"); return; }
      homeMoveTo(homeEnd, wanted ? pulses::SWITCH_LOW : pulses::SWITCH_HIGH);
      return;
    }
    if (!stableSwitch(wanted)) return;
    switchTiming = false;
    if(homeState==H_LEAVE){
      homeState=H_FINE_SEEK;homeEnd=s.slide-lroundf(10*slideStepsPerMm());
      ok("Home: slow final approach (up to 2 mm/s)");homeMoveTo(homeEnd,pulses::SWITCH_LOW);return;
    }
    if (wanted) {
      bool fine=homeState==H_FINE_SEEK;
      homeState = fine?H_FINE_LEAVE:H_LEAVE;
      homeEnd = s.slide + lroundf(50 * slideStepsPerMm());
      homeMoveTo(homeEnd, pulses::SWITCH_HIGH);
    } else {
      if(motionTrialActive)motionTrialHomeError=s.slide/slideStepsPerMm()+cfg(HOME_BACKOFF);
      homeState = H_BACK;
      ok("Home: backoff " + String(cfg(HOME_BACKOFF),1) + " mm from switch release");
      homeMoveTo(s.slide + lroundf(cfg(HOME_BACKOFF) * slideStepsPerMm()), pulses::NONE);
    }
    return;
  }
  if (digitalRead(pulses::HOME_PIN) == LOW) { homeFail("home switch pressed again during backoff"); return; }
  pulses::setPosition(0, s.press); pulses::acknowledge();
  homeState = H_IDLE; homed = true; moveEnd = millis();
  benchOnHome();
  ok(neutral ? "home = 0 mm; finger up, neutral retained" : "home = 0 mm. Wind / Unwind, then Set neutral");
}

void cmdHome() {
  if (!engineOk || !motorOn[0]) { err("the slide motor is off"); return; }
  if (!exclusiveIdle()) { err("busy: STOP first"); return; }
  benchOnHomeStart();
  // Bowden: Home keeps Neutral. A known neutral only lets the finger lift first.
  homeFollow = neutral && encValid && motorOn[1];
  if (homeFollow && homed) enqueueGoto(0); // finger up, then travel quickly to 0 before seeking
  else {
    // An unhomed coordinate is arbitrary; retries must not accumulate large negative counts.
    auto s = pulses::snapshot(); pulses::setPosition(0, s.press);
    if (homeFollow) fingerTo(0);
  }
  homeState = H_PREP;
  ok(homeFollow ? "homing; lifting before travel" : "homing; finger must be up before the first Home");
}

void finishNeutral() {
  auto s = pulses::snapshot();
  int32_t reference = ropeSteps(s.slide / slideStepsPerMm(), 0);
  pulses::setPosition(s.slide, reference); encCmdSteps += reference - s.press;
  encZero = encTotal - encSign * reference / pressStepsPerDeg();
  neutral = encValid = true; neutralState = Z_IDLE;
  benchPressReferenceChanged();
  encoderBand=encoderCandidate=0;encoderAlertError=0;encoderFaultValid=false;
  moveEnd = millis();
  ok("neutral set");
}

void cmdNeutral() {
  motionPassed=0;
  if (!needReady(false, false)) return;
  encUpdate();
  if (!encOk) { err("encoder does not answer (SDA 21, SCL 22)"); return; }
  if (encSign != 0) { finishNeutral(); return; }
  neutral = encValid = false;
  neutralStart = encTotal; neutralSamplesGood = true;
  auto s = pulses::snapshot();
  Move m{s.slide, s.press + int32_t(lroundf(20 * pressStepsPerDeg())), ABSOLUTE};
  enqueue(&m, 1); neutralState = Z_FORWARD;
  ok("setting neutral: checking encoder direction; STOP remains available");
}

void neutralTick() {
  if (neutralState == Z_IDLE) return;
  if (!encOk) neutralSamplesGood = false;
  if (busy()) return;
  if (neutralState == Z_FORWARD) { neutralAt = millis(); neutralState = Z_FORWARD_WAIT; return; }
  if (neutralState == Z_FORWARD_WAIT) {
    if (millis() - neutralAt < 40) return;
    encUpdate(); neutralMoved = encTotal - neutralStart;
    auto s = pulses::snapshot();
    Move m{s.slide, s.press - int32_t(lroundf(20 * pressStepsPerDeg())), ABSOLUTE};
    enqueue(&m, 1); neutralState = Z_RETURN;
    return;
  }
  if (neutralState == Z_RETURN) { neutralAt = millis(); neutralState = Z_RETURN_WAIT; return; }
  if (millis() - neutralAt < 150) return;
  encUpdate(); neutralState = Z_IDLE;
  if (!neutralSamplesGood || !encOk || fabsf(neutralMoved) < 10 || fabsf(neutralMoved) > 30 ||
      fabsf(encTotal - neutralStart) > 3) {
    err("encoder direction/return check failed; check magnet and rope, then Set neutral"); return;
  }
  encSign = neutralMoved > 0 ? 1 : -1;
  finishNeutral();
}

void pluck(bool forceFast = false) {
  float a = cfg(PICK1), b = cfg(PICK2), t = pick.target();
  float target = fabsf(t - b) < fabsf(t - a) ? a : b;
  if (forceFast || cfg(PICK_FAST)) pick.moveFullSpeed(target);
  else pick.moveTo(target, cfg(PICK_SPEED));
}

#include "song_player.h"

void cmdGoto(float mm, float depth = NAN) {
  if (!needReady(true)) return;
  if (mm < 0 || mm > cfg(MAX_TRAVEL)) { err("position outside slide travel limit"); return; }
  if (!isnan(depth) && (depth < MIN_DEPTH || depth > MAX_DEPTH)) { err("invalid press depth"); return; }
  if (!enqueueGoto(mm, depth)) return;
  heldFret = -1;
  ok("going to " + String(mm, 1) + " mm");
}

void cmdFinger(float deg) {
  if (!needReady(true)) return;
  if (deg < MIN_DEPTH || deg > MAX_DEPTH) { err("press depth outside -3600 to 3600 deg"); return; }
  if (!fingerTo(deg)) return;
  heldFret = -1;
  ok("finger to " + String(deg, 1) + " deg");
}

void cmdSet(const char* key, float value) {
  if (!exclusiveIdle() || pick.isRunning()) { err("wait until motion and playback finish before saving settings"); return; }
  int i = 0;
  while (i < PARAM_COUNT && strcmp(params[i].key, key)) ++i;
  if (i == PARAM_COUNT) { err("unknown setting"); return; }
  if (!validParam(i, value)) { err("setting outside valid range"); return; }
  if ((i == PICK1 || i == PICK2) && value > cfg(SERVO_RANGE)) { err("pick position exceeds servo range"); return; }
  if (i == SERVO_RANGE && (cfg(PICK1) > value || cfg(PICK2) > value || pick.target() > value)) {
    err("servo range must include the saved and current pick positions"); return;
  }
  if (i == MAX_TRAVEL && homed && value < slideMm()) { err("far limit cannot be closer than the current slide position"); return; }
  // New press pulley: keep the same cable (finger) travel for the saved depths,
  // so a bigger pulley never pulls the old number of degrees of extra cable.
  float spoolRatio = i == SPOOL ? cfg(SPOOL) / value : 1;
  if (spoolRatio != 1 && (!validParam(PRESS_DEG, cfg(PRESS_DEG) * spoolRatio) || !validParam(TOUCH_DEG, cfg(TOUCH_DEG) * spoolRatio))) {
    err("press depth would leave its range with this pulley; lower the depth first"); return;
  }
  params[i].val = value; saveParam(i);
  if (spoolRatio != 1) {
    for (int k : {PRESS_DEG, TOUCH_DEG}) { params[k].val = roundf(cfg(k) * spoolRatio * 10) / 10; saveParam(k); }
    neutral = false;
    Serial.printf("INFO new pulley: press depth now %.1f deg, touch %.1f deg (same cable travel); Set neutral again, then rerun the speed test\n", cfg(PRESS_DEG), cfg(TOUCH_DEG));
  }
  if (i == SERVO_RANGE) pick.configure(value);
  if (i == SLIDE_REV || i == SLIDE_PPR || i == MM_REV || i == HOME_BACKOFF) homed = false;
  if (i == PRESS_REV || i == PRESS_PPR) neutral = false;
  if (!neutral) { encValid = false; encSign = 0; }
  ok(String(key) + " = " + String(value, 3));
}

void setFret(int n, float mm) {
  if (!exclusiveIdle()) { err("wait until movement finishes before saving fret positions"); return; }
  if (n < 1 || n > MAX_FRET || (!isnan(mm) && (mm < 0 || mm > cfg(MAX_TRAVEL)))) {
    err("fret must be 1 to 12 and within the travel limit"); return;
  }
  fretMm[n] = isnan(mm) ? NAN : roundf(mm * 10) / 10;
  saveFloat("fretmm", n, fretMm[n]);
  ok("fret " + String(n) + (isnan(mm) ? " cleared" : " = " + String(fretMm[n], 1) + " mm"));
}

void setEnable(int motor, bool on) {
  if(motor==2){motorOn[2]=on&&pickOk;pick.enable(motorOn[2]);return;}
  stopAll();
  motorOn[motor] = on && (motor == 2 ? pickOk : engineOk);
  if (motor == 0) {
    digitalWrite(pulses::SLIDE_EN, motorOn[0] ? LOW : HIGH);
    if (!on) homed = neutral = encValid = false;
  } else if (motor == 1) {
    digitalWrite(pulses::PRESS_EN, motorOn[1] ? LOW : HIGH);
    if (!on) neutral = encValid = false;
  } else pick.enable(motorOn[2]);
}

#include "motion_trial.h"
#include "bench_runtime.h"

#ifndef DIAGNOSTIC_NATIVE
void IRAM_ATTR syncIsr() { syncEdgeMs = millis(); syncEdge = true; }
#endif
void syncPulse() {
  digitalWrite(SYNC_PIN, HIGH); syncEdgeMs = millis(); syncEdge = true; syncPulseEnd = syncEdgeMs + SYNC_PULSE_MS;
}
// Lowers the leader's pulse, and accepts an edge: string 2 checks the line is
// still high 2 ms later, so a short spike on the wire never starts a song.
void syncTick() {
  if (stringId == 1 && syncPulseEnd && int32_t(millis() - syncPulseEnd) >= 0) { digitalWrite(SYNC_PIN, LOW); syncPulseEnd = 0; }
  if (!syncEdge) return;
  uint32_t edge = syncEdgeMs;
  if (stringId == 2) {
    if (millis() - edge < 2) return;
    if (digitalRead(SYNC_PIN) != HIGH) { syncEdge = false; Serial.println("WARN sync wire: ignored a pulse shorter than 2 ms (noise?)"); return; }
  }
  syncEdge = false;
  bool waiting = songSync && syncReady && !syncStarted && songState != SG_IDLE;
  if (waiting) { syncStarted = true; syncStartMs = edge; Serial.printf("OK sync start string %d\n", stringId); }
  else if (stringId == 2) Serial.println("INFO sync pulse received on string 2");
}

// PLAY n [bpm]: this string's part starts on its own. ARM n bpm: synced, waits for GO.
void cmdPlay(int n, const char* bpmToken, bool sync = false) {
  if (!needReady(true, false)) return;
  if (!motorOn[2]) { err("pick servo is off"); return; }
  if (n < 1 || n > SONG_COUNT) { err("no such song"); return; }
  // Rests are folded into timing here; playNotes holds the notes actually played.
  static Note playNotes[MAX_SONG_NOTES];
  float lead = 0;
  int count = compilePart(SONGS[n - 1], stringId, playNotes, MAX_SONG_NOTES, lead);
  if (count < 0) { err("song has too many notes"); return; }
  const SongInfo selected{SONGS[n - 1].name, playNotes, count};
  if (!selected.len) { err("string " + String(stringId) + " has no notes in this song"); return; }
  for (int i = 0; i < selected.len; ++i) {
    int f = selected.notes[i].fret;
    if (f < 0 || f > MAX_FRET || (f && (!isfinite(fretMm[f]) || fretMm[f] > cfg(MAX_TRAVEL)))) {
      err("fret " + String(f) + " is missing or beyond travel limit"); return;
    }
  }
  bool fretted = false;
  for (int i = 0; i < selected.len; ++i) fretted |= selected.notes[i].fret > 0;
  if (fretted && cfg(PRESS_DEG) == 0) { err("press depth is not set: on the Press page press the string, then Save press depth"); return; }
  requestedBpm = bpmToken ? strtof(bpmToken, nullptr) : cfg(BPM);
  if (!validParam(BPM, requestedBpm)) { err("tempo must be 10 to 600 bpm"); return; }
  if(!encOk||!encValid){err("Set neutral with a working encoder before playback");return;}
  // Synced: both strings must use exactly this tempo and no added gaps, or they drift apart.
  songStrict = sync;
  if(!prepareSchedule(selected,requestedBpm)){songStrict=false;return;}
  songStrict = false;
  if(sync&&songBpm<requestedBpm-0.01f){err("string "+String(stringId)+" can play this song at most at "+String(limitBpm,1)+" bpm");return;}
  reportPlan(n,requestedBpm,songBpm);
  song = selected.notes; songLen = selected.len; songIdx = 0; songNum = n; heldFret = -1;
  songLeadMs = lead * 60000 / songBpm;
  songSync = sync; syncReady = syncStarted = false; syncEdge = false;
  lateLast = lateMax = 0; beatStarted = false; tPrep = millis();tNext=0;
  backgroundFret=0;backgroundPending=backgroundMoving=false;songEncoderPeak=noteEncoderPeak=0;encoderBand=0;encoderCandidate=0;
  songState = SG_WAIT;
  ok(String(sync ? "armed " : "playing ") + selected.name + " on string " + String(stringId) + " at " + String(songBpm, 1) + " bpm");
}

void cmdState() {
  auto s = pulses::snapshot();
  Serial.printf("S {\"motionTests\":1,\"motionMatch\":1,\"mm\":%.2f,\"homed\":%d,\"sw\":%d,\"homing\":%d,\"neu\":%d,\"off\":%.2f,\"fret\":%d,"
    "\"enc\":%d,\"encValid\":%d,\"encErr\":%.2f,\"cmdDeg\":%.2f,\"measuredDeg\":%.2f,\"busy\":%d,"
    "\"en\":[%d,%d,%d],\"pick\":%.1f,\"song\":%d,\"idx\":%d,\"n\":%d,\"bpm\":%.2f,\"late\":%ld,\"lmax\":%ld,"
    "\"phase\":\"%s\",\"reqBpm\":%.2f,\"limitBpm\":%.2f,\"songScale\":%.0f,\"encPeak\":%.2f,\"encBand\":%d,\"encAlertErr\":%.2f,\"clock\":%lu,\"rhythm\":2,\"spacing\":%.0f,\"addedGapMs\":%lu,\"gatePct\":%.0f,\"rampMs\":%.0f,\"encGuard\":2,\"encMoveDeg\":%.1f,\"encMoveMs\":%.0f,\"encMoving\":%d,\"trial\":%d,\"trialMask\":%d,\"trialPeak\":%.2f,\"trialMoveMs\":%lu,\"trialHomeError\":%.3f,\"faultEncValid\":%d,\"faultEncErr\":%.2f,\"faultEncCmd\":%.2f,\"faultEncMeasured\":%.2f}\n",
    s.slide / slideStepsPerMm(), homed, digitalRead(pulses::HOME_PIN) == LOW, homeState != H_IDLE, neutral, offsetDeg(), fretHere(),
    encOk, encValid, encValid ? encError() : 0.0f, s.press / pressStepsPerDeg(), encValid ? encDeg() : 0.0f,
    busy() || homeState != H_IDLE || neutralState != Z_IDLE, motorOn[0], motorOn[1], motorOn[2], pick.target(),
    songState == SG_IDLE ? 0 : songNum, songIdx, songLen, songBpm, long(lateLast), long(lateMax),songPhase,requestedBpm,limitBpm,cfg(SONG_SPEED),songEncoderPeak,encoderBand*10,encoderAlertError,(unsigned long)millis(),cfg(SONG_SPACING),(unsigned long)songAddedMs,cfg(SONG_GATE),cfg(SONG_RAMP),cfg(ENC_MOVE_DEG),cfg(ENC_MOVE_MS),busy(),motionTrialActive,motionPassedMask(),motionTrialPeak,(unsigned long)motionTrialLastMs,isfinite(motionTrialHomeError)?motionTrialHomeError:0.0f,encoderFaultValid,encoderFaultError,encoderFaultCommand,encoderFaultMeasured);
}

void cmdSongs() {
  // G n|name|frets this string uses|notes in this string's part
  for (int i = 0; i < SONG_COUNT; ++i) {
    const SongInfo part = partOf(SONGS[i], stringId);
    bool used[MAX_FRET + 1] = {};
    for (int j = 0; j < part.len; ++j) if (part.notes[j].fret > 0 && part.notes[j].fret <= MAX_FRET) used[int(part.notes[j].fret)] = true;
    String frets;
    for (int f = 1; f <= MAX_FRET; ++f) if (used[f]) frets += String(f) + " ";
    Serial.printf("G %d|%s|%s|%d|%d\n", i + 1, SONGS[i].name, frets.c_str(),
                  noteCount(SONGS[i], 1), noteCount(SONGS[i], 2));
  }
  Serial.println("GEND");
}

bool numeric(const char* token, float& value) {
  if (!token || !*token) return false;
  char* end = nullptr; value = strtof(token, &end);
  return *end == '\0' && isfinite(value);
}
bool number(const char* token, float& value) {
  if (numeric(token, value)) return true;
  err("missing or invalid number"); return false;
}
bool integer(const char* token, int& value) {
  float f;
  if (!number(token, f)) return false;
  if (f != roundf(f) || f < -32768 || f > 32767) { err("expected an integer"); return false; }
  value = int(f); return true;
}

void handle(char* line) {
  bool benchAuthenticated=false;if(!benchUnwrap(line,benchAuthenticated))return;
  char* cmd = strtok(line, " \t"); if (!cmd) return;
  char* a = strtok(nullptr, " \t"); char* b = strtok(nullptr, " \t"); char* extra = strtok(nullptr, " \t");
  for (char* c = cmd; *c; ++c) *c = toupper(uint8_t(*c));
  if(benchHandle(cmd,a,b,extra,benchAuthenticated))return;
  // STOP is accepted even with stray arguments; malformed commands never start movement.
  if (!strcmp(cmd, "STOP")) { stopAll(); ok("stopped"); return; }
  if (!strcmp(cmd, "HB")) return; // page heartbeat: only proves the laptop is still there
  if(motionTrialActive){
    bool allowed=!strcmp(cmd,"MOTIONSET")||!strcmp(cmd,"MOTIONEND")||!strcmp(cmd,"MOTIONRESET")||!strcmp(cmd,"STATE")||!strcmp(cmd,"CFG")||!strcmp(cmd,"FRETS")||!strcmp(cmd,"PING")||!strcmp(cmd,"HOME")||!strcmp(cmd,"FRET")||!strcmp(cmd,"GOTO")||!strcmp(cmd,"PRESS")||!strcmp(cmd,"ENALL")||!strcmp(cmd,"EN");
    if(!allowed){err("motion trial owns the motors; Stop the test before other commands");return;}
  }
  bool pair = !strcmp(cmd,"MOTIONSET")||!strcmp(cmd,"SET") || !strcmp(cmd,"EN") || !strcmp(cmd,"JOG");
  bool optionalPair = !strcmp(cmd,"SETFRETMM") || !strcmp(cmd,"FPRESS") || !strcmp(cmd,"PLAY") || !strcmp(cmd,"ARM") || !strcmp(cmd,"FRET") || !strcmp(cmd,"PLAN");
  bool single = !strcmp(cmd,"MOTIONBEGIN")||!strcmp(cmd,"MOTIONEND")||!strcmp(cmd,"ENALL") || !strcmp(cmd,"WIND") || !strcmp(cmd,"GOTO") || !strcmp(cmd,"FRET") ||
    !strcmp(cmd,"SAVEFRET") || !strcmp(cmd,"PRESS") || !strcmp(cmd,"PRESSTO") || !strcmp(cmd,"PICKPOS") || !strcmp(cmd,"CAP") || !strcmp(cmd,"PLUCK");
  if (extra || (b && !pair && !optionalPair) || (a && !pair && !optionalPair && !single)) {
    err("unexpected command arguments"); return;
  }
  float v = 0, d = 0; int n = 0, mode = 0;
  if (!strcmp(cmd,"MOTIONBEGIN")){if(integer(a,n))motionTrialBegin(n);}
  else if(!strcmp(cmd,"MOTIONSET")){if(a&&number(b,v))motionTrialSet(a,v);else err("trial setting key and value required");}
  else if(!strcmp(cmd,"MOTIONEND")){if(integer(a,n)&&(n==0||n==1))motionTrialEnd(n==1);else err("MOTIONEND 0 or 1");}
  else if(!strcmp(cmd,"MOTIONAPPLY"))motionTrialApply();
  else if(!strcmp(cmd,"MOTIONRESET")){if(motionTrialActive&&exclusiveIdle()){motionTrialPeak=0;motionTrialLastMs=0;ok("motion stats reset");}else err("motion trial must be idle");}
  else if (!strcmp(cmd, "PING")) ok("pong");
  else if(!strcmp(cmd,"SYNC"))Serial.printf("K %lu\n",(unsigned long)millis());
  else if (!strcmp(cmd, "STATE")){if(motionTrialActive)motionTrialAt=millis();cmdState();}
  else if (!strcmp(cmd, "CFG")) {
    for (auto& p : params) Serial.printf("C %s|%s|%s|%g\n", p.key, p.group, p.label, p.val);
    Serial.println("CEND");
  } else if (!strcmp(cmd, "FRETS")) {
    for (int f = 1; f <= MAX_FRET; ++f) Serial.printf("F %d|%.1f|%.1f|%.2f\n", f, fretMm[f], fretPress[f], fretTrim[f]);
    Serial.println("FEND");
  } else if (!strcmp(cmd, "SONGS")) cmdSongs();
  else if (!strcmp(cmd,"TESTPROFILE")) {
    if(!exclusiveIdle()||pick.isRunning()){err("stop movement before applying test settings");return;}
    cmdSet("slideSpeed",1000);cmdSet("slideAccel",5712.2);cmdSet("pressSpeed",864);cmdSet("pressAccel",2000);
    cmdSet("followSpeed",864);cmdSet("followAccel",2000);cmdSet("songSpeedPct",100);
    ok("baseline movement settings saved without a percentage reduction; use movement tests before Apply");
  }
  else if (!strcmp(cmd, "SET")) { if (a && number(b, v)) cmdSet(a, v); else if (!a) err("missing setting key"); }
  else if (!strcmp(cmd, "EN")) {
    if (!integer(a, n) || !integer(b, mode)) return;
    if (n < 0 || n > 2 || (mode != 0 && mode != 1)) { err("EN motor 0|1|2 and state 0|1"); return; }
    setEnable(n, mode); ok("motor " + String(n) + (mode ? " on" : " off"));
  } else if (!strcmp(cmd, "ENALL")) {
    if (!integer(a, mode)) return;
    if (mode != 0 && mode != 1) { err("ENALL 0|1"); return; }
    for (int m = 0; m < 3; ++m) setEnable(m, mode);
    ok(mode ? "all motors on" : "all motors off");
  } else if (!strcmp(cmd, "HOME")) cmdHome();
  else if (!strcmp(cmd, "FARLIMIT")) {
    if (needReady(false, false)) cmdSet("maxTravelMm", slideMm());
  } else if (!strcmp(cmd, "WIND")) {
    if (!number(a, v)) return;
    if (!exclusiveIdle() || !engineOk || !motorOn[1]) { err("busy, or the press motor is off"); return; }
    if (fabsf(v) > 1000) { err("wind length must be within +/-1000 mm"); return; }
    // + always winds (cable in, finger toward the string). Before Neutral this only
    // tensions the cable; after Neutral it moves the finger and Neutral stays put.
    auto s = pulses::snapshot();
    int32_t target = s.press + int32_t(lroundf(v * degPerRopeMm() * pressStepsPerDeg()));
    bool finger = neutral && encValid;
    if (finger && fabsf(target / pressStepsPerDeg()) > MAX_DEPTH) { err("finger would be more than 3600 deg from neutral"); return; }
    Move m{s.slide, target, finger ? ABSOLUTE : TENSION};
    if (!enqueue(&m, 1)) return;
    pendingWindMm = v;
    ok(String(v >= 0 ? "wind " : "unwind ") + String(fabsf(v), 2) + " mm" +
       (finger ? "; finger " + String(target / pressStepsPerDeg(), 1) + " deg from neutral" : String("")));
  } else if (!strcmp(cmd, "NEUTRAL")) cmdNeutral();
  else if (!strcmp(cmd, "GOTO")) { if (number(a, v)) cmdGoto(v); }
  else if (!strcmp(cmd, "JOG")) {
    if (!integer(a, n) || !number(b, v)) return;
    if (n == 0) cmdGoto(planned().slide / slideStepsPerMm() + v);
    else if (n == 2) {
      if (songState != SG_IDLE || !motorOn[2]) { err("pick is off or playing a song"); return; }
      if (pick.target() + v < 0 || pick.target() + v > cfg(SERVO_RANGE)) { err("pick target outside servo range"); return; }
      pick.moveFullSpeed(pick.target() + v); ok("pick " + String(pick.target(), 1) + " deg");
    } else err("JOG 0 mm (slide) or JOG 2 deg (pick); rope: WIND mm");
  } else if (!strcmp(cmd, "FRET")) {
    if (!integer(a, n) || (b && !number(b, d))) return;
    if (n == 0 && b && d != 0) err("open string must be released");
    else if (n == 0) cmdFinger(0); // open string: release, keep the carriage still
    else if (n < 1 || n > MAX_FRET || !isfinite(fretMm[n])) err("fret is not saved");
    else cmdGoto(fretMm[n], b ? d : NAN);
  } else if (!strcmp(cmd, "SAVEFRET")) {
    if (integer(a, n) && needReady(false, false)) setFret(n, slideMm());
  } else if (!strcmp(cmd, "SETFRETMM")) {
    if (integer(a, n) && (!b || number(b, v))) setFret(n, b ? v : NAN);
  } else if (!strcmp(cmd, "PRESS")) {
    if (!integer(a, n)) return;
    if (n < 0 || n > 2) { err("PRESS 0 (release), 1 (press), or 2 (touch)"); return; }
    int f = 0; float mm = planned().slide / slideStepsPerMm();
    for (int i = 1; i <= MAX_FRET; ++i) if (isfinite(fretMm[i]) && fabsf(fretMm[i] - mm) < 0.5f) { f = i; break; }
    cmdFinger(n == 0 ? 0 : n == 2 ? cfg(TOUCH_DEG) : pressAt(f));
  } else if (!strcmp(cmd, "TOUCH")) cmdFinger(cfg(TOUCH_DEG));
  else if (!strcmp(cmd, "PRESSTO")) { if (number(a, v)) cmdFinger(v); }
  else if (!strcmp(cmd, "CAP")) {
    if (!a || (strcmp(a, "touchDeg") && strcmp(a, "pressDeg"))) { err("CAP touchDeg or CAP pressDeg"); return; }
    if (needReady(true, false)) cmdSet(a, offsetDeg());
  } else if (!strcmp(cmd, "FPRESS")) {
    if (!integer(a, n) || (b && !number(b, d))) return;
    if (!exclusiveIdle()) { err("wait until movement finishes before saving depth"); return; }
    if (n < 1 || n > MAX_FRET || (b && (d < MIN_DEPTH || d > MAX_DEPTH))) { err("invalid fret or press depth"); return; }
    fretPress[n] = b ? roundf(d * 10) / 10 : NAN;
    saveFloat("fdepth", n, fretPress[n]);
    ok("fret " + String(n) + (b ? " press depth " + String(fretPress[n], 1) + " deg" : " press depth = default"));
  } else if (!strcmp(cmd, "PICKPOS")) {
    if (!integer(a, n)) return;
    if (n != 1 && n != 2) { err("PICKPOS 1|2"); return; }
    cmdSet(n == 1 ? "pickPos1" : "pickPos2", pick.target());
  } else if (!strcmp(cmd, "PLUCK")) {
    if (a && strcmp(a, "FAST")) err("PLUCK or PLUCK FAST");
    else if (!motorOn[2]) err("pick servo is off");
    else if (songState != SG_IDLE || busy() || homeState != H_IDLE || neutralState != Z_IDLE || pick.isRunning()) err("wait until motion finishes before plucking");
    else { pluck(a != nullptr); ok("pluck"); }
  } else if (!strcmp(cmd, "PLAY")) { if (integer(a, n) && (!b || number(b, v))) cmdPlay(n, b); }
  else if (!strcmp(cmd, "ARM")) { if (!b) err("ARM song bpm"); else if (integer(a, n) && number(b, v)) cmdPlay(n, b, true); }
  else if (!strcmp(cmd, "GO")) {
    if (stringId != 1) err("GO goes to string 1's board; it sends the start pulse");
    else if (songState == SG_IDLE || !songSync || !syncReady || syncStarted) err("not waiting to start: ARM the song on both strings first");
    else syncPulse(); // syncTick() reports "OK sync start string 1"
  } else if (!strcmp(cmd, "SYNCTEST")) {
    if (stringId != 1) err("SYNCTEST goes to string 1's board");
    else if (songState != SG_IDLE || syncPulseEnd) err("wait until the song stops");
    else { syncPulse(); syncEdge = false; ok("sync pulse sent on D25"); }
  }
  else if (!strcmp(cmd, "STRING")) ok("string " + String(stringId));
  else if(!strcmp(cmd,"PLAN")){
    if(!integer(a,n)||(b&&!number(b,v)))return;
    if(n<1||n>SONG_COUNT){err("no such song");return;}
    static Note planNotes[MAX_SONG_NOTES];float lead=0;
    int count=compilePart(SONGS[n-1],stringId,planNotes,MAX_SONG_NOTES,lead);
    if(count<0){err("song has too many notes");return;}
    const SongInfo part{SONGS[n-1].name,planNotes,count};
    if(!part.len){err("string "+String(stringId)+" has no notes in this song");return;}
    for(int i=0;i<part.len;++i){int f=part.notes[i].fret;if(f>0&&(!isfinite(fretMm[f])||fretMm[f]>cfg(MAX_TRAVEL))){err("save all song fret positions first");return;}}
    float request=b?v:cfg(BPM);if(!validParam(BPM,request)){err("tempo must be 10 to 600 bpm");return;}
    if(!exclusiveIdle()){err("wait until motion stops before requesting a new plan");return;}
    if(prepareSchedule(part,request))reportPlan(n,request,songBpm);
  }
  else err("unknown command " + String(cmd));
}

char lineBuf[128]; int lineLen = 0; bool lineOverflow = false;
void serialTick() {
  // Limit work per loop so a stream of input cannot starve encoder and playback updates.
  for (int i = 0; i < 96 && Serial.available(); ++i) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      lineBuf[lineLen] = 0;
      if (lineLen) benchLastHostMs = millis(); // any complete line proves the laptop is there
      if (lineOverflow) err("command too long: discarded");
      else if (lineLen) handle(lineBuf);
      lineLen = 0; lineOverflow = false;
    } else if (lineLen < int(sizeof(lineBuf)) - 1 && !lineOverflow) lineBuf[lineLen++] = c;
    else lineOverflow = true;
  }
}
}  // namespace guitar

void guitarSetup() {
  using namespace guitar;
  Serial.setTxBufferSize(4096); // STATE/telemetry must not block the beat clock on UART transmission.
  Serial.begin(115200);
  pinMode(STRING_ID_PIN, INPUT_PULLUP); // read below, after the pull-up has settled
  pinMode(pulses::SLIDE_EN,OUTPUT);pinMode(pulses::PRESS_EN,OUTPUT);
  digitalWrite(pulses::SLIDE_EN,HIGH);digitalWrite(pulses::PRESS_EN,HIGH);
  benchStorageOk=benchStoragePreflight()&&benchImportSettings();
  loadSettings(); // Flash writes happen while both motors are still disabled.
  if(benchStorageOk&&!migrateBackoffToSix()){benchStorageOk=false;benchFault=true;benchFaultReason="origin migration incomplete; restart to retry";err(benchFaultReason);}
  engineOk = pulses::begin();
  if (!engineOk) { motorOn[0] = motorOn[1] = false; err("motion timer unavailable: motors disabled"); }
  else { digitalWrite(pulses::SLIDE_EN, HIGH); digitalWrite(pulses::PRESS_EN, HIGH); }
  motorOn[0]=motorOn[1]=false;
  benchInit();
  pickOk = pick.begin();
  pick.configure(cfg(SERVO_RANGE)); pick.setHome(cfg(PICK1));
  motorOn[2] = false; pick.enable(false);
  if (!pickOk) err("pick PWM unavailable: servo disabled");
  encUpdate(); encAt = millis();
  stringId = digitalRead(STRING_ID_PIN) == LOW ? 2 : 1;
#ifndef DIAGNOSTIC_NATIVE
  if (stringId == 1) { pinMode(SYNC_PIN, OUTPUT); digitalWrite(SYNC_PIN, LOW); }
  else { pinMode(SYNC_PIN, INPUT_PULLDOWN); attachInterrupt(digitalPinToInterrupt(SYNC_PIN), syncIsr, RISING); }
#endif
  Serial.println("READY");
  Serial.printf("INFO firmware guitar_robot3 (two-string Bowden) started: this board is string %d (%s)\n", stringId, stringId == 1 ? "E4, sends the start pulse" : "B3, listens for the start pulse");
}

void guitarLoop() {
  using namespace guitar;
  benchPeriodic();serialTick();syncTick();motionTick();homeTick();
  if (millis() - encAt >= 4) { encAt = millis(); pulses::snapshot();encUpdate();pulses::snapshot();encoderGuardTick();pressCheckTick(); }
  neutralTick();songTick();pick.update();motionTrialTick();
  pulses::snapshot();benchSerial.flushSome();
}

#undef Serial
