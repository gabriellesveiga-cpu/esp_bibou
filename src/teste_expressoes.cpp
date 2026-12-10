#include <Arduino.h>
#include "expressoes.h"
#include "rostinho.h"

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(50);
}

void loop() {
  atualizarRostinho();
  if (!Serial.available()) return;
  String comando = Serial.readStringUntil('\n');
  comando.trim();
  comando.toLowerCase();
  if (comando == "diag:tft vcc-ok") {
    iniciarRostinho();
  } else if (comando.startsWith("rosto:")) {
    const String nome = comando.substring(6);
    if (expressaoValida(nome)) {
      definirExpressao(nome);
      Serial.println("Rosto: " + obterExpressao());
    } else {
      Serial.println("Expressao invalida.");
    }
  }
}
