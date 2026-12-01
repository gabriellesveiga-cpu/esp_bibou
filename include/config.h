
#ifndef CONFIG_H
#define CONFIG_H

// ===================================
// BIBOU - CONFIGURACOES GERAIS
// ===================================

// true = sem tela conectada
// false = tela TFT conectada
#define MODO_SIMULACAO true

// TELA TFT ILI9341
#define TFT_CS 5
#define TFT_DC 2
#define TFT_RST 4
#define TFT_SCK 18
#define TFT_MOSI 23

namespace PinagemMontagem {
constexpr int MPU_SDA = 17;
constexpr int MPU_SCL = 18;
constexpr int PCA_SDA = 39;
constexpr int PCA_SCL = 40;
constexpr int MAX98357A_DIN = 14;
constexpr int MAX98357A_BCLK = 21;
constexpr int MAX98357A_LRC = 47;
}

#ifdef BIBOU_DIAGNOSTICO_USB
constexpr bool DIAGNOSTICO_SO_BOOT_E_TFT = true;
#endif

// CORES
#define COR_FUNDO 0x0000
#define COR_OLHOS 0xB59F
#define COR_DETALHE 0x07FF

// TEMPOS
#define INTERVALO_PISCADA 3500
#define DURACAO_PISCADA 150

// COMUNICACAO SERIAL
#define VELOCIDADE_SERIAL 115200

#endif
