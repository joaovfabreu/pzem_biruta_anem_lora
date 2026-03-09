// --- INCLUDES NECESSÁRIOS NO TOPO ---
#include <Arduino.h>
#include <Preferences.h>
#include <ModbusMaster.h>


Preferences prefs;
float VOLTAGE_SCALE = 1.0f;
float CURRENT_SCALE = 1.0f;
// --- Variáveis para comandos/calibração ---

static float RAWVoltage = 0;
static float RAWCurrent = 0;
static float PZEMVoltage = 0;
static float PZEMCurrent = 0;
static float PZEMPower = 0;
static float PZEMEnergy = 0;
static bool READINGS_PAUSED = false;
static bool LOCAL_ECHO = false;
static uint8_t lastPZEMError = 0;

static void saveScales() {
  prefs.putFloat("v_scale", VOLTAGE_SCALE);
  prefs.putFloat("i_scale", CURRENT_SCALE);
}

static void processCommandLine(const String &line) {
  String cmd = line;
  cmd.toLowerCase();
  if (cmd.length() == 0) return;
  bool known = (cmd == "show" || cmd == "save" || cmd == "reset" ||
                cmd.startsWith("cal v ") || cmd.startsWith("cal i ") ||
                cmd.startsWith("calv ") || cmd.startsWith("cali ") ||
                cmd == "echo on" || cmd == "echo off" ||
                cmd == "pause" || cmd == "resume");
  if (!known) return;
  if (cmd == "show") {
    Serial.print("V_SCALE="); Serial.print(VOLTAGE_SCALE, 6);
    Serial.print("  I_SCALE="); Serial.println(CURRENT_SCALE, 6);
    Serial.print("RAW V="); Serial.print(RAWVoltage, 4);
    Serial.print("  RAW I="); Serial.println(RAWCurrent, 4);
    return;
  }
  if (cmd.startsWith("cal v ")) {
    float s = cmd.substring(6).toFloat();
    if (s > 0.01f && s < 10.0f) {
      VOLTAGE_SCALE = s;
      Serial.print("VOLTAGE_SCALE atualizado: "); Serial.println(VOLTAGE_SCALE, 6);
      saveScales();
      Serial.println("(salvo)");
    } else {
      Serial.println("Valor inválido para cal v <escala>");
    }
    return;
  }
  if (cmd.startsWith("cal i ")) {
    float s = cmd.substring(6).toFloat();
    if (s > 0.01f && s < 10.0f) {
      CURRENT_SCALE = s;
      Serial.print("CURRENT_SCALE atualizado: "); Serial.println(CURRENT_SCALE, 6);
      saveScales();
      Serial.println("(salvo)");
    } else {
      Serial.println("Valor inválido para cal i <escala>");
    }
    return;
  }
  if (cmd.startsWith("calv ")) {
    float vreal = cmd.substring(5).toFloat();
    if (vreal > 0.0f && RAWVoltage > 0.001f) {
      VOLTAGE_SCALE = vreal / RAWVoltage;
      Serial.print("VOLTAGE_SCALE calculado: "); Serial.println(VOLTAGE_SCALE, 6);
      prefs.putFloat("v_real", vreal);
      saveScales();
      Serial.println("(salvo)");
    } else {
      Serial.println("Use show e garanta RAW V > 0 antes de calv <Vreal>");
    }
    return;
  }
  if (cmd.startsWith("cali ")) {
    float ireal = cmd.substring(5).toFloat();
    if (ireal > 0.0f && RAWCurrent > 0.0001f) {
      CURRENT_SCALE = ireal / RAWCurrent;
      Serial.print("CURRENT_SCALE calculado: "); Serial.println(CURRENT_SCALE, 6);
      prefs.putFloat("i_real", ireal);
      saveScales();
      Serial.println("(salvo)");
    } else {
      Serial.println("Use show e garanta RAW I > 0 antes de cali <Ireal>");
    }
    return;
  }
  if (cmd == "save") {
    saveScales();
    Serial.println("Escalas salvas em NVS.");
    return;
  }
  if (cmd == "reset") {
    VOLTAGE_SCALE = 1.0f;
    CURRENT_SCALE = 1.0f;
    saveScales();
    Serial.println("Escalas resetadas para 1.0 e salvas.");
    return;
  }
  if (cmd == "echo on") {
    LOCAL_ECHO = true;
    Serial.println("Echo: ON");
    return;
  }
  if (cmd == "echo off") {
    LOCAL_ECHO = false;
    Serial.println("Echo: OFF");
    return;
  }
  if (cmd == "pause") {
    READINGS_PAUSED = true;
    Serial.println("Leituras pausadas. Digite 'resume' para continuar.");
    return;
  }
  if (cmd == "resume") {
    READINGS_PAUSED = false;
    Serial.println("Leituras retomadas.");
    return;
  }
}

