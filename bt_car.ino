#include <AFMotor.h>
#include <SoftwareSerial.h>

SoftwareSerial bt(A0, A1);  // RX (from HC-05 TXD), TX (to HC-05 RXD via divider)

AF_DCMotor motors[4] = {AF_DCMotor(1), AF_DCMotor(2), AF_DCMotor(3), AF_DCMotor(4)};

// Side mapping for M1..M4. If left/right turns are inverted while F/B work, swap true/false.
const bool isLeft[4] = {false, false, true, true};
const int flip[4] = {1, 1, 1, 1};

const unsigned long MAX_RUN_MS = 3000;
const unsigned int REVERSE_DEADTIME_MS = 40;

int speedVal = 200;
int leftDir = 0, rightDir = 0;
unsigned long lastCmd = 0;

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

void setup() {
  Serial.begin(9600);
  bt.begin(9600);
  drive(0, 0);
}

void loop() {
  if (bt.available()) {
    char raw = bt.read();
    if (raw == '\r' || raw == '\n' || raw == ' ' || raw == '\t') {
      return;
    }

    char c = toupper(raw);
    Serial.write(c);  // Log to USB Serial only; avoid half-duplex bt.write() RX interference.
    bool valid = true;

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
    else valid = false;

    if (valid) lastCmd = millis();
  }

  if ((leftDir || rightDir) && millis() - lastCmd > MAX_RUN_MS) {
    drive(0, 0);
  }
}