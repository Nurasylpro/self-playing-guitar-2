# Source navigation index

Reviewed source edition: December 2, 2026. Project: `C:\Users\nuamy\Desktop\self playing guitar 2`.

Indexed 29 source/test/workflow files. SHA-256 values are in SOURCE_REVIEW.json. Symbol extraction is a navigation aid, not a complete C++/JavaScript parser or call graph.

## Files

| Source | Lines | SHA-256 prefix |
|---|---:|---|
| [firmware/guitar_robot/controller.cpp](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp>) | 776 | `7162EFC516226B06` |
| [firmware/guitar_robot/controller.h](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.h>) | 3 | `47C0BD189FAA9171` |
| [firmware/guitar_robot/guitar_robot.ino](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/guitar_robot.ino>) | 6 | `8CF002DDE5947538` |
| [firmware/guitar_robot/motion_math.h](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/motion_math.h>) | 44 | `0521B04BD232C0ED` |
| [firmware/guitar_robot/pick_servo.h](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pick_servo.h>) | 116 | `ADF302A5AB87957E` |
| [firmware/guitar_robot/pulse_engine.cpp](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pulse_engine.cpp>) | 107 | `63014908F276929C` |
| [firmware/guitar_robot/pulse_engine.h](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pulse_engine.h>) | 19 | `48A384C44EF5BC00` |
| [firmware/guitar_robot/smooth_cruise.h](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/smooth_cruise.h>) | 60 | `046C083DFA56A517` |
| [firmware/guitar_robot/song_player.h](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h>) | 224 | `1DF31B2F4EA9FF67` |
| [firmware/guitar_robot/songs.h](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/songs.h>) | 161 | `AC1DBEE463DEE55B` |
| [tests/cli_workflow.ps1](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/cli_workflow.ps1>) | 63 | `C0C7C77EA3AB445D` |
| [tests/cruise_test.cpp](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/cruise_test.cpp>) | 41 | `8D855E5303F32C32` |
| [tests/firmware_test.cpp](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/firmware_test.cpp>) | 353 | `A9ABE8B353D4C670` |
| [tests/fret_test.mjs](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/fret_test.mjs>) | 228 | `B74BF9BEC4D7308D` |
| [tests/motion_test.cpp](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/motion_test.cpp>) | 30 | `232EECC5524DB862` |
| [tests/page_startup.mjs](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/page_startup.mjs>) | 115 | `9BB670680AD8BDDE` |
| [tests/press_defaults.mjs](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/press_defaults.mjs>) | 92 | `1ED478FE05A5C02C` |
| [tests/servo_test.cpp](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/servo_test.cpp>) | 22 | `2DBE0487B5190015` |
| [tests/song_monitor.mjs](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/song_monitor.mjs>) | 85 | `383A999A85CA7986` |
| [tests/stubs/Arduino.h](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Arduino.h>) | 69 | `B496F952A5907107` |
| [tests/stubs/Preferences.h](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Preferences.h>) | 15 | `BDF3B390F53B3139` |
| [tests/stubs/Wire.h](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Wire.h>) | 19 | `462685A2CE6FAB56` |
| [tests/verify.ps1](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/verify.ps1>) | 56 | `1DB27812DF416F6E` |
| [tests/web_test.mjs](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/web_test.mjs>) | 99 | `2191C6D48931F251` |
| [tools/guitar.ps1](<C:/Users/nuamy/Desktop/self playing guitar 2/tools/guitar.ps1>) | 94 | `25C9AE35BC3373C0` |
| [web/fret_test.js](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js>) | 576 | `54F4D60BB62DA94E` |
| [web/guitar_control.html](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html>) | 821 | `A1FA1AA165668ADD` |
| [web/press_defaults.js](<C:/Users/nuamy/Desktop/self playing guitar 2/web/press_defaults.js>) | 133 | `641202177047F2A7` |
| [web/song_monitor.js](<C:/Users/nuamy/Desktop/self playing guitar 2/web/song_monitor.js>) | 210 | `559E5909D3944F4A` |

## firmware/guitar_robot/controller.cpp

