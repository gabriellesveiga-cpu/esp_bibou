#include <Arduino.h>
#include <math.h>
#include <string.h>

#include "config.h"
#include "rostinho.h"
#include "expressoes.h"

#if defined(BIBOU_TELA_PARALELA_LENTA)
#include "tela_paralela.h"

static TelaParalela::BarramentoParaleloLento barramento;
static TelaParalela::PainelILI9341 tela(barramento);
static bool telaAtiva = false;

namespace {
// A geometria replica o painel CSS 480x360 em coordenadas TFT 320x240.
// Este recorte cobre a posicao original e os deslocamentos de olhar do rosto web.
constexpr int16_t FACE_X = 46;
constexpr int16_t FACE_Y = 37;
constexpr uint16_t FACE_W = 228;
constexpr uint16_t FACE_H = 166;
constexpr uint16_t DURACAO_TRANSICAO_EXPRESSAO = 350;
constexpr uint16_t DURACAO_TRANSICAO_OLHAR = 450;
constexpr uint16_t INTERVALO_FRAME = 55;
constexpr uint16_t TEMPO_PISCADA = 170;
constexpr unsigned long INTERVALO_PISCADA_LOCAL = 4000;
constexpr unsigned long PRAZO_PISCADA_LOCAL = 12000;
constexpr float OLHOS_CENTRO_X_ESQ = 121.0f;
constexpr float OLHOS_CENTRO_X_DIR = 199.0f;
constexpr float OLHOS_CENTRO_Y = 120.0f;

constexpr uint16_t ROXO_NEON = 0xB35F;  // #b66aff, design original do rosto web
constexpr uint16_t ROXO_GLOW_1 = 0xAABE; // #a855f7
constexpr uint16_t ROXO_GLOW_2 = 0x919D; // #9333ea
constexpr uint16_t ROXO_GLOW_3 = 0x7919; // #7e22ce
constexpr uint16_t BRILHO = 0xEEBF;      // #ead7ff

struct PoseRosto {
  float x;
  float y;
  float larguraEsq;
  float alturaEsq;
  float larguraDir;
  float alturaDir;
  float yEsq;
  float yDir;
  float anguloEsq;
  float anguloDir;
  float sorriso;
};

static uint16_t pixels[FACE_W * FACE_H];
static String expressaoAtual = "normal";
static String olharAtual = "centro";
static PoseRosto poseAtual = {0, 0, 50, 77, 50, 77, 0, 0, 0, 0, 0};
static PoseRosto poseOrigem = poseAtual;
static PoseRosto poseAlvo = poseAtual;
static bool transicaoAtiva = false;
static bool piscando = false;
static bool piscadaExibida = false;
static bool quadroPendente = false;
static unsigned long inicioTransicao = 0;
static unsigned long inicioPiscada = 0;
static unsigned long ultimaPiscada = 0;
static unsigned long ultimoQuadro = 0;
static unsigned long ultimaInteracaoRosto = 0;
static unsigned long proximaPiscadaLocal = 0;
static uint16_t duracaoTransicaoAtual = DURACAO_TRANSICAO_EXPRESSAO;

float interpolar(float a, float b, float t) {
  return a + (b - a) * t;
}

uint16_t atenuar(uint16_t cor, float intensidade) {
  intensidade = constrain(intensidade, 0.0f, 1.0f);
  const uint16_t r = (cor >> 11) & 0x1F;
  const uint16_t g = (cor >> 5) & 0x3F;
  const uint16_t b = cor & 0x1F;
  return (static_cast<uint16_t>(r * intensidade) << 11) |
         (static_cast<uint16_t>(g * intensidade) << 5) |
         static_cast<uint16_t>(b * intensidade);
}

void pixel(int16_t x, int16_t y, uint16_t cor) {
  x -= FACE_X;
  y -= FACE_Y;
  if (x >= 0 && y >= 0 && x < FACE_W && y < FACE_H) {
    pixels[static_cast<uint32_t>(y) * FACE_W + x] = cor;
  }
}

void capsula(float cx, float cy, float largura, float altura, float angulo, uint16_t cor) {
  if (!cor || largura <= 0 || altura <= 0) return;
  const float rad = angulo * 0.01745329252f;
  const float co = cosf(rad);
  const float si = sinf(rad);
  const float alcanceX = fabsf(co) * largura * 0.5f + fabsf(si) * altura * 0.5f + 1;
  const float alcanceY = fabsf(si) * largura * 0.5f + fabsf(co) * altura * 0.5f + 1;
  const float raio = min(largura, altura) * 0.5f;
  const float meiaX = largura * 0.5f - raio;
  const float meiaY = altura * 0.5f - raio;
  for (int16_t y = static_cast<int16_t>(floorf(cy - alcanceY)); y <= static_cast<int16_t>(ceilf(cy + alcanceY)); ++y) {
    for (int16_t x = static_cast<int16_t>(floorf(cx - alcanceX)); x <= static_cast<int16_t>(ceilf(cx + alcanceX)); ++x) {
      const float dx = x - cx;
      const float dy = y - cy;
      const float rx = dx * co + dy * si;
      const float ry = -dx * si + dy * co;
      const float qx = max(fabsf(rx) - meiaX, 0.0f);
      const float qy = max(fabsf(ry) - meiaY, 0.0f);
      if (qx * qx + qy * qy <= raio * raio) pixel(x, y, cor);
    }
  }
}

void elipse(float cx, float cy, float rx, float ry, uint16_t cor) {
  if (!cor || rx <= 0 || ry <= 0) return;
  const float rx2 = rx * rx;
  const float ry2 = ry * ry;
  for (int16_t y = static_cast<int16_t>(floorf(cy - ry)); y <= static_cast<int16_t>(ceilf(cy + ry)); ++y) {
    for (int16_t x = static_cast<int16_t>(floorf(cx - rx)); x <= static_cast<int16_t>(ceilf(cx + rx)); ++x) {
      const float dx = x - cx;
      const float dy = y - cy;
      if ((dx * dx) / rx2 + (dy * dy) / ry2 <= 1.0f) pixel(x, y, cor);
    }
  }
}

void desenharArcoFeliz(float cx, float cy, float largura, float peso) {
  if (peso <= 0) return;
  const float espessura = 2.5f;
  const float meio = largura * 0.5f;
  const float yCentro = cy + 3.5f;
  for (int16_t i = 0; i <= static_cast<int16_t>(largura); ++i) {
    const float t = (i - meio) / meio;
    const float y = yCentro - 7.0f * t * t;
    elipse(cx - meio + i, y, 4.0f, 4.0f, atenuar(ROXO_GLOW_2, peso));
    elipse(cx - meio + i, y, espessura, espessura, atenuar(ROXO_NEON, peso));
  }
}

void desenharOlho(float cx, float cy, float largura, float altura, float angulo, float pesoCapsula, float pesoSorriso) {
  if (pesoCapsula > 0.01f) {
    capsula(cx, cy, largura + 8, altura + 8, angulo, atenuar(ROXO_GLOW_3, pesoCapsula * 0.50f));
    capsula(cx, cy, largura + 5, altura + 5, angulo, atenuar(ROXO_GLOW_2, pesoCapsula * 0.65f));
    capsula(cx, cy, largura + 2, altura + 2, angulo, atenuar(ROXO_GLOW_1, pesoCapsula * 0.82f));
    capsula(cx, cy, largura, altura, angulo, atenuar(ROXO_NEON, pesoCapsula));
    if (pesoCapsula > 0.30f) {
      const float rad = angulo * 0.01745329252f;
      const float hx = cx - largura * 0.20f * cosf(rad) + altura * 0.15f * sinf(rad);
      const float hy = cy - altura * 0.28f * cosf(rad) - largura * 0.15f * sinf(rad);
      elipse(hx, hy, 6.5f, 10.0f, atenuar(BRILHO, pesoCapsula));
    }
  }
  desenharArcoFeliz(cx, cy, largura, pesoSorriso);
}

PoseRosto posePara(const String& expressao, const String& olhar) {
  PoseRosto p = {0, 0, 50, 77, 50, 77, 0, 0, 0, 0, 0};
  if (expressao == "feliz") {
    p.alturaEsq = p.alturaDir = 30;
    p.yEsq = p.yDir = 5;
    p.sorriso = 1;
  } else if (expressao == "triste") {
    p.alturaEsq = p.alturaDir = 52;
    p.yEsq = p.yDir = 8;
    p.anguloEsq = 10;
    p.anguloDir = -10;
  } else if (expressao == "surpreso" || expressao == "assustado" || expressao == "animado") {
    p.larguraEsq = p.larguraDir = 60;
    p.alturaEsq = p.alturaDir = 84;
  } else if (expressao == "sono" || expressao == "sonolento" || expressao == "calmo") {
    p.alturaEsq = p.alturaDir = 26;
    p.yEsq = p.yDir = 3;
  } else if (expressao == "bravo") {
    p.anguloEsq = 18;
    p.anguloDir = -18;
  } else if (expressao == "curioso") {
    p.alturaEsq = 78;
    p.alturaDir = 53;
  }

  if (olhar == "esquerda") p.x = -43;
  else if (olhar == "direita") p.x = 43;
  else if (olhar == "cima") p.y = -37;
  else if (olhar == "baixo") p.y = 37;
  return p;
}

PoseRosto misturar(const PoseRosto& a, const PoseRosto& b, float t) {
  return {
    interpolar(a.x, b.x, t), interpolar(a.y, b.y, t),
    interpolar(a.larguraEsq, b.larguraEsq, t), interpolar(a.alturaEsq, b.alturaEsq, t),
    interpolar(a.larguraDir, b.larguraDir, t), interpolar(a.alturaDir, b.alturaDir, t),
    interpolar(a.yEsq, b.yEsq, t), interpolar(a.yDir, b.yDir, t),
    interpolar(a.anguloEsq, b.anguloEsq, t), interpolar(a.anguloDir, b.anguloDir, t),
    interpolar(a.sorriso, b.sorriso, t)
  };
}

void solicitarPose(const PoseRosto& alvo, uint16_t duracao) {
  poseOrigem = poseAtual;
  poseAlvo = alvo;
  inicioTransicao = millis();
  duracaoTransicaoAtual = duracao;
  transicaoAtiva = true;
  quadroPendente = true;
}

void comporQuadro() {
  memset(pixels, 0, sizeof(pixels));
  const float cxEsq = OLHOS_CENTRO_X_ESQ + poseAtual.x;
  const float cxDir = OLHOS_CENTRO_X_DIR + poseAtual.x;
  const float cy = OLHOS_CENTRO_Y + poseAtual.y;
  if (piscando) {
    desenharOlho(cxEsq, cy, poseAtual.larguraEsq, 5, 0, 1, 0);
    desenharOlho(cxDir, cy, poseAtual.larguraDir, 5, 0, 1, 0);
    return;
  }
  desenharOlho(cxEsq, cy + poseAtual.yEsq, poseAtual.larguraEsq, poseAtual.alturaEsq,
               poseAtual.anguloEsq, 1.0f - poseAtual.sorriso, poseAtual.sorriso);
  desenharOlho(cxDir, cy + poseAtual.yDir, poseAtual.larguraDir, poseAtual.alturaDir,
               poseAtual.anguloDir, 1.0f - poseAtual.sorriso, poseAtual.sorriso);
}

void enviarQuadro() {
  comporQuadro();
  // O rosto completo vai em um único envio. Não há quadro de limpeza visível.
  tela.draw16bitRGBBitmap(FACE_X, FACE_Y, pixels, FACE_W, FACE_H);
  if (piscando) piscadaExibida = true;
  quadroPendente = false;
  ultimoQuadro = millis();
}

void iniciarTransicaoParaEstadoAtual(uint16_t duracao = DURACAO_TRANSICAO_EXPRESSAO) {
  if (!telaAtiva) return;
  ultimaInteracaoRosto = millis();
  solicitarPose(posePara(expressaoAtual, olharAtual), duracao);
}
}
#else
#ifdef BIBOU_DIAGNOSTICO_USB
#include <Arduino_GFX_Library.h>
#endif
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include "pinagem_tft_paralela.h"

