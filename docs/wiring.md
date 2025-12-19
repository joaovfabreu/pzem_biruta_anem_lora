# Esquemático textual (RS485 com ESP32 e PZEM-017)

Este é um diagrama textual para registrar as ligações e cores de jumpers.

## Ligações principais
- ESP32 GPIO4 → DE/RE (MAX485): jumper branco
- DE ↔ RE (MAX485): jumper azul (ligados entre si)
- ESP32 RX (GPIO16) ← RO (MAX485): jumper roxo
- ESP32 TX (GPIO17) → DI (MAX485): jumper laranja
- RS485 barramento: A = jumper amarelo, B = jumper azul
- GND comum entre ESP32, MAX485 e PZEM-017
- MAX485 Vcc = 5V (recomendado)
  - Se 5V, colocar divisor de tensão em RO→RX(ESP32):
    - RO —[10k]— RX(ESP32)
    - RX(ESP32) —[20k]— GND

## Notas de integridade de sinal
- Terminação: 120 Ω entre A e B no final do barramento
- Bias (se o transceptor/módulo não tiver): pull-up em A e pull-down em B
- Cabos A/B torcidos, curtos e com GND comum

## Layout Modbus
- Mestre: ESP32 (Serial2, 9600 8N1)
- Escravo: PZEM-017 no endereço 0x01
- Leituras: tentativa de 10 registradores; se endereço ilegal, usa leitura de 6 registradores
# Fiação e Esquemático (texto)

> ESP32 ↔ MAX485 ↔ PZEM-017

```
ESP32 (3V3)                               MAX485 (Vcc=5V)                         PZEM-017

GPIO17 (TX2)  ------------------------->  DI
GPIO16 (RX2)  <-- divisor 10k/20k -----  RO
GPIO4         ------------------------->  DE
GPIO4         ------------------------->  RE
GND           --------------------------  GND  -------------------------------    GND
5V (esp/alimentação externa) ----------  Vcc

(A)  -----------------------------------  A  ---------------------------------    A
(B)  -----------------------------------  B  ---------------------------------    B
```

- Divisor no RO (se MAX485=5V):
  - RO → 10k → RX(ESP32)
  - RX(ESP32) → 20k → GND
- Terminação: 120 Ω entre A e B na extremidade do barramento.
- Bias (se necessário): pull-up (ex. 680 Ω–1k) em A e pull-down em B.
- Cabos A/B torcidos; mantenha curtos.

## Cores dos jumpers (conforme montagem do usuário)
- DE↔RE interligados no módulo: azul
- GPIO4 (controle DE/RE) até DE/RE do módulo: branco
- RX (ESP32 GPIO16, vindo de RO): roxo
- TX (ESP32 GPIO17, indo para DI): laranja
- RS485 A: amarelo
- RS485 B: azul

## Notas
- Baud 9600, 8N1
- Endereço padrão do PZEM-017: 0x01
- Shunt: registrador 0x0003 (0=100A, 1=50A, 2=200A, 3=300A)
- Comandos de calibração: ver `README.md`
