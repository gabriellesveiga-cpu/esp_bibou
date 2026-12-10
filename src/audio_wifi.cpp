#include "audio_wifi.h"

#include <cmath>
#include <cstring>
#include <cstdio>
#include <driver/i2s.h>
#include <WebServer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/ringbuf.h>
#include <freertos/task.h>

#include "config.h"

namespace {
constexpr i2s_port_t PORTA_I2S = I2S_NUM_0;
constexpr size_t TAM_BUFFER_PCM = 32768;
constexpr size_t MAX_BLOCO_PCM = 8192;
constexpr size_t AMOSTRAS_POR_ITEM = HTTP_RAW_BUFLEN;

enum EstadoAudio : uint8_t { AUDIO_PARADO, AUDIO_RECEBENDO, AUDIO_DRENANDO, AUDIO_CONCLUIDO, AUDIO_CANCELADO, AUDIO_FALHA };

RingbufHandle_t bufferAudio = nullptr;
TaskHandle_t tarefaAudio = nullptr;
volatile EstadoAudio estadoAudio = AUDIO_PARADO;
volatile bool pararSolicitado = false;
portMUX_TYPE travaAudio = portMUX_INITIALIZER_UNLOCKED;
char sessaoAudio[33] = {};
uint32_t taxaAudio = 0;
size_t totalAudio = 0;
size_t recebidosAudio = 0;
size_t pcmLidoAudio = 0;
size_t bytesI2sAudio = 0;
size_t totalBloco = 0;
size_t recebidosBloco = 0;
uint32_t sequenciaAudio = 0;
bool blocoBufferCheio = false;
float volumeAudio = 1.0f;
bool i2sInstalado = false;
int ultimoErroI2s = ESP_OK;
char etapaAudio[32] = "inativo";
char detalheErroAudio[64] = "nenhum";
uint32_t ultimoLogAudio = 0;
int16_t saidaI2S[AMOSTRAS_POR_ITEM];

void registrarFalhaAudio(const char* etapa, esp_err_t erro, const char* detalhe) {
  strlcpy(etapaAudio, etapa, sizeof(etapaAudio));
  strlcpy(detalheErroAudio, detalhe, sizeof(detalheErroAudio));
  ultimoErroI2s = erro;
  estadoAudio = AUDIO_FALHA;
  Serial.printf("[AUDIO] Falha etapa=%s erro=%s detalhe=%s\n", etapaAudio,
                erro == ESP_OK ? "nenhum" : esp_err_to_name(erro), detalheErroAudio);
}

bool sessaoValida(const String& sessao) {
  return sessao.length() == 32 && sessao.equals(sessaoAudio);
}

void finalizarDriver(EstadoAudio estado) {
  i2s_stop(PORTA_I2S);
  i2s_zero_dma_buffer(PORTA_I2S);
  i2s_driver_uninstall(PORTA_I2S);
  i2sInstalado = false;
  if (bufferAudio) {
    vRingbufferDelete(bufferAudio);
    bufferAudio = nullptr;
  }
  portENTER_CRITICAL(&travaAudio);
  estadoAudio = estado;
  strlcpy(etapaAudio, estado == AUDIO_CONCLUIDO ? "reproducao_concluida" :
          estado == AUDIO_CANCELADO ? "reproducao_cancelada" : "falha_i2s", sizeof(etapaAudio));
  tarefaAudio = nullptr;
  portEXIT_CRITICAL(&travaAudio);
  Serial.printf("[AUDIO] final estado=%s pcm_rx=%u pcm_lido=%u bytes_i2s=%u erro_i2s=%d\n",
                estado == AUDIO_CONCLUIDO ? "concluido" : estado == AUDIO_CANCELADO ? "cancelado" : "falha",
                static_cast<unsigned int>(recebidosAudio), static_cast<unsigned int>(pcmLidoAudio),
                static_cast<unsigned int>(bytesI2sAudio), ultimoErroI2s);
  vTaskDelete(nullptr);
}

void tocarEmSegundoPlano(void*) {
  bool bytePendente = false;
  uint8_t valorPendente = 0;
  while (true) {
    if (pararSolicitado) finalizarDriver(AUDIO_CANCELADO);

    size_t bytes = 0;
    uint8_t* item = static_cast<uint8_t*>(xRingbufferReceive(bufferAudio, &bytes, pdMS_TO_TICKS(25)));
    if (item) {
      if (pararSolicitado) {
        vRingbufferReturnItem(bufferAudio, item);
        finalizarDriver(AUDIO_CANCELADO);
      }

      size_t amostras = 0;
      size_t cursor = 0;
      if (bytePendente && bytes) {
        const int16_t amostra = static_cast<int16_t>(static_cast<uint16_t>(valorPendente) |
                                                     (static_cast<uint16_t>(item[0]) << 8));
        const int32_t ajustada = static_cast<int32_t>(amostra * volumeAudio);
        const int16_t final = static_cast<int16_t>(constrain(ajustada, -32768, 32767));
        saidaI2S[2 * amostras] = final;
        saidaI2S[2 * amostras + 1] = final;
        ++amostras;
        ++cursor;
        bytePendente = false;
      }
      while (cursor + 1 < bytes) {
        const int16_t amostra = static_cast<int16_t>(static_cast<uint16_t>(item[cursor]) |
                                                     (static_cast<uint16_t>(item[cursor + 1]) << 8));
        const int32_t ajustada = static_cast<int32_t>(amostra * volumeAudio);
        const int16_t final = static_cast<int16_t>(constrain(ajustada, -32768, 32767));
        saidaI2S[2 * amostras] = final;
        saidaI2S[2 * amostras + 1] = final;
        ++amostras;
        cursor += 2;
      }
      if (cursor < bytes) {
        valorPendente = item[cursor];
        bytePendente = true;
      }
      pcmLidoAudio += bytes;
      if (!amostras) {
        // O callback HTTP pode entregar um fragmento de um byte. O byte fica
        // pendente para o proximo item, mas o item do ring buffer deve ser
        // devolvido para evitar esgotar o buffer com fragmentos TCP.
        vRingbufferReturnItem(bufferAudio, item);
        continue;
      }
      size_t enviados = 0;
      const esp_err_t erro = i2s_write(PORTA_I2S, saidaI2S, amostras * 2 * sizeof(int16_t),
                                       &enviados, pdMS_TO_TICKS(150));
      vRingbufferReturnItem(bufferAudio, item);
      bytesI2sAudio += enviados;
      if (erro != ESP_OK || enviados != amostras * 2 * sizeof(int16_t)) {
        registrarFalhaAudio("i2s_write", erro == ESP_OK ? ESP_ERR_TIMEOUT : erro,
                            "bytes I2S incompletos ou escrita recusada");
        finalizarDriver(AUDIO_FALHA);
      }
      if (pcmLidoAudio - ultimoLogAudio >= 16384) {
        ultimoLogAudio = pcmLidoAudio;
        Serial.printf("[AUDIO] etapa=i2s_write_ok pcm_rx=%u pcm_lido=%u bytes_i2s=%u\n",
                      static_cast<unsigned int>(recebidosAudio), static_cast<unsigned int>(pcmLidoAudio),
                      static_cast<unsigned int>(bytesI2sAudio));
      }
      continue;
    }

    if (estadoAudio == AUDIO_DRENANDO && recebidosAudio == totalAudio) {
      if (bytePendente) {
        registrarFalhaAudio("pcm_alinhamento", ESP_OK, "fluxo terminou com byte PCM incompleto");
        finalizarDriver(AUDIO_FALHA);
      }
      // O core ESP32 Arduino instalado nao expoe i2s_wait_tx_done. Aguarde
      // mais que os oito buffers DMA (512 frames cada a 8 kHz) antes de parar.
      for (uint8_t espera = 0; espera < 60; ++espera) {
        if (pararSolicitado) finalizarDriver(AUDIO_CANCELADO);
        vTaskDelay(pdMS_TO_TICKS(10));
      }
      finalizarDriver(AUDIO_CONCLUIDO);
    }
  }
}
}