static void handleSerialInput() {
  if (Serial.available()) {
    String line = Serial.readStringUntil('\n');
    line.trim();
    if (line.length() > 0) {
      Serial.print("cmd: ");
      Serial.println(line);
      processCommandLine(line);
      Serial.print("> ");
    }
  }
}

// === OLED Display ===
#include "heltec.h"

// === SD Card ===
#include "FS.h"
#include "SD.h"
#include "SPI.h"

// === RTC DS3231 ===
#include <Wire.h>
#include <RTClib.h>

#define MAX485_DE_RE 21
#define RX_PIN 32  // RX do MAX485 -> GPIO32 do ESP32
#define TX_PIN 33  // TX do MAX485 <- GPIO33 do ESP32
ModbusMaster node;
// (prefs, VOLTAGE_SCALE, CURRENT_SCALE já declarados no topo)
// Controle de fluxo RS485
void preTransmission() { digitalWrite(MAX485_DE_RE, HIGH); delayMicroseconds(200); }
void postTransmission() { Serial2.flush(); delayMicroseconds(200); digitalWrite(MAX485_DE_RE, LOW); delayMicroseconds(200); }

// === Configurações ===
// Pinos SD Card (conforme CONEXOES_RECEPTOR.md)
#define SD_CS   12  // CS
#define SD_MOSI 23  // MOSI
#define SD_MISO 13  // MISO
#define SD_SCK  17  // SCK

// Pinos RTC DS3231 (I2C)
#define RTC_SDA 4   // SDA
#define RTC_SCL 15  // SCL

// === Estrutura de dados para recepção ===
struct SensorData {
  uint32_t timestamp;
  float windSpeed;
  uint16_t windDirection;
  bool anemometroOK;
  bool birutaOK;
};

// Variáveis para dados recebidos
SensorData receivedData;
bool newDataReceived = false;
unsigned long lastDataReceived = 0;

// Variáveis de status do sistema
bool sdCardOK = false;
bool rtcOK = false;
RTC_DS3231 rtc;
DateTime now;

// SPI para SD Card
SPIClass spi1;

// Protótipos de funções
void saveDataToSD();
bool initSDCard();
bool initRTC();

