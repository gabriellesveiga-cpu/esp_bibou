#include <Arduino.h>
#include <esp32-hal-rgb-led.h>

namespace {
#ifdef TESTE_RGB_GPIO
constexpr uint8_t gpioRgb = TESTE_RGB_GPIO;
#else
constexpr uint8_t gpioRgb = PIN_RGB_LED;
#endif
static_assert(gpioRgb == 38 || gpioRgb == 48, "GPIO RGB inesperado para a DevKitC-1");

struct Cor {
  const char *nome;
  uint8_t vermelho;
  uint8_t verde;
  uint8_t azul;
};

constexpr uint8_t brilho = 32;
constexpr Cor cores[] = {
    {"vermelho", brilho, 0, 0},
    {"verde", 0, brilho, 0},
    {"azul", 0, 0, brilho},
    {"apagado", 0, 0, 0},
};
}  // namespace

void setup() {
  Serial.begin(115200);
  Serial0.begin(115200);
}

void loop() {
  for (const Cor &cor : cores) {
    rgbLedWrite(gpioRgb, cor.vermelho, cor.verde, cor.azul);
    Serial.printf("GPIO %u | RGB: %s\n", static_cast<unsigned>(gpioRgb), cor.nome);
    Serial0.printf("GPIO %u | RGB: %s\n", static_cast<unsigned>(gpioRgb), cor.nome);
    delay(2000);
  }
}
