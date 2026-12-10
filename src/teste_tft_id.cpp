#include <Arduino.h>
#include "tela_paralela.h"

namespace {
TelaParalela::BarramentoParaleloLento barramento;

void manterResetBaixo() {
  TelaParalela::manterResetBaixo();
}

void reiniciarPainel() {
  manterResetBaixo();
  delay(150);
  digitalWrite(LCD_RST, HIGH);
  delay(150);
}

// Parâmetros do perfil Adafruit_ILI9340. A escrita usa o barramento 8080.
constexpr uint8_t INIT_9340[] = {
  BEGIN_WRITE,
  WRITE_C8_BYTES, 0xEF, 3, 0x03, 0x80, 0x02,
  WRITE_C8_BYTES, 0xCF, 3, 0x00, 0xC1, 0x30,
  WRITE_C8_BYTES, 0xED, 4, 0x64, 0x03, 0x12, 0x81,
  WRITE_C8_BYTES, 0xE8, 3, 0x85, 0x00, 0x78,
  WRITE_C8_BYTES, 0xCB, 5, 0x39, 0x2C, 0x00, 0x34, 0x02,
  WRITE_C8_D8, 0xF7, 0x20,
  WRITE_C8_D16, 0xEA, 0x00, 0x00,
  WRITE_C8_D8, 0xC0, 0x23,
  WRITE_C8_D8, 0xC1, 0x10,
  WRITE_C8_D16, 0xC5, 0x3E, 0x28,
  WRITE_C8_D8, 0xC7, 0x86,
  WRITE_C8_D8, 0x3A, 0x55,
  WRITE_C8_D16, 0xB1, 0x00, 0x18,
  WRITE_C8_BYTES, 0xB6, 3, 0x08, 0x82, 0x27,
  WRITE_C8_D8, 0xF2, 0x00,
  WRITE_C8_D8, 0x26, 0x01,
  WRITE_C8_BYTES, 0xE0, 15, 0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1,
                           0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00,
  WRITE_C8_BYTES, 0xE1, 15, 0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1,
                           0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F,
  WRITE_COMMAND_8, 0x11,
  END_WRITE,
  DELAY, 150,
  BEGIN_WRITE,
  WRITE_COMMAND_8, 0x29,
  END_WRITE,
  DELAY, 150
};

class Painel9340 final : public Arduino_ILI9341 {
public:
  Painel9340() : Arduino_ILI9341(&barramento, LCD_RST, 0) {}

protected:
  void tftInit() override {
    reiniciarPainel();
    _bus->batchOperation(INIT_9340, sizeof(INIT_9340));
  }
};

struct Registro9325 {
  uint16_t indice;
  uint16_t valor;
  uint16_t pausaMs = 0;

  constexpr Registro9325(uint16_t indice, uint16_t valor, uint16_t pausaMs = 0)
      : indice(indice), valor(valor), pausaMs(pausaMs) {}
};

// Sequência de energia e geometria do perfil ILI932x de Adafruit_TFTLCD.
constexpr Registro9325 INIT_9325[] = {
  {0x00, 0x0001, 50}, {0x01, 0x0100}, {0x02, 0x0700}, {0x03, 0x1030},
  {0x04, 0x0000}, {0x08, 0x0202}, {0x09, 0x0000}, {0x0A, 0x0000},
  {0x0C, 0x0000}, {0x0D, 0x0000}, {0x0F, 0x0000},
  {0x10, 0x0000}, {0x11, 0x0007}, {0x12, 0x0000}, {0x13, 0x0000, 200},
  {0x10, 0x1690}, {0x11, 0x0227, 50}, {0x12, 0x001A, 50},
  {0x13, 0x1800}, {0x29, 0x002A, 50},
  {0x30, 0x0000}, {0x31, 0x0000}, {0x32, 0x0000}, {0x35, 0x0206},
  {0x36, 0x0808}, {0x37, 0x0007}, {0x38, 0x0201}, {0x39, 0x0000},
  {0x3C, 0x0000}, {0x3D, 0x0000},
  {0x20, 0x0000}, {0x21, 0x0000}, {0x50, 0x0000}, {0x51, 0x00EF},
  {0x52, 0x0000}, {0x53, 0x013F}, {0x60, 0xA700}, {0x61, 0x0003},
  {0x6A, 0x0000}, {0x90, 0x0010}, {0x92, 0x0000}, {0x93, 0x0003},
  {0x95, 0x1100}, {0x97, 0x0000}, {0x98, 0x0000}, {0x07, 0x0133}
};

class Painel9325 final : public Arduino_TFT {
public:
  Painel9325() : Arduino_TFT(&barramento, LCD_RST, 0, false, 240, 320, 0, 0, 0, 0) {}

