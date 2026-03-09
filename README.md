# Sistema de Monitoramento com LoRa: Anemômetro, Biruta e PZEM-017

Este projeto implementa um sistema de monitoramento sem fio utilizando LoRa, composto por duas placas ESP32 (Heltec WiFi LoRa 32).

1.  **Placa Emissora (ESP1):** Lê os dados de um anemômetro e uma biruta via Modbus (RS485) e os transmite via LoRa a cada 5 segundos.
2.  **Placa Receptora (ESP2):** Recebe os dados do vento via LoRa, lê localmente os dados de um medidor de energia PZEM-017, e salva o conjunto de informações em um cartão SD, além de exibir os dados em um display OLED.

---

## Estrutura do Projeto

-   `/`: Diretório principal do projeto PlatformIO.
-   `leitura_anem_biruta/`: Contém todo o código-fonte para as placas.
    -   `src/main_emissor.cpp`: Código da placa que lê os sensores de vento e transmite.
    -   `src/main_receptor.cpp`: Código da placa que recebe dados, lê o PZEM e salva no SD.
    -   `platformio.ini`: Arquivo de configuração com os dois ambientes (`emissor` e `receptor`).
-   `docs/`: Contém a documentação e esquemáticos.
    -   `schematic_receptor.md`: Guia completo de design e montagem da placa receptora.

---

## Como Compilar e Enviar o Código

Este projeto usa dois "ambientes" do PlatformIO. Você precisa especificar qual placa você quer programar.

Abra um terminal na raiz deste projeto (`leitura_pzem_017_19-12-25`).

### Para a Placa Receptora (ESP2)

-   **Compilar e Enviar:**
    ```powershell
    platformio run -d leitura_anem_biruta/ -e receptor --target upload
    ```
-   **Monitorar a Saída Serial:**
    ```powershell
    platformio device monitor -d leitura_anem_biruta/ -e receptor
    ```

### Para a Placa Emissora (ESP1)

-   **Compilar e Enviar:**
    ```powershell
    platformio run -d leitura_anem_biruta/ -e emissor --target upload
    ```
-   **Monitorar a Saída Serial:**
    ```powershell
    platformio device monitor -d leitura_anem_biruta/ -e emissor
    ```

---

## Hardware e Conexões

### Placa Receptora
A montagem completa, lista de materiais e diagrama em blocos estão detalhados no guia de design:
-   **[Guia de Design da Placa Receptora](./docs/schematic_receptor.md)**

### Placa Emissora
A placa emissora é mais simples e consiste em:
-   1x Placa Heltec WiFi LoRa 32 (V2)
-   1x Módulo MAX485 para conectar aos sensores de vento.
-   **Conexões:**
    -   `ESP32 GPIO 33 (TX2)` → `DI` do MAX485
    -   `ESP32 GPIO 32 (RX2)` → `RO` do MAX485
    -   `ESP32 GPIO 23` → Pinos `DE` e `RE` do MAX485
    -   `MAX485 A/B` → Barramento com os sensores anemômetro (ID 1) e biruta (ID 2).

---

## Comandos de Calibração (via Serial do Receptor)

Conecte a placa **Receptora** ao computador e use o monitor serial (baud rate 9600) para calibrar as leituras do PZEM-017.

-   `show`: Mostra as escalas de calibração atuais e os valores brutos lidos.
-   `cal v <escala>`: Define um fator de multiplicação manual para a tensão.
-   `cal i <escala>`: Define um fator de multiplicação manual para a corrente.
-   `calv <Vreal>`: Calcula o fator de escala da tensão com base em uma medida real (ex: de um multímetro).
-   `cali <Ireal>`: Calcula o fator de escala da corrente com base em uma medida real.
-   `save`: Salva as escalas na memória não volátil do ESP32.
-   `reset`: Reseta as escalas para `1.0`.
-   `pause` / `resume`: Pausa ou retoma a impressão das leituras do PZEM no monitor serial.