bool audioWifiIniciar(const String& sessao, uint32_t taxa, size_t bytes, float volume) {
  if (estadoAudio == AUDIO_RECEBENDO || estadoAudio == AUDIO_DRENANDO || tarefaAudio) {
    Serial.println("[AUDIO] etapa=validacao falha=ja_existe_sessao_ativa");
    return false;
  }
  ultimoErroI2s = ESP_OK;
  strlcpy(etapaAudio, "validando_parametros", sizeof(etapaAudio));
  strlcpy(detalheErroAudio, "nenhum", sizeof(detalheErroAudio));
  if (sessao.length() != 32 || taxa < 8000 || taxa > 48000 || !bytes || (bytes & 1) ||
      bytes > 2 * 1024 * 1024 || !std::isfinite(volume) || volume < 0 || volume > 1) {
    registrarFalhaAudio("validacao", ESP_OK, "sessao, taxa, tamanho ou volume fora dos limites");
    return false;
  }

  for (unsigned int i = 0; i < sessao.length(); ++i) {
    const char c = sessao[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  }

  bufferAudio = xRingbufferCreate(TAM_BUFFER_PCM, RINGBUF_TYPE_BYTEBUF);
  if (!bufferAudio) {
    registrarFalhaAudio("buffer_pcm", ESP_ERR_NO_MEM, "nao foi possivel criar ring buffer de 32 KB");
    return false;
  }
  strlcpy(etapaAudio, "instalando_i2s", sizeof(etapaAudio));

  i2s_config_t config = {};
  config.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_TX);
  config.sample_rate = taxa;
  config.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  config.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  config.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  config.dma_buf_count = 8;
  config.dma_buf_len = 512;
  config.use_apll = false;
  config.tx_desc_auto_clear = true;
  config.fixed_mclk = 0;

  esp_err_t erro = i2s_driver_install(PORTA_I2S, &config, 0, nullptr);
  if (erro != ESP_OK) {
    registrarFalhaAudio("i2s_driver_install", erro, "driver I2S TX nao instalado");
    vRingbufferDelete(bufferAudio);
    bufferAudio = nullptr;
    return false;
  }
  i2sInstalado = true;
  Serial.printf("[AUDIO] etapa=i2s_driver_install_ok porta=%u taxa=%lu bits=16 pcm=mono i2s=stereo dma=8x512\n",
                static_cast<unsigned int>(PORTA_I2S), static_cast<unsigned long>(taxa));

  i2s_pin_config_t pinos = {};
  pinos.mck_io_num = I2S_PIN_NO_CHANGE;
  pinos.bck_io_num = PinagemMontagem::MAX98357A_BCLK;
  pinos.ws_io_num = PinagemMontagem::MAX98357A_LRC;
  pinos.data_out_num = PinagemMontagem::MAX98357A_DIN;
  pinos.data_in_num = I2S_PIN_NO_CHANGE;
  erro = i2s_set_pin(PORTA_I2S, &pinos);
  if (erro != ESP_OK) {
    registrarFalhaAudio("i2s_set_pin", erro, "pinos I2S recusados pelo driver");
    i2s_driver_uninstall(PORTA_I2S);
    i2sInstalado = false;
    vRingbufferDelete(bufferAudio);
    bufferAudio = nullptr;
    return false;
  }
  Serial.printf("[AUDIO] etapa=i2s_pinos_ok din=%d bclk=%d ws=%d volume_digital=%.2f\n",
                pinos.data_out_num, pinos.bck_io_num, pinos.ws_io_num, volume);

  erro = i2s_zero_dma_buffer(PORTA_I2S);
  if (erro != ESP_OK) {
    registrarFalhaAudio("i2s_zero_dma_buffer", erro, "buffer DMA nao foi zerado antes da fala");
    i2s_driver_uninstall(PORTA_I2S);
    i2sInstalado = false;
    vRingbufferDelete(bufferAudio);
    bufferAudio = nullptr;
    return false;
  }
  strlcpy(sessaoAudio, sessao.c_str(), sizeof(sessaoAudio));
  taxaAudio = taxa;
  totalAudio = bytes;
  recebidosAudio = 0;
  pcmLidoAudio = 0;
  bytesI2sAudio = 0;
  sequenciaAudio = 0;
  totalBloco = recebidosBloco = 0;
  volumeAudio = volume;
  ultimoLogAudio = 0;
  pararSolicitado = false;
  estadoAudio = AUDIO_RECEBENDO;
  strlcpy(etapaAudio, "aguardando_pcm", sizeof(etapaAudio));

  if (xTaskCreate(tocarEmSegundoPlano, "bibou_audio", 6144, nullptr, 3, &tarefaAudio) != pdPASS) {
    registrarFalhaAudio("xTaskCreate", ESP_ERR_NO_MEM, "tarefa de reproducao nao criada");
    i2s_driver_uninstall(PORTA_I2S);
    i2sInstalado = false;
    vRingbufferDelete(bufferAudio);
    bufferAudio = nullptr;
    estadoAudio = AUDIO_FALHA;
    return false;
  }
  Serial.printf("[AUDIO] etapa=pronto taxa=%lu pcm_bytes=%u ring_bytes=%u\n",
                static_cast<unsigned long>(taxaAudio), static_cast<unsigned int>(totalAudio),
                static_cast<unsigned int>(TAM_BUFFER_PCM));
  return true;
}

