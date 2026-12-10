#include <Arduino.h>
#include "perifericos.h"

static constexpr const char* COMANDOS[] = {
  "diag:boot", "diag:mpu vcc-ok", "diag:audio vcc-ok", "diag:mic vcc-ok"
};
static constexpr const char* COMANDO = COMANDOS[BIBOU_TESTE_PERIFERICO];

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(50);
}

void loop() {
  static unsigned long proximoAviso = 0;
  if (millis() - proximoAviso >= 3000) {
    proximoAviso = millis();
    Serial.printf("Teste individual. Envie %s seguido de Enter.\n", COMANDO);
  }
  if (!Serial.available()) return;
  String comando = Serial.readStringUntil('\n');
  comando.trim();
  if (comando != COMANDO) return;
  if (BIBOU_TESTE_PERIFERICO == 0) {
    Serial.printf("[BOOT] %s rev=%u flash=%lu PSRAM=%lu heap=%lu\n",
      ESP.getChipModel(), static_cast<unsigned>(ESP.getChipRevision()),
      static_cast<unsigned long>(ESP.getFlashChipSize()),
      static_cast<unsigned long>(ESP.getPsramSize()),
      static_cast<unsigned long>(ESP.getFreeHeap()));
  } else {
    testarPeriferico(comando);
  }
}
