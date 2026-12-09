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
  {"mmPerRev", "Slide", "Slide mm per motor turn (GT2 40 teeth = 80 mm)", 80, 1, 500, false},
  {"maxTravelMm", "Slide", "Far travel limit (mm from home)", 330, 10, 3000, false},
  {"homeSpeed", "Slide", "Homing top speed (mm/s)", 20, 1, 100, false},
  {"slideSpeed", "Slide", "Slide top speed (mm/s)", 1000, 1, 5000, false},
  {"spoolMm", "Press", "Spool diameter at the middle of the rope (mm)", 15.8, 5, 300, false},
  {"pressDeg", "Press", "Default press depth beyond neutral (deg)", 90, MIN_DEPTH, MAX_DEPTH, false},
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
  {"ropeFollowPct", "Press", "Rope follows slide (% of exact)", 100, 0, 150, false},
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
extern bool benchMoveHasSlide,benchStorageOk,benchFault;
extern const char* benchFaultReason;
void benchPressReferenceChanged();
float fretMm[MAX_FRET + 1], fretPress[MAX_FRET + 1], fretTrim[MAX_FRET + 1];
struct TrimPoint { float mm, deg; };
TrimPoint trimPoints[MAX_FRET + 1];
int trimCount = 0;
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

void rebuildTrims() {
  trimCount = 1; trimPoints[0] = {0, 0};
  for (int f = 1; f <= MAX_FRET; ++f) {
    if (!isfinite(fretMm[f]) || !isfinite(fretTrim[f]) || fretMm[f] <= 0) continue;
    int i = 1;
    while (i < trimCount && trimPoints[i].mm < fretMm[f]) ++i;
    if (i < trimCount && fabsf(trimPoints[i].mm - fretMm[f]) < 0.001f) continue;
    for (int j = trimCount; j > i; --j) trimPoints[j] = trimPoints[j - 1];
    trimPoints[i] = {fretMm[f], fretTrim[f]}; ++trimCount;
  }
}

float trimAt(float mm) {
  if (mm <= 0 || trimCount < 2) return 0;
  for (int i = 1; i < trimCount; ++i) {
    const auto& a = trimPoints[i - 1]; const auto& b = trimPoints[i];
    if (mm <= b.mm) return a.deg + (b.deg - a.deg) * (mm - a.mm) / (b.mm - a.mm);
  }
  return trimPoints[trimCount - 1].deg;
}

int32_t ropeSteps(float mm, float off) {
  float deg = -mm * degPerRopeMm() * cfg(FOLLOW) / 100.0f + trimAt(mm) + off;
  return lroundf(deg * pressStepsPerDeg());
}

float offsetDeg() {
  auto s = pulses::snapshot();
  return (s.press - ropeSteps(s.slide / slideStepsPerMm(), 0)) / pressStepsPerDeg();
}
float pressAt(int fret) { return fret > 0 && isfinite(fretPress[fret]) ? fretPress[fret] : cfg(PRESS_DEG); }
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
  rebuildTrims();
}

// Encoder values are session references. Lost I2C samples during motion invalidate unwrapping;
// they never modify fret depths, trims, or any persistent setting.
float encTotal = 0, encLast = -1, encZero = 0;
int encSign = 0;
bool encOk = false, encValid = false, correctionArmed = false;
uint32_t encAt = 0, moveEnd = 0, fixAt = 0;
int fixTries = 0;

float encRaw() {
  Wire.beginTransmission(0x36); Wire.write(0x0C);
  if (Wire.endTransmission(false)) return -1;
  if (Wire.requestFrom(uint8_t(0x36), size_t(2)) != 2) return -1;
  int hi = Wire.read(), lo = Wire.read();
  return (((hi & 15) << 8) | lo) * (360.0f / 4096);
}

void encUpdate() { benchReadPress(); }

float encDeg() { return encSign * (encTotal - encZero); }
float encError() { return pulses::snapshot().press / pressStepsPerDeg() - encDeg(); }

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
  bool follows=from.slide!=to.slide;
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
float moveTime(const Move& from,const Move& to,bool home=false,float scale=1,bool cruiseShape=false){
  if(cruiseShape){auto curve=cruiseFor(from,to,scale);if(curve.count)return curve.seconds;}
  auto l=limitsFor(from,to,home,scale);
  return motion::duration(to.slide-from.slide,to.press-from.press,slideStepsPerMm(),pressStepsPerDeg(),
    l.slideSpeed,l.pressSpeed,l.slideAccel,l.pressAccel);
}

