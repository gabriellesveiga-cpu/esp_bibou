
#ifndef DIAGNOSTICO_H
#define DIAGNOSTICO_H

#include <Arduino.h>

void iniciarDiagnostico();
void atualizarDiagnostico();
void mostrarDiagnostico();

#ifdef BIBOU_DIAGNOSTICO_USB
bool executarDiagnosticoUSB(const String& comando);
#endif

#endif