- [Line 66](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:66>) — `float cfg(int i) { return params[i].val; }`
- [Line 67](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:67>) — `float slideStepsPerMm() { return cfg(SLIDE_PPR) / cfg(MM_REV); }`
- [Line 68](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:68>) — `float pressStepsPerDeg() { return cfg(PRESS_PPR) / 360.0f; }`
- [Line 69](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:69>) — `float degPerRopeMm() { return 360.0f / (PI * cfg(SPOOL)); }`
- [Line 70](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:70>) — `float slideMm() { return pulses::snapshot().slide / slideStepsPerMm(); }`
- [Line 71](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:71>) — `void ok(const String& s) { Serial.println("OK " + s); }`
- [Line 72](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:72>) — `void err(const String& s) { Serial.println("ERR " + s); }`
- [Line 73](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:73>) — `bool validParam(int i, float v) {`
- [Line 77](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:77>) — `void rebuildTrims() {`
- [Line 89](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:89>) — `float trimAt(float mm) {`
- [Line 98](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:98>) — `int32_t ropeSteps(float mm, float off) {`
- [Line 103](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:103>) — `float offsetDeg() {`
- [Line 107](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:107>) — `float pressAt(int fret) { return fret > 0 && isfinite(fretPress[fret]) ? fretPress[fret] : cfg(PRESS_DEG); }`
- [Line 108](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:108>) — `int fretHere() {`
- [Line 114](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:114>) — `void saveFloat(const char* space, int n, float value) {`
- [Line 121](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:121>) — `void saveParam(int i) {`
- [Line 125](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:125>) — `void loadSettings() {`
- [Line 177](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:177>) — `float encRaw() {`
- [Line 185](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:185>) — `void encUpdate() {`
- [Line 191](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:191>) — `float encDeg() { return encSign * (encTotal - encZero); }`
- [Line 192](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:192>) — `float encError() { return pulses::snapshot().press / pressStepsPerDeg() - encDeg(); }`
- [Line 201](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:201>) — `bool busy() { return active || qCount; }`
- [Line 208](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:208>) — `bool enqueue(const Move* moves, int count) {`
- [Line 219](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:219>) — `float moveTime(const Move& from, const Move& to, bool home = false, float scale = 1, bool cruiseShape=false) {`
- [Line 229](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:229>) — `int planGoto(Move from, float mm, Move* moves) {`
- [Line 254](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:254>) — `bool enqueueGoto(float mm, float depth = NAN) {`
- [Line 262](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:262>) — `bool fingerTo(float off) {`
- [Line 305](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:305>) — `void stopAll() {`
- [Line 321](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:321>) — `void motionTick() {`
- [Line 352](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:352>) — `bool exclusiveIdle() { return !busy() && homeState == H_IDLE && neutralState == Z_IDLE && songState == SG_IDLE; }`
- [Line 353](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:353>) — `bool needReady(bool needNeutral, bool allowQueue = true) {`
- [Line 363](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:363>) — `bool stableSwitch(bool expected) {`
- [Line 369](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:369>) — `void homeMoveTo(int32_t target, pulses::Trigger trigger) {`
- [Line 377](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:377>) — `void homeFail(const String& why) { stopAll(); homed = neutral = false; err(why); }`
- [Line 379](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:379>) — `void homeTick() {`
- [Line 422](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:422>) — `void cmdHome() {`
- [Line 436](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:436>) — `void finishNeutral() {`
- [Line 447](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:447>) — `void cmdNeutral() {`
- [Line 460](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:460>) — `void neutralTick() {`
- [Line 477](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:477>) — `fabsf(encTotal - neutralStart) > 3) {`
- [Line 484](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:484>) — `void encFixTick() {`
- [Line 503](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:503>) — `void pluck(bool forceFast = false) {`
- [Line 512](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:512>) — `void cmdGoto(float mm, float depth = NAN) {`
- [Line 521](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:521>) — `void cmdFinger(float deg) {`
- [Line 529](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:529>) — `void cmdSet(const char* key, float value) {`
- [Line 548](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:548>) — `void setFret(int n, float mm) {`
- [Line 560](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:560>) — `void setEnable(int motor, bool on) {`
- [Line 572](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:572>) — `void cmdPlay(int n, const char* bpmToken) {`
- [Line 595](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:595>) — `void cmdState() {`
- [Line 607](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:607>) — `void cmdSongs() {`
- [Line 618](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:618>) — `bool numeric(const char* token, float& value) {`
- [Line 623](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:623>) — `bool number(const char* token, float& value) {`
- [Line 627](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:627>) — `bool integer(const char* token, int& value) {`
- [Line 634](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:634>) — `void handle(char* line) {`
- [Line 739](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:739>) — `void serialTick() {`
- [Line 754](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:754>) — `void guitarSetup() {`
- [Line 771](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/controller.cpp:771>) — `void guitarLoop() {`

## firmware/guitar_robot/controller.h


## firmware/guitar_robot/guitar_robot.ino

- [Line 5](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/guitar_robot.ino:5>) — `void setup() { guitarSetup(); }`
- [Line 6](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/guitar_robot.ino:6>) — `void loop() { guitarLoop(); }`

## firmware/guitar_robot/motion_math.h

