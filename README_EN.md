# Puzhong-7 Mecanum-Wheel Smart Car (STC89C52RC)

> Bluetooth remote control + 16×16 LED matrix + buzzer music + cliff / obstacle protection + one-key demo
> Keil C51, bare-metal register access, zero library dependencies.

**English** | [简体中文](README.md)

---

## Contents

- [Features](#features)
- [Hardware](#hardware)
- [Wiring](#wiring)
- [Firmware](#firmware)
- [Commands](#commands)
- [Build](#build)
- [Code structure](#code-structure)
- [Implementation notes](#implementation-notes)
- [Troubleshooting](#troubleshooting)
- [Configuration](#configuration)

---

## Features

| Feature | Description |
|---|---|
| Bluetooth / UART control | Forward, backward, spin left/right, mecanum strafe, diagonal, stop, speed control |
| 16×16 LED matrix | Forward `D→↑`, backward `R→↓`, spin left `L→←`, spin right `R→→`, strafe shows a crab, stop `P` |
| Buzzer | Plays *Lan Hua Cao* (the street-sprinkler tune) while moving; a *The Way I Still Love You* riff while reversing; silent when stopped |
| Cliff / obstacle detection | IR sensors stop the car immediately; also aborts the auto demo |
| One-key demo | Press K6 or wait 3 s after power-on: 45° star pattern, 8 directions, loops forever |
| Speed ramping | Target speed changes by 4% every 10 ms, avoiding inrush current that browns out the 5 V rail |

### Matrix preview

![Matrix icons](点阵图标预览.png)

> Icon order: `D`, `R`, `L`, `P`, ↑, ↓, ←, →, crab, self-test.
> Icons are pre-rotated 90° counter-clockwise in code to match the panel's mounting orientation; use `MATRIX_VFLIP` / `MATRIX_HFLIP` if you mount it differently.

---

## Hardware

| Part | Model / spec | Qty | Notes |
|---|---|---|---|
| MCU board | Puzhong-7 (STC89C52RC, 11.0592 MHz) | 1 | Carries 4× 74HC595, 16×16 matrix header, buzzer |
| Motor driver | L9110S four-channel board | 1 | Drives 4 DC motors |
| Motors | TT gear motor + mecanum wheel | 4 | Omnidirectional |
| Matrix | 16×16 monochrome LED module | 1 | Plugs into the on-board matrix header |
| Bluetooth | HC-05 / HC-06 | 1 | 9600 baud, PIN 1234 |
| IR sensors | HW-096A (4-ch) + HW-096B (1-ch) | 1 each | Cliff / obstacle |
| Power | 5 V 2 A USB adapter or USB 3.0 port | 1 | Motors and matrix share the board's 5 V |

---

## Wiring

### Motors (8 signal + 2 power)

| L9110S | Puzhong-7 | Wheel |
|---|---|---|
| A1 / A2 | P1.0 / P1.1 | Front-left |
| B1 / B2 | P1.2 / P1.3 | Rear-left |
| C1 / C2 | P1.4 / P1.5 | Front-right |
| D1 / D2 | P1.6 / P1.7 | Rear-right |
| + / − | 5 V / GND | Motor supply |

### Bluetooth HC-05

| Module | Puzhong-7 |
|---|---|
| VCC | 5 V |
| GND | GND |
| TXD | P3.0 (MCU RXD) |
| RXD | P3.1 (MCU TXD) |

> TX/RX must be crossed. Remove the P30/P31 jumpers when using Bluetooth, refit them for flashing.

### Sensors

| Module | Puzhong-7 | Notes |
|---|---|---|
| HW-096A OUT1 + OUT4 | P3.2 | Front corners; open-drain outputs wired together |
| HW-096A VCC / GND | 3.3 V / GND | |
| HW-096B OUT | P3.3 | Front-facing obstacle |
| HW-096B VCC / GND | 3.3 V / GND | |

### 16×16 LED matrix (4× 74HC595 in series)

The four 595s are daisy-chained: A/B drive the 16 row anodes, C/D drive the 16 column cathodes, using only 3 control lines.

| Matrix | Connect to | Notes |
|---|---|---|
| P1 – P8 | **J27** (595 A outputs QA1–QA8) | Rows 1–8 |
| P9 – P16 | **J32** (595 B outputs QB1–QB8) | Rows 9–16 |
| SE | P3.4 | 595 serial data (SER) |
| RC | P3.5 | 595 latch clock (RCLK) |
| SC | P3.6 | 595 shift clock (SRCLK) |

> **Leave P0 and P2 completely unconnected.** The matrix no longer uses them.
> The C/D outputs are already hard-wired to the matrix columns on the PCB — no extra wiring needed.

### Buzzer

| From | To | Notes |
|---|---|---|
| **J7** (single-pin pad on the buzzer module) | **P2.5** | Not connected from the factory — one jumper wire is required |

> The buzzer is transistor-driven; a square wave is enough. Without the J7 wire it will never make a sound.

---

## Firmware

| File | Size | Behaviour |
|---|---|---|
| `car_serial.hex` | 14868 B | **Bluetooth / UART control**: idles after power-on, waits for commands |
| `car.hex` / `car_fast.hex` | 14833 B | **Auto demo**: starts the 45° star pattern 3 s after power-on |

Flash with PZ-ISP (or STC-ISP): chip `STC89C5xx-RC`, CH340 port, 9600 or 128000 baud.

> STC requires a **cold start**: click Download, then power-cycle the board immediately.
> Unplug the J7 buzzer wire and the matrix ribbon while flashing to reduce the 5 V load.

---

## Commands

9600 baud. Append `#` to execute immediately (e.g. `F80#`); otherwise a command is executed 30 ms after the last byte.

| Command | Action | Notes |
|---|---|---|
| `F` / `F80` | Forward | Default speed 100%, optional 0–100 |
| `B` | Backward | Also plays the reverse tune |
| `L` / `R` | Spin left / right | Wheels counter-rotate |
| `Q` / `E` | Mecanum strafe left / right | Shows the left-/right-claw crab |
| `S` | Stop | Target speed to zero, ramped down |
| `1`–`9`, `0` | Speed preset | 10%–90%, 100% |
| `V80` | Set speed | 0–100 |
| `T1`–`T4` | Single-motor test | 0.8 s each, for wiring checks |
| `D` | Read sensors | Returns `E0/1 O0/1` (E = cliff, O = obstacle) |
| `M` | Matrix self-test | Test image → crab → P |
| `P` | Ping | Returns `PONG` |
| `?` | Help | Prints the command list |

---

## Build

1. Open `car.uvproj` with Keil uVision5 (C51 toolchain);
2. Press **F7** — the output is `Objects\car.hex`;
3. For the serial build set `DEMO_MODE` to `0` in `config.h`; for the auto demo set it to `1`.

> The current code is ~4.9 KB, so a full PK51 licence is required (the 2 KB evaluation version is too small).

---

## Code structure

```
autocar/
├─ main.c          Init + main loop (also holds the MUSIC_ONLY test branch)
├─ config.h        ★ all pin maps, baud rate, speeds, matrix/buzzer options
├─ common.h        Type definitions
├─ timer.c/.h      Timer0 1 ms tick (software PWM + millisecond counter)
├─ pwm.c/.h        8-channel software PWM on P1.0–P1.7
├─ motor.c/.h      L9110S direction + speed
├─ car.c/.h        Motion combos, speed ramp, motor test, action → display/buzzer
├─ uart.c/.h       UART driver with ring buffer
├─ bt.c/.h         Bluetooth command parser
├─ key.c/.h        K6 button
├─ sensor.c/.h     Cliff / obstacle sensors
├─ demo.c/.h       45° star auto demo
├─ matrix.c/.h     16×16 matrix: 32-bit 595 driver, icons, scanning
├─ buzzer.c/.h     Buzzer: Timer2 tone generation, two tunes
├─ delay.c/.h      Millisecond delay
├─ STARTUP.A51     Keil startup file
└─ car.uvproj      Keil project
```

---

## Implementation notes

### 1. Matrix: four cascaded 595s, 32 bits per row

- A/B drive the 16 row anodes, C/D drive the 16 column cathodes — 3 control lines in total;
- Each row needs **32 bits**: `[right 8 cols][left 8 cols][bottom 8 rows][top 8 rows]` (the first bits shifted end up at the far end of the chain);
- The 595 shifts each byte LSB-first, so every byte is bit-reversed in software to keep left/top aligned;
- The next row's data is shifted **before** latching, so each row is lit for almost its entire 1 ms slot — that is the maximum brightness a 1/16 multiplex can give.

### 2. Scanning moved out of the interrupt

Bit-banging 32 bits takes ~0.4 ms. Inside the Timer0 ISR that would:

- consume ~40% of the CPU;
- chop the buzzer's 70–200 µs square-wave toggles, which sounds like electrical noise.

So the scan now runs in the main loop (`matrix_poll()`, still one row per millisecond) and the ISR only advances the software PWM and the millisecond counter. The buzzer waveform stays clean.

### 3. Buzzer: Timer2 tone generation

- Buzzer on P2.5 through a transistor;
- The STC89C52's **Timer2** (16-bit auto-reload) generates the square wave, so Timer0 (PWM + matrix) and Timer1 (UART baud rate) are untouched;
- The ISR must toggle with a **whole-port XOR** (`P2 ^= 0x20`), not `BUZ = !BUZ`: the latter reads the pin back, and the transistor base holds it low, so the output would never toggle (this was a real bug);
- The tunes are `{note, duration}` tables in 10 ms units, with a short gap between repeated notes so the melody is articulated.

### 4. Speed ramp

The target speed changes by 4% every 10 ms (0 → 100% in ~250 ms), preventing four motors from starting simultaneously and collapsing the 5 V rail.

---

## Troubleshooting

| Symptom | Cause | Fix |
|---|---|---|
| "Chip write timeout" while flashing | No cold start / jumpers missing / Bluetooth on P3.0–P3.1 | Click Download then power-cycle; refit P30/P31 jumpers; unplug Bluetooth |
| Garbage on the phone | Module not at 9600, or a 12 MHz board | Restore 9600; for 12 MHz boards use 4800 |
| Car hums but does not move | 5 V supply too weak, L9110S power missing | Use a 5 V/2 A port; check + / − wiring |
| Board resets when motors start | 5 V sag from motors + matrix | Lower speed, power the matrix separately, add 1000 µF |
| One wheel spins backwards | Motor polarity | Set `INV_xx` in `config.h` or swap the two wires |
| Car spins while driving forward | Left/right sides reversed | Swap `M_LF/M_LR` with `M_RF/M_RR` |
| Matrix all dark / inverted | Wrong polarity | Flip `MATRIX_ROW_ACTIVE_LOW` / `MATRIX_COL_ACTIVE_LOW` |
| Matrix upside down / mirrored | Row / column order | Set `MATRIX_VFLIP` / `MATRIX_HFLIP` |
| Only one scrolling horizontal line | 32-bit chain order wrong | Set `MATRIX_CHAIN_COL_FIRST` to 0 |
| Buzzer silent | J7 not wired | Add a jumper from J7 to P2.5 |
| Buzzer buzzes / hisses | Scan ISR chopping the waveform | Already fixed by `matrix_poll()` |
| Music out of tune | Note table or score | Edit `note_t[]` / `music[]` in `buzzer.c` |

---

## Configuration

| Macro | Purpose | Current |
|---|---|---|
| `FOSC` | Crystal frequency | 11.0592 MHz |
| `UART_BAUD` | Bluetooth baud rate | 9600 |
| `PWM_STEPS` | Software PWM levels | 20 (50 Hz) |
| `CAR_RAMP_STEP` | Speed change per 10 ms | 4 |
| `DEFAULT_SPEED` | Default speed | 100 |
| `DEMO_MODE` | 1 = auto demo, 0 = serial | 1 |
| `MATRIX_ALL_595` | 1 = rows and columns both via 595 | 1 |
| `MATRIX_LETTER_MS` | Letter shown before the arrow | 300 ms |
| `MATRIX_SPLASH_MS` | Power-on self-test image | 1200 ms |
| `BUZZER_TEST` | 1 = play a sample at power-on | 0 |
| `MUSIC_ONLY` | 1 = music-only test build | 0 |

---

## Notes

- Built for coursework / learning; both `car.hex` and `car_serial.hex` are provided and can be flashed directly;
- There are no encoders or gyro, so the demo's angles and distances are **open-loop, time-based** — drift is expected;
- If the mecanum strafe direction is reversed, swap the wheel patterns of `car_strafe_left` / `car_strafe_right` in `car.c`.
