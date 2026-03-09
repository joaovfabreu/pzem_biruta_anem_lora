# Guia Completo do Projeto: Monitoramento LoRa

Este documento é a fonte de verdade centralizada para o projeto de monitoramento sem fio. O objetivo é que qualquer pessoa (incluindo você no futuro) possa entender, montar, programar e depurar o sistema de forma rápida e sem ambiguidades.

---

## 1. Visão Geral do Projeto

Este sistema utiliza LoRa para comunicação sem fio entre duas placas ESP32 (Heltec WiFi LoRa 32), operando como um par Emissor-Receptor.

*   **Placa Emissora (ESP1):** Responsável por ler sensores de ambiente (anemômetro para velocidade do vento e biruta para direção) via um barramento Modbus RS485. Os dados coletados são transmitidos via LoRa a cada 5 segundos.

*   **Placa Receptora (ESP2):** Recebe os dados do vento via LoRa. Simultaneamente, faz a leitura de um medidor de energia PZEM-017 localmente, também via Modbus RS485. Todos os dados (vento + energia) são registrados em um cartão MicroSD com data e hora (timestamp) de um módulo RTC e exibidos em tempo real no display OLED da placa.

---

## 2. Estrutura dos Arquivos

*   `/`: Diretório principal do projeto.
*   `PROJETO_GUIA_COMPLETO.md`: **Este arquivo.** O manual central do projeto.
*   `leitura_anem_biruta/`: Contém todo o código-fonte para as placas.
    *   `src/main_emissor.cpp`: O código-fonte da Placa Emissora.
    *   `src/main_receptor.cpp`: O código-fonte da Placa Receptora.
    *   `platformio.ini`: Arquivo de configuração do PlatformIO com os ambientes `emissor` e `receptor`.
*   `docs/`: Contém documentação de apoio e esquemáticos.
    *   `schematic_receptor.md`: Arquivo com o desenvolvimento do esquemático do receptor.

---

## 3. Placa Receptora (ESP2)

### 3.1. Lista de Materiais (BOM)

| Qtd | Componente |
|---|---|
| 1 | Heltec WiFi LoRa 32 (V2) |
| 1 | Módulo RTC DS3231 (5V compatível) |
| 1 | Módulo Cartão MicroSD (5V compatível) |
| 1 | Módulo RS485 MAX485 (5V compatível) |
| 1 | Conector Borne (2 Pinos) para o PZEM-017 |
| ~ | Barras de Pinos e Jumpers |

### 3.2. Mapa de Conexões e Cores

Esta tabela reflete a montagem física confirmada.

#### **Alimentação**
- A placa Heltec é alimentada via USB.
- A saída **5V** da placa Heltec alimenta os pinos `VCC` de **todos** os outros módulos (RTC, SD e MAX485).
- Todos os pinos `GND` são conectados ao `GND` comum da placa Heltec.

#### **Conexões de Dados e Cores dos Jumpers**

| Módulo | Pino do Módulo | Fio Cor | Pino no Heltec ESP32 |
|---|---|---|---|
| RS485 (Controle) | DI (Data Input) | Laranja | GPIO 33 (TX2) |
| RS485 (Controle) | RO (Receiver Out) | Roxo | GPIO 32 (RX2) |
| RS485 (Controle) | DE/RE (Controle) | Branco | GPIO 21 |
| RS485 (Barramento) | A | Amarelo | Para o pino A do PZEM-017 |
| RS485 (Barramento) | B | Azul | Para o pino B do PZEM-017 |
| Cartão SD | VCC | Vermelho | 5V |
| Cartão SD | GND | Preto | GND |
| Cartão SD | MISO | Marrom | GPIO 13 |
| Cartão SD | MOSI | Verde | GPIO 23 |
| Cartão SD | SCK (Clock) | Amarelo | GPIO 17 |
| Cartão SD | CS (Chip Select) | Azul | GPIO 12 |
| RTC (I2C) | VCC | Vermelho | 5V |
| RTC (I2C) | GND | Preto | GND |
| RTC (I2C) | SDA (Data) | Verde | GPIO 4 |
| RTC (I2C) | SCL (Clock) | Amarelo | GPIO 15 |

