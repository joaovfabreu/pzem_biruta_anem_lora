# ESP32 + PZEM-017 (RS485) – Leituras, Calibração e Fiação

Este projeto lê tensão, corrente, potência e energia do PZEM-017 via RS485 usando um ESP32 e a biblioteca ModbusMaster. Inclui:
- Leitura compatível com layouts de 10 e 6 registradores do PZEM-017
- UART em 9600 8N1 e controle DE/RE com tempos de virada para MAX485
- Calibração interativa persistente em NVS (`show`, `cal v`, `cal i`, `calv`, `cali`, `save`, `reset`)

## Como compilar e enviar

```powershell
C:\Users\victo\.platformio\penv\Scripts\platformio.exe run
C:\Users\victo\.platformio\penv\Scripts\platformio.exe run --target upload
C:\Users\victo\.platformio\penv\Scripts\platformio.exe device monitor
```

## Comandos de calibração (Serial 115200)
- `show`: mostra escalas atuais e valores brutos (sem escala)
- `cal v <escala>`: define `VOLTAGE_SCALE`
- `cal i <escala>`: define `CURRENT_SCALE`
- `calv <Vreal>`: usa o último valor bruto de tensão para calcular `VOLTAGE_SCALE`
- `cali <Ireal>`: usa o último valor bruto de corrente para calcular `CURRENT_SCALE`
- `save`: salva escalas em NVS
- `reset`: volta escalas para 1.0 e salva

Exemplo: se o multímetro mede 9.30 V e o bruto mostra 6.50 V, rode `calv 9.30`.

## Shunt PZEM-017 (opcional)
- Registrador `0x0003` define o shunt: `0=100A`, `1=50A`, `2=200A`, `3=300A`.
- No código existe `setShunt()`. Descomente a chamada no `setup()` apenas para configurar uma vez; depois comente novamente e regrave.

## Ligação de hardware (MAX485)
- Baud: 9600 8N1
- Endereço Modbus padrão: 0x01
- Terminação: 120 Ω entre A e B no fim do barramento
- Bias (se necessário): pull-up em A e pull-down em B para manter nível em repouso
- Cabos A/B torcidos, GND comum entre ESP32, MAX485 e PZEM

### Alimentação do transceptor
- Módulos baseados em MAX485 normalmente exigem 5V para operação estável.
- ATENÇÃO: `RO` (saída do MAX485) em 5V NÃO é tolerado pelo RX do ESP32. Use um divisor:
  - RO → 10k → RX(ESP32)
  - RX(ESP32) → 20k → GND
  - DI (TX do ESP32 → MAX485) em 3V3 funciona normalmente.

### Mapeamento de pinos (ESP32 ↔ MAX485)
- `GPIO17 (TX2)` → DI (laranja)
- `GPIO16 (RX2)` ← RO (roxo) [via divisor 10k/20k se MAX485=5V]
- `GPIO4` → DE e RE (jumper azul interligando DE↔RE no módulo; fio branco até o GPIO4)
- `5V` → Vcc do MAX485
- `GND` ↔ GND do MAX485 e do PZEM-017

### Barramento RS485 (MAX485 ↔ PZEM-017)
- A (amarelo) ↔ A do PZEM-017
- B (azul) ↔ B do PZEM-017

### Resumo das cores (conforme montagem do usuário)
- DE↔RE: jumper azul no módulo
- Controle DE/RE ao ESP32 GPIO4: fio branco
- RX (ESP32 RX2=GPIO16) vindo do RO: fio roxo
- TX (ESP32 TX2=GPIO17) indo ao DI: fio laranja
- RS485 A: amarelo
- RS485 B: azul

## Arquivos relevantes
- Código principal: `src/main.cpp`
- Configuração do PlatformIO: `platformio.ini`
- Fiação detalhada: `docs/wiring.md`

## Créditos
- Biblioteca: 4-20ma/ModbusMaster @ ^2.0.1
- Plataforma: Espressif32 (Arduino)
