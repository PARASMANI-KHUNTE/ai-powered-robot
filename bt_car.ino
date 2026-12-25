#include <AFMotor.h>
#include <Servo.h>
#include <SoftwareSerial.h>

// Bluetooth HC-05 (A0 = RX from HC-05 TXD, A1 = TX to HC-05 RXD via voltage divider)
const int BT_RX_PIN = A0;
const int BT_TX_PIN = A1;
const long BT_BAUD = 9600;
SoftwareSerial bt(BT_RX_PIN, BT_TX_PIN);

// 4WD DC motors on Adafruit Motor Shield v1 (Timer 0: M3/M4, Timer 2: M1/M2)
AF_DCMotor motors[4] = {AF_DCMotor(1), AF_DCMotor(2), AF_DCMotor(3), AF_DCMotor(4)};

// Side mapping for M1..M4. Update to match physical Left vs Right wiring.
const bool isLeft[4] = {false, false, true, true};
const int flip[4] = {1, 1, 1, 1};

const unsigned int REVERSE_DEADTIME_MS = 40;

int speedVal = 200;
int leftDir = 0;
int rightDir = 0;

// Pan/Tilt neck servos on Adafruit Motor Shield v1 headers (Timer 1: D9/D10)
// Kept detached while idle so Timer 1 ISRs never collide with SoftwareSerial.
const int PAN_PIN = 10;   // SERVO1 (bottom servo: left/right)
const int TILT_PIN = 9;   // SERVO2 (upper servo: up/down)
const int PAN_MIN = 10, PAN_MAX = 170;
const int TILT_MIN = 30, TILT_MAX = 150;
const int SERVO_STEP_MIN = 1, SERVO_STEP_MAX = 15;
int servoStep = 5;  // Adjustable step size (degrees per command) for precise neck control

const unsigned int SERVO_FIRST_MOVE_MS = 250;
const unsigned int SERVO_RAMP_DELAY_MS = 20;  // 20 ms/deg (~50 deg/s) to protect plastic gears
const unsigned int SERVO_SETTLE_MS = 60;

Servo panServo;
Servo tiltServo;
int panAngle = 90;
int tiltAngle = 90;
bool panInitialized = false;
bool tiltInitialized = false;
bool neckMode = false;  // false = DRIVE mode (F/B/L/R drive motors), true = NECK mode (F/B/L/R aim neck)

// ---------------------------------------------------------------------------
// Motor Control (isolated — never touches servos or Bluetooth)
// ---------------------------------------------------------------------------
void applyMotors() {
  for (int i = 0; i < 4; i++) {
    int d = (isLeft[i] ? leftDir : rightDir) * flip[i];
    if (d == 0) {
      motors[i].setSpeed(0);
      motors[i].run(RELEASE);
    } else {
      motors[i].setSpeed(speedVal);
      motors[i].run(d > 0 ? FORWARD : BACKWARD);
    }
  }
}

void drive(int l, int r) {
  // Ignore redundant identical commands to avoid unnecessary shift-register writes.
  if (l == leftDir && r == rightDir) {
    return;
  }

  // Brief release before reversing direction to avoid stall current spikes / brownouts.
  bool reversing = (leftDir != 0 && l == -leftDir) || (rightDir != 0 && r == -rightDir);
  if (reversing) {
    for (int i = 0; i < 4; i++) {
      motors[i].setSpeed(0);
      motors[i].run(RELEASE);
    }
    delay(REVERSE_DEADTIME_MS);
  }

  leftDir = l;
  rightDir = r;
  applyMotors();
}

void setSpeedValue(int newSpeed) {
  speedVal = constrain(newSpeed, 0, 255);
  // Only push new PWM to motors if they are actively moving.
  if (leftDir != 0 || rightDir != 0) {
    applyMotors();
  }
}