- [Line 28](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/motion_math.h:28>) — `inline float axisTime(float distance, float speed, float accel) {`

## firmware/guitar_robot/pick_servo.h

- [Line 13](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pick_servo.h:13>) — `class PickServo {`
- [Line 17](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pick_servo.h:17>) — `bool begin() {`
- [Line 30](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pick_servo.h:30>) — `void configure(float rangeDeg) { range_ = max(1.0f, rangeDeg); }`
- [Line 34](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pick_servo.h:34>) — `void setHome(float deg) { cur_ = target_ = clampDeg(deg); }`
- [Line 37](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pick_servo.h:37>) — `void enable(bool on) {`
- [Line 46](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pick_servo.h:46>) — `void moveTo(float deg, float degPerSec) {`
- [Line 53](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pick_servo.h:53>) — `void moveFullSpeed(float deg) {`
- [Line 61](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pick_servo.h:61>) — `void stop() {`
- [Line 68](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pick_servo.h:68>) — `void update() {`
- [Line 90](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pick_servo.h:90>) — `static float fullSpeedTime(float deg) { return fabsf(deg) > 0 ? fabsf(deg) * (0.19f / 60) + 0.04f : 0; }`
- [Line 93](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pick_servo.h:93>) — `static float swingTime(float deg, float degPerSec) { return fabsf(deg) / max(1.0f, degPerSec) + 0.02f; }`
- [Line 108](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pick_servo.h:108>) — `void writeAngle(float deg) { writeDuty((uint32_t)(usFor(deg) * 65536.0f / 20000.0f)); }`
- [Line 109](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pick_servo.h:109>) — `void writeDuty(uint32_t duty) {`

## firmware/guitar_robot/pulse_engine.cpp

- [Line 44](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pulse_engine.cpp:44>) — `bool begin() {`
- [Line 65](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pulse_engine.cpp:65>) — `Snapshot snapshot() {`
- [Line 72](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pulse_engine.cpp:72>) — `void setPosition(int32_t slide, int32_t press) {`
- [Line 96](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pulse_engine.cpp:96>) — `void stop() {`
- [Line 102](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/pulse_engine.cpp:102>) — `void acknowledge() {`

## firmware/guitar_robot/pulse_engine.h


## firmware/guitar_robot/smooth_cruise.h

- [Line 10](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/smooth_cruise.h:10>) — `inline CruisePlan cruise(int32_t ds,int32_t dp,float smm,float pdeg,float sv,float pv,float sa,float pa,float rampMs){`

## firmware/guitar_robot/song_player.h

- [Line 3](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:3>) — `float songMoveTime(const Move& from, const Move& to) { return moveTime(from,to,false,cfg(SONG_SPEED)/100,cfg(SONG_PROFILE)); }`
- [Line 4](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:4>) — `float pickTimeMs() {`
- [Line 8](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:8>) — `float preparedTime(Move from,int fret) {`
- [Line 19](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:19>) — `float pressOnlyTime(int fret) {`
- [Line 25](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:25>) — `float prepBudgetMs(float seconds){return seconds>0?seconds*1150+25:0;}`
- [Line 26](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:26>) — `void phase(const char* name) {`
- [Line 30](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:30>) — `float gateOf(const Note& note){return note.gate>0?std::max(.1f,std::min(1.0f,note.gate)):cfg(SONG_GATE)/100;}`
- [Line 31](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:31>) — `float writtenMs(const Note& note,float bpm){return note.beats*60000/bpm;}`
- [Line 32](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:32>) — `float minimumHold(const Note& note,float bpm){return std::max(pickTimeMs()+10,std::min(cfg(SONG_HOLD),writtenMs(note,bpm)*gateOf(note)));}`
- [Line 33](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:33>) — `bool cycleFor(const Note& prev,int next){return prev.fret>0&&prev.fret==next&&(gateOf(prev)<.999f||prev.gapBeats>0);}`
- [Line 35](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:35>) — `bool buildIntervals(const SongInfo& info,float bpm){`
- [Line 64](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:64>) — `float calculateTempo(const SongInfo& info){`
- [Line 71](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:71>) — `bool prepareSchedule(const SongInfo& info,float request){`
- [Line 86](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:86>) — `void reportPlan(int n,float request,float effective){`
- [Line 89](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:89>) — `void recordEncoderFault(float limit,uint32_t duration){`
- [Line 95](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:95>) — `void songFault(const String& message,bool reference=false,float limit=0,uint32_t duration=0){`
- [Line 102](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:102>) — `void encoderAlert(int band,float e){`
- [Line 110](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:110>) — `bool songPositionCheck(float maxError){`
- [Line 115](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:115>) — `float prepTime(int fret) {`
- [Line 120](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:120>) — `void prepNote(int fret){`
- [Line 124](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:124>) — `void beginSongPress(int fret){`
- [Line 127](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:127>) — `void waitSongPress(int fret){`
- [Line 131](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:131>) — `void songTick(){`
- [Line 201](<C:/Users/nuamy/Desktop/self playing guitar 2/firmware/guitar_robot/song_player.h:201>) — `void encoderGuardTick(){`

