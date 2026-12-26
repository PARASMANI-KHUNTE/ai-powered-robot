#include <AFMotor.h>
#include <SoftwareSerial.h>

SoftwareSerial bt(A0, A1);  // RX (from HC-05 TXD), TX (to HC-05 RXD via divider)

// Optional instant Bluetooth-disconnect failsafe:
// Connect HC-05 STATE pin -> Arduino A2, then set USE_BT_STATE_PIN to true.
const bool USE_BT_STATE_PIN = false;
const int BT_STATE_PIN = A2;

AF_DCMotor motors[4] = {AF_DCMotor(1), AF_DCMotor(2), AF_DCMotor(3), AF_DCMotor(4)};

// Side mapping for M1..M4. If left/right turns are inverted while F/B work, swap true/false.
const bool isLeft[4] = {false, false, true, true};
const int flip[4] = {1, 1, 1, 1};

// Shared-battery brownout protection (soft-start PWM ramping + reversal dead-time)
const unsigned int REVERSE_DEADTIME_MS = 120;
const unsigned int RAMP_INTERVAL_MS = 18;
const int RAMP_STEP = 15;

int speedVal = 150;     // Safer default for shared battery (adjustable 0-9 / Q up to 255)
int currentPwm = 0;

int leftDir = 0, rightDir = 0;
int targetLeft = 0, targetRight = 0;

bool inDeadtime = false;
unsigned long deadtimeStart = 0;
unsigned long lastRampMs = 0;

void applyMotors(int pwm) {
  for (int i = 0; i < 4; i++) {
    int d = (isLeft[i] ? leftDir : rightDir) * flip[i];
    if (d == 0 || pwm <= 0) {
      motors[i].setSpeed(0);
      motors[i].run(RELEASE);
    } else {
      motors[i].setSpeed(pwm);
      motors[i].run(d > 0 ? FORWARD : BACKWARD);
    }
  }
}

void stopAll() {
  inDeadtime = false;
  targetLeft = 0;
  targetRight = 0;
  leftDir = 0;
  rightDir = 0;
  currentPwm = 0;
  applyMotors(0);
}

void drive(int l, int r) {
  if (l == 0 && r == 0) {
    stopAll();
    return;
  }

  // Ignore redundant identical commands so we don't re-write the shift register or re-ramp.
  if (l == targetLeft && r == targetRight) {
    return;
  }

  bool reversing = (leftDir != 0 && l == -leftDir) || (rightDir != 0 && r == -rightDir);
  targetLeft = l;
  targetRight = r;

  if (reversing) {
    // Release motors with PWM=0 first so back-EMF settles before reversing direction.
    leftDir = 0;
    rightDir = 0;
    currentPwm = 0;
    applyMotors(0);
    inDeadtime = true;
    deadtimeStart = millis();
  } else {
    // Start smoothly from 0 if coming from stopped; keep current PWM if just steering.
    if (leftDir == 0 && rightDir == 0) {
      currentPwm = 0;
    }
    inDeadtime = false;
    leftDir = l;
    rightDir = r;
    lastRampMs = millis() - RAMP_INTERVAL_MS;  // Begin first ramp step right away.
  }
}

void updateMotors() {
  unsigned long now = millis();

  if (inDeadtime) {
    if (now - deadtimeStart >= REVERSE_DEADTIME_MS) {
      inDeadtime = false;
      leftDir = targetLeft;
      rightDir = targetRight;
      currentPwm = 0;
      lastRampMs = now - RAMP_INTERVAL_MS;
    }
    return;
  }

  if (leftDir == 0 && rightDir == 0) {
    return;
  }

  if (currentPwm != speedVal && (now - lastRampMs >= RAMP_INTERVAL_MS)) {
    lastRampMs = now;
    if (currentPwm < speedVal) {
      currentPwm += RAMP_STEP;
      if (currentPwm > speedVal) currentPwm = speedVal;
    } else {
      currentPwm -= RAMP_STEP;
      if (currentPwm < speedVal) currentPwm = speedVal;
    }
    applyMotors(currentPwm);
  }
}

void setup() {
  Serial.begin(9600);
  if (USE_BT_STATE_PIN) {
    pinMode(BT_STATE_PIN, INPUT);
  }
  stopAll();
  bt.begin(9600);
  Serial.println(F("READY (soft-start enabled)"));
}

void loop() {
  if (USE_BT_STATE_PIN &&
      (leftDir != 0 || rightDir != 0 || targetLeft != 0 || targetRight != 0) &&
      digitalRead(BT_STATE_PIN) == LOW) {
    stopAll();
    Serial.println(F("BT DISCONNECTED -> STOP"));
  }

  if (bt.available()) {
    char raw = bt.read();
    if (raw == '\r' || raw == '\n' || raw == ' ' || raw == '\t') {
      return;
    }

    char c = toupper(raw);
    Serial.write(c);  // Log to USB Serial only; avoid half-duplex bt.write() RX interference.

    if      (c == 'F') drive(1, 1);              // Forward
    else if (c == 'B') drive(-1, -1);            // Backward
    else if (c == 'L') drive(-1, 1);             // Turn Left (in place)
    else if (c == 'R') drive(1, -1);             // Turn Right (in place)
    else if (c == 'G') drive(0, 1);              // Forward Left
    else if (c == 'I') drive(1, 0);              // Forward Right
    else if (c == 'H') drive(0, -1);             // Backward Left
    else if (c == 'J') drive(-1, 0);             // Backward Right
    else if (c == 'S' || c == 'D') drive(0, 0);  // Stop / All Stop
    else if (c == 'Q') {                         // Max speed (100%)
      speedVal = 255;
    }
    else if (c >= '0' && c <= '9') {             // Speed 0%..90%
      speedVal = map(c - '0', 0, 9, 0, 255);
    }
  }

  updateMotors();
}
