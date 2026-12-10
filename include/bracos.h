
#ifndef BRACOS_H
#define BRACOS_H

#include <Arduino.h>

void iniciarBracos();
void atualizarBracos();

bool executarAcaoBracos(String acao);
bool testarServoCanal(uint8_t canal, int angulo);
void pararBracos();

void posicionarBracos(int esquerdo, int direito);
void posicionarCabeca(int angulo);

String obterAcaoBracos();
String obterStatusServos();

#endif
