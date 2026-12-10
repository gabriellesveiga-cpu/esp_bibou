
#ifndef BRACOS_H
#define BRACOS_H

#include <Arduino.h>

void iniciarBracos();
void atualizarBracos();

bool executarAcaoBracos(String acao);
bool processarComandoServoSerial(const String& comando, bool movimentoLiberado = true);
bool servosFisicosArmados();
void desarmarServosFisicos();
void pararBracos();

void posicionarBracos(int esquerdo, int direito);
void posicionarCabeca(int angulo);

String obterAcaoBracos();
String obterStatusServos();

#endif