*Nota: O jumper entre os pinos DE e RE do módulo MAX485 também usa um fio **Azul**.*

### 3.3. Diagrama de Blocos

```mermaid
graph TD
    subgraph ESP32 [Heltec WiFi LoRa 32]
        P5V["Saída 5V"]
        GND
        SDA(GPIO 4)
        SCL(GPIO 15)
        MISO(GPIO 13)
        MOSI(GPIO 23)
        SCK(GPIO 17)
        CS(GPIO 12)
        TX2(GPIO 33)
        RX2(GPIO 32)
        CTRL(GPIO 21)
    end

    subgraph Modulos_Externos ["Módulos (Alimentação 5V)"]
        RTC(RTC DS3231)
        SD(Cartão SD)
        RS485(MAX485)
    end
    
    %% Distribuição de Energia
    P5V -- "Alimentação 5V" --> RTC & SD & RS485
    GND -- "GND Comum" --> RTC & SD & RS485

    %% Conexões de Dados
    ESP32 -- "I2C" --> RTC
    ESP32 -- "SPI" --> SD
    ESP32 -- "UART & Controle" --> RS485
    RS485 -- "A / B" --> PZEM[Conector para PZEM-017]
    
    %% Estilos
    classDef esp fill:#9cf,stroke:#333;
    classDef module fill:#f9f,stroke:#333;
    class ESP32 esp;
    class RTC,SD,RS485,PZEM module;
```

---

## 4. Placa Emissora (ESP1)

### Lista de Materiais (BOM)

| Qtd | Componente |
|---|---|
| 1 | Heltec WiFi LoRa 32 (V2) |
| 1 | Módulo RS485 MAX485 |
| 1 | Conector Borne (2 Pinos) para os sensores |

### Mapa de Conexões

| Pino no Heltec ESP32 | Fio Cor | Conecta em... |
|---|---|---|
| GPIO 33 (TX2) | Laranja | DI do MAX485 |
| GPIO 32 (RX2) | Roxo | RO do MAX485 |
| GPIO 23 | Branco | Pinos DE e RE do MAX485 |
| 5V | Vermelho | VCC do MAX485 |
| GND | Preto | GND do MAX485 |

### Nota Crítica sobre Alimentação (Emissor)
- **Os sensores (anemômetro e biruta) devem ser alimentados com uma fonte externa de 12V.** Não tente alimentá-los pela placa Heltec.

---

## 5. Como Compilar e Enviar o Código

Abra um terminal na raiz do projeto (`C:\...leitura_pzem_017_19-12-25`).

### Para a Placa **Receptora** (ESP2)
- **Enviar:** `platformio run -d leitura_anem_biruta/ -e receptor --target upload`
- **Monitorar:** `platformio device monitor -d leitura_anem_biruta/ -e receptor`

### Para a Placa **Emissora** (ESP1)
- **Enviar:** `platformio run -d leitura_anem_biruta/ -e emissor --target upload`
- **Monitorar:** `platformio device monitor -d leitura_anem_biruta/ -e emissor`

---

## 6. Guia de Calibração (via Serial do Receptor)

Conecte a placa **Receptora** ao PC e abra o monitor serial (baud rate 9600) para calibrar o PZEM-017.

- `show`: Mostra as escalas de calibração atuais e os valores brutos.
- `calv <Vreal>`: Calcula a escala da tensão com base em uma medida real (ex: de um multímetro).
- `cali <Ireal>`: Calcula a escala da corrente com base em uma medida real.
- `save`: Salva as escalas na memória do ESP32.
- `reset`: Reseta as escalas para `1.0`.

---

## 7. Guia de Solução de Problemas (Troubleshooting)

- **`Erro Modbus: E2` (no Receptor):**
  - Causa Provável 1: A fonte de energia que o PZEM-017 está medindo está desligada.
  - Causa Provável 2: Mau contato nos jumpers RX/TX (fios Roxo/Laranja) entre o ESP32 e o MAX485.