// ---------------------------------------------------------------------------
// Pan/Tilt Neck Control (isolated — strict mutual exclusion with SoftwareSerial)
// ---------------------------------------------------------------------------
void pulseServoTo(Servo &servo, int pin, int &currentAngle, bool &initialized, int targetAngle) {
  // Pre-load last known angle BEFORE attach() so Servo.h never snaps toward 90 deg.
  servo.write(currentAngle);
  servo.attach(pin);

  if (!initialized) {
    // Wait briefly at the assumed starting angle before ramping to target.
    delay(SERVO_FIRST_MOVE_MS);
  }

  // Smooth 1-degree ramp to protect internal plastic gears.
  int dir = (targetAngle > currentAngle) ? 1 : -1;
  for (int angle = currentAngle; angle != targetAngle; angle += dir) {
    servo.write(angle + dir);
    delay(SERVO_RAMP_DELAY_MS);
  }
  delay(SERVO_SETTLE_MS);

  servo.detach();

  // Hold signal line LOW when detached so floating noise cannot twitch the servo.
  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);

  currentAngle = targetAngle;
  initialized = true;
}

void setServoStep(int newStep) {
  servoStep = constrain(newStep, SERVO_STEP_MIN, SERVO_STEP_MAX);
  Serial.print(F("SERVO STEP -> "));
  Serial.print(servoStep);
  Serial.println(F(" deg"));
}

void movePan(int target) {
  target = constrain(target, PAN_MIN, PAN_MAX);
  if (panInitialized && target == panAngle) {
    Serial.print(F("PAN limit: "));
    Serial.println(panAngle);
    return;
  }

  bt.end();  // Disable SoftwareSerial PCINT interrupts while Timer 1 drives the servo.
  pulseServoTo(panServo, PAN_PIN, panAngle, panInitialized, target);
  bt.begin(BT_BAUD);

  Serial.print(F("PAN -> "));
  Serial.print(panAngle);
  Serial.print(F(" (step "));
  Serial.print(servoStep);
  Serial.println(F(")"));
}

void moveTilt(int target) {
  target = constrain(target, TILT_MIN, TILT_MAX);
  if (tiltInitialized && target == tiltAngle) {
    Serial.print(F("TILT limit: "));
    Serial.println(tiltAngle);
    return;
  }

  bt.end();  // Disable SoftwareSerial PCINT interrupts while Timer 1 drives the servo.
  pulseServoTo(tiltServo, TILT_PIN, tiltAngle, tiltInitialized, target);
  bt.begin(BT_BAUD);

  Serial.print(F("TILT -> "));
  Serial.print(tiltAngle);
  Serial.print(F(" (step "));
  Serial.print(servoStep);
  Serial.println(F(")"));
}

void centerNeck() {
  bool needPan = !panInitialized || panAngle != 90;
  bool needTilt = !tiltInitialized || tiltAngle != 90;
  if (!needPan && !needTilt) {
    Serial.println(F("NECK already centered (90, 90)"));
    return;
  }

  bt.end();  // Move one servo at a time to halve peak current spikes and avoid BT corruption.
  if (needPan) {
    pulseServoTo(panServo, PAN_PIN, panAngle, panInitialized, 90);
  }
  if (needPan && needTilt) {
    delay(20);
  }
  if (needTilt) {
    pulseServoTo(tiltServo, TILT_PIN, tiltAngle, tiltInitialized, 90);
  }
  bt.begin(BT_BAUD);

  Serial.println(F("NECK -> CENTER (90, 90)"));
}

// ---------------------------------------------------------------------------
// Setup & Main Loop
// ---------------------------------------------------------------------------
void setNeckMode(bool enable) {
  neckMode = enable;
  if (neckMode) {
    // Safety: stop all 4 drive motors when handing F/B/L/R over to the neck D-Pad.
    drive(0, 0);
    Serial.println(F("MODE -> NECK (F=Up, B=Down, L=Left, R=Right; motors stopped)"));
  } else {
    Serial.println(F("MODE -> DRIVE (F/B/L/R control 4WD motors)"));
  }
}

