# Smart Fire & Gas Early-Warning System (Adaptive Rate-of-Rise)

An embedded multi-sensor fire and gas early-warning prototype built on **Arduino Uno (ATmega328P)** using **auto-baseline calibration**, **moving-average noise filtering**, **rate-of-rise (Δ/Δt) detection**, and a **3-stage non-blocking Finite State Machine (FSM)**.

## Why This Approach?
Conventional low-cost gas and fire alarms rely on fixed static thresholds, which often trigger false alarms when ambient air drifts or respond too late during a real hazard. This project addresses both issues by calibrating a fresh baseline at boot and monitoring how fast gas concentration and temperature rise per second.

## Key Features
- **5-Second Auto-Baseline Calibration:** Samples clean ambient air at startup (25 readings) to establish a dynamic `gasBaseline` with an OLED progress indicator.
- **Moving-Average Noise Filter:** Uses a 3-sample circular buffer to smooth raw MQ135 ADC jitter without delaying rapid hazard spikes.
- **Rate-of-Rise Detection (ΔG/Δt & ΔT/Δt):** Triggers early warning on sudden upward jumps before absolute danger limits are crossed.
- **3-Stage Finite State Machine (FSM):** Non-blocking `millis()`-driven states — `SAFE`, `WARNING` (1200 Hz beep + blinking Red LED), and `EMERGENCY` (alternating dual-tone siren 2500 Hz / 1800 Hz + alternating Red LEDs + inverted OLED banner).
- **Dual Telemetry:** Live local dashboard on an SH1106 128×64 I2C OLED plus 9600-baud Serial Plotter output (`Gas`, `Baseline`, `DeltaGas`, `TempC`).
- **Stability & Memory Optimizations:** Uses `F()` Flash-string macros, integer-only processing to preserve Arduino Uno SRAM alongside the 1,024-byte SH1106 display buffer, and `Wire.setWireTimeout(3000, true)` to prevent I2C bus lockups.

## Hardware Components
| Component | Specification |
| :--- | :--- |
| Microcontroller | Arduino Uno (ATmega328P, 5V, 10-bit ADC) |
| Gas & Smoke Sensor | MQ135 Module (analog output) |
| Temp & Humidity Sensor | DHT11 Digital Sensor |
| Display | 0.96" I2C OLED (`DST-015`, **SH1106** driver, addr `0x3C`) |
| Indicators | 2× Red 5 mm LEDs (with 220 Ω resistors) + 5V Active Buzzer |

## Pinout & Wiring
| Component | Module Pin | Arduino Uno Pin |
| :--- | :--- | :--- |
| MQ135 Gas Sensor | VCC / GND / A0 | 5V / GND / A0 |
| DHT11 Sensor | VCC / GND / DATA | 5V / GND / D2 |
| SH1106 OLED | VCC / GND / SDA / SCL | 5V / GND / A4 / A5 |
| Red LED 1 & 2 | Anode (+) via 220 Ω | D6 & D7 (Cathodes to GND) |
| Active Buzzer | Positive (+) | D8 (Negative to GND) |

## Required Arduino Libraries
Install via **Arduino IDE → Library Manager**:
- `Adafruit GFX Library`
- `Adafruit SH110X`
- `DHT sensor library` (by Adafruit)

## How to Run
1. Open `Smart_Fire_Gas_Warning/Smart_Fire_Gas_Warning.ino` in Arduino IDE.
2. Select **Board:** `Arduino Uno` and the correct **COM Port**.
3. Click **Upload**.
4. Open **Serial Monitor** or **Serial Plotter** at **9600 baud**.

## Key Hardware Debugging Lessons
- Identified the OLED module (`DST-015`) uses an **SH1106** controller rather than SSD1306, resolved using `Adafruit_SH110X` and `display.setContrast(255)`.
- Mitigated 5V rail sag caused by the MQ135 heater (~150–180 mA) during startup via a boot stabilization delay, hollow calibration bar (`drawRect`), and optional dedicated 5V supply guidance.
- Reduced Uno SRAM stack pressure and I2C hang risks using `F()` macros, integer-only loop variables, `Wire.setWireTimeout(3000, true)`, and automatic OLED I2C health checks (`OLED:OK` / `OLED:ERR`).

## Author
**Ayushi Gupta** — Final-Year B.Tech ECE, SCRIET, CCS University, Meerut  
LinkedIn: https://linkedin.com/in/ayushi-gupta-embedded | GitHub: https://github.com/ayushi-gupta9919
