
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>

#include "config.h"
#include "bracos.h"
#include "servos_config.h"

// BIBOU - CONTROLE DOS SERVOS

static constexpr bool SIMULAR =
    !BIBOU_SERVOS_FISICOS;

static Adafruit_PWMServoDriver pca(0x40);
static TwoWire barramentoServos(1);

constexpr uint8_t SERVO_ESQUERDO = 0;
constexpr uint8_t SERVO_DIREITO = 1;
constexpr uint8_t SERVO_CABECA = 2;

constexpr unsigned long INTERVALO = 20;
constexpr int PASSO_GRAUS = 1;

struct ServoBibou {
    uint8_t canal;
    int atual;
    int destino;
};

static ServoBibou servos[] = {
    {SERVO_ESQUERDO, 90, 90},
    {SERVO_DIREITO, 90, 90},
    {SERVO_CABECA, 90, 90}
};

static bool pronto = false;
static unsigned long ultimaAtualizacao = 0;
static String acaoAtual = "parados";

// SEQUENCIAS DE MOVIMENTO

struct Passo {
    int esquerdo;
    int direito;
    int cabeca;
    unsigned long duracao;
};

static const Passo ACENAR[] = {
    {90, 90, 90, 400},
    {90, 55, 90, 700},
    {90, 110, 90, 700},
    {90, 55, 90, 700},
    {90, 90, 90, 700}
};

static const Passo LEVANTAR[] = {
    {40, 140, 90, 1000}
};

static const Passo ABAIXAR[] = {
    {90, 90, 90, 1000}
};

static const Passo ABRIR[] = {
    {40, 140, 90, 1000}
};

static const Passo DANCAR[] = {
    {60, 120, 70, 700},
    {120, 60, 110, 900},
    {50, 130, 70, 900},
    {130, 50, 110, 900},
    {90, 90, 90, 900}
};

static const Passo OLHAR_ESQUERDA[] = {
    {90, 90, 50, 1000}
};

static const Passo OLHAR_DIREITA[] = {
    {90, 90, 130, 1000}
};

static const Passo LEVANTAR_ESQUERDO[] = {
    {40, 90, 90, 1000}
};

static const Passo LEVANTAR_DIREITO[] = {
    {90, 140, 90, 1000}
};

static const Passo* sequencia = nullptr;
static size_t quantidadePassos = 0;
static size_t passoAtual = 0;
static unsigned long inicioPasso = 0;
static bool executando = false;

// CONVERSAO DE ANGULO

static int limitarAngulo(uint8_t canal, int angulo) {
    if (canal >= 3) return 90;
    return constrain(angulo, LIMITES_SERVOS[canal].minGraus, LIMITES_SERVOS[canal].maxGraus);
}

static void escreverServo(
    uint8_t canal,
    int angulo
) {
    if (!pronto) return;

    if (canal >= 3) return;
    angulo = limitarAngulo(canal, angulo);

    if (SIMULAR) {
        return;
    }

    if (!BIBOU_SERVO_LIMITES_CONFIRMADOS) return;

    const LimitesServo& limite = LIMITES_SERVOS[canal];

    int pulso = map(
        angulo,
        limite.minGraus, limite.maxGraus,
        limite.minMicros, limite.maxMicros
    );

    pca.writeMicroseconds(canal, pulso);
}

// DEFINIR POSICOES

void posicionarBracos(
    int esquerdo,
    int direito
) {
    servos[0].destino =
        limitarAngulo(SERVO_ESQUERDO, esquerdo);

    servos[1].destino =
        limitarAngulo(SERVO_DIREITO, direito);
}

void posicionarCabeca(int angulo) {
    servos[2].destino =
        limitarAngulo(SERVO_CABECA, angulo);
}

bool testarServoCanal(uint8_t canal, int angulo) {
    if (!pronto) {
        Serial.println("[SERVOS] Inicialize somente apos conferencia supervisionada.");
        return false;
    }
    if (canal >= 3) return false;
    if (!BIBOU_SERVO_LIMITES_CONFIRMADOS) {
        Serial.println("[SERVOS] Movimento bloqueado: falta calibracao local confirmada pelo professor.");
        return false;
    }
    const LimitesServo& limite = LIMITES_SERVOS[canal];
    if (angulo < limite.minGraus || angulo > limite.maxGraus) {
        Serial.printf("[SERVOS] Canal %u bloqueado. Faixa aprovada: %d..%d graus.\n",
                      canal, limite.minGraus, limite.maxGraus);
        return false;
    }

    executando = false;
    sequencia = nullptr;
    quantidadePassos = 0;
    for (auto& servo : servos) servo.destino = servo.atual;
    servos[canal].destino = angulo;
    acaoAtual = String("teste_canal_") + String(canal);
    Serial.println(obterStatusServos());
    return true;
}

// INICIALIZACAO

