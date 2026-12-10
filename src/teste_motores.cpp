
#include <Arduino.h>
#include "motores.h"

static String entrada = "";

void processarComando(String comando) {

    comando.trim();
    comando.toLowerCase();

    if (comando.length() == 0) {
        return;
    }

    Serial.println("Recebido: [" + comando + "]");

#ifdef BIBOU_BANCADA_TB6612
    if (comando == "diag:tb6612 vcc-ok") {
        Serial.println(armarTesteTB6612() ? "Driver armado em standby." :
                       "Bloqueado: pinagem local ausente ou invalida.");
        return;
    }
#endif

    if (comando == "status") {
        Serial.println(obterStatusMotores());
        return;
    }

    if (comando.startsWith("velocidade:")) {

        String valor = comando.substring(11);

        if (valor.length() == 0 ||
            valor.length() > 3) {
            Serial.println("Velocidade invalida");
            return;
        }

        for (unsigned int i = 0; i < valor.length(); i++) {
            if (!isDigit(valor[i])) {
                Serial.println("Velocidade invalida");
                return;
            }
        }

        int velocidade = valor.toInt();

        if (velocidade > 100) {
            Serial.println("Velocidade invalida");
            return;
        }

        definirVelocidade(velocidade);
        return;
    }

    if (executarMovimento(comando)) {
        Serial.println("Comando aceito!");
    } else {
        Serial.println("Comando invalido!");
    }
}

void setup() {

    Serial.begin(115200);

    delay(1000);

    iniciarMotores();

    Serial.println("======================");
    Serial.println("BIBOU - TESTE MOTORES");
    Serial.println("Inicializacao em simulacao.");
#ifdef BIBOU_BANCADA_TB6612
    Serial.println("diag:tb6612 vcc-ok arma em standby, sem movimento");
    Serial.println("esquerdo:frente | esquerdo:tras | direito:frente | direito:tras | parar");
#endif
    Serial.println("======================");

    Serial.println("Comandos:");
    Serial.println("frente");
    Serial.println("tras");
    Serial.println("esquerda");
    Serial.println("direita");
    Serial.println("parar");
    Serial.println("velocidade:50");
    Serial.println("status");
}

void loop() {

    atualizarMotores();

    for (unsigned int lidos = 0; lidos < 64 && Serial.available(); ++lidos) {

        char c = Serial.read();

        if (c == '\n' || c == '\r') {

            if (entrada.length() > 0) {

                processarComando(entrada);
                entrada = "";
            }
        }

        else if (c == 8 || c == 127) {

            if (entrada.length() > 0) {
                entrada.remove(
                    entrada.length() - 1
                );
            }
        }

        else if (c >= 32 && c <= 126) {

            if (entrada.length() < 100) {
                entrada += c;
            }
        }
    }
}