#ifdef BIBOU_DIAGNOSTICO_USB
static Arduino_ESP32PAR8 barramento(
  LCD_DC, LCD_CS, LCD_WR, GFX_NOT_DEFINED,
  LCD_D0, LCD_D1, LCD_D2, LCD_D3, LCD_D4, LCD_D5, LCD_D6, LCD_D7
);
static Arduino_ILI9341 tela(&barramento, LCD_RST, 1);
static bool telaAtiva = false;
#else
Adafruit_ILI9341 tela(TFT_CS, TFT_DC, TFT_RST);
static_assert(MODO_SIMULACAO || TFT_MOSI != 23,
              "O mapa SPI legado usa GPIO23, indisponivel no ESP32-S3.");
static const bool telaAtiva = !MODO_SIMULACAO;
#endif
static bool piscando = false;
static unsigned long inicioPiscada = 0;
static unsigned long ultimaPiscada = 0;
static String expressaoAtual = "normal";
static String olharAtual = "centro";
#endif

#if !defined(BIBOU_TELA_PARALELA_LENTA)
static void desenharOlho(int x, int y, int largura, int altura) {
  tela.fillRoundRect(x, y, largura, altura, min(largura, altura) / 2, COR_OLHOS);
}
#endif

static void desenharExpressao() {
#if defined(BIBOU_TELA_PARALELA_LENTA)
  if (telaAtiva) iniciarTransicaoParaEstadoAtual();
#else
  if (!telaAtiva) return;
  tela.fillScreen(COR_FUNDO);
  if (expressaoAtual == "feliz") {
    tela.drawRoundRect(85, 105, 45, 35, 15, COR_OLHOS);
    tela.drawRoundRect(190, 105, 45, 35, 15, COR_OLHOS);
  } else {
    desenharOlho(85, 85, 45, 70);
    desenharOlho(190, 85, 45, 70);
  }
#endif
}

