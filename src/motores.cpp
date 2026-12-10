
#include <Arduino.h>
#include "motores.h"

static bool driverArmado = false;
static constexpr unsigned long TEMPO_SEGURANCA = 1000;

#ifdef BIBOU_TB6612_INTEGRADO
#include "barramento_pca.h"
#include <esp_timer.h>
#if __has_include("tb6612-integrado.local.h")
#include "tb6612-integrado.local.h"
#endif
#ifndef BIBOU_TB6612_PINAGEM_APROVADA
#define BIBOU_TB6612_PINAGEM_APROVADA 0
#endif

namespace {
constexpr int AIN1 = 1;
constexpr int PWMA = 2;
constexpr int PWMB = 41;
constexpr int STBY = 42;
constexpr uint8_t AIN2 = 3;
constexpr uint8_t BIN1 = 4;
constexpr uint8_t BIN2 = 5;
constexpr unsigned long INTERVALO_VERIFICACAO_PCA = 100;
unsigned long ultimaVerificacaoPca = 0;
esp_timer_handle_t temporizadorStby = nullptr;
portMUX_TYPE travaStby = portMUX_INITIALIZER_UNLOCKED;
int64_t prazoStby = 0;
bool prazoStbyExpirou = false;

// A leitura de um corpo HTTP pode bloquear o loop. Este callback só controla
// STBY e o estado do prazo, sem acessar I2C, Serial ou o servidor.
void vigiarStby(void*) {
  portENTER_CRITICAL(&travaStby);
  if (prazoStby && esp_timer_get_time() >= prazoStby) {
    digitalWrite(STBY, LOW);
    prazoStby = 0;
    prazoStbyExpirou = true;
  }
  portEXIT_CRITICAL(&travaStby);
}

bool prepararVigiaStby() {
  if (temporizadorStby) return true;
  esp_timer_create_args_t args = {};
  args.callback = vigiarStby;
  args.name = "tb6612_stby";
  if (esp_timer_create(&args, &temporizadorStby) != ESP_OK) return false;
  if (esp_timer_start_periodic(temporizadorStby, 10000) == ESP_OK) return true;
  esp_timer_delete(temporizadorStby);
  temporizadorStby = nullptr;
  return false;
}

void baixarStby() {
  portENTER_CRITICAL(&travaStby);
  digitalWrite(STBY, LOW);
  portEXIT_CRITICAL(&travaStby);
}

bool expirouStby() {
  vigiarStby(nullptr);
  portENTER_CRITICAL(&travaStby);
  const bool expirou = prazoStbyExpirou;
  portEXIT_CRITICAL(&travaStby);
  return expirou;
}

bool registroPcaIgual(uint8_t registro, uint8_t mascara, uint8_t esperado) {
  Wire1.beginTransmission(BarramentoPca::ENDERECO);
  Wire1.write(registro);
  if (Wire1.endTransmission(false) != 0 ||
      Wire1.requestFrom(BarramentoPca::ENDERECO, uint8_t(1)) != 1) return false;
  return (Wire1.read() & mascara) == esperado;
}

bool escreverRegistroPca(uint8_t registro, uint8_t valor) {
  Wire1.beginTransmission(BarramentoPca::ENDERECO);
  Wire1.write(registro);
  Wire1.write(valor);
  return Wire1.endTransmission() == 0;
}

bool conferirDirecaoPca(uint8_t canal, bool alto) {
  const uint8_t off = 0x09 + canal * 4;
  return registroPcaIgual(off, 0x10, alto ? 0 : 0x10) &&
         (!alto || (registroPcaIgual(off - 3, 0xff, 0) &&
                    registroPcaIgual(off - 2, 0x1f, 0x10)));
}

bool escreverDirecaoPca(uint8_t canal, bool alto) {
  const uint8_t off = 0x09 + canal * 4;
  // FULL_OFF tem prioridade e permite preparar FULL_ON antes de liberar a saida.
  return escreverRegistroPca(off, 0x10) &&
         (!alto || (escreverRegistroPca(off - 3, 0) && escreverRegistroPca(off - 2, 0x10) &&
                    escreverRegistroPca(off, 0))) &&
         conferirDirecaoPca(canal, alto);
}

bool modoPcaDirecaoValido() {
  // MODE1 acordado. MODE2: push-pull, sem inversao e atualizacao no STOP.
  // O modo ACK exigiria escrever os quatro registradores de cada canal.
  return registroPcaIgual(0x00, 0x10, 0) && registroPcaIgual(0x01, 0x1c, 0x04);
}

bool aplicarDirecaoPca(int esquerdo, int direito) {
  return escreverDirecaoPca(AIN2, esquerdo < 0) &&
         escreverDirecaoPca(BIN1, direito > 0) &&
         escreverDirecaoPca(BIN2, direito < 0);
}

void aplicarDriver(int esquerdo, int direito) {
  if (!driverArmado) return;
  baixarStby();
  ledcWrite(0, 0);
  ledcWrite(1, 0);
  digitalWrite(AIN1, LOW);
  if (esquerdo == 0 && direito == 0) {
    portENTER_CRITICAL(&travaStby);
    prazoStby = 0;
    portEXIT_CRITICAL(&travaStby);
    return;
  }

  if (!modoPcaDirecaoValido() || !aplicarDirecaoPca(esquerdo, direito)) {
    desarmarTB6612();
    Serial.println("[TB6612] Falha na direcao PCA. STBY baixo.");
    return;
  }
  digitalWrite(AIN1, esquerdo > 0);
  ledcWrite(0, abs(esquerdo) * 255 / 100);
  ledcWrite(1, abs(direito) * 255 / 100);
  ultimaVerificacaoPca = millis();
  portENTER_CRITICAL(&travaStby);
  const int64_t agora = esp_timer_get_time();
  const bool liberar = !prazoStbyExpirou && (!prazoStby || agora < prazoStby);
  if (liberar) {
    prazoStby = agora + TEMPO_SEGURANCA * 1000;
    digitalWrite(STBY, HIGH);
  }
  portEXIT_CRITICAL(&travaStby);
  if (!liberar) desarmarTB6612();
}
}
#endif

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
#if defined(BIBOU_BANCADA_TB6612) || defined(BIBOU_TB6612_INTEGRADO)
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
#if defined(BIBOU_BANCADA_TB6612) || defined(BIBOU_TB6612_INTEGRADO)
  aplicarDriver(motorEsquerdo, motorDireito);
