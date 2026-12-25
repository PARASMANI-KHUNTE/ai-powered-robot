#include <AFMotor.h>
#include <SoftwareSerial.h>

SoftwareSerial bt(A0, A1);  // RX (from HC-05 TXD), TX (to HC-05 RXD via divider)

AF_DCMotor motors[4] = {AF_DCMotor(1), AF_DCMotor(2), AF_DCMotor(3), AF_DCMotor(4)};

const bool isLeft[4] = {true, true, false, false};
const int flip[4] = {1, 1, 1, 1};

const unsigned long MAX_RUN_MS = 3000;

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
    char c = toupper(bt.read());
    bt.write(c);
    Serial.write(c);
    bool valid = true;

    if      (c == 'F') drive(1, 1);
    else if (c == 'B') drive(-1, -1);
    else if (c == 'L') drive(-1, 1);
    else if (c == 'R') drive(1, -1);
    else if (c == 'S') drive(0, 0);
    else if (c >= '0' && c <= '9') {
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