void setup() {
  Serial.begin(9600);

  // Ensure both servo signal lines stay LOW and detached on boot (no uncommanded movement).
  pinMode(PAN_PIN, OUTPUT);
  digitalWrite(PAN_PIN, LOW);
  pinMode(TILT_PIN, OUTPUT);
  digitalWrite(TILT_PIN, LOW);

  // Ensure all motors start fully off and released.
  leftDir = 0;
  rightDir = 0;
  applyMotors();

  bt.begin(BT_BAUD);
  Serial.println(F("READY (motors stopped, servos detached)"));
}

void loop() {
  if (!bt.available()) {
    return;
  }

  char raw = bt.read();
  if (raw == '\r' || raw == '\n' || raw == ' ' || raw == '\t') {
    return;
  }

  char c = toupper(raw);

  // Mode switching (for apps where RC Car and D-Pad both send F/B/L/R)
  if (c == 'M') {
    setNeckMode(!neckMode);
  } else if (c == 'E') {
    setNeckMode(true);
  } else if (c == 'K') {
    setNeckMode(false);
  }
  // Stop always stops all 4 motors immediately in either mode.
  else if (c == 'S' || c == 'D') {
    drive(0, 0);
    Serial.println(F("CMD S/D -> STOP"));
  }
  // Directional keys route by mode: DRIVE (4WD RC Car) vs NECK (D-Pad Pan/Tilt).
  else if (c == 'F') {
    if (neckMode) moveTilt(tiltAngle + servoStep);
    else { drive(1, 1); Serial.println(F("CMD F -> FORWARD")); }
  } else if (c == 'B') {
    if (neckMode) moveTilt(tiltAngle - servoStep);
    else { drive(-1, -1); Serial.println(F("CMD B -> BACKWARD")); }
  } else if (c == 'L') {
    if (neckMode) movePan(panAngle + servoStep);
    else { drive(-1, 1); Serial.println(F("CMD L -> LEFT")); }
  } else if (c == 'R') {
    if (neckMode) movePan(panAngle - servoStep);
    else { drive(1, -1); Serial.println(F("CMD R -> RIGHT")); }
  } else if (c == 'G') {
    drive(0, 1);
    Serial.println(F("CMD G -> FWD LEFT"));
  } else if (c == 'I') {
    drive(1, 0);
    Serial.println(F("CMD I -> FWD RIGHT"));
  } else if (c == 'H') {
    drive(0, -1);
    Serial.println(F("CMD H -> BACK LEFT"));
  } else if (c == 'J') {
    drive(-1, 0);
    Serial.println(F("CMD J -> BACK RIGHT"));
  } else if (c == 'Q') {
    setSpeedValue(255);
    Serial.println(F("CMD Q -> SPEED 255"));
  } else if (c >= '0' && c <= '9') {
    setSpeedValue(map(c - '0', 0, 9, 0, 255));
    Serial.print(F("CMD "));
    Serial.print(c);
    Serial.print(F(" -> SPEED "));
    Serial.println(speedVal);
  }
  // Pan/Tilt neck commands (only affect the commanded servo)
  else if (c == 'W' || c == 'Y') {
    moveTilt(tiltAngle + servoStep);
  } else if (c == 'X') {
    moveTilt(tiltAngle - servoStep);
  } else if (c == 'A') {
    movePan(panAngle + servoStep);
  } else if (c == 'Z') {
    movePan(panAngle - servoStep);
  } else if (c == 'C') {
    centerNeck();
  } else if (c == '+' || c == 'U') {
    setServoStep(servoStep + (servoStep < 5 ? 1 : 5));
  } else if (c == '-' || c == 'N') {
    setServoStep(servoStep - (servoStep <= 5 ? 1 : 5));
  } else {
    Serial.print(F("IGNORED: 0x"));
    Serial.println((unsigned char)raw, HEX);
  }
}
