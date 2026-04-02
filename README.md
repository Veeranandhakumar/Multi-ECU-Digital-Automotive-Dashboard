# 🚗 CAN-Based Digital Car Dashboard
### Multi-ECU Distributed Embedded System — LPC2129 · CAN Bus · Real Hardware

[![Platform](https://img.shields.io/badge/Platform-LPC2129_ARM7-orange)]()
[![Protocol](https://img.shields.io/badge/Protocol-Classical_CAN-blue)]()
[![ADC](https://img.shields.io/badge/ADC-MCP3204_SPI_12bit-green)]()
[![Build](https://img.shields.io/badge/IDE-Keil_µVision-red)]()
[![License](https://img.shields.io/badge/License-MIT-lightgrey)]()

> **Three independent LPC2129 microcontrollers. One CAN bus. Real sensors. Real hardware.**  
> Designed and built to mirror actual automotive ECU architecture.

---

## Why This Project Is Different

Most embedded projects put everything on a single controller.  
Real vehicles don't — they use a **network of domain-specific ECUs** (Engine, Body, Chassis, Infotainment) each with its own processor, talking over CAN.

This project replicates that architecture:

- **3 physically separate LPC2129 boards** — not a simulation, not a single-chip shortcut
- **Layered driver architecture** — `Driver → Middleware → Application` per ECU
- **Register-level peripheral control** — direct SFR access (no HAL/BSP abstraction)
- **MCP3204 SPI-ADC** for 12-bit resolution sensor readings (vs. internal 10-bit ADC)
- **PWM-controlled motor** with real L293D H-bridge — actual mechanical output for speed
- **SW4 = 100% duty overspeed** — triggers local buzzer on ECU-2 AND a CAN warning flag that activates buzzer + LED on ECU-3 independently

---

## System Architecture

```
  ┌─────────────────────────┐       ┌─────────────────────────┐
  │      ECU-1 (Engine)     │       │     ECU-2 (Vehicle)     │
  │─────────────────────────│       │─────────────────────────│
  │ LM35   → SPI-ADC → °C  │       │ SW1–4  → PWM → Motor    │
  │ HC-SR04→ Timer  → cm   │       │ SPI-ADC→ Battery %       │
  │                         │       │ BUZZER on SW4 (local)   │
  │  TX: CAN ID 0x101       │       │  TX: CAN ID 0x100       │
  └────────────┬────────────┘       └────────────┬────────────┘
               │                                 │
               └──────────────┬──────────────────┘
                              │
               ╔══════════════╧══════════════╗
               ║   CAN BUS (Classical CAN)   ║
               ║  MCP2551 transceivers        ║
               ║  120 Ω end-to-end termination║
               ╚══════════════╤══════════════╝
                              │
               ┌──────────────┴────────────────┐
               │       ECU-3 (Dashboard)        │
               │────────────────────────────────│
               │ Decodes 0x100 → speed, battery │
               │ Decodes 0x101 → temp, fuel     │
               │ 16×2 LCD — live 4-param view   │
               │ Buzzer + LED — 3 alert types   │
               └────────────────────────────────┘
```

---

## ECU Breakdown

### ECU-1 — Engine Monitoring (`ECU1_Engine/ecu1_engine.c`)

| Sensor | Interface | Signal | Conversion |
|--------|-----------|--------|------------|
| LM35 | SPI → MCP3204 (12-bit) | Voltage (V) | `V / 0.01 → °C` |
| HC-SR04 | GPIO + Timer0 (1 MHz) | Echo pulse (µs) | `(ticks × 0.0343) / 2 → cm` |

**CAN TX: ID `0x101`**
```
byteA = temperature (unsigned int, °C)
byteB = fuel distance (unsigned int, cm from sensor to fuel surface)
```

The 12-bit SPI-ADC gives 4× the resolution of the LPC2129's built-in 10-bit ADC — important for the LM35's 10 mV/°C output at low temperatures.

---

### ECU-2 — Vehicle Dynamics (`ECU2_Vehicle/ecu2_vehicle.c`)

| Input | Pin | Duty Cycle | Motor State | Alert |
|-------|-----|------------|-------------|-------|
| SW1 | P0.14 | 25% | Low speed | — |
| SW2 | P0.15 | 50% | Medium | — |
| SW3 | P0.16 | 75% | High | — |
| **SW4** | **P0.17** | **100%** | **OVERSPEED** | 🔴 **Local buzzer + CAN flag=4** |

**PWM configuration:**
- Timer: PWM5 on P0.21 via `PINSEL1`
- Period: `PWMMR0 = 14999` → 1 kHz at 15 MHz PWMCLK
- Duty: `PWMMR5` updated + latched via `PWMLER` on each switch press

**CAN TX: ID `0x100`**
```
byteA = battery percentage (SPI-ADC, scaled to 0–100)
byteB = pwm_flag (1=low, 2=medium, 3=high, 4=overspeed)
```

---

### ECU-3 — Digital Dashboard (`ECU3_Dashboard/ecu3_dashboard.c`)

Receives both IDs in a blocking `can_rx()` loop, decodes by message ID, and:

**LCD Layout:**
```
Line 1: TEMP:XXc  FUEL:xx%
Line 2: SPD:XXXk  B:XX%
```

**Alert matrix:**

| Condition | Trigger | Output |
|-----------|---------|--------|
| `pwm_flag == 4` | SW4 pressed on ECU-2 | 🔴 Buzzer + LED + "!! OVERSPEED !!" banner |
| `fuel_cm >= 25` | Tank nearly empty | 🔴 Buzzer + LED |
| `temp_c >= 80`  | Engine overtemp | 🔴 Buzzer + LED |

---

## Hardware

| Component | Qty | Notes |
|-----------|-----|-------|
| LPC2129 (ARM7TDMI-S, 60 MHz) | 3× | One per ECU |
| MCP2551 / SN65HVD230 | 3× | CAN transceivers |
| MCP3204 | 2× | 12-bit SPI-ADC (ECU-1, ECU-2) |
| LM35 | 1× | 10 mV/°C, read via SPI-ADC |
| HC-SR04 | 1× | Ultrasonic fuel-level sensor |
| DC Motor + L293D | 1× | Speed simulation |
| 16×2 LCD (HD44780) | 1× | 4-bit mode, P0.8–13 |
| Buzzer | 2× | ECU-2 local + ECU-3 dashboard |
| LED | 1× | ECU-3 warning indicator |
| Switches | 4× | SW1–SW4 speed control |
| 120 Ω resistors | 2× | CAN bus termination (both ends) |

---

## Repository Structure

```
CAN-Dashboard/
├── common/
│   └── drivers/
│       ├── can_driver.h    ← CAN2 init, TX, RX (shared by all ECUs)
│       ├── lcd_driver.h    ← HD44780 4-bit LCD driver
│       ├── spi_adc.h       ← SPI master + MCP3204 12-bit ADC
│       └── delay.h         ← Timer0 delay_s / delay_ms
│
├── ECU1_Engine/
│   └── ecu1_engine.c       ← LM35 + HC-SR04 → CAN TX 0x101
│
├── ECU2_Vehicle/
│   └── ecu2_vehicle.c      ← PWM + SPI-ADC → CAN TX 0x100
│
├── ECU3_Dashboard/
│   └── ecu3_dashboard.c    ← CAN RX → LCD + Alert logic
│
└── docs/
    └── project_report.pdf
```

---

## Software Design

```
┌──────────────────────────────────────────────────┐
│              Application Layer                   │
│  ECU-specific logic · CAN frame packing          │
│  Alert evaluation · Dashboard rendering          │
├──────────────────────────────────────────────────┤
│              Middleware Layer                    │
│  Sensor data conversion (V→°C, count→cm, V→%)   │
│  PWM duty-cycle management                       │
├──────────────────────────────────────────────────┤
│               Driver Layer                       │
│  can_driver.h · lcd_driver.h · spi_adc.h         │
│  delay.h · Direct LPC2129 SFR access             │
└──────────────────────────────────────────────────┘
```

All three ECUs share the same `common/drivers/` layer. Each ECU's `main.c` only contains application-level logic.

---

## How to Build and Flash

```bash
# Toolchain: Keil µVision 5 with ARM-MDK for LPC2129

# 1. Open Keil project for each ECU (create one per folder)
# 2. Add the relevant .c file + common/drivers/ to include path
# 3. Set target: LPC2129, XTAL=12MHz, PCLK=60MHz
# 4. Build → Flash via Flash Magic (ISP/UART) or JTAG

# Hardware setup:
# - Connect all CAN-H together, all CAN-L together (twisted pair)
# - Place 120Ω across CAN-H/CAN-L at each END of the bus
# - Common GND across all three boards
# - Power up ECU-3 first (dashboard ready to receive)
# - Then ECU-1 and ECU-2 start transmitting
```

---

## Testing Methodology

```
Phase 1 → Individual sensor test via UART debug (commented out in final code)
Phase 2 → CAN loopback: single ECU sends and reads its own frame
Phase 3 → Two-node: ECU-1 → ECU-3 (verify temperature/fuel display)
Phase 4 → Two-node: ECU-2 → ECU-3 (verify speed/battery + SW4 alert)
Phase 5 → Full 3-node integration test
Phase 6 → Fault injection: cover HC-SR04, press SW4, heat LM35
```

---

## Key Technical Points

- **SPI-ADC (MCP3204)** — 12-bit resolution vs LPC2129's internal 10-bit. The 3-byte SPI protocol, CS management, and 12-bit reconstruction (`((hbyte & 0x0F) << 8) | lbyte`) are fully implemented from the datasheet.
- **Timer0 dual-use** — Timer0 is shared between `delay_us()` (for HC-SR04 trigger) and `get_fuel_distance()` (echo counting). The reset sequence (`T0TCR = 0x02`) ensures clean reuse without counter carry-over.
- **PWM latch mechanism** — `PWMLER` (Latch Enable Register) prevents mid-cycle glitches when updating `PWMMR5`. Written after every duty-cycle change.
- **CAN RX polling** — `C2GSR[0]` (Receive Buffer Status) polled in a tight loop. An interrupt-driven version would use the CAN interrupt vector — a natural upgrade path.
- **Buzzer dual activation** — ECU-2's local buzzer fires immediately on SW4 (hardware-close response). ECU-3's buzzer fires when the CAN flag arrives — demonstrating distributed alert handling.

---

## Future Roadmap

- [ ] FreeRTOS — task per sensor, CAN TX task with queue
- [ ] CAN interrupt-driven RX (C2IER) instead of polling
- [ ] UDS protocol (ISO 14229) — fault code storage and readout
- [ ] TFT graphical display — replace 16×2 LCD
- [ ] SD card data logging — trip recorder
- [ ] Second HC-SR04 on ECU-2 for collision detection

---

## Hardware Prototype

> 📸 *Add photos here — three boards wired together with a running LCD*  
> A real hardware photo is the single most impactful thing you can add to this README.

---

## Author

**Veeranandhakumar G** — Embedded Systems Engineer  
*Built on real hardware. Register-level. No shortcuts.*

---

<div align="center">
<sub>LPC2129 · ARM7TDMI · Classical CAN · MCP2551 · MCP3204 · LM35 · HC-SR04 · L293D · PWM · Keil µVision</sub>
</div>