void updateOLED() {
  Heltec.display->clear();
  
  // Título
  Heltec.display->setFont(ArialMT_Plain_10);
  Heltec.display->drawString(0, 0, "ESP2 - RECEPTOR");
  
  // Linha divisória
  Heltec.display->drawHorizontalLine(0, 12, 128);
  
  // Alterna entre mostrar vento e tensão/corrente a cada ~2s
  static unsigned long lastSwitch = 0;
  static bool showWind = true;
  if (millis() - lastSwitch > 2000) { showWind = !showWind; lastSwitch = millis(); }
  unsigned long timeSinceLastData = millis() - lastDataReceived;
  Heltec.display->setFont(ArialMT_Plain_10);
  if (showWind) {
    if (timeSinceLastData < 10000 && newDataReceived) {
      Heltec.display->drawString(0, 16, "Status: CONECTADO");
      Heltec.display->drawString(0, 28, "Velocidade:");
      if (receivedData.anemometroOK) {
        String speedStr = String(receivedData.windSpeed, 1) + " m/s";
        Heltec.display->drawString(0, 40, speedStr);
      } else {
        Heltec.display->drawString(0, 40, "Erro anemometro");
      }
      Heltec.display->drawString(0, 52, "Direcao:");
      if (receivedData.birutaOK) {
        String dirStr = String(receivedData.windDirection) + " graus";
        Heltec.display->drawString(70, 52, dirStr);
      } else {
        Heltec.display->drawString(70, 52, "Erro");
      }
    } else {
      Heltec.display->drawString(0, 16, "Status: AGUARDANDO");
      Heltec.display->drawString(0, 28, "Dados do ESP1...");
    }
  } else {
    Heltec.display->drawString(0, 16, "Tensao:");
    Heltec.display->drawString(60, 16, String(PZEMVoltage, 2) + " V");
    Heltec.display->drawString(0, 32, "Corrente:");
    Heltec.display->drawString(60, 32, String(PZEMCurrent, 3) + " A");
    Heltec.display->drawString(0, 48, "Potencia:");
    Heltec.display->drawString(60, 48, String(PZEMPower, 1) + " W");
    if (lastPZEMError != 0) {
      Heltec.display->drawString(0, 56, "PZEM ERR: 0x" + String(lastPZEMError, HEX));
    }
  }
  
  Heltec.display->display();
}

void receiveLoRaData() {
  int packetSize = LoRa.parsePacket();
  if (packetSize == sizeof(SensorData)) {
    // Lê os dados recebidos
    LoRa.readBytes((uint8_t*)&receivedData, sizeof(receivedData));
    newDataReceived = true;
    lastDataReceived = millis();
    
    Serial.println("Dados recebidos via LoRa:");
    Serial.printf("Timestamp: %lu\n", receivedData.timestamp);
    Serial.printf("Velocidade: %.1f m/s\n", receivedData.windSpeed);
    Serial.printf("Direção: %d graus\n", receivedData.windDirection);
    Serial.printf("Status: Anem=%s, Biruta=%s\n", 
                  receivedData.anemometroOK ? "OK" : "ERRO",
                  receivedData.birutaOK ? "OK" : "ERRO");
    Serial.printf("RSSI: %d dBm\n", LoRa.packetRssi());
    Serial.println("---");
    
    // Salva no SD Card (se disponível)
    if (sdCardOK) {
      saveDataToSD();
    }
    
  } else if (packetSize > 0) {
    Serial.printf("Pacote com tamanho incorreto: %d bytes (esperado: %d)\n",
                  packetSize, sizeof(SensorData));
    // Limpa o buffer
    while (LoRa.available()) {
      LoRa.read();
    }
  }
}

void saveDataToSD() {
  // Atualiza hora do RTC (se disponível)
  if (rtcOK) {
    now = rtc.now();
  }
  
  // Abre arquivo CSV
  File file = SD.open("/wind_data.csv", FILE_APPEND);
  if (!file) {
    Serial.println("❌ Erro ao abrir CSV");
    sdCardOK = false;
    return;
  }
  
  // Formata linha CSV
  char csvLine[256];
  if (rtcOK) {
    snprintf(csvLine, sizeof(csvLine), 
             "%04d-%02d-%02d,%02d:%02d:%02d,%lu,%.1f,%d,%d,%d,%d,%.2f,%.3f,%.1f,%.0f\n",
             now.year(), now.month(), now.day(),
             now.hour(), now.minute(), now.second(),
             receivedData.timestamp, receivedData.windSpeed,
             receivedData.windDirection, receivedData.anemometroOK,
             receivedData.birutaOK, LoRa.packetRssi(),
             PZEMVoltage, PZEMCurrent,
             PZEMPower, PZEMEnergy);
  } else {
    snprintf(csvLine, sizeof(csvLine), 
             "N/A,N/A,%lu,%.1f,%d,%d,%d,%d,%.2f,%.3f,%.1f,%.0f\n",
             receivedData.timestamp, receivedData.windSpeed,
             receivedData.windDirection, receivedData.anemometroOK,
             receivedData.birutaOK, LoRa.packetRssi(),
             PZEMVoltage, PZEMCurrent,
             PZEMPower, PZEMEnergy);
  }
  file.print(csvLine);
  file.close();
  Serial.println("✅ Salvo no SD");
}

