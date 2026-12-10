#pragma once

#include <Wire.h>
#include "config.h"

namespace BarramentoPca {
constexpr uint8_t ENDERECO = 0x40;
enum Usuario : uint8_t { Servos = 1, Motores = 2 };

inline uint8_t& usuarios() {
    static uint8_t ativos = 0;
    return ativos;
}

inline bool abrir(Usuario usuario) {
    if (usuarios() == 0) {
        if (!Wire1.begin(PinagemMontagem::PCA_SDA, PinagemMontagem::PCA_SCL, 100000)) return false;
        Wire1.setTimeOut(25);
    }
    usuarios() |= usuario;
    return true;
}

inline void fechar(Usuario usuario) {
    if (!(usuarios() & usuario)) return;
    usuarios() &= ~usuario;
    if (usuarios() == 0) Wire1.end();
}
}
