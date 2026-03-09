#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoOTA.h>
#include <WiFiClient.h>
#include "time.h" // Para pegar a hora da internet (NTP)

// Servidor Telnet para logs remotos
WiFiServer telnetServer(23);
WiFiClient telnetClient;

// --- INICIO DAS CONFIGURACOES ---
// Coloque aqui o nome e a senha da sua rede Wi-Fi
const char* ssid = "ILZAMAGDA";
const char* password = "inventaumaai";

// --- CONFIGURAÇÃO DOS PINOS (ESP32-C3) ---
const int motorPin = 2;    // Pino do MOTOR
const int buttonPin = 4;   // Pino do BOTÃO (ligue um botão entre este pino e o GND)

// --- CONFIGURAÇÃO DO ALARME (Padrão) ---
int alarmeHora = 7;    // Hora padrão (0-23), será atualizado pela web
int alarmeMinuto = 30; // Minuto padrão (0-59), será atualizado pela web

// Configurações do PWM (ledc) para o motor
const int canalPWM = 0;     
const int freqPWM = 5000;   
const int resolucaoPWM = 8; 

// --- CONFIGURAÇÃO DO RELÓGIO (NTP) ---
const char* ntpServer = "pool.ntp.org";
const long  gmtOffset_sec = -3 * 3600; // Offset GMT (Brasília = -3 horas)
const int   daylightOffset_sec = 0;    
// Intervalo para re-sincronizar o relógio (10 minutos)
const long ntpSyncInterval = 10 * 60 * 1000; 
unsigned long lastNtpSync = 0;
// --- FIM DAS CONFIGURACOES ---

// Cria uma instância do servidor na porta 80
WebServer server(80);

// Variáveis globais de estado
bool motorState = false;        
bool alarmeTocadoHoje = false;

// Variáveis para soft start não-bloqueante
bool softStartAtivo = false;
unsigned long softStartInicio = 0;
int softStartDutyCycle = 0;

// Variáveis para debounce do botão
unsigned long lastButtonPress = 0;
const unsigned long debounceDelay = 200; // 200ms de debounce
bool lastButtonState = HIGH;
bool motorJustStarted = false; // Flag para ignorar leituras durante soft start
unsigned long motorStartTime = 0;

// --- Funções de Log ---

// Função auxiliar para enviar log tanto para Serial quanto para Telnet
void logPrint(String msg) {
  Serial.print(msg);
  if (telnetClient && telnetClient.connected()) {
    telnetClient.print(msg);
  }
}

void logPrintln(String msg) {
  Serial.println(msg);
  if (telnetClient && telnetClient.connected()) {
    telnetClient.println(msg);
  }
}

// --- Funções do Motor (Com Soft Start) ---

void ligarMotor() {
  if (motorState) {
    logPrintln("AVISO: ligarMotor() chamado mas motor ja estava LIGADO!");
    return;
  }
  
  motorState = true;
  alarmeTocadoHoje = true; // Marca que o alarme de hoje já foi
  motorJustStarted = true; // Marca que o motor acabou de ligar (ignora botão temporariamente)
  motorStartTime = millis();
  
  // Inicia soft start não-bloqueante
  softStartAtivo = true;
  softStartInicio = millis();
  softStartDutyCycle = 0;
  
  logPrintln("ALARME TOCANDO! Iniciando partida suave...");
}

// Processa o soft start de forma não-bloqueante (chamada no loop)
void processSoftStart() {
  if (!softStartAtivo) return;
  
  unsigned long agora = millis();
  unsigned long tempoDecorrido = agora - softStartInicio;
  
  // Cada step de 5 acontece a cada 5ms
  int targetDutyCycle = min(255, (int)(tempoDecorrido / 5) * 5);
  
  if (targetDutyCycle > softStartDutyCycle) {
    softStartDutyCycle = targetDutyCycle;
    ledcWrite(canalPWM, softStartDutyCycle);
  }
  
  // Terminou o soft start?
  if (softStartDutyCycle >= 255) {
    softStartAtivo = false;
    ledcWrite(canalPWM, 255);
    logPrintln("Motor ligado (soft start completo).");
  }
}

void desligarMotor() {
  if (!motorState) {
    logPrintln("AVISO: desligarMotor() chamado mas motor ja estava DESLIGADO!");
    return;
  }
  
  // Cancela soft start se estiver ativo
  softStartAtivo = false;
  
  motorState = false;
  logPrintln("Desligando o motor.");
  ledcWrite(canalPWM, 0);
}

