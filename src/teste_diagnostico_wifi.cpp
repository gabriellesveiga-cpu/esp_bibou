#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>
#include <Wire.h>
#include <cstring>

#include "config.h"
#include "mpu_json.h"
#include "wifi_config.h"

namespace {
constexpr uint32_t FREQUENCIA_I2C = 100000;
constexpr uint16_t TIMEOUT_I2C_MS = 20;
constexpr uint32_t LIMITE_VARREDURA_MS = 300;
constexpr uint8_t PRIMEIRO_ENDERECO = 0x08;
constexpr uint8_t ULTIMO_ENDERECO = 0x77;

struct Barramento {
  Barramento(TwoWire& porta, int pinoSda, int pinoScl)
      : wire(porta), sda(pinoSda), scl(pinoScl) {}

  TwoWire& wire;
  int sda;
  int scl;
  const char* estado = "aguardando_serial";
  bool respondeu[128] = {};
  int nivelSda = -1;
  int nivelScl = -1;
  int erroWire = -1;
  int enderecoErro = -1;
  uint32_t amostraMs = 0;
};

Barramento mpu{Wire, PinagemMontagem::MPU_SDA, PinagemMontagem::MPU_SCL};
Barramento pca{Wire1, PinagemMontagem::PCA_SDA, PinagemMontagem::PCA_SCL};
Mpu::Leitura leitura68(0x68);
Mpu::Leitura leitura69(0x69);
int mode1 = -1;
WebServer servidor(80);
bool httpConfigurado = false;

void coletar(Barramento& bus) {
  memset(bus.respondeu, 0, sizeof(bus.respondeu));
  bus.erroWire = bus.enderecoErro = -1;
  bus.amostraMs = millis();
  if (&bus == &mpu) {
    leitura68 = Mpu::Leitura(0x68);
    leitura69 = Mpu::Leitura(0x69);
  } else {
    mode1 = -1;
  }

  pinMode(bus.sda, INPUT);
  pinMode(bus.scl, INPUT);
  bus.nivelSda = digitalRead(bus.sda);
  bus.nivelScl = digitalRead(bus.scl);
  if (bus.nivelSda == LOW || bus.nivelScl == LOW) {
    bus.estado = "linha_baixa";
    return;
  }
  if (!bus.wire.begin(bus.sda, bus.scl, FREQUENCIA_I2C)) {
    bus.estado = "falha_inicializacao";
    return;
  }
  bus.wire.setTimeOut(TIMEOUT_I2C_MS);
  bool encontrou = false;
  bus.estado = "concluido";
  for (uint8_t endereco = PRIMEIRO_ENDERECO; endereco <= ULTIMO_ENDERECO; ++endereco) {
    if (millis() - bus.amostraMs >= LIMITE_VARREDURA_MS) {
      bus.estado = "limite_tempo";
      break;
    }
    bus.wire.beginTransmission(endereco);
    const uint8_t resultado = bus.wire.endTransmission();
    if (resultado == 0) {
      bus.respondeu[endereco] = encontrou = true;
    } else if (resultado != 2) {
      bus.estado = "erro_i2c";
      bus.erroWire = resultado;
      bus.enderecoErro = endereco;
      break;
    }
  }
  if (strcmp(bus.estado, "concluido") == 0) {
    if (!encontrou) bus.estado = "sem_resposta";
    if (&bus == &mpu) {
      leitura68.estado = leitura69.estado = "sem_resposta";
      if (bus.respondeu[0x68]) leitura68 = Mpu::coletar(bus.wire, 0x68);
      if (bus.respondeu[0x69]) leitura69 = Mpu::coletar(bus.wire, 0x69);
    } else if (bus.respondeu[0x40]) {
      uint8_t modo;
      if (Mpu::ler(bus.wire, 0x40, 0x00, &modo, 1)) mode1 = modo;
    }
  }
  bus.wire.end();
  pinMode(bus.sda, INPUT);
  pinMode(bus.scl, INPUT);
}

String jsonNumero(int valor) {
  return valor < 0 ? String("null") : String(valor);
}

String jsonBarramento(const Barramento& bus) {
  String json = "{\"estado\":\"" + String(bus.estado) + "\",\"sda\":" + String(bus.sda)
      + ",\"scl\":" + String(bus.scl) + ",\"nivel_sda\":" + jsonNumero(bus.nivelSda)
      + ",\"nivel_scl\":" + jsonNumero(bus.nivelScl) + ",\"amostra_ms\":" + String(bus.amostraMs)
      + ",\"erro_wire\":" + jsonNumero(bus.erroWire) + ",\"endereco_erro\":" + jsonNumero(bus.enderecoErro)
      + ",\"enderecos\":[";
  bool primeiro = true;
  for (uint8_t endereco = PRIMEIRO_ENDERECO; endereco <= ULTIMO_ENDERECO; ++endereco) {
    if (!bus.respondeu[endereco]) continue;
    if (!primeiro) json += ',';
    json += String(endereco);
    primeiro = false;
  }
  return json + "]}";
}

String gerarStatus() {
  const bool conectado = WiFi.status() == WL_CONNECTED;
  String json;
  json.reserve(1800);
  json = "{\"nome\":\"BIBOU\",\"online\":true,\"expressao\":\"normal\",\"rosto_inicializado\":false,"
      "\"diagnostico\":{\"perfil\":\"diagnostico_wifi\",\"somente_leitura\":true,\"uptime_ms\":";
  json += String(millis()) + ",\"chip\":\"ESP32-S3\",\"revisao\":" + String(ESP.getChipRevision())
      + ",\"ip\":" + (conectado ? "\"" + WiFi.localIP().toString() + "\"" : String("null"))
      + ",\"flash_bytes\":" + String(ESP.getFlashChipSize()) + ",\"psram_bytes\":" + String(ESP.getPsramSize())
      + ",\"heap_bytes\":" + String(ESP.getFreeHeap()) + ",\"rssi_dbm\":"
      + (conectado ? String(WiFi.RSSI()) : String("null"))
      + ",\"i2c_hz\":" + String(FREQUENCIA_I2C);
  json += ",\"i2c\":{\"mpu\":" + jsonBarramento(mpu) + ",\"pca\":" + jsonBarramento(pca) + "}";
  json += ",\"mpu6050\":{\"who_am_i_0x68\":" + jsonNumero(leitura68.identidade)
      + ",\"who_am_i_0x69\":" + jsonNumero(leitura69.identidade) + "},\"pca9685\":{\"mode1_0x40\":" + jsonNumero(mode1) + "}";
  json += ",\"imu\":[" + jsonLeituraMpu(leitura68) + "," + jsonLeituraMpu(leitura69) + "]";
  return json + ",\"componentes\":{\"tela\":\"nao_inicializada\",\"motores\":\"bloqueados\","
      "\"servos\":\"bloqueados\",\"audio\":\"bloqueado\",\"microfone\":\"bloqueado\","
      "\"energia\":\"nao_medida\",\"base\":\"nao_testada\"}}}";
}

bool autorizar() {
  servidor.sendHeader("Cache-Control", "no-store");
  if (servidor.header("X-Bibou-Key") == CHAVE_API) return true;
  servidor.send(401, "application/json", "{\"erro\":\"Acesso nao autorizado\"}");
  return false;
}

void processarSerial() {
  static String comando;
  static bool excedeu = false;
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\r') continue;
    if (c != '\n') {
      if (comando.length() < 40 && !excedeu) comando += c;
      else excedeu = true;
      continue;
    }
    if (!excedeu) {
      if (comando == "diag:i2c mpu vcc-ok") coletar(mpu);
      if (comando == "diag:i2c pca vcc-ok") coletar(pca);
      if (comando == "diag:status" || comando == "diag:i2c mpu vcc-ok" || comando == "diag:i2c pca vcc-ok") {
        Serial.println(gerarStatus());
      }
    }
    comando = "";
    excedeu = false;
  }
}
}