## firmware/guitar_robot/songs.h


## tests/cli_workflow.ps1

- [Line 30](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/cli_workflow.ps1:30>) — `function Check([bool]$condition,[string]$reason){if(!$condition){throw $reason}}`
- [Line 31](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/cli_workflow.ps1:31>) — `function Reject([scriptblock]$action){$failed=$false;try{& $action}catch{$failed=$true};Check $failed 'Expected refusal did not occur'}`

## tests/cruise_test.cpp

- [Line 5](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/cruise_test.cpp:5>) — `int main(){`

## tests/firmware_test.cpp

- [Line 24](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/firmware_test.cpp:24>) — `uint32_t millis() { return uint32_t(testUs / 1000); }`
- [Line 25](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/firmware_test.cpp:25>) — `uint32_t micros() { return uint32_t(testUs); }`
- [Line 26](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/firmware_test.cpp:26>) — `void pinMode(int, int) {}`
- [Line 27](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/firmware_test.cpp:27>) — `int digitalRead(int pin) {`
- [Line 31](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/firmware_test.cpp:31>) — `void digitalWrite(int pin, int value) {`
- [Line 51](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/firmware_test.cpp:51>) — `void delayMicroseconds(uint32_t) {} // advancing is controlled by the deterministic timer below`
- [Line 52](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/firmware_test.cpp:52>) — `float testEncoderAngle() { return 100 + physicalPress * 360.0f / 1600 + encoderBias; }`
- [Line 54](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/firmware_test.cpp:54>) — `void command(const std::string& s) {`
- [Line 59](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/firmware_test.cpp:59>) — `void advance(uint32_t milliseconds) {`
- [Line 67](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/firmware_test.cpp:67>) — `void untilIdle(uint32_t timeout = 120000) {`
- [Line 74](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/firmware_test.cpp:74>) — `void ready() {`
- [Line 82](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/firmware_test.cpp:82>) — `void expectError(const std::string& c) {`
- [Line 86](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/firmware_test.cpp:86>) — `int main(int argc, char** argv) {`

## tests/fret_test.mjs

- [Line 6](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/fret_test.mjs:6>) — `function random(){seed=(1664525*seed+1013904223)>>>0;return seed/4294967296-.5;}`
- [Line 7](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/fret_test.mjs:7>) — `function waveform(hz,rate,kind='guitar'){`
- [Line 45](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/fret_test.mjs:45>) — `function fixture(settings={}){`
- [Line 161](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/fret_test.mjs:161>) — `async function waitFor(predicate){`
- [Line 201](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/fret_test.mjs:201>) — `constructor(){this.state='running';this.sampleRate=48000;}`
- [Line 202](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/fret_test.mjs:202>) — `async resume(){}`
- [Line 203](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/fret_test.mjs:203>) — `createMediaStreamSource(){return{connect(target){connectedTo=target;},disconnect(){}};}`
- [Line 204](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/fret_test.mjs:204>) — `createAnalyser(){return{fftSize:8192,getFloatTimeDomainData(data){data.set(waveform(196,48000));}};}`
- [Line 205](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/fret_test.mjs:205>) — `async close(){contextClosed=true;this.state='closed';}`
- [Line 208](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/fret_test.mjs:208>) — `async getUserMedia(c){constraints=c;return stream;},async enumerateDevices(){return[{kind:'audioinput',deviceId:'fake-mic',label:'Fake'}];}`

## tests/motion_test.cpp

- [Line 6](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/motion_test.cpp:6>) — `int main() {`

## tests/page_startup.mjs

- [Line 7](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/page_startup.mjs:7>) — `class Element{`
- [Line 8](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/page_startup.mjs:8>) — `constructor(tag='div',id=''){this.tagName=tag;this.id=id;this.children=[];this.options=[];this.attrs={};this.dataset={};this.style={};this.hidden=false;this._text='';this._value='';this.className='';`
- [Line 13](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/page_startup.mjs:13>) — `appendChild(el){this.children.push(el);return el;}append(...els){this.children.push(...els);}add(el){this.options.push(el);}`
- [Line 14](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/page_startup.mjs:14>) — `setAttribute(k,v){this.attrs[k]=v;}removeAttribute(k){delete this.attrs[k];}`
- [Line 15](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/page_startup.mjs:15>) — `querySelectorAll(){return[];}querySelector(s){if(s==='h2')return this.heading;return null;}`

