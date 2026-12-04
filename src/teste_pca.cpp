
#include <Arduino.h>
#include <Wire.h>

void setup() {
    Serial.begin(115200);
    delay(1500);

    Wire.begin(39, 40);
    Wire.setClock(100000);

    Serial.println("Scanner I2C BIBOU");
}

void loop() {
    int encontrados = 0;

    Serial.println("Procurando dispositivos...");

    for (int endereco = 1; endereco < 127; endereco++) {
        Wire.beginTransmission(endereco);

        if (Wire.endTransmission() == 0) {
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

    delay(3000);
}
