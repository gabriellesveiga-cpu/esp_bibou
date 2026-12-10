#include <Arduino.h>
#include "tela_paralela.h"

static TelaParalela::BarramentoParaleloLento barramento;
static TelaParalela::PainelILI9341 tela(barramento);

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

static constexpr unsigned long DURACAO_COR_MS = 5000;
static bool telaIniciada = false;

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(50);
}

static void iniciarTeste() {
  Serial.println("[TFT] Teste ILI9341 com barramento paralelo lento de 8 bits.");
  Serial.printf("[TFT] WR=%d RS/DC=%d CS=%d RST=%d; RD sem GPIO.\n",
    LCD_WR, LCD_DC, LCD_CS, LCD_RST);
  Serial.printf("[TFT] D0 a D7: %d %d %d %d %d %d %d %d.\n",
    LCD_D0, LCD_D1, LCD_D2, LCD_D3, LCD_D4, LCD_D5, LCD_D6, LCD_D7);

  Serial.printf("[TFT] Iniciando barramento e reset por GPIO %d (alto 100 ms, baixo 150 ms, alto 150 ms).\n",
    LCD_RST);
  Serial.println("[TFT] Inicializacao prevista: Sleep Out (0x11), espera de 150 ms, Display On (0x29).");
  telaIniciada = tela.begin();
  if (telaIniciada) {
    Serial.printf("[TFT] Reset e comandos enviados. Area de desenho: %d x %d. Confira as cores na tela.\n",
      tela.width(), tela.height());
  } else {
    Serial.println("[TFT] FALHA: begin retornou false. Ciclo interrompido.");
  }
}

void loop() {
  if (!telaIniciada) {
    if (Serial.available()) {
      String comando = Serial.readStringUntil('\n');
      comando.trim();
      if (comando == "diag:tft vcc-ok") iniciarTeste();
    }
    delay(20);
    return;
  }

  Serial.println("[TFT] Inicio do ciclo de cores.");
  for (const CorTeste& cor : CORES) {
    Serial.printf("[TFT] Cor esperada: %s | RGB565 0x%04X\n",
      cor.nome, static_cast<unsigned int>(cor.rgb565));
    tela.fillScreen(cor.rgb565);
    Serial.printf("[TFT] Preenchimento enviado. Pausa: %lu ms.\n", DURACAO_COR_MS);
    delay(DURACAO_COR_MS);
  }
}
