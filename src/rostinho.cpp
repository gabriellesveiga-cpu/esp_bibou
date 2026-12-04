
#include <Arduino.h>

#include "config.h"
#include "rostinho.h"

#if defined(BIBOU_TELA_PARALELA_LENTA)
#include "tela_paralela.h"

static TelaParalela::BarramentoParaleloLento barramento;
static Arduino_ILI9341 tela(
  &barramento, LCD_RST, 1, false, ILI9341_TFTWIDTH, ILI9341_TFTHEIGHT,
  0, 0, 0, 0, TelaParalela::INICIALIZACAO_ILI9341,
  sizeof(TelaParalela::INICIALIZACAO_ILI9341)
);
static bool telaAtiva = false;
#elif defined(BIBOU_DIAGNOSTICO_USB)
#include <Arduino_GFX_Library.h>
#include "pinagem_tft_paralela.h"

static Arduino_ESP32PAR8 barramento(
  LCD_DC, LCD_CS, LCD_WR, GFX_NOT_DEFINED,
  LCD_D0, LCD_D1, LCD_D2, LCD_D3, LCD_D4, LCD_D5, LCD_D6, LCD_D7
);
static Arduino_ILI9341 tela(&barramento, LCD_RST, 1);
static bool telaAtiva = false;
#else
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>

Adafruit_ILI9341 tela(TFT_CS, TFT_DC, TFT_RST);
static const bool telaAtiva = !MODO_SIMULACAO;
#endif

String expressaoAtual = "normal";

unsigned long ultimaPiscada = 0;
unsigned long inicioPiscada = 0;

bool piscando = false;

// ===================================
// DESENHAR OLHO
// ===================================

void desenharOlho(
  int x,
  int y,
  int largura,
  int altura
) {
  tela.fillRoundRect(
    x,
    y,
    largura,
    altura,
    min(largura, altura) / 2,
    COR_OLHOS
  );
}

// ===================================
// DESENHAR EXPRESSAO
// ===================================

void desenharExpressao() {

  if (!telaAtiva) {
    Serial.println(
      "Expressao: " + expressaoAtual
    );
    return;
  }

#ifdef BIBOU_TELA_PARALELA_LENTA
  // Abrange os olhos e a l?grima de todas as express?es.
  tela.fillRect(65, 75, 190, 96, COR_FUNDO);
#else
  tela.fillScreen(COR_FUNDO);
#endif

  if (expressaoAtual == "normal") {
    desenharOlho(85, 85, 45, 70);
    desenharOlho(190, 85, 45, 70);
  }

  else if (expressaoAtual == "feliz") {
    tela.drawRoundRect(
      85, 105, 45, 35, 15, COR_OLHOS
    );

    tela.drawRoundRect(
      190, 105, 45, 35, 15, COR_OLHOS
    );

    desenharOlho(85, 125, 45, 10);
    desenharOlho(190, 125, 45, 10);
  }

  else if (expressaoAtual == "triste") {
    desenharOlho(90, 110, 35, 45);
    desenharOlho(195, 110, 35, 45);

    tela.fillCircle(
      130, 165, 5, COR_DETALHE
    );
  }

  else if (expressaoAtual == "surpreso") {
    desenharOlho(95, 75, 30, 85);
    desenharOlho(200, 75, 30, 85);
  }

  else if (expressaoAtual == "sono") {
    desenharOlho(85, 120, 45, 6);
    desenharOlho(190, 120, 45, 6);
  }

  else if (expressaoAtual == "bravo") {
    tela.fillTriangle(
      85, 95,
      130, 110,
      85, 125,
      COR_OLHOS
    );

    tela.fillTriangle(
      235, 95,
      190, 110,
      235, 125,
      COR_OLHOS
    );
  }

  else if (expressaoAtual == "esquerda") {
    desenharOlho(65, 85, 45, 70);
    desenharOlho(170, 85, 45, 70);
  }

  else if (expressaoAtual == "direita") {
    desenharOlho(105, 85, 45, 70);
    desenharOlho(210, 85, 45, 70);
  }
}

// ===================================
// INICIAR ROSTINHO
// ===================================

void iniciarRostinho() {

#if defined(BIBOU_TELA_PARALELA_LENTA)
  if (!telaAtiva) {
    telaAtiva = tela.begin();
    if (!telaAtiva) {
      Serial.println("[TFT] FALHA ao iniciar o barramento paralelo lento.");
      return;
    }
    tela.fillScreen(COR_FUNDO);
    Serial.println("[TFT] Rostinho no barramento paralelo lento.");
  }
  ultimaPiscada = millis();
#elif defined(BIBOU_DIAGNOSTICO_USB)
  telaAtiva = telaAtiva || tela.begin();
  Serial.println(telaAtiva
    ? "[TFT] Desenho enviado. Confira os olhos e a piscada na tela."
    : "[TFT] FALHA ao iniciar o barramento.");
  if (!telaAtiva) return;
  ultimaPiscada = millis();
#else
  if (telaAtiva) {
    SPI.begin(
      TFT_SCK,
      -1,
      TFT_MOSI,
      TFT_CS
    );

    tela.begin();
    tela.setRotation(1);
  }
#endif

  desenharExpressao();
}

// ===================================
// DEFINIR EXPRESSAO
// ===================================

void definirExpressao(String novaExpressao) {

  novaExpressao.trim();
  novaExpressao.toLowerCase();

  if (
    novaExpressao == "normal" ||
    novaExpressao == "feliz" ||
    novaExpressao == "triste" ||
    novaExpressao == "surpreso" ||
    novaExpressao == "sono" ||
    novaExpressao == "bravo" ||
    novaExpressao == "esquerda" ||
    novaExpressao == "direita"
  ) {

    expressaoAtual = novaExpressao;
    piscando = false;

    desenharExpressao();
  }
}

// ===================================
// CONSULTAR EXPRESSAO
// ===================================

String obterExpressao() {
  return expressaoAtual;
}

// ===================================
// ATUALIZAR ANIMACOES
// ===================================

void atualizarRostinho() {
#if defined(BIBOU_DIAGNOSTICO_USB) || defined(BIBOU_TELA_PARALELA_LENTA)
  if (!telaAtiva) return;
#endif

  unsigned long agora = millis();

  if (piscando && agora - inicioPiscada >= DURACAO_PISCADA) {
    piscando = false;
    desenharExpressao();
  }

  if (
    expressaoAtual == "normal" &&
    !piscando &&
    agora - ultimaPiscada >= INTERVALO_PISCADA
  ) {

    piscando = true;


    ultimaPiscada = agora;

    if (!telaAtiva) {
      Serial.println("BIBOU piscou!");
    }

    else {
#ifdef BIBOU_TELA_PARALELA_LENTA
      tela.fillRect(85, 85, 45, 70, COR_FUNDO);
      tela.fillRect(190, 85, 45, 70, COR_FUNDO);
#else
      tela.fillScreen(COR_FUNDO);
#endif

      desenharOlho(85, 120, 45, 6);
      desenharOlho(190, 120, 45, 6);
    }
    inicioPiscada = millis();
  }
}
