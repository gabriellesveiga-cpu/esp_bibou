
#ifndef MOTORES_H
#define MOTORES_H

#include <Arduino.h>

void iniciarMotores();
bool armarTesteTB6612();
bool tb6612Armado();
bool armarTB6612Integrado();
void desarmarTB6612();
bool executarMovimentoFisicoTB6612(String comando);
void atualizarMotores();

bool executarMovimento(String comando);
void pararMotores();

void definirVelocidade(int velocidade);

String obterMovimento();
int obterVelocidade();

int obterMotorEsquerdo();
int obterMotorDireito();

String obterStatusMotores();

#endif
