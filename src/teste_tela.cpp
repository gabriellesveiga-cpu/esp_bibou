#include <Arduino.h>
#include <Arduino_GFX_Library.h>

#include "pinagem_tft_paralela.h"

static Arduino_ESP32PAR8 barramento(
  LCD_DC, LCD_CS, LCD_WR, GFX_NOT_DEFINED,
  LCD_D0, LCD_D1, LCD_D2, LCD_D3, LCD_D4, LCD_D5, LCD_D6, LCD_D7
);
static Arduino_ILI9341 tela(&barramento, LCD_RST, 1);

struct CorTeste {
  const char* nome;
  uint16_t rgb565;
};

static constexpr CorTeste CORES[] = {
  {"vermelho", 0xF800},
  {"verde",    0x07E0},
  {"azul",     0x001F},
  {"branco",   0xFFFF},
  {"preto",    0x0000},
};

static constexpr unsigned long DURACAO_COR_MS = 3000;
static bool telaIniciada = false;

void setup() {
  Serial.begin(115200);
  Serial.println("[TFT] Teste de cores ILI9341 paralelo de 8 bits.");
  Serial.printf("[TFT] WR=%d RS/DC=%d CS=%d RST=%d; RD sem GPIO.\n",
    LCD_WR, LCD_DC, LCD_CS, LCD_RST);
  Serial.printf("[TFT] D0 a D7: %d %d %d %d %d %d %d %d.\n",
    LCD_D0, LCD_D1, LCD_D2, LCD_D3, LCD_D4, LCD_D5, LCD_D6, LCD_D7);

  Serial.println("[TFT] Chamando begin: configuracao do barramento, RST e comandos do ILI9341.");
  telaIniciada = tela.begin();
  if (telaIniciada) {
    Serial.printf("[TFT] begin retornou OK. Area de desenho: %d x %d. Confira as cores na tela.\n",
      tela.width(), tela.height());
  } else {
    Serial.println("[TFT] FALHA: begin retornou false. Ciclo interrompido.");
  }
}

void loop() {
  if (!telaIniciada) {
    delay(100);
    return;
  }

  Serial.println("[TFT] Inicio do ciclo de cores.");
  for (const CorTeste& cor : CORES) {
    tela.fillScreen(cor.rgb565);
    Serial.printf("[TFT] Preenchimento enviado: %s (RGB565 0x%04X), 3 s.\n",
      cor.nome, static_cast<unsigned int>(cor.rgb565));
    delay(DURACAO_COR_MS);
  }
}
