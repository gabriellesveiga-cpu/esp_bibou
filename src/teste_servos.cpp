
#include <Arduino.h>
#include "bracos.h"

String entrada = "";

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
#endif
    if (comando == "status") {
        Serial.println(obterStatusServos());
    }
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
    Serial.println("[SERVOS] Confirme a montagem antes de diag:servos vcc-ok.");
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
