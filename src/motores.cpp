
#include <Arduino.h>
#include "motores.h"

#ifdef BIBOU_BANCADA_TB6612
#if __has_include("tb6612.local.h")
#include "tb6612.local.h"
#else
static constexpr int BIBOU_TB_STBY = -1;
static constexpr int BIBOU_TB_AIN1 = -1;
static constexpr int BIBOU_TB_AIN2 = -1;
static constexpr int BIBOU_TB_PWMA = -1;
static constexpr int BIBOU_TB_BIN1 = -1;
static constexpr int BIBOU_TB_BIN2 = -1;
static constexpr int BIBOU_TB_PWMB = -1;
#endif

static bool driverArmado = false;

static bool pinoJaUsadoNaMontagem(int pino) {
  // Sinais efetivamente ligados ao TFT paralelo, MPU, áudio, RGB e PCA9685.
  // GPIO2 do mapa SPI legado só pode ser candidato no perfil paralelo atual.
  return (pino >= 4 && pino <= 18) || pino == 21 || pino == 38 ||
         pino == 39 || pino == 40 || pino == 47 || pino == 48;
}

static void escreverCanal(int in1, int in2, int canal, int valor) {
  ledcWrite(canal, 0);
  digitalWrite(in1, valor > 0);
  digitalWrite(in2, valor < 0);
  ledcWrite(canal, abs(valor) * 255 / 100);
}

static void aplicarDriver(int esquerdo, int direito) {
  if (!driverArmado) return;
  digitalWrite(BIBOU_TB_STBY, LOW);
  escreverCanal(BIBOU_TB_AIN1, BIBOU_TB_AIN2, 0, esquerdo);
  escreverCanal(BIBOU_TB_BIN1, BIBOU_TB_BIN2, 1, direito);
  digitalWrite(BIBOU_TB_STBY, esquerdo != 0 || direito != 0);
}
#endif

bool armarTesteTB6612() {
#ifdef BIBOU_BANCADA_TB6612
  if (driverArmado) {
    pararMotores();
    return true;
  }
  const int pinos[] = {BIBOU_TB_STBY, BIBOU_TB_AIN1, BIBOU_TB_AIN2, BIBOU_TB_PWMA,
                       BIBOU_TB_BIN1, BIBOU_TB_BIN2, BIBOU_TB_PWMB};
  for (size_t i = 0; i < sizeof(pinos) / sizeof(pinos[0]); ++i) {
    const int pino = pinos[i];
    if (pino < 0 || pino > 48 || pino == 0 || pino == 3 ||
        (pino >= 19 && pino <= 20) || (pino >= 22 && pino <= 37) ||
        (pino >= 43 && pino <= 46) || pinoJaUsadoNaMontagem(pino)) return false;
    for (size_t j = 0; j < i; ++j) {
      if (pino == pinos[j]) return false;
    }
  }
  digitalWrite(BIBOU_TB_STBY, LOW);
  pinMode(BIBOU_TB_STBY, OUTPUT);
  for (int pino : {BIBOU_TB_AIN1, BIBOU_TB_AIN2, BIBOU_TB_BIN1, BIBOU_TB_BIN2}) {
    digitalWrite(pino, LOW);
    pinMode(pino, OUTPUT);
  }
  if (!ledcSetup(0, 1000, 8) || !ledcSetup(1, 1000, 8)) return false;
  ledcWrite(0, 0);
  ledcWrite(1, 0);
  ledcAttachPin(BIBOU_TB_PWMA, 0);
  ledcAttachPin(BIBOU_TB_PWMB, 1);
  driverArmado = true;
  pararMotores();
  definirVelocidade(20);
  return true;
#else
  return false;
#endif
}

// ====================================
// BIBOU - CONTROLE DE MOTORES
// Versao logica / simulada
// ====================================

static String movimentoAtual = "parado";
static int velocidadeAtual = 50;
static int motorEsquerdo = 0;
static int motorDireito = 0;

