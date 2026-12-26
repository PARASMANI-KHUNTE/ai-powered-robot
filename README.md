# AI Powered Robot

An AI-powered mobile robot built in iterative phases — starting from a Bluetooth-controlled 4WD base and evolving into an ESP32-integrated robot with a pan/tilt neck and a web server featuring swappable AI backends.

## Roadmap

### Phase 1: Robot Base *(Current)*
- 4WD chassis driven by an Arduino with an Adafruit Motor Shield (`AFMotor`).
- Wireless control via an HC-05 Bluetooth module using `SoftwareSerial`.
- Single-character serial commands for movement, speed control, and a built-in safety timeout.

### Phase 2: ESP32 & Tilt Neck
- Integrate an ESP32 microcontroller to communicate with and extend the base platform.
- Add a 2-servo pan/tilt neck mechanism for camera/sensor orientation.

### Phase 3: Web Server with Swappable AI
- Host a web server interface for remote control, live telemetry, and interaction.
- Implement a modular architecture that supports swapping between different AI models/providers.

### Phase 4: Assembly & Testing
- Full mechanical and electrical assembly of the robot.
- End-to-end testing, calibration, and tuning of movement, servos, and AI integration.

---

## Phase 1: Hardware & Wiring

- **Microcontroller**: Arduino Uno (or compatible)
- **Motor Driver**: Adafruit Motor Shield v1 (`AFMotor` library)
- **Motors**: 4× DC gear motors connected to M1–M4
  - M1, M2: Left side
  - M3, M4: Right side
- **Bluetooth Module**: HC-05
  - Arduino `A0` (RX) ← HC-05 `TXD`
  - Arduino `A1` (TX) → HC-05 `RXD` (via voltage divider for 3.3V logic)
- **Baud Rate**: `9600` (both `Serial` and Bluetooth)

## Phase 1: Control Protocol

Send single uppercase/lowercase characters over Bluetooth (supports both serial terminal apps and standard mobile Bluetooth RC Controller apps). Received commands are logged to USB Serial.

| Command | Action |
| :--- | :--- |
| `F` | Move Forward |
| `B` | Move Backward |
| `L` | Turn Left (in place) |
| `R` | Turn Right (in place) |
| `G` | Forward Left |
| `I` | Forward Right |
| `H` | Backward Left |
| `J` | Backward Right |
| `S` / `D` | Stop (release all motors) |
| `0`–`9` | Set speed (`0` = 0, `9` = 255) |
| `Q` | Max speed (255) |

### Control Behavior & Stability
- Continuous remote-control mode: motors keep running until a stop command (`S` / `D`) or another direction command is received.
- **Soft-start PWM ramping (shared-battery friendly)**: ramps motors non-blockingly from `0` → `speedVal` (`+15` every `18 ms`) to cut inrush current spikes that can disconnect the HC-05. Default speed is `150` (still adjustable via `0`–`9` and `Q`).
- Reversing direction sets PWM to `0` and releases motors for `120 ms` so back-EMF settles before reversing.
- Redundant identical drive commands are skipped to avoid unnecessary shift-register writes.
- Optional instant disconnect failsafe: wire HC-05 `STATE` → Arduino `A2` and set `USE_BT_STATE_PIN = true` in `bt_car.ino` to stop immediately if Bluetooth drops.
- `bt.write()` echo is disabled to avoid half-duplex `SoftwareSerial` RX interruptions during continuous mobile app input.
- Line endings and whitespace (`\r`, `\n`, spaces) are ignored.

### Hardware Tip (Brownout Prevention)
If the robot stops and requires a full power cycle, power the Adafruit Motor Shield from a **separate battery pack** (remove the `PWR` jumper on the shield) rather than sharing the Arduino's supply rail, and add a decoupling capacitor (`100µF`–`470µF`) across motor power.

## Setup (Phase 1)

1. Open [`bt_car.ino`](./bt_car.ino) in the Arduino IDE.
2. Install the **Adafruit Motor Shield library** (`AFMotor`).
3. Select your board and COM port, then upload the sketch.
4. Pair with the HC-05 module and send commands using any Bluetooth Serial Terminal app (at 9600 baud).

## Repository Structure

```text
.
├── bt_car.ino    # Phase 1: Arduino Bluetooth 4WD base controller
└── README.md     # Project documentation and roadmap
```
