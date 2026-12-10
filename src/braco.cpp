
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>

#include "config.h"
#include "barramento_pca.h"
#include "bracos.h"
#include "servos_config.h"

// BIBOU - CONTROLE DOS SERVOS

static constexpr bool SIMULAR =
    !BIBOU_SERVOS_FISICOS;

constexpr uint8_t ENDERECO_PCA = 0x40;
static Adafruit_PWMServoDriver pca(ENDERECO_PCA, Wire1);
static bool fisicosArmados = false;
static int canalAtivo = -1;
static uint8_t prescaleServos = 0;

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

static bool escreverServo(uint8_t canal, int angulo) {
    const LimitesServo& limite = LIMITES_SERVOS[canal];
    const int pulso = map(angulo, limite.minGraus, limite.maxGraus,
                         limite.minMicros, limite.maxMicros);
    const uint32_t divisor = 1000000UL * (prescaleServos + 1);
    const uint32_t ticks = (uint64_t(pulso) * pca.getOscillatorFrequency() + divisor / 2) / divisor;
    return ticks > 0 && ticks < 4096 && pca.setPWM(canal, 0, ticks) == 0;
}

bool servosFisicosArmados() {
    return fisicosArmados;
}

static bool desligarSaidasServo() {
    // LEDn_OFF_H desativa o canal mesmo com auto-incremento desligado.
    bool desligados = true;
    for (const auto& servo : servos) {
        Wire1.beginTransmission(ENDERECO_PCA);
        Wire1.write(uint8_t(0x09 + 4 * servo.canal));
        Wire1.write(uint8_t(0x10));
        desligados = (Wire1.endTransmission() == 0) && desligados;
    }
    return desligados;
}

void desarmarServosFisicos() {
    if (!fisicosArmados) return;
    fisicosArmados = false;
    canalAtivo = -1;
    const bool desligados = desligarSaidasServo();
    BarramentoPca::fechar(BarramentoPca::Servos);
    pararBracos();
    Serial.println(desligados ? "[SERVOS] Desarmados, PWM desligado."
                             : "[SERVOS] PWM indeterminado por falha I2C. Corte V+.");
}

// DEFINIR POSICOES

void posicionarBracos(
    int esquerdo,
    int direito
) {
    if (!SIMULAR) return;
    servos[0].destino =
        limitarAngulo(SERVO_ESQUERDO, esquerdo);

    servos[1].destino =
        limitarAngulo(SERVO_DIREITO, direito);
}

void posicionarCabeca(int angulo) {
    if (!SIMULAR) return;
    servos[2].destino =
        limitarAngulo(SERVO_CABECA, angulo);
}

static bool testarServoCanal(uint8_t canal, int angulo) {
    if (canalAtivo != canal) {
        Serial.println("[SERVOS] Inicialize este canal explicitamente primeiro.");
        return false;
    }
    const LimitesServo& limite = LIMITES_SERVOS[canal];
    if (angulo < limite.minGraus || angulo > limite.maxGraus) {
        Serial.printf("[SERVOS] Canal %u bloqueado. Faixa aprovada: %d..%d graus.\n",
                      canal, limite.minGraus, limite.maxGraus);
        return false;
    }
    servos[canal].destino = angulo;
    acaoAtual = String("teste_canal_") + String(canal);
    Serial.println(obterStatusServos());
    return true;
}

void iniciarBracos() {
    pronto = SIMULAR;
    if (SIMULAR) Serial.println("[SERVOS] Simulacao ativa");
}

static bool modoPcaPronto() {
    Wire1.beginTransmission(ENDERECO_PCA);
    Wire1.write(uint8_t(0x00)); // MODE1
    if (Wire1.endTransmission(false) != 0 || Wire1.requestFrom(ENDERECO_PCA, uint8_t(1)) != 1) return false;
    // AI ligado e SLEEP desligado para a escrita multibyte da biblioteca.
    return (Wire1.read() & 0x30) == 0x20;
}

