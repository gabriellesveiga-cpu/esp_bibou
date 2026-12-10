
#include <Arduino.h>
#include "bracos.h"

String entrada = "";

#if BIBOU_SERVOS_FISICOS
static bool numeroDecimal(const String& texto) {
    if (texto.isEmpty()) return false;
    for (unsigned int i = 0; i < texto.length(); ++i) {
        if (!isDigit(texto[i])) return false;
    }
    return true;
}

static bool processarTesteCanal(const String& comando) {
    if (!comando.startsWith("servo:canal")) return false;
    const int separador = comando.indexOf(':', 11);
    if (separador < 0) {
        Serial.println("Formato: servo:canal0:<graus> (canais 0, 1 e 2)");
        return true;
    }
    const String canalTexto = comando.substring(11, separador);
    const String anguloTexto = comando.substring(separador + 1);
    if (canalTexto.length() != 1 || !numeroDecimal(canalTexto) ||
        !numeroDecimal(anguloTexto) || anguloTexto.length() > 3) {
        Serial.println("Formato: servo:canal0:<graus> (canais 0, 1 e 2)");
        return true;
    }
    const int canal = canalTexto.toInt();
    const int angulo = anguloTexto.toInt();
    if (canal < 0 || canal > 2 || angulo < 0 || angulo > 180) {
        Serial.println("Canal/angulo fora do formato permitido.");
        return true;
    }
    if (!testarServoCanal(static_cast<uint8_t>(canal), angulo)) {
        Serial.println("Canal nao movido. Consulte status e limites aprovados.");
    }
    return true;
}
#endif

void processarComando(String comando) {

    comando.trim();
    comando.toLowerCase();

    if (comando.length() == 0) {
        return;
    }

    Serial.println();
    Serial.println("Recebido: [" + comando + "]");

#if BIBOU_SERVOS_FISICOS
    if (comando == "diag:servos vcc-ok") {
        static bool tentativa = false;
        if (!tentativa) {
            tentativa = true;
            iniciarBracos();
        }
        return;
    }
    if (comando == "servo:parar") {
        pararBracos();
        return;
    }
    if (processarTesteCanal(comando)) return;
#endif
    if (comando == "status") {
        Serial.println(obterStatusServos());
    }
#if BIBOU_SERVOS_FISICOS
    else if (comando == "parar") {
        pararBracos();
    }
#endif
    else if (executarAcaoBracos(comando)) {
        Serial.println("Comando aceito!");
    }
    else {
        Serial.println("Comando invalido");
    }
}

void setup() {

    Serial.begin(115200);

    delay(1500);

#if BIBOU_SERVOS_FISICOS
    Serial.println("[SERVOS] Boot sem inicializar I2C ou emitir pulsos.");
    Serial.println("[SERVOS] Confirme bancada e limites com o professor antes de diag:servos vcc-ok.");
    Serial.println("[SERVOS] status | servo:canal0/1/2:<graus> | servo:parar | parar");
#else
    iniciarBracos();
#endif

    Serial.println();
    Serial.println("========================");
    Serial.println(" BIBOU - TESTE DE SERVOS ");
    Serial.println("========================");
    Serial.println("Digite um comando:");
}

void loop() {

    atualizarBracos();

    while (Serial.available() > 0) {

        char caractere = Serial.read();

        if (caractere == '\n' ||
            caractere == '\r') {

            processarComando(entrada);
            entrada = "";
        }
        else if (caractere == 8 ||
                 caractere == 127) {

            if (entrada.length() > 0) {
                entrada.remove(entrada.length() - 1);
            }
        }
        else if (caractere >= 32 &&
                 caractere <= 126) {

            if (entrada.length() < 100) {
                entrada += caractere;
            }
        }
    }
}
