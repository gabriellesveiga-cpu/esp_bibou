#include "perifericos.h"
#include "config.h"
#include "mpu_json.h"
#include <Wire.h>
#include <driver/i2s.h>

#if __has_include("microfone.local.h")
#include "microfone.local.h"
#endif

namespace {
Mpu::Leitura leitura68(0x68);
Mpu::Leitura leitura69(0x69);

void testarI2C(bool mpu) {
  TwoWire& wire = mpu ? Wire : Wire1;
  const int sda = mpu ? PinagemMontagem::MPU_SDA : PinagemMontagem::PCA_SDA;
  const int scl = mpu ? PinagemMontagem::MPU_SCL : PinagemMontagem::PCA_SCL;
  if (mpu) {
    leitura68 = Mpu::Leitura(0x68);
    leitura69 = Mpu::Leitura(0x69);
    leitura68.estado = leitura69.estado = "falha_inicializacao";
  }
  if (!wire.begin(sda, scl, 100000)) {
    Serial.println("[I2C] Falha ao iniciar.");
    return;
  }
  wire.setTimeOut(25);
  if (mpu) {
    leitura68 = Mpu::coletar(wire, 0x68, delay);
    leitura69 = Mpu::coletar(wire, 0x69, delay);
    Serial.println(obterDiagnosticoMpuJSON());
  } else {
    uint8_t modo = 0;
    if (Mpu::ler(wire, 0x40, 0, &modo, 1)) {
      Serial.printf("[PCA9685] 0x40 respondeu, MODE1=0x%02X.\n", modo);
    } else {
      Serial.println("[PCA9685] Falha na leitura de MODE1.");
    }
  }
  wire.end();
}

#ifdef BIBOU_MIC_BCLK
bool pinoDisponivelParaMicrofone(int pino) {
  // Reserva a pinagem da montagem para uso simultaneo no firmware integrado.
  return pino == 1 || pino == 2 || pino == 41 || pino == 42;
}
#endif

void testarAudio(bool entrada, int bclk, int ws, int dados,
                 i2s_channel_fmt_t canal = I2S_CHANNEL_FMT_ONLY_LEFT) {
  constexpr i2s_port_t porta = I2S_NUM_0;
  i2s_config_t config = {};
  config.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | (entrada ? I2S_MODE_RX : I2S_MODE_TX));
  config.sample_rate = 16000;
  config.bits_per_sample = entrada ? I2S_BITS_PER_SAMPLE_32BIT : I2S_BITS_PER_SAMPLE_16BIT;
  config.channel_format = entrada ? canal : I2S_CHANNEL_FMT_RIGHT_LEFT;
  config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  config.dma_buf_count = 4;
  config.dma_buf_len = 128;
  config.tx_desc_auto_clear = true;
  esp_err_t erro = i2s_driver_install(porta, &config, 0, nullptr);
  if (erro != ESP_OK) {
    Serial.printf("[I2S] Falha ao instalar: %s\n", esp_err_to_name(erro));
    return;
  }
  i2s_pin_config_t pinos = {};
  pinos.mck_io_num = I2S_PIN_NO_CHANGE;
  pinos.bck_io_num = bclk;
  pinos.ws_io_num = ws;
  pinos.data_out_num = entrada ? I2S_PIN_NO_CHANGE : dados;
  pinos.data_in_num = entrada ? dados : I2S_PIN_NO_CHANGE;
  erro = i2s_set_pin(porta, &pinos);
  uint32_t pico = 0;
  if (erro == ESP_OK && entrada) {
    int32_t amostras[128] = {};
    size_t bytes = 0;
    erro = i2s_read(porta, amostras, sizeof(amostras), &bytes, pdMS_TO_TICKS(100));
    if (bytes != sizeof(amostras) && erro == ESP_OK) erro = ESP_ERR_TIMEOUT;
    for (size_t i = 0; i < bytes / sizeof(amostras[0]); ++i) {
      const int64_t valor = amostras[i];
      const uint32_t magnitude = valor < 0 ? -valor : valor;
      if (magnitude > pico) pico = magnitude;
    }
  } else if (erro == ESP_OK) {
    int16_t amostras[128 * 2];
    for (size_t bloco = 0; bloco < 24 && erro == ESP_OK; ++bloco) {
      for (size_t i = 0; i < 128; ++i) {
        const int16_t tom = ((bloco * 128 + i) % 40 < 20) ? 400 : -400;
        amostras[2 * i] = amostras[2 * i + 1] = tom;
      }
      size_t bytes = 0;
      erro = i2s_write(porta, amostras, sizeof(amostras), &bytes, pdMS_TO_TICKS(100));
      if (bytes != sizeof(amostras) && erro == ESP_OK) erro = ESP_ERR_TIMEOUT;
    }
    if (erro == ESP_OK) delay(40);
  }
  i2s_driver_uninstall(porta);
  if (erro != ESP_OK) {
    Serial.printf("[I2S] Falha: %s\n", esp_err_to_name(erro));
  } else if (entrada) {
    Serial.printf("[MIC] Pico bruto: %lu. Compare silencio e som.\n", static_cast<unsigned long>(pico));
  } else {
    Serial.println("[MAX98357A] Tom enviado. Confira no alto-falante.");
  }
}
}

String obterDiagnosticoMpuJSON() {
  return "[" + jsonLeituraMpu(leitura68) + "," + jsonLeituraMpu(leitura69) + "]";
}

void testarPeriferico(const String& comando) {
  if (comando == "diag:mpu vcc-ok") {
    testarI2C(true);
  } else if (comando == "diag:pca vcc-ok") {
    testarI2C(false);
  } else if (comando == "diag:audio vcc-ok") {
    testarAudio(false, PinagemMontagem::MAX98357A_BCLK,
                PinagemMontagem::MAX98357A_LRC, PinagemMontagem::MAX98357A_DIN);
  } else if (comando == "diag:mic vcc-ok") {
#ifdef BIBOU_MIC_BCLK
    if (!pinoDisponivelParaMicrofone(BIBOU_MIC_BCLK) ||
        !pinoDisponivelParaMicrofone(BIBOU_MIC_WS) ||
        !pinoDisponivelParaMicrofone(BIBOU_MIC_DOUT) ||
        BIBOU_MIC_BCLK == BIBOU_MIC_WS || BIBOU_MIC_BCLK == BIBOU_MIC_DOUT ||
        BIBOU_MIC_WS == BIBOU_MIC_DOUT) {
      Serial.println("[MIC] Bloqueado: GPIO repetido ou reservado na montagem.");
      return;
    }
    testarAudio(true, BIBOU_MIC_BCLK, BIBOU_MIC_WS, BIBOU_MIC_DOUT,
                BIBOU_MIC_DIREITO ? I2S_CHANNEL_FMT_ONLY_RIGHT : I2S_CHANNEL_FMT_ONLY_LEFT);
#else
    Serial.println("[MIC] Bloqueado: modelo, pinos e canal pendentes.");
#endif
  }
}