bool audioWifiPrepararBloco(const String& sessao, uint32_t sequencia, size_t bytes) {
  blocoBufferCheio = false;
  if (estadoAudio != AUDIO_RECEBENDO || !sessaoValida(sessao) || sequencia != sequenciaAudio ||
      !bytes || bytes > MAX_BLOCO_PCM || (bytes & 1) || recebidosAudio + bytes > totalAudio) return false;
  if (!bufferAudio || xRingbufferGetCurFreeSize(bufferAudio) < bytes + 256) {
    blocoBufferCheio = true;
    return false;
  }
  totalBloco = bytes;
  recebidosBloco = 0;
  return true;
}

bool audioWifiBlocoBufferCheio() { return blocoBufferCheio; }

bool audioWifiEscreverBloco(const uint8_t* dados, size_t bytes) {
  if (estadoAudio != AUDIO_RECEBENDO || !dados || !bytes || recebidosBloco + bytes > totalBloco) return false;
  if (xRingbufferSend(bufferAudio, dados, bytes, 0) != pdTRUE) return false;
  recebidosBloco += bytes;
  return true;
}

bool audioWifiConcluirBloco() {
  if (recebidosBloco != totalBloco || !totalBloco) return false;
  recebidosAudio += totalBloco;
  strlcpy(etapaAudio, "pcm_recebido", sizeof(etapaAudio));
  Serial.printf("[AUDIO] etapa=pcm_recebido seq=%lu bloco=%u total=%u livres=%u\n",
                static_cast<unsigned long>(sequenciaAudio), static_cast<unsigned int>(totalBloco),
                static_cast<unsigned int>(recebidosAudio),
                static_cast<unsigned int>(xRingbufferGetCurFreeSize(bufferAudio)));
  ++sequenciaAudio;
  totalBloco = recebidosBloco = 0;
  return true;
}

