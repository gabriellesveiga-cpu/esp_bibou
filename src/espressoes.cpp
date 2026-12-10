#include "expressoes.h"

bool expressaoValida(const String& nome) {
  static constexpr const char* EXPRESSOES[] = {
    "normal", "feliz", "triste", "surpreso", "sono", "bravo", "esquerda", "direita"
  };
  for (const char* expressao : EXPRESSOES) {
    if (nome == expressao) return true;
  }
  return false;
}