// --- Funções de Relógio e Alarme ---

// Helper para pegar a hora atual formatada
String getHoraAtualString() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    return "Sincronizando...";
  }
  char timeString[9]; // HH:MM:SS\0
  strftime(timeString, sizeof(timeString), "%H:%M:%S", &timeinfo);
  return String(timeString);
}

// Helper para pegar a hora do alarme formatada
String getAlarmeString() {
  char alarmeString[6]; // HH:MM\0
  sprintf(alarmeString, "%02d:%02d", alarmeHora, alarmeMinuto);
  return String(alarmeString);
}

void checarAlarme() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    return; // Ainda não pegou a hora
  }

  // Lógica para resetar o alarme (uma vez por dia, à meia-noite)
  if (timeinfo.tm_hour == 0 && timeinfo.tm_min == 0) {
    alarmeTocadoHoje = false;
  }

  // Verifica se é a hora e minuto do alarme
  if (timeinfo.tm_hour == alarmeHora && 
      timeinfo.tm_min == alarmeMinuto && 
      !motorState && 
      !alarmeTocadoHoje) 
  {
    ligarMotor();
  }
}

void checarBotao() {
  // Ignora leituras do botão por 500ms após ligar o motor (evita ruído do soft start)
  if (motorJustStarted && (millis() - motorStartTime < 500)) {
    return;
  }
  motorJustStarted = false;
  
  // Filtro digital: lê 3 vezes com pequeno delay para confirmar estado estável
  // (proteção contra ruído eletromagnético do motor)
  int leituras = 0;
  for (int i = 0; i < 3; i++) {
    if (digitalRead(buttonPin) == LOW) {
      leituras++;
    }
    delayMicroseconds(100); // Pequeno delay entre leituras
  }
  
  // Considera pressionado apenas se TODAS as 3 leituras forem LOW
  bool currentButtonState = (leituras == 3) ? LOW : HIGH;
  
  // Detecta borda de descida (botão foi pressionado)
  if (currentButtonState == LOW && lastButtonState == HIGH) {
    unsigned long now = millis();
    
    // Verifica se passou tempo suficiente desde o último pressionamento (debounce)
    if (now - lastButtonPress > debounceDelay) {
      lastButtonPress = now;
      
      // Se o motor está ligado, desliga
      if (motorState) {
        logPrintln(">>> BOTAO FISICO pressionado, desabilitando alarme!");
        desligarMotor();
      }
    }
  }
  
  lastButtonState = currentButtonState;
}

// Re-sincroniza o NTP de 10 em 10 minutos
void sincronizarNTP() {
  if (millis() - lastNtpSync > ntpSyncInterval) {
    Serial.println("Re-sincronizando hora com NTP...");
    configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
    lastNtpSync = millis();
  }
}

// --- Funções do Servidor Web ---

