#pragma once

#include <Arduino.h>
#include <Arduino_GFX_Library.h>

#include "pinagem_tft_paralela.h"

namespace TelaParalela {

static constexpr uint8_t PINOS_DADOS[] = {
  LCD_D0, LCD_D1, LCD_D2, LCD_D3, LCD_D4, LCD_D5, LCD_D6, LCD_D7
};
static constexpr unsigned int TEMPO_BARRAMENTO_US = 1;

// O perfil validado mantém o controlador em reset antes de Arduino_GFX
// configurar o barramento e iniciar a sequência específica do ILI9341.
inline void manterResetBaixo() {
  pinMode(LCD_RST, OUTPUT);
  digitalWrite(LCD_RST, LOW);
}

class BarramentoParaleloLento final : public Arduino_DataBus {
public:
  bool begin(int32_t, int8_t) override {
    pinMode(LCD_CS, OUTPUT);
    digitalWrite(LCD_CS, HIGH);
    pinMode(LCD_WR, OUTPUT);
    digitalWrite(LCD_WR, HIGH);
    pinMode(LCD_DC, OUTPUT);
    digitalWrite(LCD_DC, HIGH);
    for (uint8_t pino : PINOS_DADOS) {
      pinMode(pino, OUTPUT);
      digitalWrite(pino, LOW);
    }
    return true;
  }

  void beginWrite() override {
    digitalWrite(LCD_CS, LOW);
    delayMicroseconds(TEMPO_BARRAMENTO_US);
  }

  void endWrite() override {
    digitalWrite(LCD_CS, HIGH);
    delayMicroseconds(TEMPO_BARRAMENTO_US);
  }

  void writeCommand(uint8_t comando) override {
    digitalWrite(LCD_DC, LOW);
    write(comando);
    digitalWrite(LCD_DC, HIGH);
  }

  void writeCommand16(uint16_t comando) override {
    digitalWrite(LCD_DC, LOW);
    write16(comando);
    digitalWrite(LCD_DC, HIGH);
  }

  void writeCommandBytes(uint8_t* comandos, uint32_t quantidade) override {
    digitalWrite(LCD_DC, LOW);
    writeBytes(comandos, quantidade);
    digitalWrite(LCD_DC, HIGH);
  }

  void write(uint8_t valor) override {
    for (unsigned int bit = 0; bit < sizeof(PINOS_DADOS); ++bit) {
      digitalWrite(PINOS_DADOS[bit], (valor & (1u << bit)) ? HIGH : LOW);
    }
    delayMicroseconds(TEMPO_BARRAMENTO_US);
    digitalWrite(LCD_WR, LOW);
    delayMicroseconds(TEMPO_BARRAMENTO_US);
    digitalWrite(LCD_WR, HIGH);
    delayMicroseconds(TEMPO_BARRAMENTO_US);
  }

  void write16(uint16_t valor) override {
    write(static_cast<uint8_t>(valor >> 8));
    write(static_cast<uint8_t>(valor));
  }

  void writeRepeat(uint16_t valor, uint32_t quantidade) override {
    for (uint32_t i = 0; i < quantidade; ++i) {
      write16(valor);
    }
  }

  void writeBytes(uint8_t* dados, uint32_t quantidade) override {
    for (uint32_t i = 0; i < quantidade; ++i) {
      write(dados[i]);
    }
  }

  void writePixels(uint16_t* pixels, uint32_t quantidade) override {
    for (uint32_t i = 0; i < quantidade; ++i) {
      write16(pixels[i]);
    }
  }
};

// Preserve os ajustes type1 do painel e aguarde a saída do modo sleep.
static constexpr uint8_t INICIALIZACAO_ILI9341[] = {
  BEGIN_WRITE,
  WRITE_C8_BYTES, 0xCF, 3, 0x00, 0xC1, 0x30,
  WRITE_C8_BYTES, 0xED, 4, 0x64, 0x03, 0x12, 0x81,
  WRITE_C8_BYTES, 0xE8, 3, 0x85, 0x00, 0x78,
  WRITE_C8_BYTES, 0xCB, 5, 0x39, 0x2C, 0x00, 0x34, 0x02,
  WRITE_C8_D8, 0xF7, 0x20,
  WRITE_C8_D16, 0xEA, 0x00, 0x00,
  WRITE_C8_D8, ILI9341_PWCTR1, 0x10,
  WRITE_C8_D8, ILI9341_PWCTR2, 0x00,
  WRITE_C8_D16, ILI9341_VMCTR1, 0x30, 0x30,
  WRITE_C8_D8, ILI9341_VMCTR2, 0xB7,
  WRITE_C8_D8, ILI9341_PIXFMT, 0x55,
  WRITE_C8_D16, ILI9341_FRMCTR1, 0x00, 0x1A,
  WRITE_C8_BYTES, ILI9341_DFUNCTR, 3, 0x08, 0x82, 0x27,
  WRITE_C8_D8, 0xF2, 0x00,
  WRITE_C8_D8, ILI9341_GAMMASET, 0x01,
  WRITE_COMMAND_8, ILI9341_SLPOUT,
  END_WRITE,
  DELAY, 150,
  BEGIN_WRITE,
  WRITE_COMMAND_8, ILI9341_DISPON,
  END_WRITE
};

class PainelILI9341 final : public Arduino_ILI9341 {
public:
  explicit PainelILI9341(BarramentoParaleloLento& barramento)
      : Arduino_ILI9341(&barramento, LCD_RST, 1), barramento(barramento) {}

protected:
  void tftInit() override {
    pinMode(LCD_RST, OUTPUT);
    digitalWrite(LCD_RST, HIGH);
    delay(100);
    digitalWrite(LCD_RST, LOW);
    delay(150);
    digitalWrite(LCD_RST, HIGH);
    delay(150);
    barramento.batchOperation(INICIALIZACAO_ILI9341, sizeof(INICIALIZACAO_ILI9341));
    invertDisplay(false);
  }

private:
  BarramentoParaleloLento& barramento;
};

}  // namespace TelaParalela