void iniciarRostinho() {
#if defined(BIBOU_TELA_PARALELA_LENTA)
  if (!telaAtiva) {
    TelaParalela::manterResetBaixo();
    telaAtiva = tela.begin();
    if (!telaAtiva) {
      Serial.println("[TFT] FALHA ao iniciar o barramento paralelo lento.");
      return;
    }
    tela.fillScreen(COR_FUNDO);
    poseAtual = poseAlvo = posePara(expressaoAtual, olharAtual);
    ultimaInteracaoRosto = millis();
    proximaPiscadaLocal = millis() + INTERVALO_PISCADA_LOCAL;
    enviarQuadro();
    Serial.println("[TFT] Rostinho original lilas iniciado no ILI9341 paralelo.");
  }
#else
  #ifdef BIBOU_DIAGNOSTICO_USB
  telaAtiva = telaAtiva || tela.begin();
  #else
  if (telaAtiva) {
    SPI.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);
    tela.begin();
    tela.setRotation(1);
    tela.fillScreen(COR_FUNDO);
  }
  #endif
#endif
  ultimaPiscada = millis();
}

void definirExpressao(String novaExpressao) {
  novaExpressao.trim();
  novaExpressao.toLowerCase();
  if (!expressaoValida(novaExpressao)) return;
  expressaoAtual = novaExpressao;
  piscando = false;
  if (novaExpressao == "esquerda" || novaExpressao == "direita") {
    olharAtual = novaExpressao;
  }
#if defined(BIBOU_TELA_PARALELA_LENTA)
  iniciarTransicaoParaEstadoAtual(DURACAO_TRANSICAO_EXPRESSAO);
#else
  desenharExpressao();
#endif
}