// Função para gerar o HTML da página web
String getHtml() {
  String status = motorState ? "LIGADO" : "DESLIGADO";
  String cor = motorState ? "on" : "off";

  String html = "<!DOCTYPE html><html lang='pt-BR'>";
  html += "<head><meta charset='UTF-8'><meta name='viewport' content='width=device-width, initial-scale=1.0'>";
  html += "<title>Despertador ESP32</title>";
  html += "<style>";
  html += "body { font-family: Arial, sans-serif; text-align: center; margin-top: 30px; background-color: #f0f0f0; }";
  html += "h1 { color: #333; }";
  html += ".container { max-width: 400px; margin: auto; background-color: white; padding: 20px; border-radius: 10px; box-shadow: 0 4px 8px rgba(0,0,0,0.1); }";
  html += ".bloco { margin-bottom: 20px; padding: 10px; border: 1px solid #ddd; border-radius: 5px; }";
  html += ".status { font-size: 1.2em; }";
  html += ".status span { font-weight: bold; padding: 5px 10px; border-radius: 5px; color: white; }";
  html += ".on { background-color: #28a745; }";
  html += ".off { background-color: #dc3545; }";
  html += "button { font-size: 1em; padding: 10px 20px; border: none; border-radius: 5px; color: white; cursor: pointer; background-color: #007bff; }";
  html += "button:hover { background-color: #0056b3; }";
  html += "input { font-size: 1.1em; width: 60px; text-align: center; }";
  html += "form { margin-top: 10px; }";
  html += "</style>";
  html += "<script>";
  html += "function atualizarHora() {";
  html += "  fetch('/hora').then(r => r.text()).then(h => {";
  html += "    document.getElementById('horaAtual').innerText = h;";
  html += "  });";
  html += "}";
  html += "setInterval(atualizarHora, 1000);"; // Atualiza a cada 1 segundo
  html += "</script>";
  html += "</head><body>";
  html += "<div class='container'>";
  
  html += "<h1>Despertador IoT</h1>";
  
  // Bloco 1: Relógio
  html += "<div class='bloco'>";
  html += "<h2>Hora Atual</h2>";
  html += "<h3 id='horaAtual' style='font-size: 2em; margin: 0;'>" + getHoraAtualString() + "</h3>";
  html += "</div>";

  // Bloco 2: Configurar Alarme
  html += "<div class='bloco'>";
  html += "<h2>Configurar Alarme</h2>";
  html += "<p>Alarme definido para: <strong>" + getAlarmeString() + "</strong></p>";
  html += "<form action='/set' method='POST'>"; // Formulário para definir o alarme
  html += "<label>Hora: <input type='number' name='hora' min='0' max='23' value='" + String(alarmeHora) + "'></label> : ";
  html += "<label>Min: <input type='number' name='minuto' min='0' max='59' value='" + String(alarmeMinuto) + "'></label>";
  html += "<br><br><button type='submit'>Salvar Alarme</button>";
  html += "</form></div>";
  
  // Bloco 3: Controle Manual
  html += "<div class='bloco'>";
  html += "<h2>Controle Manual</h2>";
  html += String("<p class='status'>Motor: <span class='") + cor + "'>" + status + "</span></p>";
  html += "<a href='/on'><button style='background-color:#28a745;'>Ligar Manual</button></a> ";
  html += "<a href='/off'><button style='background-color:#dc3545;'>Desligar Manual</button></a>";
  html += "</div>";

  html += "</div></body></html>";
  
  return html;
}

// Função para lidar com a requisição na raiz ("/")
void handleRoot() {
  server.send(200, "text/html", getHtml());
}

// Função para retornar apenas a hora (JSON/texto)
void handleHora() {
  server.send(200, "text/plain", getHoraAtualString());
}

// Função para LIGAR o motor (Manual)
void handleOn() {
  logPrintln("=== INICIO handleOn() ===");
  logPrintln("WEB: Requisicao para LIGAR o motor recebida");
  ligarMotor();
  server.send(200, "text/html", getHtml());
  logPrintln("=== FIM handleOn() ===");
}

// Função para DESLIGAR o motor (Manual)
void handleOff() {
  logPrintln("=== INICIO handleOff() ===");
  logPrintln("WEB: Requisicao para DESLIGAR o motor recebida");
  logPrint("WEB: Estado do motor antes: ");
  logPrintln(motorState ? "LIGADO" : "DESLIGADO");
  
  desligarMotor();
  
  logPrint("WEB: Estado do motor depois: ");
  logPrintln(motorState ? "LIGADO" : "DESLIGADO");
  logPrintln("WEB: Enviando resposta...");
  
  // Envia a página atualizada de volta (sem redirect)
  server.send(200, "text/html", getHtml());
  logPrintln("=== FIM handleOff() ===");
}

// --- PÁGINA NOVA: /set ---
// Função para lidar com o formulário de definir o alarme
void handleSetAlarm() {
  // Verifica se os argumentos "hora" e "minuto" foram enviados
  if (server.hasArg("hora") && server.hasArg("minuto")) {
    alarmeHora = server.arg("hora").toInt();
    alarmeMinuto = server.arg("minuto").toInt();

    // Reseta a trava do alarme, para que ele possa tocar no dia seguinte (ou hoje, se for o caso)
    alarmeTocadoHoje = false; 

    Serial.print("Novo alarme definido para: ");
    Serial.printf("%02d:%02d\n", alarmeHora, alarmeMinuto);
  }
  
  // Redireciona o cliente de volta para a página principal
  server.sendHeader("Location", "/");
  server.send(302, "text/plain", "");
}

void handleNotFound() {
  logPrint("404: Rota nao encontrada: ");
  logPrintln(server.uri());
  server.send(404, "text/plain", "404: Nao encontrado");
}