static void atualizarSaidas() {
  motorEsquerdo = 0;
  motorDireito = 0;
  if (movimentoAtual == "frente" || movimentoAtual == "direita") motorEsquerdo = velocidadeAtual;
  if (movimentoAtual == "tras" || movimentoAtual == "esquerda") motorEsquerdo = -velocidadeAtual;
  if (movimentoAtual == "frente" || movimentoAtual == "esquerda") motorDireito = velocidadeAtual;
  if (movimentoAtual == "tras" || movimentoAtual == "direita") motorDireito = -velocidadeAtual;
#ifdef BIBOU_BANCADA_TB6612
  if (movimentoAtual == "esquerdo" || movimentoAtual == "esquerdo:frente") motorEsquerdo = velocidadeAtual;
  if (movimentoAtual == "esquerdo:tras") motorEsquerdo = -velocidadeAtual;
  if (movimentoAtual == "direito" || movimentoAtual == "direito:frente") motorDireito = velocidadeAtual;
  if (movimentoAtual == "direito:tras") motorDireito = -velocidadeAtual;
  if (movimentoAtual == "frente_esquerda") {
    motorEsquerdo = velocidadeAtual / 2; motorDireito = velocidadeAtual;
  }
  if (movimentoAtual == "frente_direita") {
    motorEsquerdo = velocidadeAtual; motorDireito = velocidadeAtual / 2;
  }
  if (movimentoAtual == "tras_esquerda") {
    motorEsquerdo = -velocidadeAtual / 2; motorDireito = -velocidadeAtual;
  }
  if (movimentoAtual == "tras_direita") {
    motorEsquerdo = -velocidadeAtual; motorDireito = -velocidadeAtual / 2;
  }
#endif
#ifdef BIBOU_BANCADA_TB6612
  aplicarDriver(motorEsquerdo, motorDireito);
#endif
}

// Tempo maximo sem novo comando
static const unsigned long TEMPO_SEGURANCA = 1000;

static unsigned long ultimoComando = 0;

// ====================================
// INICIALIZACAO
// ====================================

void iniciarMotores() {
  movimentoAtual = "parado";
  velocidadeAtual = 50;
  ultimoComando = millis();
  atualizarSaidas();

  Serial.println("Motores inicializados (simulacao)");
}

// ====================================
// PARADA
// ====================================

void pararMotores() {
  movimentoAtual = "parado";

  atualizarSaidas();

  Serial.println("BIBOU: motores parados");
}

// ====================================
// VELOCIDADE
// ====================================

void definirVelocidade(int velocidade) {
  velocidadeAtual = constrain(velocidade, 0, 100);
  atualizarSaidas();

  Serial.print("Velocidade configurada: ");
  Serial.print(velocidadeAtual);
  Serial.println("%");
}

// ====================================
// COMANDOS DE MOVIMENTO
// ====================================

bool executarMovimento(String comando) {
  comando.trim();
  comando.toLowerCase();

  if (comando == "parar") {
    pararMotores();
    return true;
  }

  if (
    comando == "frente" ||
    comando == "tras" ||
    comando == "esquerda" ||
    comando == "direita"
#ifdef BIBOU_BANCADA_TB6612
    || comando == "esquerdo" || comando == "direito"
    || comando == "esquerdo:frente" || comando == "esquerdo:tras"
    || comando == "direito:frente" || comando == "direito:tras"
    || comando == "frente_esquerda" || comando == "frente_direita"
    || comando == "tras_esquerda" || comando == "tras_direita"
#endif
  ) {
    movimentoAtual = comando;
    ultimoComando = millis();
    atualizarSaidas();

    Serial.println("Movimento: " + movimentoAtual);
    return true;
  }

  Serial.println("Movimento desconhecido");
  return false;
}

// ====================================
// ATUALIZACAO DE SEGURANCA
// ====================================

void atualizarMotores() {
  if (
    movimentoAtual != "parado" &&
    millis() - ultimoComando >= TEMPO_SEGURANCA
  ) {
    Serial.println("Seguranca: comando expirou");
    pararMotores();
  }
}

// ====================================
// CONSULTAS
// ====================================

String obterMovimento() {
  return movimentoAtual;
}

int obterVelocidade() {
  return velocidadeAtual;
}


int obterMotorEsquerdo() {
  return motorEsquerdo;
}

int obterMotorDireito() {
  return motorDireito;
}

String obterStatusMotores() {
  String modo = "simulacao";
#ifdef BIBOU_BANCADA_TB6612
  if (driverArmado) modo = "driver armado";
#endif
  return "Modo: " + modo + " | Movimento: " + movimentoAtual
    + " | Esquerdo: " + String(motorEsquerdo) + "% | Direito: " + String(motorDireito) + "%";
}
