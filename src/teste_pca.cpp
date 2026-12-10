
#include <Arduino.h>
#include <Wire.h>
#include "config.h"
#include "perifericos.h"

void setup() {
    Serial.begin(115200);
    Serial.setTimeout(50);
}

static void procurarDispositivos() {
    if (!Wire1.begin(PinagemMontagem::PCA_SDA, PinagemMontagem::PCA_SCL, 100000)) {
        Serial.println("Falha ao iniciar o barramento I2C.");
        return;
    }
    Wire1.setTimeOut(25);
    int encontrados = 0;

    Serial.println("Procurando dispositivos...");

    for (int endereco = 1; endereco < 127; endereco++) {
        Wire1.beginTransmission(endereco);

        if (Wire1.endTransmission() == 0) {
            Serial.printf(
                "Dispositivo encontrado: 0x%02X\n",
                endereco
            );

            encontrados++;
        }
    }

    if (encontrados == 0) {
        Serial.println("Nenhum dispositivo encontrado.");
    }

    Wire1.end();
}

void loop() {
    if (!Serial.available()) return;
    String comando = Serial.readStringUntil('\n');
    comando.trim();
    if (comando == "diag:pca scan vcc-ok") procurarDispositivos();
    if (comando == "diag:pca vcc-ok") testarPeriferico(comando);
}