void setup() {
  Serial.begin(VELOCIDADE_SERIAL);
  Serial.println("[DIAG] I2C aguardando autorizacao local. Use diag:status.");
  if (!WIFI_CELULAR[0] || !CHAVE_API[0] ||
      strcmp(CHAVE_API, "SUA_CHAVE_PRIVADA_LONGA_E_ALEATORIA") == 0 ||
      strcmp(CHAVE_API, "COLOQUE_UMA_CHAVE_LONGA_E_ALEATORIA") == 0) {
    Serial.println("[DIAG] HTTP desligado: configure a rede e a chave local.");
    return;
  }
  const char* cabecalhos[] = {"X-Bibou-Key"};
  servidor.collectHeaders(cabecalhos, 1);
  servidor.on("/ping", HTTP_GET, [] {
    if (autorizar()) servidor.send(200, "application/json", "{\"online\":true}");
  });
  servidor.on("/status", HTTP_GET, [] {
    if (autorizar()) servidor.send(200, "application/json", gerarStatus());
  });
  servidor.on("/comando", HTTP_ANY, [] {
    if (autorizar()) servidor.send(403, "application/json", "{\"erro\":\"Diagnostico somente leitura\"}");
  });
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_CELULAR, SENHA_CELULAR);
  servidor.begin();
  httpConfigurado = true;
}

void loop() {
  if (httpConfigurado) {
    static bool estavaConectado = false;
    const bool conectado = WiFi.status() == WL_CONNECTED;
    if (conectado && !estavaConectado) Serial.println("[DIAG] IP: " + WiFi.localIP().toString());
    estavaConectado = conectado;
    if (conectado) servidor.handleClient();
  }
  processarSerial();
  delay(1);
}