  void writeAddrWindow(int16_t x, int16_t y, uint16_t largura, uint16_t altura) override {
    _bus->writeC16D16(0x50, x);
    _bus->writeC16D16(0x51, x + largura - 1);
    _bus->writeC16D16(0x52, y);
    _bus->writeC16D16(0x53, y + altura - 1);
    _bus->writeC16D16(0x20, x);
    _bus->writeC16D16(0x21, y);
    _bus->writeCommand16(0x22);
  }

protected:
  void tftInit() override {
    reiniciarPainel();
    for (const auto& registro : INIT_9325) {
      _bus->beginWrite();
      _bus->writeC16D16(registro.indice, registro.valor);
      _bus->endWrite();
      if (registro.pausaMs) delay(registro.pausaMs);
    }
  }
};

TelaParalela::PainelILI9341 ili9341(barramento);
Painel9340 ili9340;
Painel9325 ili9325;
Arduino_ILI9486 ili9486(&barramento, LCD_RST, 0);
Arduino_HX8347D hx8347d(&barramento, LCD_RST, 0);
Arduino_ST7789 st7789(&barramento, LCD_RST, 0, true, 240, 320);

struct Perfil {
  const char* nome;
  Arduino_TFT* painel;
};

const Perfil PERFIS[] = {
  {"ili9341", &ili9341}, {"ili9340", &ili9340}, {"ili9325", &ili9325},
  {"ili9486", &ili9486}, {"hx8347-d", &hx8347d}, {"st7789", &st7789}
};

struct Cor {
  const char* nome;
  uint16_t valor;
};

constexpr Cor CORES[] = {
  {"preto", 0x0000}, {"vermelho", 0xF800}, {"verde", 0x07E0},
  {"azul", 0x001F}, {"branco", 0xFFFF}
};

void ajuda() {
  Serial.println("diag:tft bus | diag:tft id | diag:tft cores <perfil>");
  Serial.println("Perfis: ili9341 ili9340 ili9325 ili9486 hx8347-d st7789");
}

void testarBarramento() {
  manterResetBaixo();
  barramento.begin(0, 0);
  Serial.println("[TFT] BUS: CS=alto, WR=alto, RST=baixo. RD sem GPIO.");
  for (unsigned int bit = 0; bit < 8; ++bit) {
    for (unsigned int linha = 0; linha < 8; ++linha) {
      digitalWrite(TelaParalela::PINOS_DADOS[linha], linha == bit ? HIGH : LOW);
    }
    Serial.printf("[TFT] BUS 0x%02X: D%u (GPIO%u) alto.\n",
                  1u << bit, bit, static_cast<unsigned>(TelaParalela::PINOS_DADOS[bit]));
    delay(1000);
  }
  for (uint8_t pino : TelaParalela::PINOS_DADOS) digitalWrite(pino, LOW);
  Serial.println("[TFT] BUS concluido. Painel mantido em reset ate o proximo teste de cores.");
}

void testarCores(const Perfil& perfil) {
  Serial.printf("[TFT] Perfil %s: reset por GPIO%d e inicializacao.\n", perfil.nome, LCD_RST);
  manterResetBaixo();
  if (!perfil.painel->begin()) {
    Serial.println("[TFT] Falha ao configurar o barramento.");
    return;
  }
  Serial.printf("[TFT] %s: janela %d x %d. Confira visualmente.\n",
                perfil.nome, perfil.painel->width(), perfil.painel->height());
  for (const auto& cor : CORES) {
    Serial.printf("[TFT] %s: %s (RGB565 0x%04X)\n", perfil.nome, cor.nome,
                  static_cast<unsigned>(cor.valor));
    perfil.painel->fillScreen(cor.valor);
    delay(3500);
  }
  Serial.printf("[TFT] %s: ciclo concluido.\n", perfil.nome);
}

void executar(String comando) {
  comando.trim();
  comando.toLowerCase();
  if (comando == "diag:tft bus") {
    testarBarramento();
  } else if (comando == "diag:tft id") {
    Serial.println("[TFT] ID bloqueado: RD fixo em alto; circuito de leitura pendente de validacao.");
  } else if (comando.startsWith("diag:tft cores ")) {
    const String nome = comando.substring(sizeof("diag:tft cores ") - 1);
    for (const auto& perfil : PERFIS) {
      if (nome == perfil.nome) {
        testarCores(perfil);
        return;
      }
    }
    Serial.println("[TFT] Perfil invalido.");
    ajuda();
  } else {
    ajuda();
  }
}
}

void setup() {
  Serial.begin(115200);
  ajuda();
}

void loop() {
  static String comando;
  static bool excedeu = false;
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      if (!excedeu) executar(comando);
      else Serial.println("[TFT] Comando muito longo.");
      comando = "";
      excedeu = false;
    } else if (comando.length() < 48 && !excedeu) {
      comando += c;
    } else {
      excedeu = true;
    }
  }
  delay(1);
}
