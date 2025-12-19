#include <ModbusMaster.h>
#include <Preferences.h>

// --- CONFIGURAÇÃO DE PINOS ---
#define MAX485_DE_RE 4  // Ligue os pinos DE e RE do módulo aqui
#define RX_PIN 16       // Ligue no RO do módulo
#define TX_PIN 17       // Ligue no DI do módulo

// --- ENDEREÇOS / PARAMETROS ---
static uint8_t pzemSlaveAddr = 0x01;      // Endereço padrão do PZEM-017
static uint16_t NewshuntAddr = 0x0001;    // 0x0000=100A, 0x0001=50A, 0x0002=200A, 0x0003=300A

// Fatores de calibração (ajuste fino)
static float VOLTAGE_SCALE = 1.00f;  // ajuste se necessário: V_real = V_medida * VOLTAGE_SCALE
static float CURRENT_SCALE = 1.00f;  // ajuste se necessário: I_real = I_medida * CURRENT_SCALE

ModbusMaster node;
Preferences prefs;

// Editor de linha simples para ecoar o que é digitado
static char CMD_BUF[96];
static size_t CMD_LEN = 0;
static bool LOCAL_ECHO = false; // controla se ecoa cada tecla
static bool READINGS_PAUSED = false; // controla se imprime leituras

// Variáveis para leitura
float PZEMVoltage = 0;
float PZEMCurrent = 0;
float PZEMPower = 0;
float PZEMEnergy = 0;
// Valores "brutos" (sem escala) para facilitar calibração automática
float RAWVoltage = 0;
float RAWCurrent = 0;

// --- CONTROLE DE FLUXO RS485 ---
void preTransmission() {
  digitalWrite(MAX485_DE_RE, HIGH); // Habilita envio (TX)
  delayMicroseconds(200);          // tempo para o MAX485 habilitar o driver
}

void postTransmission() {
  Serial2.flush();                  // garante que todos bytes saíram
  delayMicroseconds(200);
  digitalWrite(MAX485_DE_RE, LOW);  // Habilita recepção (RX)
  delayMicroseconds(200);           // tempo para o MAX485 entrar em RX
}

// Configura shunt via Modbus (executar apenas uma vez quando necessário)
bool setShunt(uint16_t shuntSel) {
  // Registrador 0x0003 define o shunt (0:100A, 1:50A, 2:200A, 3:300A)
  uint8_t res = node.writeSingleRegister(0x0003, shuntSel);
  return (res == node.ku8MBSuccess);
}

void setup() {
  Serial.begin(115200);

  // Configura pino de controle
  pinMode(MAX485_DE_RE, OUTPUT);
  digitalWrite(MAX485_DE_RE, LOW);

  // UART do ESP32 para Modbus (PZEM usa 9600 8N1)
  Serial2.begin(9600, SERIAL_8N1, RX_PIN, TX_PIN);
  Serial2.setTimeout(200);

  // Inicializa Modbus
  node.begin(pzemSlaveAddr, Serial2);
  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);

  delay(500);

  // Carrega calibração persistente
  prefs.begin("pzem17", false);
  VOLTAGE_SCALE = prefs.getFloat("v_scale", VOLTAGE_SCALE);
  CURRENT_SCALE = prefs.getFloat("i_scale", CURRENT_SCALE);
  float lastVReal = prefs.getFloat("v_real", 0.0f);
  float lastIReal = prefs.getFloat("i_real", 0.0f);
  Serial.print("Escalas carregadas: V="); Serial.print(VOLTAGE_SCALE, 4);
  Serial.print("  I="); Serial.println(CURRENT_SCALE, 4);
  if (lastVReal > 0.0f || lastIReal > 0.0f) {
    Serial.print("Últimos reais: V="); Serial.print(lastVReal, 3);
    Serial.print("  I="); Serial.println(lastIReal, 3);
  }
  Serial.println("Comandos: show | cal v <escala> | cal i <escala> | calv <Vreal> | cali <Ireal> | save | reset");
  Serial.println("Extras: echo on | echo off | pause | resume");
  Serial.print("> ");

  // Para configurar o shunt, descomente por UMA leitura e regrave o firmware:
  // bool ok = setShunt(NewshuntAddr);
  // Serial.print("Set shunt: "); Serial.println(ok ? "OK" : "FALHA");
}