## tests/press_defaults.mjs

- [Line 16](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/press_defaults.mjs:16>) — `function fixture(options={}){`

## tests/servo_test.cpp

- [Line 6](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/servo_test.cpp:6>) — `uint32_t millis(){return uint32_t(testUs/1000);}`
- [Line 7](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/servo_test.cpp:7>) — `int main(){`

## tests/song_monitor.mjs

- [Line 31](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/song_monitor.mjs:31>) — `function fixture(settings={}){`

## tests/stubs/Arduino.h

- [Line 24](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Arduino.h:24>) — `inline void portENTER_CRITICAL(portMUX_TYPE*) {}`
- [Line 25](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Arduino.h:25>) — `inline void portEXIT_CRITICAL(portMUX_TYPE*) {}`
- [Line 26](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Arduino.h:26>) — `inline void portENTER_CRITICAL_ISR(portMUX_TYPE*) {}`
- [Line 27](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Arduino.h:27>) — `inline void portEXIT_CRITICAL_ISR(portMUX_TYPE*) {}`
- [Line 29](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Arduino.h:29>) — `class String {`
- [Line 33](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Arduino.h:33>) — `String(const char* s): data(s ? s : "") {}`
- [Line 34](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Arduino.h:34>) — `String(std::string s): data(std::move(s)) {}`
- [Line 36](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Arduino.h:36>) — `String(float v, int places = 2) { char b[80]; std::snprintf(b, sizeof b, "%.*f", places, double(v)); data = b; }`
- [Line 45](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Arduino.h:45>) — `void setTxBufferSize(size_t value){txBufferSize=value;}`
- [Line 46](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Arduino.h:46>) — `void begin(int) {}`
- [Line 47](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Arduino.h:47>) — `int available() { return int(input.size()); }`
- [Line 49](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Arduino.h:49>) — `void println(const String& s) { output += s.c_str(); output += '\n'; }`
- [Line 50](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Arduino.h:50>) — `void printf(const char* fmt, ...) {`
- [Line 65](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Arduino.h:65>) — `inline void timerAttachInterrupt(hw_timer_t*, void (*callback)()) { testTimer = callback; }`
- [Line 66](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Arduino.h:66>) — `inline void timerAlarm(hw_timer_t*, uint64_t, bool, uint64_t) {}`
- [Line 67](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Arduino.h:67>) — `inline bool ledcAttach(uint8_t, int, int) { return true; }`
- [Line 69](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Arduino.h:69>) — `inline void ledcWrite(uint8_t, uint32_t duty) { testLedcDuty = duty; ++testLedcWrites; }`

## tests/stubs/Preferences.h

- [Line 4](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Preferences.h:4>) — `class Preferences {`
- [Line 9](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Preferences.h:9>) — `bool begin(const char* s, bool) { space = s; return true; }`
- [Line 10](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Preferences.h:10>) — `void end() {}`
- [Line 11](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Preferences.h:11>) — `bool isKey(const char* k) { return storage[space].count(k); }`
- [Line 12](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Preferences.h:12>) — `float getFloat(const char* k, float fallback = 0) { return isKey(k) ? float(storage[space][k]) : fallback; }`
- [Line 13](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Preferences.h:13>) — `int32_t getLong(const char* k, int32_t fallback = 0) { return isKey(k) ? int32_t(storage[space][k]) : fallback; }`

## tests/stubs/Wire.h

- [Line 7](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Wire.h:7>) — `void begin(int, int) {}`
- [Line 8](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Wire.h:8>) — `void setClock(int) {}`
- [Line 9](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Wire.h:9>) — `void setTimeOut(int) {}`
- [Line 10](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Wire.h:10>) — `void beginTransmission(int) {}`
- [Line 11](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Wire.h:11>) — `void write(int) {}`
- [Line 12](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Wire.h:12>) — `int endTransmission(bool) { return testEncoderOnline ? 0 : 1; }`
- [Line 17](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/stubs/Wire.h:17>) — `int read() { return index++ ? raw & 255 : raw >> 8; }`

## tests/verify.ps1


## tests/web_test.mjs

- [Line 15](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/web_test.mjs:15>) — `function node(id) {`
- [Line 23](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/web_test.mjs:23>) — `setInterval(){},document:{getElementById:node,activeElement:null,querySelectorAll(){return buttons;}},navigator:{}});`
- [Line 28](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/web_test.mjs:28>) — `function run(s){return vm.runInContext(s,context);}`
- [Line 29](<C:/Users/nuamy/Desktop/self playing guitar 2/tests/web_test.mjs:29>) — `function line(s){context.reply=s;run('onLine(reply)');}`