bool initSDCard() {
  Serial.println("Inicializando SD...");
  
  // Configuração SPI igual ao exemplo (SCK=17, MISO=13, MOSI=23, CS=12)
  spi1.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  
  if (!SD.begin(SD_CS, spi1)) {
    Serial.println("❌ SD falhou");
    return false;
  }
  
  uint8_t cardType = SD.cardType();
  if (cardType == CARD_NONE) {
    Serial.println("❌ Sem cartão SD");
    return false;
  }
  
  Serial.println("✅ SD OK");
  
  // Cria CSV com cabeçalhos se não existir
  if (!SD.exists("/wind_data.csv")) {
    File file = SD.open("/wind_data.csv", FILE_WRITE);
    if (file) {
      file.println("Data,Hora,Timestamp_ms,Velocidade_ms,Direcao_graus,Anem_OK,Biruta_OK,RSSI_dBm,Tensao_V,Corrente_A,Potencia_W,Energia_Wh");
      file.close();
      Serial.println("✅ CSV criado");
    }
  }
  
  return true;
}

bool initRTC() {
  Serial.println("Inicializando RTC...");
  
  // Inicializa I2C com os pinos corretos
  Wire.begin(RTC_SDA, RTC_SCL);
  
  if (!rtc.begin()) {
    Serial.println("❌ RTC não encontrado");
    return false;
  }
  
  if (rtc.lostPower()) {
    Serial.println("⚠️ RTC perdeu energia, ajustando para data de compilação");
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }
  
  now = rtc.now();
  Serial.printf("✅ RTC OK - %04d-%02d-%02d %02d:%02d:%02d\n",
                now.year(), now.month(), now.day(),
                now.hour(), now.minute(), now.second());
  
  return true;
}

void setup() {
  // Inicializa o Heltec (OLED habilitado, LoRa HABILITADO, Serial DESABILITADO)
  Heltec.begin(true /*DisplayEnable*/, true /*LoRa*/, false /*Serial*/, true /*PABOOST*/, 470E6 /*Band*/);
  
  // Configura o Serial manualmente
  Serial.begin(9600);
  Serial.flush();
  delay(200);
  Serial.println("[DEBUG] Serial inicializada em 9600");
  Serial.println("ESP2 - RECEPTOR LoRa inicializado");
  Serial.printf("Frequência LoRa: %lu Hz\n", 470000000UL);
  Serial.printf("Tamanho esperado do pacote: %d bytes\n", sizeof(SensorData));
  
  // Tela inicial
  Heltec.display->clear();
  Heltec.display->setFont(ArialMT_Plain_10);
  Heltec.display->drawString(0, 0, "ESP2 - RECEPTOR");
  Heltec.display->setFont(ArialMT_Plain_10);
  Heltec.display->drawString(0, 15, "Inicializando...");
  Heltec.display->display();
  delay(1000);
  
  // Inicializa dados padrão
  receivedData.timestamp = 0;
  receivedData.windSpeed = 0.0;
  receivedData.windDirection = 0;
  receivedData.anemometroOK = false;
  receivedData.birutaOK = false;
  
  Serial.println("\n=== INICIALIZANDO RECURSOS ===");
  
  // === INICIALIZA RTC DS3231 ===
  rtcOK = initRTC();
  if (!rtcOK) {
    Serial.println("⚠️ Timestamps serão relativos");
  }
  
  // === INICIALIZA SD CARD ===
  sdCardOK = initSDCard();
  if (!sdCardOK) {
    Serial.println("⚠️ Sistema funcionará SEM armazenamento");
  }

  // === INICIALIZA PZEM-017 ===
  Serial.println("Inicializando PZEM-017...");
  pinMode(MAX485_DE_RE, OUTPUT);
  digitalWrite(MAX485_DE_RE, LOW);
  Serial2.begin(9600, SERIAL_8N1, RX_PIN, TX_PIN);
  Serial2.setTimeout(200);
  node.begin(0x01, Serial2);
  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);
  delay(500);
  prefs.begin("pzem17", false);
  VOLTAGE_SCALE = prefs.getFloat("v_scale", 1.0f);
  CURRENT_SCALE = prefs.getFloat("i_scale", 1.0f);
  Serial.println("PZEM-017 pronto.");

  Serial.println("\n--- Comandos disponíveis ---");
  Serial.println("show, cal v <escala>, cal i <escala>, calv <Vreal>, cali <Ireal>, save, reset, echo on/off, pause, resume");
  Serial.print("> ");
  
  Serial.println("\n✅ Sistema pronto!\n");
}

