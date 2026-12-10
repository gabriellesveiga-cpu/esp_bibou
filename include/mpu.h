#pragma once

#include <stddef.h>
#include <stdint.h>

namespace Mpu {
enum class Modelo { desconhecido, mpu6050, mpu6500 };

constexpr Modelo identificar(int identidade) {
  return identidade == 0x68 ? Modelo::mpu6050 :
         identidade == 0x70 ? Modelo::mpu6500 : Modelo::desconhecido;
}

inline const char* nome(Modelo modelo) {
  return modelo == Modelo::mpu6050 ? "MPU6050" :
         modelo == Modelo::mpu6500 ? "MPU6500" : "desconhecido";
}

constexpr int16_t palavra(uint8_t alto, uint8_t baixo) {
  return static_cast<int16_t>((static_cast<uint16_t>(alto) << 8) | baixo);
}

constexpr float temperatura(Modelo modelo, int16_t bruto) {
  return modelo == Modelo::mpu6050 ? bruto / 340.0f + 36.53f : bruto / 333.87f + 21.0f;
}

constexpr bool eixosDisponiveis(Modelo modelo, uint8_t energia1, uint8_t energia2) {
  // Reset, ciclo de baixa potência, clock parado e standby não fornecem seis eixos válidos.
  return !(energia1 & 0xA0) && (energia1 & 0x07) != 7 && !(energia2 & 0x3F) &&
         (modelo != Modelo::mpu6500 || !(energia1 & 0x10));
}

struct Leitura {
  explicit Leitura(uint8_t endereco) : endereco(endereco) {}

  uint8_t endereco;
  int identidade = -1;
  Modelo modelo = Modelo::desconhecido;
  const char* estado = "nao_testado";
  int16_t aceleracao[3] = {};
  int16_t giroscopio[3] = {};
  bool temperaturaDisponivel = false;
  float temperaturaC = 0;
};

template <typename Wire>
bool ler(Wire& wire, uint8_t endereco, uint8_t registro, uint8_t* dados, size_t tamanho) {
  wire.beginTransmission(endereco);
  wire.write(registro);
  if (wire.endTransmission(false) != 0 || wire.requestFrom(endereco, tamanho, true) != tamanho) {
    return false;
  }
  for (size_t i = 0; i < tamanho; ++i) dados[i] = wire.read();
  return true;
}

// Os dois modelos compartilham WHO_AM_I, PWR_MGMT_1/2 e o bloco
// ACCEL_XOUT_H…GYRO_ZOUT_L. A conversão de temperatura depende do modelo.
template <typename Wire>
Leitura coletar(Wire& wire, uint8_t endereco, void (*esperarAcordar)(uint32_t) = nullptr) {
  Leitura leitura(endereco);
  uint8_t id;
  if (!ler(wire, endereco, 0x75, &id, 1)) {
    leitura.estado = "sem_identidade";
    return leitura;
  }
  leitura.identidade = id;
  leitura.modelo = identificar(id);
  if (leitura.modelo == Modelo::desconhecido) {
    leitura.estado = "identidade_inesperada";
    return leitura;
  }

  uint8_t energia[2];
  leitura.estado = "falha_leitura";
  if (!ler(wire, endereco, 0x6B, energia, sizeof(energia))) return leitura;
  if (!eixosDisponiveis(leitura.modelo, energia[0], energia[1])) {
    leitura.estado = "eixos_indisponiveis";
    return leitura;
  }
  if (energia[0] & 0x40) {
    if (!esperarAcordar) {
      leitura.estado = "em_sleep";
      return leitura;
    }
    wire.beginTransmission(endereco);
    wire.write(0x6B);
    wire.write(energia[0] & ~0x40);
    if (wire.endTransmission() != 0) {
      leitura.estado = "falha_ao_acordar";
      return leitura;
    }
    esperarAcordar(100);
  }
  uint8_t dados[14];
  if (!ler(wire, endereco, 0x3B, dados, sizeof(dados))) return leitura;
  for (size_t i = 0; i < 3; ++i) {
    leitura.aceleracao[i] = palavra(dados[2 * i], dados[2 * i + 1]);
    leitura.giroscopio[i] = palavra(dados[8 + 2 * i], dados[9 + 2 * i]);
  }
  leitura.temperaturaDisponivel = !(energia[0] & 0x08);
  if (leitura.temperaturaDisponivel) leitura.temperaturaC = temperatura(leitura.modelo, palavra(dados[6], dados[7]));
  leitura.estado = "ok";
  return leitura;
}
}