## tools/guitar.ps1

- [Line 34](<C:/Users/nuamy/Desktop/self playing guitar 2/tools/guitar.ps1:34>) — `function Invoke-GuitarCli([string[]]$Arguments){`
- [Line 38](<C:/Users/nuamy/Desktop/self playing guitar 2/tools/guitar.ps1:38>) — `function Get-FirmwareSignature {`
- [Line 47](<C:/Users/nuamy/Desktop/self playing guitar 2/tools/guitar.ps1:47>) — `function Build-Guitar {`
- [Line 62](<C:/Users/nuamy/Desktop/self playing guitar 2/tools/guitar.ps1:62>) — `function Assert-FreshBuild {`
- [Line 69](<C:/Users/nuamy/Desktop/self playing guitar 2/tools/guitar.ps1:69>) — `foreach($binary in $manifest.binaries){`

## web/fret_test.js

- [Line 28](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:28>) — `function abortError(reason = 'Stopped') {`
- [Line 31](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:31>) — `function check(signal) { if (signal?.aborted) throw abortError(signal.reason?.message || signal.reason || 'Stopped'); }`
- [Line 32](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:32>) — `function sleep(ms, signal) {`
- [Line 43](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:43>) — `function detectPitch(input, sampleRate) {`
- [Line 92](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:92>) — `function assess(frames, expected, options = {}) {`
- [Line 112](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:112>) — `class OnsetDetector {`
- [Line 113](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:113>) — `constructor(){this.previous=0;this.floor=0.0005;this.lastTime=-Infinity;this.lastOnset=-Infinity;}`
- [Line 114](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:114>) — `push(rms,t){`
- [Line 124](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:124>) — `class Microphone {`
- [Line 125](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:125>) — `constructor(options = {}) {`
- [Line 136](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:136>) — `async enable(deviceId = '') {`
- [Line 180](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:180>) — `async devices() {`
- [Line 184](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:184>) — `async collect(ms, signal) {`
- [Line 190](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:190>) — `async close(cancelPending = true) {`
- [Line 202](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:202>) — `class Runner {`
- [Line 203](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:203>) — `constructor(options) {`
- [Line 212](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:212>) — `notify(message) { this.message = message; this.update(this); }`
- [Line 213](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:213>) — `onLine(line) {`
- [Line 237](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:237>) — `async request(command, match, signal, timeout = 4000) {`
- [Line 259](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:259>) — `async freshState(signal) {`
- [Line 266](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:266>) — `assertState(s) {`
- [Line 270](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:270>) — `async waitIdle(match, signal, timeout) {`
- [Line 282](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:282>) — `movementTimeout(mm, depth) {`
- [Line 296](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:296>) — `async heldWait(ms, signal) {`
- [Line 305](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:305>) — `async listen(expected, options, signal) {`
- [Line 318](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:318>) — `makeRow(fret, depth, expected) {`
- [Line 324](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:324>) — `finishRow(row, warning) {`
- [Line 331](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:331>) — `advance() {`
- [Line 335](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:335>) — `waitForContinue(nextFret, signal) {`
- [Line 346](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:346>) — `async release(signal) {`
- [Line 352](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:352>) — `cancel(reason = 'Stopped', sendStop = true) {`
- [Line 358](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:358>) — `async run(options) {`
- [Line 450](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:450>) — `function csv(report) {`
- [Line 459](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:459>) — `function attach(options) {`
- [Line 471](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:471>) — `function render(runner) {`
- [Line 512](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:512>) — `function refreshFrets() {`
- [Line 518](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:518>) — `async function enableMic() {`
- [Line 554](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:554>) — `function download(extension, data, type) {`
- [Line 564](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:564>) — `cancel(message, sendStop) {`
- [Line 568](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:568>) — `onLine(line) { runner.onLine(line); if (line === 'FEND') refreshFrets(); },`
- [Line 569](<C:/Users/nuamy/Desktop/self playing guitar 2/web/fret_test.js:569>) — `async close() { ++startGeneration; runner.cancel('Page closed'); await mic.close(); }`

## web/guitar_control.html