#endif
}

static unsigned long ultimoComando = 0;

bool tb6612Armado() {
  return driverArmado;
}

bool armarTB6612Integrado() {
#ifdef BIBOU_TB6612_INTEGRADO
  if (BIBOU_TB6612_PINAGEM_APROVADA != 1) return false;
  if (driverArmado) {
    pararMotores();
    return true;
  }

  digitalWrite(STBY, LOW);
  pinMode(STBY, OUTPUT);
  digitalWrite(AIN1, LOW);
  pinMode(AIN1, OUTPUT);
  if (!BarramentoPca::abrir(BarramentoPca::Motores)) return false;
  if (!modoPcaDirecaoValido() || !aplicarDirecaoPca(0, 0) ||
      !ledcSetup(0, 1000, 8) || !ledcSetup(1, 1000, 8) || !prepararVigiaStby()) {
    BarramentoPca::fechar(BarramentoPca::Motores);
    return false;
  }
  ledcWrite(0, 0);
  ledcWrite(1, 0);
  ledcAttachPin(PWMA, 0);
  ledcAttachPin(PWMB, 1);
  movimentoAtual = "parado";
  velocidadeAtual = 0;
  motorEsquerdo = 0;
  motorDireito = 0;
  portENTER_CRITICAL(&travaStby);
  prazoStby = 0;
  prazoStbyExpirou = false;
  portEXIT_CRITICAL(&travaStby);
  driverArmado = true;
  return true;
#else
  return false;
#endif
}