void iniciarBracos() {

    pronto = false;

    if (!SIMULAR) {

        if (!barramentoServos.begin(
            PinagemMontagem::PCA_SDA,
            PinagemMontagem::PCA_SCL,
            100000
        )) {
            Serial.println("[SERVOS] Falha no barramento I2C");
            return;
        }

        barramentoServos.beginTransmission(0x40);

        if (barramentoServos.endTransmission() != 0) {
            Serial.println("[SERVOS] PCA9685 ausente");
            return;
        }

        pca = Adafruit_PWMServoDriver(
            0x40,
            barramentoServos
        );

        if (!pca.begin()) {
            Serial.println("[SERVOS] Falha no PCA9685");
            return;
        }

        pca.setPWMFreq(50);
    }

    pronto = true;

    for (auto &servo : servos) {
        servo.atual = 90;
        servo.destino = 90;
    }

    if (SIMULAR) {
        Serial.println("[SERVOS] Simulacao ativa");
    } else if (!BIBOU_SERVO_LIMITES_CONFIRMADOS) {
        Serial.println("[SERVOS] PCA9685 pronto, sem pulsos. Movimento bloqueado ate calibracao aprovada.");
    } else {
        Serial.println("[SERVOS] PCA9685 pronto, sem pulsos de inicializacao.");
    }
}

// PARAR MOVIMENTOS

void pararBracos() {

    executando = false;
    sequencia = nullptr;
    quantidadePassos = 0;

    for (auto &servo : servos) {
        servo.destino = servo.atual;
    }

    acaoAtual = "parados";

    Serial.println("[SERVOS] Movimento interrompido");
}

// SEQUENCIAS

static void aplicarPasso() {

    const Passo &passo =
        sequencia[passoAtual];

    posicionarBracos(
        passo.esquerdo,
        passo.direito
    );

    posicionarCabeca(passo.cabeca);

    Serial.println(obterStatusServos());
}

static void iniciarSequencia(
    const Passo* passos,
    size_t quantidade,
    String nome
) {

    sequencia = passos;
    quantidadePassos = quantidade;
    passoAtual = 0;

    acaoAtual = nome;
    executando = true;
    inicioPasso = millis();

    aplicarPasso();
}

#define EXECUTAR(seq, nome) \
    iniciarSequencia( \
        seq, \
        sizeof(seq) / sizeof(seq[0]), \
        nome \
    )

// COMANDOS

bool executarAcaoBracos(String acao) {

    acao.trim();
    acao.toLowerCase();

    if (acao == "parar") {
        pararBracos();
        return true;
    }

    if (!pronto) {
        Serial.println("[SERVOS] Indisponiveis");
        return false;
    }

    if (!SIMULAR) {
        Serial.println("[SERVOS] Perfil fisico aceita apenas servo:canal0/1/2:<graus> e parar.");
        return false;
    }

    if (acao == "acenar") {
        EXECUTAR(ACENAR, acao);
    }
    else if (acao == "levantar") {
        EXECUTAR(LEVANTAR, acao);
    }
    else if (
        acao == "abaixar" ||
        acao == "centralizar"
    ) {
        EXECUTAR(ABAIXAR, acao);
    }
    else if (acao == "abrir") {
        EXECUTAR(ABRIR, acao);
    }
    else if (acao == "dancar") {
        EXECUTAR(DANCAR, acao);
    }
    else if (acao == "olhar_esquerda") {
        EXECUTAR(OLHAR_ESQUERDA, acao);
    }
    else if (acao == "olhar_direita") {
        EXECUTAR(OLHAR_DIREITA, acao);
    }
    else if (acao == "levantar_esquerdo") {
        EXECUTAR(LEVANTAR_ESQUERDO, acao);
    }
    else if (acao == "levantar_direito") {
        EXECUTAR(LEVANTAR_DIREITO, acao);
    }
    else {
        return false;
    }

    return true;
}

// ATUALIZACAO SEM DELAY

void atualizarBracos() {

    if (!pronto) return;

    unsigned long agora = millis();

    if (
        agora - ultimaAtualizacao
        >= INTERVALO
    ) {

        ultimaAtualizacao = agora;

        for (auto &servo : servos) {

            if (servo.atual == servo.destino) {
                continue;
            }

            int diferenca =
                servo.destino - servo.atual;

            servo.atual += constrain(diferenca, -PASSO_GRAUS, PASSO_GRAUS);

            escreverServo(
                servo.canal,
                servo.atual
            );
        }
    }

    if (!executando || sequencia == nullptr) {
        return;
    }

    bool chegaram = true;

    for (auto &servo : servos) {
        if (servo.atual != servo.destino) {
            chegaram = false;
        }
    }

    if (
        chegaram &&
        agora - inicioPasso >=
        sequencia[passoAtual].duracao
    ) {

        passoAtual++;

        if (passoAtual >= quantidadePassos) {

            executando = false;
            sequencia = nullptr;
            acaoAtual = "parados";

            Serial.println("[SERVOS] Acao concluida");
            Serial.println(obterStatusServos());

            return;
        }

        inicioPasso = agora;
        aplicarPasso();
    }
}

// ESTADO

String obterAcaoBracos() {
    return acaoAtual;
}

String obterStatusServos() {

    String status = "[SERVOS] ";

    status += "Esquerdo: ";
    status += String(servos[0].atual);
    status += " -> ";
    status += String(servos[0].destino);

    status += " | Direito: ";
    status += String(servos[1].atual);
    status += " -> ";
    status += String(servos[1].destino);

    status += " | Cabeca: ";
    status += String(servos[2].atual);
    status += " -> ";
    status += String(servos[2].destino);

    status += " | Acao: ";
    status += acaoAtual;

    return status;
}