- [Line 314](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:314>) — `function log(t) {`
- [Line 320](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:320>) — `async function tx(cmd, owner = null) {`
- [Line 334](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:334>) — `function reqCfg()   { cfgRows = [];  tx('CFG'); }`
- [Line 335](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:335>) — `function reqFrets() { fretRows = []; tx('FRETS'); }`
- [Line 336](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:336>) — `function reqSongs() { songRows = []; tx('SONGS'); }`
- [Line 339](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:339>) — `function setConn(on) {`
- [Line 354](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:354>) — `async function toggleConnect() { if (connected) await disconnect(); else await connect(); }`
- [Line 356](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:356>) — `async function connect() {`
- [Line 371](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:371>) — `setTimeout(() => { if (connected) { reqCfg(); reqFrets(); reqSongs(); startPolling(); } }, 2000);`
- [Line 374](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:374>) — `async function readLoop() {`
- [Line 391](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:391>) — `async function disconnect() {`
- [Line 405](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:405>) — `function startPolling() { stopPolling(); pollTimer = setInterval(() => tx('STATE'), 400); }`
- [Line 406](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:406>) — `function stopPolling() { if (pollTimer) clearInterval(pollTimer); pollTimer = null; }`
- [Line 408](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:408>) — `function onLine(line) {`
- [Line 455](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:455>) — `function P(key) { const r = cfgList.find(r => r[0] === key); return r ? parseFloat(r[3]) : NaN; }`
- [Line 462](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:462>) — `function status(s) {`
- [Line 496](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:496>) — `function inputFocused(cls) {`
- [Line 500](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:500>) — `function refreshDump() { $('dump').value = cfgDump + fretDump; }`
- [Line 503](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:503>) — `function renderCfg() {`
- [Line 535](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:535>) — `function fixMm() {`
- [Line 543](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:543>) — `function renderFrets() {`
- [Line 576](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:576>) — `function suggestFrets() {`
- [Line 619](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:619>) — `function ropeMove(sign) {`
- [Line 625](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:625>) — `function captureTouch() {`
- [Line 631](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:631>) — `function pressSaveReady() {`
- [Line 636](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:636>) — `function updatePressSaveControls() {`
- [Line 643](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:643>) — `async function capturePress() {`
- [Line 657](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:657>) — `function renderFretPress() {`
- [Line 685](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:685>) — `function fpSelect() { $('fpAsk').hidden = true; fpDeg = NaN; fpPending = false; updatePressSaveControls(); }`
- [Line 687](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:687>) — `function fpShow() {`
- [Line 694](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:694>) — `async function fpGo() {`
- [Line 705](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:705>) — `function fpAdjust(sign) {`
- [Line 715](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:715>) — `function fpSave() {`
- [Line 724](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:724>) — `function fpNext() {`
- [Line 732](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:732>) — `function fillSongs() {`
- [Line 741](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:741>) — `function renderSong() {`
- [Line 749](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:749>) — `function rhythmReady(){`
- [Line 754](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:754>) — `function playSong(){if(rhythmReady())return tx('PLAY '+$('songSel').value+' '+$('bpm').value);return false;}`
- [Line 755](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:755>) — `function checkSongPlan(){if(rhythmReady())tx('PLAN '+$('songSel').value+' '+$('bpm').value);}`
- [Line 758](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:758>) — `function jogRow(id, m, vals, unit) {`
- [Line 771](<C:/Users/nuamy/Desktop/self playing guitar 2/web/guitar_control.html:771>) — `function showPage() {`

## web/press_defaults.js