void desarmarTB6612() {
#ifdef BIBOU_TB6612_INTEGRADO
  if (!driverArmado) return;
  baixarStby();
  portENTER_CRITICAL(&travaStby);
  prazoStby = 0;
  portEXIT_CRITICAL(&travaStby);
  ledcWrite(0, 0);
  ledcWrite(1, 0);
  digitalWrite(AIN1, LOW);
  driverArmado = false;
  BarramentoPca::fechar(BarramentoPca::Motores);
  movimentoAtual = "parado";
  motorEsquerdo = 0;
  motorDireito = 0;
#endif
}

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
#ifdef BIBOU_TB6612_INTEGRADO
  // Um ajuste de velocidade nunca reativa a saida fisica.
  if (driverArmado && velocidadeAtual == 0) {
    pararMotores();
  } else if (!driverArmado) {
    atualizarSaidas();
  }
#else
  atualizarSaidas();
#endif

  Serial.print("Velocidade configurada: ");
  Serial.print(velocidadeAtual);
  Serial.println("%");
}

// ====================================
// COMANDOS DE MOVIMENTO
// ====================================

static bool executarMovimentoInterno(String comando, bool fisico) {
  comando.trim();
  comando.toLowerCase();

  if (comando == "parar") {
    pararMotores();
    return true;
  }

#ifdef BIBOU_TB6612_INTEGRADO
  if (fisico != driverArmado) return false;
#endif

  if (
    comando == "frente" ||
    comando == "tras" ||
    comando == "esquerda" ||
    comando == "direita"
#if defined(BIBOU_BANCADA_TB6612) || defined(BIBOU_TB6612_INTEGRADO)
    || (
#ifdef BIBOU_TB6612_INTEGRADO
        fisico &&
#endif
        (comando == "esquerdo" || comando == "direito"
    || comando == "esquerdo:frente" || comando == "esquerdo:tras"
    || comando == "direito:frente" || comando == "direito:tras"
    || comando == "frente_esquerda" || comando == "frente_direita"
    || comando == "tras_esquerda" || comando == "tras_direita"))
#endif
  ) {
    movimentoAtual = comando;
    ultimoComando = millis();
    atualizarSaidas();

    if (fisico && !driverArmado) return false;
    Serial.println("Movimento: " + movimentoAtual);
    return true;
  }

  Serial.println("Movimento desconhecido");
  return false;
}

bool executarMovimento(String comando) {
  return executarMovimentoInterno(comando, false);
}

bool executarMovimentoFisicoTB6612(String comando) {
#ifdef BIBOU_TB6612_INTEGRADO
  return driverArmado && executarMovimentoInterno(comando, true);
#else
  return false;
#endif
}

// ====================================
// ATUALIZACAO DE SEGURANCA
// ====================================

void atualizarMotores() {
#ifdef BIBOU_TB6612_INTEGRADO
  if (driverArmado && expirouStby()) {
    desarmarTB6612();
    Serial.println("[TB6612] Vigia expirou. STBY baixo.");
    return;
  }
#endif
  if (
    movimentoAtual != "parado" &&
    millis() - ultimoComando >= TEMPO_SEGURANCA
  ) {
#ifdef BIBOU_TB6612_INTEGRADO
    if (driverArmado) {
      desarmarTB6612();
      Serial.println("[TB6612] Comando expirou. STBY baixo.");
      return;
    }
#endif
    Serial.println("Seguranca: comando expirou");
    pararMotores();
  }
#ifdef BIBOU_TB6612_INTEGRADO
  if (driverArmado && (motorEsquerdo != 0 || motorDireito != 0) &&
      millis() - ultimaVerificacaoPca >= INTERVALO_VERIFICACAO_PCA) {
    ultimaVerificacaoPca = millis();
    if (!modoPcaDirecaoValido() || !conferirDirecaoPca(AIN2, motorEsquerdo < 0) ||
        !conferirDirecaoPca(BIN1, motorDireito > 0) || !conferirDirecaoPca(BIN2, motorDireito < 0)) {
      desarmarTB6612();
      Serial.println("[TB6612] Direcao PCA indeterminada. STBY baixo.");
    }
  }
#endif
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
#if defined(BIBOU_BANCADA_TB6612) || defined(BIBOU_TB6612_INTEGRADO)
  if (driverArmado) modo = "driver armado";
#endif
  return "Modo: " + modo + " | Movimento: " + movimentoAtual
    + " | Esquerdo: " + String(motorEsquerdo) + "% | Direito: " + String(motorDireito) + "%";
}
