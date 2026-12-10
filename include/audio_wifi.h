#pragma once

#include <Arduino.h>
#include <stddef.h>
#include <stdint.h>

bool audioWifiIniciar(const String& sessao, uint32_t taxa, size_t bytes, float volume);
bool audioWifiPrepararBloco(const String& sessao, uint32_t sequencia, size_t bytes);
bool audioWifiBlocoBufferCheio();
bool audioWifiEscreverBloco(const uint8_t* dados, size_t bytes);
bool audioWifiConcluirBloco();
void audioWifiAbortarBloco();
bool audioWifiFinalizar(const String& sessao);
bool audioWifiParar(const String& sessao = "");
String audioWifiStatus();
