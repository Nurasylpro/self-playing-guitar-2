// FastAccelStepper check. Upload to one ESP32, open Serial Monitor at 115200.
// It only checks that the library compiles and can attach to the guitar's STEP pins.
// The drivers stay switched OFF (EN pins held HIGH), so no motor moves.
#include <FastAccelStepper.h>
#include <FasTimed.h>   // also used by the guitar firmware

constexpr int SLIDE_STEP = 32, SLIDE_DIR = 33, SLIDE_EN = 14;
constexpr int PRESS_STEP = 18, PRESS_DIR = 19, PRESS_EN = 23;

FastAccelStepperEngine engine;

void setup() {
  // Keep both TMC2209 drivers disabled (EN is active LOW).
  pinMode(SLIDE_EN, OUTPUT); digitalWrite(SLIDE_EN, HIGH);
  pinMode(PRESS_EN, OUTPUT); digitalWrite(PRESS_EN, HIGH);

  Serial.begin(115200);
  delay(1500);
  Serial.println();
  Serial.println("=== FastAccelStepper check ===");
  Serial.println("Compiled OK: FastAccelStepper.h and FasTimed.h were found.");

  engine.init();
  FastAccelStepper* slide = engine.stepperConnectToPin(SLIDE_STEP);
  FastAccelStepper* press = engine.stepperConnectToPin(PRESS_STEP);

  bool ok = true;
  if (slide) { slide->setDirectionPin(SLIDE_DIR); Serial.println("Slide stepper attached to GPIO 32: OK"); }
  else { Serial.println("Slide stepper on GPIO 32: FAILED"); ok = false; }
  if (press) { press->setDirectionPin(PRESS_DIR); Serial.println("Press stepper attached to GPIO 18: OK"); }
  else { Serial.println("Press stepper on GPIO 18: FAILED"); ok = false; }

  if (ok) {
    // Queue settings only; drivers are disabled so nothing turns.
    slide->setSpeedInHz(1000); slide->setAcceleration(2000);
    Serial.printf("Slide position counter: %ld\n", (long)slide->getCurrentPosition());
  }
  Serial.println(ok ? "RESULT: library works on this board." : "RESULT: library problem, see lines above.");
}

void loop() {}
