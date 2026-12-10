#include "mpu.h"

using Mpu::Modelo;

static_assert(Mpu::identificar(0x68) == Modelo::mpu6050, "WHO_AM_I MPU6050");
static_assert(Mpu::identificar(0x70) == Modelo::mpu6500, "WHO_AM_I MPU6500");
static_assert(Mpu::identificar(0x69) == Modelo::desconhecido, "Endereco nao e identidade");
static_assert(Mpu::identificar(-1) == Modelo::desconhecido, "Sem resposta");
static_assert(Mpu::identificar(0x71) == Modelo::desconhecido, "Modelo nao suportado");
static_assert(Mpu::palavra(0x40, 0) == 16384, "Eixo positivo");
static_assert(Mpu::palavra(0x80, 0) == -32768, "Limite negativo");
static_assert(Mpu::palavra(0xff, 0xff) == -1, "Complemento de dois");
static_assert(Mpu::palavra(0x7f, 0xff) == 32767, "Limite positivo");
static_assert(Mpu::temperatura(Modelo::mpu6050, 340) == 37.53f, "Escala positiva MPU6050");
static_assert(Mpu::temperatura(Modelo::mpu6050, -340) == 35.53f, "Escala negativa MPU6050");
static_assert(Mpu::temperatura(Modelo::mpu6500, 0) == 21.0f, "Referencia MPU6500");
static_assert(Mpu::temperatura(Modelo::mpu6500, 334) > 22.0f &&
              Mpu::temperatura(Modelo::mpu6500, 334) < 22.01f, "Escala MPU6500");
static_assert(Mpu::eixosDisponiveis(Modelo::mpu6500, 1, 0), "Modo normal");
static_assert(!Mpu::eixosDisponiveis(Modelo::mpu6500, 0x11, 0), "Standby do giroscopio");
static_assert(!Mpu::eixosDisponiveis(Modelo::mpu6500, 0x21, 0), "Ciclo de baixa potencia");
static_assert(!Mpu::eixosDisponiveis(Modelo::mpu6050, 1, 4), "Eixo desativado");
static_assert(!Mpu::eixosDisponiveis(Modelo::mpu6050, 7, 0), "Clock parado");