static void saveScales() {
  prefs.putFloat("v_scale", VOLTAGE_SCALE);
  prefs.putFloat("i_scale", CURRENT_SCALE);
}

static void processCommandLine(const String &line) {
  String cmd = line;
  cmd.toLowerCase();

  // Só processa após Enter; ignora linhas vazias
  if (cmd.length() == 0) return;

  // Aceita apenas comandos conhecidos; ignora silenciosamente desconhecidos
  bool known = (cmd == "show" || cmd == "save" || cmd == "reset" ||
                cmd.startsWith("cal v ") || cmd.startsWith("cal i ") ||
                cmd.startsWith("calv ") || cmd.startsWith("cali ") ||
                cmd == "echo on" || cmd == "echo off" ||
                cmd == "pause" || cmd == "resume");
  if (!known) {
    // Silenciosamente ignora entradas desconhecidas para evitar ruído
    return;
  }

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

  // Nunca chega aqui por causa do filtro "known" acima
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

void loop() {
  // Processa comandos de calibração via Serial (com eco)
  handleSerialInput();
  uint8_t result;

  // Tenta layout amplo (10 regs). Se der 0x02 (Illegal Data Address), cai para layout de 6 regs.
  result = node.readInputRegisters(0x0000, 10);

  if (result == node.ku8MBSuccess) {
    uint32_t u32 = 0;

    // Tensão (0.01V)
    RAWVoltage = node.getResponseBuffer(0) / 100.0f;
    PZEMVoltage = RAWVoltage * VOLTAGE_SCALE;

    // Corrente (32-bit, 0.001A)
    u32 = (static_cast<uint32_t>(node.getResponseBuffer(2)) << 16) | node.getResponseBuffer(1);
    RAWCurrent = u32 / 1000.0f;
    PZEMCurrent = RAWCurrent * CURRENT_SCALE;

    // Potência (32-bit, 0.1W)
    u32 = (static_cast<uint32_t>(node.getResponseBuffer(4)) << 16) | node.getResponseBuffer(3);
    PZEMPower = u32 / 10.0f;

    // Energia (32-bit, 1Wh)
    u32 = (static_cast<uint32_t>(node.getResponseBuffer(6)) << 16) | node.getResponseBuffer(5);
    PZEMEnergy = u32;

    if (!READINGS_PAUSED) {
      Serial.print(PZEMVoltage, 2); Serial.print("V  ");
      Serial.print(PZEMCurrent, 3); Serial.print("A  ");
      Serial.print(PZEMPower, 1);   Serial.print("W  ");
      Serial.print(PZEMEnergy, 0);  Serial.print("Wh ");
      Serial.println();
    }
  } else if (result == 0x02) {
    // Mapa alternativo (6 regs) — comum em algumas versões
    uint32_t u32 = 0;
    uint8_t res2 = node.readInputRegisters(0x0000, 6);
    if (res2 == node.ku8MBSuccess) {
      // Tensão (0.01V)
      RAWVoltage = node.getResponseBuffer(0) / 100.0f;
      PZEMVoltage = RAWVoltage * VOLTAGE_SCALE;
      // Corrente (0.01A)
      RAWCurrent = node.getResponseBuffer(1) / 100.0f;
      PZEMCurrent = RAWCurrent * CURRENT_SCALE;
      // Potência (32-bit, 0.1W)
      u32 = (static_cast<uint32_t>(node.getResponseBuffer(3)) << 16) | node.getResponseBuffer(2);
      PZEMPower = u32 / 10.0f;
      // Energia (32-bit, 1Wh)
      u32 = (static_cast<uint32_t>(node.getResponseBuffer(5)) << 16) | node.getResponseBuffer(4);
      PZEMEnergy = u32;

      if (!READINGS_PAUSED) {
        Serial.print(PZEMVoltage, 2); Serial.print("V  ");
        Serial.print(PZEMCurrent, 3); Serial.print("A  ");
        Serial.print(PZEMPower, 1);   Serial.print("W  ");
        Serial.print(PZEMEnergy, 0);  Serial.print("Wh ");
        Serial.println();
      }
    } else {
      if (!READINGS_PAUSED) {
        Serial.print("Erro Modbus (fallback): ");
        Serial.println(res2, HEX);
      }
    }
  } else {
    if (!READINGS_PAUSED) {
      Serial.print("Erro Modbus: ");
      Serial.println(result, HEX); // E2 = timeout, outros = ver tabela
    }
  }

  delay(1000);
}