void setup() {
  Serial.begin(115200);
  
  pinMode(buttonPin, INPUT_PULLUP);
  
  ledcSetup(canalPWM, freqPWM, resolucaoPWM);
  ledcAttachPin(motorPin, canalPWM);
  ledcWrite(canalPWM, 0); // Garante que o motor comece desligado

  // Conecta ao Wi-Fi
  Serial.print("Conectando a ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi conectado!");
  Serial.print("Endereco IP: ");
  Serial.println(WiFi.localIP());

  // Configura o OTA (Over-The-Air)
  ArduinoOTA.setHostname("Despertador-ESP32"); // Nome do dispositivo na rede
  ArduinoOTA.setPassword("despertador123");    // Senha para upload OTA (opcional mas recomendado)
  
  ArduinoOTA.onStart([]() {
    String type;
    if (ArduinoOTA.getCommand() == U_FLASH) {
      type = "sketch";
    } else { // U_SPIFFS
      type = "filesystem";
    }
    Serial.println("Iniciando atualizacao OTA (" + type + ")...");
  });
  
  ArduinoOTA.onEnd([]() {
    Serial.println("\nAtualizacao OTA concluida!");
  });
  
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("Progresso: %u%%\r", (progress / (total / 100)));
  });
  
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("Erro[%u]: ", error);
    if (error == OTA_AUTH_ERROR) Serial.println("Falha na autenticacao");
    else if (error == OTA_BEGIN_ERROR) Serial.println("Falha ao iniciar");
    else if (error == OTA_CONNECT_ERROR) Serial.println("Falha na conexao");
    else if (error == OTA_RECEIVE_ERROR) Serial.println("Falha ao receber");
    else if (error == OTA_END_ERROR) Serial.println("Falha ao finalizar");
  });
  
  ArduinoOTA.begin();
  Serial.println("OTA pronto! Use 'despertador123' como senha.");

  // Inicia servidor Telnet para logs remotos
  telnetServer.begin();
  telnetServer.setNoDelay(true);
  Serial.println("Servidor Telnet iniciado na porta 23");
  Serial.print("Conecte via: telnet ");
  Serial.println(WiFi.localIP());

  // Configura e sincroniza a hora
  Serial.println("Sincronizando hora com servidor NTP...");
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  lastNtpSync = millis(); // Marca a primeira sincronia

  // Define as rotas do servidor
  server.on("/", HTTP_GET, handleRoot);     // Página principal
  server.on("/hora", HTTP_GET, handleHora); // Retorna apenas a hora
  server.on("/set", HTTP_POST, handleSetAlarm); // Rota para o formulário
  server.on("/on", HTTP_GET, handleOn);     // Ligar manual
  server.on("/off", HTTP_GET, handleOff);    // Desligar manual
  server.onNotFound(handleNotFound);

  // Inicia o servidor
  server.begin();
  Serial.println("Servidor web iniciado.");
}

void loop() {
  ArduinoOTA.handle();   // Processa requisições OTA
  server.handleClient(); // Escuta por requisições de clientes
  
  // Handle conexões Telnet para logs remotos
  if (telnetServer.hasClient()) {
    if (!telnetClient || !telnetClient.connected()) {
      if (telnetClient) telnetClient.stop();
      telnetClient = telnetServer.available();
      logPrintln("Cliente Telnet conectado!");
    }
  }
  
  processSoftStart();    // Processa soft start não-bloqueante
  checarAlarme();        // Verifica se é hora de tocar
  checarBotao();         // Verifica se o botão foi pressionado
  sincronizarNTP();      // Re-sincroniza a hora a cada 10 min
  
  // Log periódico de estado (DEBUG)
  static unsigned long lastDebugLog = 0;
  if (millis() - lastDebugLog > 3000) {
    logPrint("[DEBUG] motorState=");
    logPrint(motorState ? "LIGADO" : "DESLIGADO");
    logPrint(", softStartAtivo=");
    logPrint(softStartAtivo ? "SIM" : "NAO");
    logPrint(", dutyCycle=");
    logPrintln(String(softStartDutyCycle));
    lastDebugLog = millis();
  }
  
  // Um pequeno delay no loop é saudável, mas não podemos usar um grande
  // pois o servidor web precisa responder rápido.
  delay(10); 
}