// Split only at saved rope-trim knots. In every segment both axes use the SAME
// progress, so interpolated trim, rope payout, and press offset remain distinct.
int planGoto(Move from, float mm, Move* moves) {
  int count = 0;
  float start = from.slide / slideStepsPerMm();
  moves[count++] = {from.slide, ropeSteps(start, 0), ABSOLUTE}; // fully lift before any travel
  if (mm > start) {
    for (int i = 1; i < trimCount; ++i)
      if (trimPoints[i].mm > start && trimPoints[i].mm < mm)
      {
        int32_t s = lroundf(trimPoints[i].mm * slideStepsPerMm());
        moves[count++] = {s, ropeSteps(s / slideStepsPerMm(), 0), ABSOLUTE};
      }
  } else {
    for (int i = trimCount - 1; i >= 1; --i)
      if (trimPoints[i].mm < start && trimPoints[i].mm > mm)
      {
        int32_t s = lroundf(trimPoints[i].mm * slideStepsPerMm());
        moves[count++] = {s, ropeSteps(s / slideStepsPerMm(), 0), ABSOLUTE};
      }
  }
  // Use the quantized carriage position when calculating neutral.
  int32_t target = std::min(int32_t(lroundf(mm * slideStepsPerMm())), int32_t(floorf(cfg(MAX_TRAVEL) * slideStepsPerMm())));
  moves[count++] = {target, ropeSteps(target / slideStepsPerMm(), 0), ABSOLUTE};
  return count;
}

