
#ifndef MOTORES_H
#define MOTORES_H

#include <Arduino.h>

void iniciarMotores();
bool armarTesteTB6612();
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
