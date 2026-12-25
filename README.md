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
| `W` / `Y` | Tilt neck Up (`+step`, `30°`–`150°`) |
| `X` | Tilt neck Down (`-step`, `30°`–`150°`) |
| `A` | Pan neck Left (`+step`, `10°`–`170°`) |
| `Z` | Pan neck Right (`-step`, `10°`–`170°`) |
| `C` | Center neck (`90°`, `90°`) |
| `+` / `U` | Increase servo step size (faster, up to `15°`) |
| `-` / `N` | Decrease servo step size (finer, down to `1°`, default `5°`) |
| `M` | Toggle `F`/`B`/`L`/`R` between **DRIVE** mode (default) and **NECK** D-Pad mode |
| `E` | Switch to **NECK** mode (stops motors; `F`=Up, `B`=Down, `L`=Left, `R`=Right) |
| `K` | Switch back to **DRIVE** mode (`F`/`B`/`L`/`R` control 4WD motors) |

> **Using RC Car + D-Pad Separately**:
> - **Option 1 (no mode switching)**: Leave the app on default `DRIVE` mode for **RC Car**, and configure the **D-Pad** buttons in app settings to send `W` (Up), `X` (Down), `A` (Left), `Z` (Right), `C` (Center).
> - **Option 2 (if D-Pad also sends `F`/`B`/`L`/`R`)**: Send **`E`** (or toggle with **`M`**) to route `F`/`B`/`L`/`R` to the pan/tilt neck (motors stop automatically), and **`K`** (or **`M`**) to return to RC Car driving.

### Phase 2: Pan/Tilt Neck Wiring & Isolation
- **Bottom Servo (Pan — left/right)**: `SERVO1` header → Arduino pin `D10`
- **Upper Servo (Tilt — up/down)**: `SERVO2` header → Arduino pin `D9`
- Wire colors: Brown/Black → `-` (`GND`), Red → `+` (`5V`), Orange/Yellow → `S` (`Signal`).
- Servos start **detached** with signal lines held `LOW` on boot — nothing moves until explicitly commanded.
- To prevent AVR `Servo.h` (Timer 1) and `SoftwareSerial` (`PCINT1`) interrupt collisions, Bluetooth RX is briefly paused (`bt.end()`) only while the single commanded servo moves, then the servo detaches and Bluetooth resumes (`bt.begin(9600)`).
- Center (`C`) moves Pan then Tilt sequentially to reduce peak current spikes.
- To protect internal plastic gears, `servo.write(currentAngle)` is called **before** `attach()` (preventing the default `90°` re-attach snap), and movement ramps smoothly `1°` at a time (`20 ms/deg`, ~50°/s).

### Control Behavior & Stability
- Continuous remote-control mode: motors keep running until a stop command (`S` / `D`) or another direction command is received.
- Drive commands only affect motors (servos remain detached); neck commands only attach and move the specific servo requested.
- Stopped motors always set PWM to `0` before `RELEASE`, and redundant identical drive commands are skipped.
- Reversing direction briefly releases motors (`40 ms`) to reduce inrush/stall current spikes and prevent brownouts.
- `bt.write()` echo is disabled to avoid half-duplex `SoftwareSerial` RX interruptions during continuous mobile app input.
- Line endings and whitespace (`\r`, `\n`, spaces) are ignored, and unknown bytes are logged to USB Serial in hex.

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
