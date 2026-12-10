#pragma once

#ifndef BIBOU_SERVOS_FISICOS
#define BIBOU_SERVOS_FISICOS 0
#endif

#if BIBOU_SERVOS_FISICOS && __has_include("servos.local.h")
#include "servos.local.h"
#endif

#ifndef BIBOU_SERVO_LIMITES_CONFIRMADOS
#if BIBOU_SERVOS_FISICOS
#define BIBOU_SERVO_LIMITES_CONFIRMADOS 0
#else
#define BIBOU_SERVO_LIMITES_CONFIRMADOS 1
#endif
#endif

// Without professor-approved calibration, all physical ranges collapse to
// neutral and test movement remains blocked by BIBOU_SERVO_LIMITES_CONFIRMADOS.
#if BIBOU_SERVOS_FISICOS && !BIBOU_SERVO_LIMITES_CONFIRMADOS
#define BIBOU_SERVO_C0_MIN_GRAUS 90
#define BIBOU_SERVO_C0_MAX_GRAUS 90
#define BIBOU_SERVO_C0_MIN_US 0
#define BIBOU_SERVO_C0_MAX_US 0
#define BIBOU_SERVO_C1_MIN_GRAUS 90
#define BIBOU_SERVO_C1_MAX_GRAUS 90
#define BIBOU_SERVO_C1_MIN_US 0
#define BIBOU_SERVO_C1_MAX_US 0
#define BIBOU_SERVO_C2_MIN_GRAUS 90
#define BIBOU_SERVO_C2_MAX_GRAUS 90
#define BIBOU_SERVO_C2_MIN_US 0
#define BIBOU_SERVO_C2_MAX_US 0
#elif !BIBOU_SERVOS_FISICOS
// Simulation-only defaults. Physical builds never inherit these endpoints.
#define BIBOU_SERVO_C0_MIN_GRAUS 40
#define BIBOU_SERVO_C0_MAX_GRAUS 140
#define BIBOU_SERVO_C0_MIN_US 1000
#define BIBOU_SERVO_C0_MAX_US 2000
#define BIBOU_SERVO_C1_MIN_GRAUS 40
#define BIBOU_SERVO_C1_MAX_GRAUS 140
#define BIBOU_SERVO_C1_MIN_US 1000
#define BIBOU_SERVO_C1_MAX_US 2000
#define BIBOU_SERVO_C2_MIN_GRAUS 40
#define BIBOU_SERVO_C2_MAX_GRAUS 140
#define BIBOU_SERVO_C2_MIN_US 1000
#define BIBOU_SERVO_C2_MAX_US 2000
#else
#if !defined(BIBOU_SERVO_C0_MIN_GRAUS) || !defined(BIBOU_SERVO_C0_MAX_GRAUS) || \
    !defined(BIBOU_SERVO_C0_MIN_US) || !defined(BIBOU_SERVO_C0_MAX_US) || \
    !defined(BIBOU_SERVO_C1_MIN_GRAUS) || !defined(BIBOU_SERVO_C1_MAX_GRAUS) || \
    !defined(BIBOU_SERVO_C1_MIN_US) || !defined(BIBOU_SERVO_C1_MAX_US) || \
    !defined(BIBOU_SERVO_C2_MIN_GRAUS) || !defined(BIBOU_SERVO_C2_MAX_GRAUS) || \
    !defined(BIBOU_SERVO_C2_MIN_US) || !defined(BIBOU_SERVO_C2_MAX_US)
#error "Preencha todos os limites calibrados em include/servos.local.h."
#endif
#endif

struct LimitesServo {
  int minGraus;
  int maxGraus;
  int minMicros;
  int maxMicros;
};

static constexpr LimitesServo LIMITES_SERVOS[] = {
  {BIBOU_SERVO_C0_MIN_GRAUS, BIBOU_SERVO_C0_MAX_GRAUS, BIBOU_SERVO_C0_MIN_US, BIBOU_SERVO_C0_MAX_US},
  {BIBOU_SERVO_C1_MIN_GRAUS, BIBOU_SERVO_C1_MAX_GRAUS, BIBOU_SERVO_C1_MIN_US, BIBOU_SERVO_C1_MAX_US},
  {BIBOU_SERVO_C2_MIN_GRAUS, BIBOU_SERVO_C2_MAX_GRAUS, BIBOU_SERVO_C2_MIN_US, BIBOU_SERVO_C2_MAX_US}
};

#if BIBOU_SERVOS_FISICOS && BIBOU_SERVO_LIMITES_CONFIRMADOS
static_assert(BIBOU_SERVO_C0_MIN_GRAUS >= 0 && BIBOU_SERVO_C0_MIN_GRAUS < BIBOU_SERVO_C0_MAX_GRAUS && BIBOU_SERVO_C0_MAX_GRAUS <= 180, "Limite angular invalido no canal 0.");
static_assert(BIBOU_SERVO_C1_MIN_GRAUS >= 0 && BIBOU_SERVO_C1_MIN_GRAUS < BIBOU_SERVO_C1_MAX_GRAUS && BIBOU_SERVO_C1_MAX_GRAUS <= 180, "Limite angular invalido no canal 1.");
static_assert(BIBOU_SERVO_C2_MIN_GRAUS >= 0 && BIBOU_SERVO_C2_MIN_GRAUS < BIBOU_SERVO_C2_MAX_GRAUS && BIBOU_SERVO_C2_MAX_GRAUS <= 180, "Limite angular invalido no canal 2.");
static_assert(BIBOU_SERVO_C0_MIN_US > 0 && BIBOU_SERVO_C0_MIN_US < BIBOU_SERVO_C0_MAX_US && BIBOU_SERVO_C0_MAX_US < 20000, "Limite PWM invalido no canal 0.");
static_assert(BIBOU_SERVO_C1_MIN_US > 0 && BIBOU_SERVO_C1_MIN_US < BIBOU_SERVO_C1_MAX_US && BIBOU_SERVO_C1_MAX_US < 20000, "Limite PWM invalido no canal 1.");
static_assert(BIBOU_SERVO_C2_MIN_US > 0 && BIBOU_SERVO_C2_MIN_US < BIBOU_SERVO_C2_MAX_US && BIBOU_SERVO_C2_MAX_US < 20000, "Limite PWM invalido no canal 2.");
#endif