bool enqueueGoto(float mm, float depth = NAN) {
  Move moves[BATCH_CAP]; int n = planGoto(planned(), mm, moves);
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

enum HomeState { H_IDLE, H_PREP, H_SEEK, H_LEAVE, H_BACK };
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
enum SongState { SG_IDLE, SG_WAIT, SG_MOVE, SG_SLIDE, SG_PRESS_WAIT, SG_PRESS, SG_SETTLE, SG_READY, SG_END, SG_RELEASE };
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

void stopAll() {
  benchOnStop();
  if(motionTrialActive)motionTrialFaulted=true;
  pulses::stop();
  auto s = pulses::snapshot();
  if (active && activeMove.kind != ABSOLUTE) {
    int32_t delta = s.press - activePressStart;
    pulses::setPosition(s.slide, activePressStart);
    if (activeMove.kind == TENSION && encValid) encZero += encSign * delta / pressStepsPerDeg();
  }
  if (homeState != H_IDLE) homed = neutral = false;
  if (neutralState != Z_IDLE) neutral = encValid = false;
  active = false; qHead = qCount = 0;
  homeState = H_IDLE; neutralState = Z_IDLE; songState = SG_IDLE;
  backgroundPending = backgroundMoving = false; songPhase = "idle";
  pick.stop(); motorOn[2] = pick.enabled(); heldFret = -1; correctionArmed = false;
}

void motionTick() {
  auto s = pulses::snapshot();
  if(s.fault){String reason=pulses::errorReason();benchFault=true;benchFaultReason=pulses::errorReason();stopAll();homed=neutral=encValid=false;err("FastAccelStepper trajectory stopped: "+reason+"; Home and Set neutral again");return;}
  if (active && s.done) {
    if(!s.triggered&&!benchAllowSlideCompletion())return;
    if (s.triggered) {
      stopAll(); homed = neutral = false;
      err("unexpected home switch: stopped both motors; Home and Set neutral again");
      return;
    }
    if (activeMove.kind != ABSOLUTE) {
      pulses::setPosition(s.slide, activePressStart);
      if (activeMove.kind == TENSION && encValid)
        encZero += encSign * (s.press - activePressStart) / pressStepsPerDeg();
    }
    active = false; pulses::acknowledge(); moveEnd = millis();
  }
  if (active || homeState == H_SEEK || homeState == H_LEAVE || homeState == H_BACK) return;
  // Discard zero-distance moves without adding artificial delays to repeated notes.
  while (qCount) {
    Move m = queue[qHead]; qHead = (qHead + 1) % QUEUE_CAP; --qCount;
    s = pulses::snapshot(); Move from{s.slide, s.press, ABSOLUTE};
    bool shaped=cfg(SONG_PROFILE);
    float scale=songState==SG_IDLE?1:cfg(SONG_SPEED)/100;
    auto curve=shaped?cruiseFor(from,m,scale):motion::CruisePlan{};
    float duration = curve.count?curve.seconds:moveTime(from,m,false,scale);
    if (!duration) continue;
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
  int32_t press = s.press;
  if (homeFollow) press = ropeSteps(target / slideStepsPerMm(), 0);
  Move from{s.slide, s.press, ABSOLUTE}, to{target, press, ABSOLUTE};
  pulses::start(target, press, moveTime(from, to, true), cfg(SLIDE_REV), !cfg(PRESS_REV), trigger);
}

void homeFail(const String& why) { stopAll(); homed = neutral = false; err(why); }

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
  if (homeState == H_SEEK || homeState == H_LEAVE) {
    bool wanted = homeState == H_SEEK;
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
    if (wanted) {
      homeState = H_LEAVE;
      homeEnd = s.slide + lroundf(50 * slideStepsPerMm());
      homeMoveTo(homeEnd, pulses::SWITCH_HIGH);
    } else {
      if(motionTrialActive)motionTrialHomeError=s.slide/slideStepsPerMm()+cfg(HOME_BACKOFF);
      homeState = H_BACK;
      homeMoveTo(s.slide + lroundf(cfg(HOME_BACKOFF) * slideStepsPerMm()), pulses::NONE);
    }
    return;
  }
  if (digitalRead(pulses::HOME_PIN) == LOW) { homeFail("home switch pressed again during backoff"); return; }
  int32_t newPress = homeFollow ? ropeSteps(0, 0) : s.press;
  if (homeFollow && encValid) encZero += encSign * (s.press - newPress) / pressStepsPerDeg();
  pulses::setPosition(0, newPress); pulses::acknowledge();
  homeState = H_IDLE; homed = true; moveEnd = millis();
  benchOnHome();
  correctionArmed = homeFollow;
  ok(homeFollow ? "home = 0 mm; finger up, neutral retained" : "home = 0 mm. Wind / Unwind, then Set neutral");
}

void cmdHome() {
  if (!engineOk || !motorOn[0]) { err("the slide motor is off"); return; }
  if (!exclusiveIdle()) { err("busy: STOP first"); return; }
  benchOnHomeStart();
  homeFollow = homed && neutral && encValid && motorOn[1];
  correctionArmed = false;
  if (homeFollow) { enqueueGoto(0); homeState = H_PREP; }
  else {
    // An unhomed coordinate is arbitrary; retries must not accumulate large negative counts.
    auto s = pulses::snapshot(); pulses::setPosition(0, s.press);
    neutral = encValid = false; homeState = H_PREP;
  }
  ok(homeFollow ? "homing; lifting before travel" : "homing; finger must be up before the first Home");
}

void finishNeutral() {
  auto s = pulses::snapshot();
  int32_t reference = ropeSteps(s.slide / slideStepsPerMm(), 0);
  pulses::setPosition(s.slide, reference);
  encZero = encTotal - encSign * reference / pressStepsPerDeg();
  neutral = encValid = true; neutralState = Z_IDLE;
  benchPressReferenceChanged();
  encoderBand=encoderCandidate=0;encoderAlertError=0;encoderFaultValid=false;
  correctionArmed = true; fixTries = 0; moveEnd = millis();
  ok("neutral set");
}

void cmdNeutral() {
  motionPassed=0;
  if (!needReady(false, false)) return;
  encUpdate();
  if (!encOk) { err("encoder does not answer (SDA 21, SCL 22)"); return; }
  if (encSign != 0 && encValid) { finishNeutral(); return; }
  neutral = encValid = correctionArmed = false;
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
    if (millis() - neutralAt < 150) return;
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

void encFixTick() {
  if (!correctionArmed || !neutral || !encValid || !encOk || !encSign || !motorOn[1] ||
      !exclusiveIdle() || pick.isRunning() || fabsf(offsetDeg()) > 0.5f) return;
  if (millis() - moveEnd < 200 || millis() - fixAt < 200) return;
  fixAt = millis();
  float e = encError();
  if (fabsf(e) <= 0.5f) { fixTries = 0; return; }
  if(fabsf(e)>=10){correctionArmed=false;err("large encoder error: inspect mechanics and Set neutral");return;}
  if (fixTries >= 3 || fabsf(e) > 45) {
    correctionArmed = false;
    err("encoder and commanded position disagree; check mechanics and Set neutral"); return;
  }
  ++fixTries;
  auto s = pulses::snapshot();
  Move m{s.slide, s.press + int32_t(lroundf(e * pressStepsPerDeg())), CORRECTION};
  enqueue(&m, 1);
  Serial.printf("FIX %.2f deg\n", e);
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
  heldFret = -1; correctionArmed = true;
  ok("going to " + String(mm, 1) + " mm");
}

void cmdFinger(float deg) {
  if (!needReady(true)) return;
  if (deg < MIN_DEPTH || deg > MAX_DEPTH) { err("press depth outside -3600 to 3600 deg"); return; }
  if (!fingerTo(deg)) return;
  correctionArmed = true; heldFret = -1;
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
  params[i].val = value; saveParam(i);
  if (i == SERVO_RANGE) pick.configure(value);
  if (i == SLIDE_REV || i == SLIDE_PPR || i == MM_REV || i == HOME_BACKOFF) homed = neutral = false;
  if (i == PRESS_REV || i == PRESS_PPR || i == SPOOL || i == FOLLOW) neutral = false;
  if (!neutral) { encValid = correctionArmed = false; encSign = 0; }
  ok(String(key) + " = " + String(value, 3));
}

void setFret(int n, float mm) {
  if (!exclusiveIdle()) { err("wait until movement finishes before saving fret positions"); return; }
  if (n < 1 || n > MAX_FRET || (!isnan(mm) && (mm < 0 || mm > cfg(MAX_TRAVEL)))) {
    err("fret must be 1 to 12 and within the travel limit"); return;
  }
  fretMm[n] = isnan(mm) ? NAN : roundf(mm * 10) / 10;
  saveFloat("fretmm", n, fretMm[n]); rebuildTrims();
  // A trim point changed the neutral curve: ask the user to re-establish tension.
  if (isfinite(fretTrim[n])) { neutral = encValid = correctionArmed = false; }
  ok("fret " + String(n) + (isnan(mm) ? " cleared" : " = " + String(fretMm[n], 1) + " mm"));
}

void setEnable(int motor, bool on) {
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

void cmdPlay(int n, const char* bpmToken) {
  if (!needReady(true, false)) return;
  if (!motorOn[2]) { err("pick servo is off"); return; }
  if (n < 1 || n > SONG_COUNT) { err("no such song"); return; }
  const auto& selected = SONGS[n - 1];
  for (int i = 0; i < selected.len; ++i) {
    int f = selected.notes[i].fret;
    if (f < 0 || f > MAX_FRET || (f && (!isfinite(fretMm[f]) || fretMm[f] > cfg(MAX_TRAVEL)))) {
      err("fret " + String(f) + " is missing or beyond travel limit"); return;
    }
  }
  requestedBpm = bpmToken ? strtof(bpmToken, nullptr) : cfg(BPM);
  if (!validParam(BPM, requestedBpm)) { err("tempo must be 10 to 600 bpm"); return; }
  if(!encOk||!encValid){err("Set neutral with a working encoder before playback");return;}
  if(!prepareSchedule(selected,requestedBpm))return;
  reportPlan(n,requestedBpm,songBpm);
  song = selected.notes; songLen = selected.len; songIdx = 0; songNum = n; heldFret = -1;
  lateLast = lateMax = 0; beatStarted = false; tPrep = millis();tNext=0;
  backgroundFret=0;backgroundPending=backgroundMoving=false;songEncoderPeak=noteEncoderPeak=0;encoderBand=0;encoderCandidate=0;
  songState = SG_WAIT; correctionArmed = false;
  ok("playing " + String(selected.name) + " at " + String(songBpm, 1) + " bpm");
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
  for (int i = 0; i < SONG_COUNT; ++i) {
    bool used[MAX_FRET + 1] = {};
    for (int j = 0; j < SONGS[i].len; ++j) used[int(SONGS[i].notes[j].fret)] = true;
    String frets;
    for (int f = 1; f <= MAX_FRET; ++f) if (used[f]) frets += String(f) + " ";
    Serial.printf("G %d|%s|%s\n", i + 1, SONGS[i].name, frets.c_str());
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
  if(motionTrialActive){
    bool allowed=!strcmp(cmd,"MOTIONSET")||!strcmp(cmd,"MOTIONEND")||!strcmp(cmd,"MOTIONRESET")||!strcmp(cmd,"STATE")||!strcmp(cmd,"CFG")||!strcmp(cmd,"FRETS")||!strcmp(cmd,"PING")||!strcmp(cmd,"HOME")||!strcmp(cmd,"FRET")||!strcmp(cmd,"PRESS")||!strcmp(cmd,"ENALL")||!strcmp(cmd,"EN");
    if(!allowed){err("motion trial owns the motors; Stop the test before other commands");return;}
  }
  bool pair = !strcmp(cmd,"MOTIONSET")||!strcmp(cmd,"SET") || !strcmp(cmd,"EN") || !strcmp(cmd,"JOG");
  bool optionalPair = !strcmp(cmd,"SETFRETMM") || !strcmp(cmd,"FPRESS") || !strcmp(cmd,"PLAY") || !strcmp(cmd,"FRET") || !strcmp(cmd,"PLAN");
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
    auto s = pulses::snapshot();
    Move m{s.slide, s.press + int32_t(lroundf(v * degPerRopeMm() * pressStepsPerDeg())), TENSION};
    enqueue(&m, 1); correctionArmed = false;
    ok(String(v >= 0 ? "wind " : "unwind ") + String(fabsf(v), 2) + " mm");
  } else if (!strcmp(cmd, "NEUTRAL")) cmdNeutral();
  else if (!strcmp(cmd, "GOTO")) { if (number(a, v)) cmdGoto(v); }
  else if (!strcmp(cmd, "JOG")) {
    if (!integer(a, n) || !number(b, v)) return;
    if (n == 0) cmdGoto(planned().slide / slideStepsPerMm() + v);
    else if (n == 2) {
      if (songState != SG_IDLE || !motorOn[2]) { err("pick is off or playing a song"); return; }
      if (pick.target() + v < 0 || pick.target() + v > cfg(SERVO_RANGE)) { err("pick target outside servo range"); return; }
      pick.moveTo(pick.target() + v, 60); ok("pick " + String(pick.target(), 1) + " deg");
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
  else if(!strcmp(cmd,"PLAN")){
    if(!integer(a,n)||(b&&!number(b,v)))return;
    if(n<1||n>SONG_COUNT){err("no such song");return;}
    for(int i=0;i<SONGS[n-1].len;++i){int f=SONGS[n-1].notes[i].fret;if(f>0&&(!isfinite(fretMm[f])||fretMm[f]>cfg(MAX_TRAVEL))){err("save all song fret positions first");return;}}
    float request=b?v:cfg(BPM);if(!validParam(BPM,request)){err("tempo must be 10 to 600 bpm");return;}
    if(!exclusiveIdle()){err("wait until motion stops before requesting a new plan");return;}
    if(prepareSchedule(SONGS[n-1],request))reportPlan(n,request,songBpm);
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
  pinMode(pulses::SLIDE_EN,OUTPUT);pinMode(pulses::PRESS_EN,OUTPUT);
  digitalWrite(pulses::SLIDE_EN,HIGH);digitalWrite(pulses::PRESS_EN,HIGH);
  benchStorageOk=benchStoragePreflight()&&benchImportSettings();
  loadSettings(); // Flash writes happen while both motors are still disabled.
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
  Serial.println("READY");
}

void guitarLoop() {
  using namespace guitar;
  benchPeriodic();serialTick();motionTick();homeTick();
  if (millis() - encAt >= 4) { encAt = millis(); pulses::snapshot();encUpdate();pulses::snapshot();encoderGuardTick(); }
  neutralTick();songTick();if(!motionTrialActive)encFixTick();pick.update();motionTrialTick();
  pulses::snapshot();benchSerial.flushSome();
}

#undef Serial