- **`Erro Modbus: E0` (no Receptor):**
  - Causa Provável: Falha total de comunicação. Nada está chegando na porta serial do ESP32 vindo do MAX485. Verifique a fiação `ROXO`.

- **Tela do Receptor fica em `Status: Aguardando`:**
  - Causa Provável 1: A placa Emissora está desligada ou fora de alcance.
  - Causa Provável 2: As antenas LoRa estão desconectadas ou frouxas em uma ou ambas as placas.
  - Causa Provável 3: As duas placas estão com versões de firmware diferentes (ex: uma foi atualizada e a outra não).

- **Falha ao iniciar o Cartão SD ou RTC:**
  - Causa Provável: Mau contato na fiação de alimentação (`VCC`/`GND`) ou dados (SPI/I2C) do respectivo módulo.

---

## 8. Visão Geral do Firmware

Esta seção detalha o que o software faz e o que já foi implementado e validado.

### 8.1. Funcionalidades Implementadas

- **Comunicação LoRa:** A troca de dados entre a placa Emissora e a Receptora está funcional.
- **Leitura de Sensores (Emissor):** Leitura do anemômetro e da biruta via Modbus RS485.
- **Leitura de Energia (Receptor):** Leitura de tensão, corrente, potência e energia do PZEM-017 via Modbus RS485.
- **Armazenamento de Dados:** Todos os dados (vento + energia) são consolidados e gravados em um arquivo `wind_data.csv` no cartão MicroSD.
- **Timestamping:** Um módulo RTC (Real-Time Clock) DS3231 é usado para adicionar data e hora exatas a cada registro de dados.
- **Display OLED:** O display no Receptor mostra informações relevantes, alternando entre telas.
- **Interface de Calibração:** O sistema permite a calibração fina do sensor PZEM-017 através de comandos no Monitor Serial.

### 8.2. Lógica do Display (Receptor)

O display OLED da placa Receptora foi programado para alternar entre duas telas a cada 2 segundos para exibir o máximo de informação.

- **Tela 1: Dados LoRa (Vento):**
  - Mostra o status da conexão LoRa ("CONECTADO" ou "AGUARDANDO").
  - Exibe a velocidade do vento e a direção em graus, recebidas da placa Emissora.

- **Tela 2: Dados Locais (Energia):**
  - Exibe as leituras de Tensão (V), Corrente (A) e Potência (W) do PZEM-017.
  - Caso ocorra um erro de leitura no PZEM-017, o código do erro (ex: `PZEM ERR: 0xE2`) é exibido na parte inferior da tela.

---

## 9. Próximos Passos e Ideias

Esta seção serve como um registro de ideias e tarefas para o futuro, para garantir a evolução contínua do projeto.

### 9.1. Testes Futuros

- **Validar Segundo Módulo PZEM-017:**
  - **Objetivo:** Substituir o módulo PZEM-017 atualmente em uso pelo segundo módulo idêntico que está guardado.
  - **Motivo:** O sistema atual, por estar estável e funcional, serve como uma bancada de testes perfeita para validar se o segundo sensor também funciona corretamente.

### 9.2. Implementações Futuras

- **Navegação por Menus com Encoder Rotativo:**
  - **Ideia:** Integrar um encoder rotativo (modelo KY-040) na placa Receptora.
  - **Objetivo:** Permitir a navegação por diferentes telas de dados no display OLED e, principalmente, permitir o ajuste dos valores de calibração do PZEM diretamente no dispositivo, sem a necessidade de conectar um computador e usar o Monitor Serial.

- **Melhorias na Montagem Física:**
  - **Ideia:** Utilizar terminais do tipo "olhal" para prender os fios de carga no resistor shunt do PZEM-017.
  - **Objetivo:** Garantir uma conexão elétrica mais segura, estável e com melhor contato, diminuindo o risco de mau contato ou superaquecimento nos pontos de medição de alta corrente.
