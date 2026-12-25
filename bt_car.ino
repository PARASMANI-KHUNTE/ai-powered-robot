#include <AFMotor.h>
#include <Servo.h>
#include <SoftwareSerial.h>

SoftwareSerial bt(A0, A1);  // RX (from HC-05 TXD), TX (to HC-05 RXD via divider)

AF_DCMotor motors[4] = {AF_DCMotor(1), AF_DCMotor(2), AF_DCMotor(3), AF_DCMotor(4)};

// Pan/Tilt neck servos on Adafruit Motor Shield v1 headers
const int PAN_PIN = 10;   // SERVO1 (bottom servo: left/right)
const int TILT_PIN = 9;   // SERVO2 (upper servo: up/down)
const int PAN_MIN = 10, PAN_MAX = 170;
const int TILT_MIN = 30, TILT_MAX = 150;
const int SERVO_STEP = 10;

Servo panServo;
Servo tiltServo;
int panAngle = 90;
int tiltAngle = 90;

// Side mapping for M1..M4. If left/right turns are inverted while F/B work, swap true/false.
const bool isLeft[4] = {false, false, true, true};
const int flip[4] = {1, 1, 1, 1};

const unsigned int REVERSE_DEADTIME_MS = 40;

int speedVal = 200;
int leftDir = 0, rightDir = 0;

void apply() {
  for (int i = 0; i < 4; i++) {
    int d = (isLeft[i] ? leftDir : rightDir) * flip[i];
    motors[i].setSpeed(speedVal);
    motors[i].run(d > 0 ? FORWARD : d < 0 ? BACKWARD : RELEASE);
  }
}

void drive(int l, int r) {
  // Brief release before reversing direction to avoid stall current spikes / brownouts.
  bool reversing = (leftDir != 0 && l == -leftDir) || (rightDir != 0 && r == -rightDir);
  if (reversing) {
    for (int i = 0; i < 4; i++) {
      motors[i].run(RELEASE);
    }
    delay(REVERSE_DEADTIME_MS);
  }
  leftDir = l;
  rightDir = r;
  apply();
}

void setNeck(int pan, int tilt) {
  panAngle = constrain(pan, PAN_MIN, PAN_MAX);
  tiltAngle = constrain(tilt, TILT_MIN, TILT_MAX);
  panServo.write(panAngle);
  tiltServo.write(tiltAngle);
}

void setup() {
  Serial.begin(9600);
  bt.begin(9600);
  drive(0, 0);

  panServo.attach(PAN_PIN);
  tiltServo.attach(TILT_PIN);
  setNeck(90, 90);  // Center both servos on startup
}

void loop() {
  if (bt.available()) {
    char raw = bt.read();
    if (raw == '\r' || raw == '\n' || raw == ' ' || raw == '\t') {
      return;
    }

    char c = toupper(raw);
    Serial.write(c);  // Log to USB Serial only; avoid half-duplex bt.write() RX interference.

    if      (c == 'F') drive(1, 1);     // Forward
    else if (c == 'B') drive(-1, -1);   // Backward
    else if (c == 'L') drive(-1, 1);    // Turn Left (in place)
    else if (c == 'R') drive(1, -1);    // Turn Right (in place)
    else if (c == 'G') drive(0, 1);     // Forward Left
    else if (c == 'I') drive(1, 0);     // Forward Right
    else if (c == 'H') drive(0, -1);    // Backward Left
    else if (c == 'J') drive(-1, 0);    // Backward Right
    else if (c == 'S' || c == 'D') drive(0, 0);  // Stop / All Stop
    else if (c == 'Q') {                // Max speed (100%)
      speedVal = 255;
      apply();
    }
    else if (c >= '0' && c <= '9') {    // Speed 0%..90%
      speedVal = map(c - '0', 0, 9, 0, 255);
      apply();
    }
    // Pan/Tilt neck remote commands
    else if (c == 'W') setNeck(panAngle, tiltAngle + SERVO_STEP);  // Tilt Up
    else if (c == 'X') setNeck(panAngle, tiltAngle - SERVO_STEP);  // Tilt Down
    else if (c == 'A') setNeck(panAngle + SERVO_STEP, tiltAngle);  // Pan Left
    else if (c == 'Z') setNeck(panAngle - SERVO_STEP, tiltAngle);  // Pan Right
    else if (c == 'C') setNeck(90, 90);                            // Center Neck
  }
}