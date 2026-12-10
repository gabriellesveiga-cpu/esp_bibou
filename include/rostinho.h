
#ifndef ROSTINHO_H
#define ROSTINHO_H

#include <Arduino.h>

void iniciarRostinho();
void atualizarRostinho();

void definirExpressao(String novaExpressao);
void definirOlhar(String direcao);
void piscarRostinho();
String obterExpressao();
String obterOlhar();
bool rostoInicializado();

#endif
