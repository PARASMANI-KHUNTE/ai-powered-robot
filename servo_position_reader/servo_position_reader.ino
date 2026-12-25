#include <Servo.h>

// Pan/Tilt neck servos on Adafruit Motor Shield v1 headers
const int PAN_PIN = 10;   // SERVO1 (bottom servo: left/right)
const int TILT_PIN = 9;   // SERVO2 (upper servo: up/down)

const int ANGLE_MIN = 0;
const int ANGLE_MAX = 180;
const unsigned int RAMP_DELAY_MS = 20;   // 20 ms/deg (~50 deg/s) to protect plastic gears
const unsigned int FIRST_MOVE_MS = 250;
const unsigned int SETTLE_MS = 60;

Servo panServo;
Servo tiltServo;

int panAngle = 90;
int tiltAngle = 90;
bool panInitialized = false;
bool tiltInitialized = false;

void printStatus() {
  Serial.print(F("POS -> PAN (D10): "));
  Serial.print(panAngle);
  Serial.print(F(" deg | TILT (D9): "));
  Serial.print(tiltAngle);
  Serial.println(F(" deg"));
}

void printHelp() {
  Serial.println(F("\n=== Servo Position Reader / Calibration ==="));
  Serial.println(F("Note: Standard 3-wire servos have no feedback wire."));
  Serial.println(F("Use these commands to step gently and record exact angles:"));
  Serial.println(F("  p <0-180>  Move Pan (D10) to angle   (e.g. p 90)"));
  Serial.println(F("  t <0-180>  Move Tilt (D9) to angle   (e.g. t 120)"));
  Serial.println(F("  a / d      Pan  -5 / +5 deg   |  q / e  Pan  -1 / +1 deg"));
  Serial.println(F("  s / w      Tilt -5 / +5 deg   |  f / r  Tilt -1 / +1 deg"));
  Serial.println(F("  c          Center both to 90 deg (one at a time)"));
  Serial.println(F("  ?          Print current positions & help\n"));
  printStatus();
}

void moveServoGentle(Servo &servo, int pin, int &currentAngle, bool &initialized, int target) {
  target = constrain(target, ANGLE_MIN, ANGLE_MAX);
  if (initialized && target == currentAngle) {
    printStatus();
    return;
  }

  // Pre-load last known angle BEFORE attach() so Servo.h never snaps toward 90 deg.
  servo.write(currentAngle);
  servo.attach(pin);

  if (!initialized) {
    delay(FIRST_MOVE_MS);
  }

  int dir = (target > currentAngle) ? 1 : -1;
  for (int angle = currentAngle; angle != target; angle += dir) {
    servo.write(angle + dir);
    delay(RAMP_DELAY_MS);
  }
  delay(SETTLE_MS);

  servo.detach();
  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);

  currentAngle = target;
  initialized = true;
  printStatus();
}

void setup() {
  Serial.begin(9600);

  // Keep both servos detached and LOW on boot (no uncommanded movement).
  pinMode(PAN_PIN, OUTPUT);
  digitalWrite(PAN_PIN, LOW);
  pinMode(TILT_PIN, OUTPUT);
  digitalWrite(TILT_PIN, LOW);

  printHelp();
}

void loop() {
  if (!Serial.available()) {
    return;
  }

  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0) {
    return;
  }

  char cmd = tolower(line.charAt(0));

  if (cmd == 'p' && line.length() > 1) {
    int val = line.substring(1).toInt();
    moveServoGentle(panServo, PAN_PIN, panAngle, panInitialized, val);
  } else if (cmd == 't' && line.length() > 1) {
    int val = line.substring(1).toInt();
    moveServoGentle(tiltServo, TILT_PIN, tiltAngle, tiltInitialized, val);
  } else if (cmd == 'a') {
    moveServoGentle(panServo, PAN_PIN, panAngle, panInitialized, panAngle - 5);
  } else if (cmd == 'd') {
    moveServoGentle(panServo, PAN_PIN, panAngle, panInitialized, panAngle + 5);
  } else if (cmd == 'q') {
    moveServoGentle(panServo, PAN_PIN, panAngle, panInitialized, panAngle - 1);
  } else if (cmd == 'e') {
    moveServoGentle(panServo, PAN_PIN, panAngle, panInitialized, panAngle + 1);
  } else if (cmd == 'w') {
    moveServoGentle(tiltServo, TILT_PIN, tiltAngle, tiltInitialized, tiltAngle + 5);
  } else if (cmd == 's') {
    moveServoGentle(tiltServo, TILT_PIN, tiltAngle, tiltInitialized, tiltAngle - 5);
  } else if (cmd == 'r') {
    moveServoGentle(tiltServo, TILT_PIN, tiltAngle, tiltInitialized, tiltAngle + 1);
  } else if (cmd == 'f') {
    moveServoGentle(tiltServo, TILT_PIN, tiltAngle, tiltInitialized, tiltAngle - 1);
  } else if (cmd == 'c') {
    moveServoGentle(panServo, PAN_PIN, panAngle, panInitialized, 90);
    delay(50);
    moveServoGentle(tiltServo, TILT_PIN, tiltAngle, tiltInitialized, 90);
  } else if (cmd == '?') {
    printHelp();
  } else {
    Serial.print(F("Unknown command: "));
    Serial.println(line);
  }
}