static void armarServosFisicos() {
    if (fisicosArmados) return;
    if (!BarramentoPca::abrir(BarramentoPca::Servos)) {
        Serial.println("[SERVOS] Falha ao iniciar I2C.");
        return;
    }
    if (desligarSaidasServo() && pca.begin()) {
        pca.setPWMFreq(50);
        const uint8_t esperado = (pca.getOscillatorFrequency() + 102400UL) / 204800UL - 1;
        prescaleServos = pca.readPrescale();
        if (prescaleServos == esperado && modoPcaPronto() && desligarSaidasServo()) {
            fisicosArmados = true;
            Serial.println("[SERVOS] Armados, canais desligados. Primeiro pulso requer servo:iniciar:<canal>.");
            return;
        }
    }
    BarramentoPca::fechar(BarramentoPca::Servos);
    Serial.println("[SERVOS] Falha de inicializacao. Mantenha V+ desligado.");
}

static int lerNumeroServo(const String& texto) {
    if (texto.isEmpty() || texto.length() > 3) return -1;
    for (unsigned int i = 0; i < texto.length(); ++i) {
        if (!isDigit(texto[i])) return -1;
    }
    return texto.toInt();
}

bool processarComandoServoSerial(const String& comando, bool movimentoLiberado) {
    if (comando == "servo:status") {
        Serial.println(obterStatusServos());
        return true;
    }
    if (comando == "servo:parar") {
        pararBracos();
        return true;
    }
    if (comando == "servo:desarmar") {
        desarmarServosFisicos();
        return true;
    }
    const bool armar = comando == "diag:servos vcc-ok";
    const bool iniciar = comando.startsWith("servo:iniciar:");
    const bool mover = comando.startsWith("servo:canal");
    if (!armar && !iniciar && !mover) return false;
    if (SIMULAR || !BIBOU_SERVO_LIMITES_CONFIRMADOS || !movimentoLiberado) {
        Serial.println("[SERVOS] Movimento fisico bloqueado: confira calibracao e seguranca.");
        return true;
    }
    if (armar) {
        armarServosFisicos();
        return true;
    }
    if (!fisicosArmados) {
        Serial.println("[SERVOS] Arme somente apos conferencia supervisionada.");
        return true;
    }

    if (iniciar) {
        const String texto = comando.substring(sizeof("servo:iniciar:") - 1);
        const int canal = lerNumeroServo(texto);
        if (texto.length() != 1 || canal < 0 || canal > 2 || canalAtivo >= 0) {
            Serial.println("[SERVOS] Selecione um canal 0..2. Desarme antes de trocar de canal.");
            return true;
        }
        const int inicial = ANGULOS_INICIAIS_SERVOS[canal];
        if (!escreverServo(canal, inicial)) {
            Serial.println("[SERVOS] Falha no primeiro pulso.");
            desarmarServosFisicos();
            return true;
        }
        servos[canal].atual = inicial;
        servos[canal].destino = inicial;
        canalAtivo = canal;
        ultimaAtualizacao = millis();
        acaoAtual = String("teste_canal_") + String(canal);
        Serial.println(obterStatusServos());
        return true;
    }

    const int prefixo = sizeof("servo:canal") - 1;
    const int canal = lerNumeroServo(comando.substring(prefixo, prefixo + 1));
    if (canal < 0 || canal > 2 || comando.charAt(prefixo + 1) != ':' ||
        !testarServoCanal(canal, lerNumeroServo(comando.substring(prefixo + 2)))) {
        Serial.println("[SERVOS] Use servo:canal0/1/2:<graus_aprovados>.");
    }
    return true;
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

    if (!SIMULAR) {
        if (!fisicosArmados || canalAtivo < 0 || millis() - ultimaAtualizacao < INTERVALO) return;
        auto& servo = servos[canalAtivo];
        if (servo.atual == servo.destino) return;
        const int proximo = servo.atual + constrain(servo.destino - servo.atual, -PASSO_GRAUS, PASSO_GRAUS);
        if (!escreverServo(servo.canal, proximo)) {
            Serial.println("[SERVOS] Falha na escrita do pulso.");
            desarmarServosFisicos();
            return;
        }
        servo.atual = proximo;
        ultimaAtualizacao = millis();
        return;
    }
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
    if (!BIBOU_SERVO_LIMITES_CONFIRMADOS) return "[SERVOS] Desarmados. Falta calibracao.";
    if (!SIMULAR) {
        if (!fisicosArmados) return "[SERVOS] Desarmados.";
        if (canalAtivo < 0) return "[SERVOS] Armados, aguardando primeiro pulso.";
        const auto& servo = servos[canalAtivo];
        return "[SERVOS] Canal " + String(servo.canal) + ": " + String(servo.atual) +
               " -> " + String(servo.destino) + " (angulos comandados)";
    }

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
