# Wiring Schematic — ESP32 + MAX485 + PZEM-017

This document records the physical wiring including jumper colors you used.

## ESP32 Pins
- GPIO 4 (DE/RE control): jumper white
- RX2 (GPIO 16 → Serial2 RX): jumper purple
- TX2 (GPIO 17 → Serial2 TX): jumper orange
- 5V: supply MAX485 Vcc
- GND: common ground with MAX485 and PZEM-017

## MAX485 (typical module)
- Vcc: 5V
- GND: common ground
- RO (receiver out): goes to ESP32 RX2 through voltage divider (to avoid 5V into ESP32):
  - RO → 10k → ESP32 RX2
  - ESP32 RX2 → 20k → GND
- DI (driver in): from ESP32 TX2 (3V3 is OK for MAX485 VIH)
- DE: tied to ESP32 GPIO 4 (control). Jumper color: blue between DE and RE; white to GPIO4.
- RE: tied to ESP32 GPIO 4 (control). Jumper color: blue between DE and RE; white to GPIO4.
- A/B: RS485 differential outputs
  - A: jumper yellow
  - B: jumper blue
- Termination: 120 Ω resistor between A and B at the bus end.
- Bias (if needed): pull-up on A, pull-down on B (e.g., 1k) to keep bus idle.

## PZEM-017 RS485
- Connect A↔A (yellow), B↔B (blue)
- Share GND with ESP32/MAX485

## Notes
- Baud 9600, 8N1 (configured in code).
- `DE/RE` switching has microsecond delays in code to avoid timeouts.
- Ensure twisted pair for A/B and keep cables short.