void definirOlhar(String direcao) {
  direcao.trim();
  direcao.toLowerCase();
  if (direcao != "centro" && direcao != "esquerda" && direcao != "direita" &&
      direcao != "cima" && direcao != "baixo") return;
  olharAtual = direcao;
#if defined(BIBOU_TELA_PARALELA_LENTA)
  iniciarTransicaoParaEstadoAtual(DURACAO_TRANSICAO_OLHAR);
#else
  desenharExpressao();
#endif
}

void piscarRostinho() {
  piscando = true;
  piscadaExibida = false;
  inicioPiscada = millis();
#if defined(BIBOU_TELA_PARALELA_LENTA)
  ultimaInteracaoRosto = inicioPiscada;
  quadroPendente = true;
#else
  desenharExpressao();
#endif
}

String obterExpressao() { return expressaoAtual; }
String obterOlhar() { return olharAtual; }
bool rostoInicializado() { return telaAtiva; }

void atualizarRostinho() {
  if (!telaAtiva) return;
  const unsigned long agora = millis();

  if (piscando && piscadaExibida && agora - inicioPiscada >= TEMPO_PISCADA) {
    piscando = false;
    quadroPendente = true;
  }

#if defined(BIBOU_TELA_PARALELA_LENTA)
  if (!piscando && agora - ultimaInteracaoRosto >= PRAZO_PISCADA_LOCAL &&
      static_cast<int32_t>(agora - proximaPiscadaLocal) >= 0) {
    piscando = true;
    piscadaExibida = false;
    inicioPiscada = agora;
    proximaPiscadaLocal = agora + INTERVALO_PISCADA_LOCAL;
    quadroPendente = true;
  }

  if (transicaoAtiva) {
    const float t = min(1.0f, static_cast<float>(agora - inicioTransicao) / duracaoTransicaoAtual);
    const float suave = t * t * (3.0f - 2.0f * t);
    poseAtual = misturar(poseOrigem, poseAlvo, suave);
    quadroPendente = true;
    if (t >= 1.0f) {
      transicaoAtiva = false;
      poseAtual = poseAlvo;
    }
  }

  if (quadroPendente && (agora - ultimoQuadro >= INTERVALO_FRAME || piscando)) {
    enviarQuadro();
  }
#else
  if (piscando && agora - inicioPiscada >= DURACAO_PISCADA) {
    piscando = false;
    desenharExpressao();
  }
  if (!piscando && agora - ultimaPiscada >= INTERVALO_PISCADA) {
    ultimaPiscada = agora;
    piscarRostinho();
  }
#endif
}
