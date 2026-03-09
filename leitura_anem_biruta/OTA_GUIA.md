# 📡 Guia de Atualização OTA (Over-The-Air)

## 🎯 O que é OTA?

OTA permite atualizar o firmware do ESP32 **via WiFi**, sem precisar conectar o cabo USB!

---

## 🔧 Como Ativar o Modo OTA

### **Passo a passo:**

1. **Pressione e SEGURE** o botão **PRG** (GPIO 0)
2. **Pressione e SOLTE** o botão **RST** (reset)
3. **SOLTE** o botão **PRG**

✅ O ESP32 vai iniciar em **Modo OTA**!

### **O que acontece:**

```
ESP2 - RECEPTOR
─────────────────
MODO OTA
IP: 192.168.1.100
Host: ESP32-Receptor
Aguardando 5min...
```

---

## 📤 Como Fazer Upload via OTA

### **Método 1: PlatformIO (Recomendado)**

1. Ative o modo OTA no ESP32 (botão PRG)
2. Espere aparecer o IP no OLED
3. No VS Code, abra o terminal
4. Execute:

```bash
pio run --target upload --upload-port 192.168.1.100 --environment receptor
```

**OU** adicione no `platformio.ini`:

```ini
[env:receptor]
upload_protocol = espota
upload_port = 192.168.1.100
upload_flags = 
    --auth=admin123
```

E faça upload normalmente!

### **Método 2: Arduino IDE**

1. Ferramentas → Porta → Porta de Rede
2. Selecione "ESP32-Receptor at 192.168.1.100"
3. Clique em Upload

---

## ⏱️ Timeout do Modo OTA

- **Duração:** 5 minutos
- **Após 5 minutos:** ESP32 reinicia automaticamente e volta ao modo LoRa normal
- **Para sair antes:** Pressione o botão **RST**

---

## 🔐 Segurança OTA

### **Credenciais configuradas:**

| Item | Valor |
|------|-------|
| **Hostname** | `ESP32-Receptor` |
| **Senha OTA** | `admin123` |
| **WiFi SSID** | `AndroidAP3958` |
| **WiFi Senha** | `SUA_SENHA` |

⚠️ **Altere essas senhas no código para produção!**

---

## 🛠️ Configuração no Código

### **Receptor (main_receptor.cpp):**

```cpp
// WiFi para OTA
const char* wifi_ssid = "AndroidAP3958";        // ← Seu WiFi
const char* wifi_password = "SUA_SENHA";         // ← Sua senha
const char* ota_hostname = "ESP32-Receptor";    // ← Nome na rede
const char* ota_password = "admin123";          // ← Senha OTA
```

### **Emissor (main_emissor.cpp):**

```cpp
// WiFi para OTA
const char* wifi_ssid = "AndroidAP3958";        // ← Seu WiFi
const char* wifi_password = "SUA_SENHA";         // ← Sua senha
const char* ota_hostname = "ESP32-Emissor";     // ← Nome na rede
const char* ota_password = "admin123";          // ← Senha OTA
```

---

## 📊 Progresso do Upload OTA

Durante o upload, o OLED mostra:

```
Atualizando OTA
45%
████████░░░░░░░░░░
```

Após completar:

```
Atualização OK!
Reiniciando...
```

---

## ❌ Troubleshooting

### **"WiFi falhou - Voltando ao modo normal"**
- Verifique se o SSID e senha estão corretos
- Certifique-se que o WiFi está disponível
- Reinicie e tente novamente

### **"Erro OTA: Autenticação falhou"**
- Senha OTA incorreta
- Verifique `ota_password` no código
- Use a flag `--auth=admin123` no upload

### **"Timeout OTA"**
- 5 minutos se passaram sem upload
- Ative o modo OTA novamente (PRG + RST)

### **"Não encontro o ESP32 na rede"**
- Verifique se está na mesma rede WiFi
- Use o IP mostrado no OLED
- Tente fazer ping: `ping 192.168.1.100`

### **"Upload via USB não funciona mais"**
- O cabo USB ainda funciona normalmente!
- OTA é apenas uma opção adicional
- Basta fazer upload como sempre (sem ativar modo OTA)

---

## 🎯 Quando Usar OTA?

### ✅ **Use OTA quando:**
- ESP32 está instalado em local de difícil acesso
- Quer atualizar remotamente via WiFi
- Está testando código e quer agilizar

### ❌ **Use USB quando:**
- Primeira instalação no ESP32
- WiFi não está disponível
- Quer máxima velocidade de upload
- ESP32 não liga (brick recovery)

---

## 🔄 Fluxo Completo

```
┌─────────────────────────────────────────┐
│  1. Pressiona PRG + RST                 │
│  2. ESP32 entra em modo OTA             │
│  3. Conecta WiFi                        │
│  4. Mostra IP no OLED                   │
│  5. Aguarda upload por 5 minutos        │
│     ├─ Upload recebido → Atualiza       │
│     └─ Timeout → Reinicia (modo LoRa)   │
└─────────────────────────────────────────┘
```

---

## 📝 Notas Importantes

1. ⚠️ **WiFi só liga no modo OTA** - Não interfere com LoRa no modo normal
2. ⚡ **Brownout detector** - Se resetar sozinho, melhore a alimentação
3. 🔋 **Bateria do RTC** - OTA não afeta o RTC DS3231
4. 💾 **SD Card** - Dados não são perdidos durante OTA
5. 📡 **LoRa** - Desligado durante OTA, volta após reiniciar

---

## 🚀 Exemplo Prático

### **Situação:** ESP32 instalado no telhado medindo vento

**Sem OTA:**
1. Subir no telhado ❌
2. Desconectar tudo ❌
3. Levar para o computador ❌
4. Upload via USB
5. Subir no telhado novamente ❌
6. Reconectar tudo ❌

**Com OTA:**
1. Apertar PRG + RST remotamente (ou timer) ✅
2. Upload via WiFi do computador ✅
3. Pronto! ✅

---

**Última atualização:** Outubro 2025  
**Versão OTA:** 1.0