void loop() {
  // --- CÓDIGO PRINCIPAL DE LEITURA (LoRa + PZEM + SD + OLED) --- 
  handleSerialInput();
  receiveLoRaData();

  // Leitura local do PZEM-017
  static unsigned long lastPzem = 0;
  if (millis() - lastPzem > 1000) {
    uint8_t result = node.readInputRegisters(0x0000, 10);
    if (result == node.ku8MBSuccess) {
      uint32_t u32 = 0;
      RAWVoltage = node.getResponseBuffer(0) / 100.0f;
      PZEMVoltage = RAWVoltage * VOLTAGE_SCALE;
      u32 = (static_cast<uint32_t>(node.getResponseBuffer(2)) << 16) | node.getResponseBuffer(1);
      RAWCurrent = u32 / 1000.0f;
      PZEMCurrent = RAWCurrent * CURRENT_SCALE;
      u32 = (static_cast<uint32_t>(node.getResponseBuffer(4)) << 16) | node.getResponseBuffer(3);
      PZEMPower = u32 / 10.0f;
      u32 = (static_cast<uint32_t>(node.getResponseBuffer(6)) << 16) | node.getResponseBuffer(5);
      PZEMEnergy = u32;
      Serial.print(PZEMVoltage, 2); Serial.print("V  ");
      Serial.print(PZEMCurrent, 3); Serial.print("A  ");
      Serial.print(PZEMPower, 1);   Serial.print("W  ");
      Serial.print(PZEMEnergy, 0);  Serial.print("Wh ");
      Serial.println();
      lastPZEMError = 0;
    } else if (result == 0x02) {
      uint32_t u32 = 0;
      uint8_t res2 = node.readInputRegisters(0x0000, 6);
      if (res2 == node.ku8MBSuccess) {
        RAWVoltage = node.getResponseBuffer(0) / 100.0f;
        PZEMVoltage = RAWVoltage * VOLTAGE_SCALE;
        RAWCurrent = node.getResponseBuffer(1) / 100.0f;
        PZEMCurrent = RAWCurrent * CURRENT_SCALE;
        u32 = (static_cast<uint32_t>(node.getResponseBuffer(3)) << 16) | node.getResponseBuffer(2);
        PZEMPower = u32 / 10.0f;
        u32 = (static_cast<uint32_t>(node.getResponseBuffer(5)) << 16) | node.getResponseBuffer(4);
        PZEMEnergy = u32;
        Serial.print(PZEMVoltage, 2); Serial.print("V  ");
        Serial.print(PZEMCurrent, 3); Serial.print("A  ");
        Serial.print(PZEMPower, 1);   Serial.print("W  ");
        Serial.print(PZEMEnergy, 0);  Serial.print("Wh ");
        Serial.println();
        lastPZEMError = 0;
      } else {
        Serial.print("Erro Modbus (fallback): ");
        Serial.println(res2, HEX);
        lastPZEMError = res2;
      }
    } else {
      Serial.print("Erro Modbus: ");
      Serial.println(result, HEX);
      lastPZEMError = result;
    }
    lastPzem = millis();
  }

  updateOLED();
  delay(100);
}