- [Line 9](<C:/Users/nuamy/Desktop/self playing guitar 2/web/press_defaults.js:9>) — `function snapshot(P,frets){return JSON.stringify({settings:KEYS.map(k=>[k,P(k)]),frets:frets.map(r=>r.slice(0,4))});}`
- [Line 10](<C:/Users/nuamy/Desktop/self playing guitar 2/web/press_defaults.js:10>) — `function profile(firstDeg,spoolMm,endMm,frets){`
- [Line 23](<C:/Users/nuamy/Desktop/self playing guitar 2/web/press_defaults.js:23>) — `class Calibrator extends api.Runner{`
- [Line 24](<C:/Users/nuamy/Desktop/self playing guitar 2/web/press_defaults.js:24>) — `constructor(options){super(options);this.blocked=options.blocked||(()=>false);this.preview=null;this.lastApply=null;this.message='Capture fret 1, calculate the estimates, then review and Apply.';}`
- [Line 25](<C:/Users/nuamy/Desktop/self playing guitar 2/web/press_defaults.js:25>) — `calculate(endMm){`
- [Line 36](<C:/Users/nuamy/Desktop/self playing guitar 2/web/press_defaults.js:36>) — `async operation(action){`
- [Line 48](<C:/Users/nuamy/Desktop/self playing guitar 2/web/press_defaults.js:48>) — `async captureFirst(){`
- [Line 64](<C:/Users/nuamy/Desktop/self playing guitar 2/web/press_defaults.js:64>) — `async apply(numbers=null){`
- [Line 89](<C:/Users/nuamy/Desktop/self playing guitar 2/web/press_defaults.js:89>) — `cancel(reason='Calibration saving stopped'){`
- [Line 93](<C:/Users/nuamy/Desktop/self playing guitar 2/web/press_defaults.js:93>) — `function attach(options){`
- [Line 97](<C:/Users/nuamy/Desktop/self playing guitar 2/web/press_defaults.js:97>) — `function rowsNow(){return profile(options.getConfig('pressDeg'),options.getConfig('spoolMm'),Number.parseFloat($('pdEnd').value),options.getFrets());}`
- [Line 98](<C:/Users/nuamy/Desktop/self playing guitar 2/web/press_defaults.js:98>) — `function render(){`
- [Line 111](<C:/Users/nuamy/Desktop/self playing guitar 2/web/press_defaults.js:111>) — `function refresh(){`
- [Line 121](<C:/Users/nuamy/Desktop/self playing guitar 2/web/press_defaults.js:121>) — `function calculate(){try{const p=runner.calculate(Number.parseFloat($('pdEnd').value));drop=p.firstDeg*Math.PI*p.spoolMm/360-p.endMm;try{root.localStorage?.setItem('guitar.pressEstimate.v1',JSON.strin`
- [Line 129](<C:/Users/nuamy/Desktop/self playing guitar 2/web/press_defaults.js:129>) — `estimate(n){try{const rows=rowsNow();return Number.isFinite(rows[0].previousDeg)&&Math.abs(rows[0].previousDeg-options.getConfig('pressDeg'))<=.11?rows[n-1]:null;}catch{return null;}},`
- [Line 130](<C:/Users/nuamy/Desktop/self playing guitar 2/web/press_defaults.js:130>) — `async applyOne(n){if(!calculate())return false;return runner.apply([n]);}};`

## web/song_monitor.js

- [Line 9](<C:/Users/nuamy/Desktop/self playing guitar 2/web/song_monitor.js:9>) — `function alignOnsets(notes,onsets,lag){`
- [Line 26](<C:/Users/nuamy/Desktop/self playing guitar 2/web/song_monitor.js:26>) — `function analyse(report){`
- [Line 61](<C:/Users/nuamy/Desktop/self playing guitar 2/web/song_monitor.js:61>) — `function csv(report){`
- [Line 68](<C:/Users/nuamy/Desktop/self playing guitar 2/web/song_monitor.js:68>) — `class Monitor extends Runner{`
- [Line 69](<C:/Users/nuamy/Desktop/self playing guitar 2/web/song_monitor.js:69>) — `constructor(options){`
- [Line 72](<C:/Users/nuamy/Desktop/self playing guitar 2/web/song_monitor.js:72>) — `notify(message){this.status=this.message=message;this.update(this);}`
- [Line 73](<C:/Users/nuamy/Desktop/self playing guitar 2/web/song_monitor.js:73>) — `onFrame(frame){`
- [Line 79](<C:/Users/nuamy/Desktop/self playing guitar 2/web/song_monitor.js:79>) — `onLine(line){`
- [Line 106](<C:/Users/nuamy/Desktop/self playing guitar 2/web/song_monitor.js:106>) — `async start(song,bpm){`
- [Line 143](<C:/Users/nuamy/Desktop/self playing guitar 2/web/song_monitor.js:143>) — `finish(completed,message){`
- [Line 149](<C:/Users/nuamy/Desktop/self playing guitar 2/web/song_monitor.js:149>) — `cancel(reason='Stopped',sendStop=true){`
- [Line 156](<C:/Users/nuamy/Desktop/self playing guitar 2/web/song_monitor.js:156>) — `function attach(options){`
- [Line 164](<C:/Users/nuamy/Desktop/self playing guitar 2/web/song_monitor.js:164>) — `function render(m){`
- [Line 178](<C:/Users/nuamy/Desktop/self playing guitar 2/web/song_monitor.js:178>) — `async function enable(){`
- [Line 198](<C:/Users/nuamy/Desktop/self playing guitar 2/web/song_monitor.js:198>) — `function download(ext,data,type){const url=URL.createObjectURL(new Blob([data],{type})),a=document.createElement('a');a.href=url;a.download='guitar-song-timing-'+new Date().toISOString().replaceAll(':`
- [Line 204](<C:/Users/nuamy/Desktop/self playing guitar 2/web/song_monitor.js:204>) — `cancel(message,sendStop){++startGeneration;monitor.cancel(message,sendStop);if(busyMic)mic.close().catch(()=>{});},`
- [Line 205](<C:/Users/nuamy/Desktop/self playing guitar 2/web/song_monitor.js:205>) — `async close(){++startGeneration;monitor.cancel('Page closed');await mic.close();}`

