#pragma once

#include <Arduino.h>
#include "mpu.h"

inline String jsonEixosMpu(const int16_t eixos[3]) {
  return "[" + String(eixos[0]) + "," + String(eixos[1]) + "," + String(eixos[2]) + "]";
}

inline String jsonLeituraMpu(const Mpu::Leitura& leitura) {
  String json = "{\"endereco\":" + String(leitura.endereco)
      + ",\"who_am_i\":" + (leitura.identidade < 0 ? String("null") : String(leitura.identidade))
      + ",\"modelo\":\"" + String(Mpu::nome(leitura.modelo)) + "\",\"estado\":\"" + leitura.estado + "\"";
  if (strcmp(leitura.estado, "ok") == 0) {
    json += ",\"aceleracao_bruta\":" + jsonEixosMpu(leitura.aceleracao)
        + ",\"giroscopio_bruto\":" + jsonEixosMpu(leitura.giroscopio)
        + ",\"temperatura_c\":" + (leitura.temperaturaDisponivel ? String(leitura.temperaturaC, 2) : String("null"));
  }
  return json + "}";
}