void audioWifiAbortarBloco() {
  totalBloco = recebidosBloco = 0;
}

bool audioWifiFinalizar(const String& sessao) {
  if (estadoAudio != AUDIO_RECEBENDO || !sessaoValida(sessao) || recebidosAudio != totalAudio) return false;
  estadoAudio = AUDIO_DRENANDO;
  strlcpy(etapaAudio, "drenando_i2s", sizeof(etapaAudio));
  Serial.printf("[AUDIO] etapa=drenando_i2s pcm_rx=%u pcm_lido=%u bytes_i2s=%u\n",
                static_cast<unsigned int>(recebidosAudio), static_cast<unsigned int>(pcmLidoAudio),
                static_cast<unsigned int>(bytesI2sAudio));
  return true;
}

bool audioWifiParar(const String& sessao) {
  if (sessao.length() && !sessaoValida(sessao)) return false;
  if (estadoAudio == AUDIO_RECEBENDO || estadoAudio == AUDIO_DRENANDO) pararSolicitado = true;
  return true;
}

String audioWifiStatus() {
  const char* estado = estadoAudio == AUDIO_RECEBENDO ? "recebendo" :
                       estadoAudio == AUDIO_DRENANDO ? "drenando" :
                       estadoAudio == AUDIO_CONCLUIDO ? "concluido" :
                       estadoAudio == AUDIO_CANCELADO ? "cancelado" :
                       estadoAudio == AUDIO_FALHA ? "falha" : "parado";
  const size_t livres = bufferAudio ? xRingbufferGetCurFreeSize(bufferAudio) : TAM_BUFFER_PCM;
  char json[512];
  snprintf(json, sizeof(json),
           "{\"estado\":\"%s\",\"sessao\":\"%s\",\"etapa\":\"%s\",\"taxa_hz\":%lu,"
           "\"bits\":16,\"pcm_canais\":1,\"i2s_canais\":2,\"din\":%d,\"bclk\":%d,\"ws\":%d,"
           "\"volume_digital\":%.2f,\"up_ms\":%lu,\"pcm_total\":%u,\"pcm_recebido\":%u,\"pcm_lido\":%u,"
           "\"bytes_i2s\":%u,\"buffer_livre\":%u,\"i2s_instalado\":%s,\"erro_i2s\":%d,\"detalhe\":\"%s\"}",
           estado, sessaoAudio, etapaAudio, static_cast<unsigned long>(taxaAudio),
           PinagemMontagem::MAX98357A_DIN, PinagemMontagem::MAX98357A_BCLK, PinagemMontagem::MAX98357A_LRC,
           volumeAudio, static_cast<unsigned long>(millis()), static_cast<unsigned int>(totalAudio), static_cast<unsigned int>(recebidosAudio),
           static_cast<unsigned int>(pcmLidoAudio), static_cast<unsigned int>(bytesI2sAudio),
           static_cast<unsigned int>(livres), i2sInstalado ? "true" : "false", ultimoErroI2s, detalheErroAudio);
  return String(json);
}
