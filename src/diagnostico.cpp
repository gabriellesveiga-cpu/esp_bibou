
#include <Arduino.h>

#include "diagnostico.h"
#include "config.h"
#include "comunicacao.h"
#include "motores.h"
#include "bracos.h"
#include "rostinho.h"
#include "energia.h"
#include "seguranca.h"
#include "base_carregamento.h"

static unsigned long ultimoDiagnostico = 0;
static const unsigned long INTERVALO = 30000;

void iniciarDiagnostico() {
  Serial.println("Diagnostico BIBOU iniciado!");
}

void mostrarDiagnostico() {

  Serial.println();
  Serial.println("===== DIAGNOSTICO BIBOU =====");

  Serial.print("Tempo ligado: ");
  Serial.print(millis() / 1000);
  Serial.println(" segundos");

  Serial.print("Memoria livre: ");
  Serial.print(ESP.getFreeHeap());
  Serial.println(" bytes");

  Serial.print("Wi-Fi: ");
  Serial.println(
    wifiEstaConectado() ? "conectado" : "desconectado"
  );

  Serial.print("IP: ");
  Serial.println(obterIPBibou());

  Serial.print("Expressao: ");
  Serial.println(obterExpressao());

  Serial.print("Movimento: ");
  Serial.println(obterMovimento());

  Serial.print("Bateria: ");
  Serial.print(obterNivelBateria());
  Serial.println("%");

  Serial.print("Emergencia: ");
  Serial.println(
    emergenciaAtiva() ? "ATIVA" : "inativa"
  );

  Serial.print("Base: ");
  Serial.println(obterEstadoBase());

  Serial.println("============================");
}

void atualizarDiagnostico() {

  unsigned long agora = millis();

  if (agora - ultimoDiagnostico >= INTERVALO) {
    ultimoDiagnostico = agora;
    mostrarDiagnostico();
  }
}

#ifdef BIBOU_DIAGNOSTICO_USB
#include <Wire.h>

static bool iniciarBarramento(TwoWire& barramento, int sda, int scl) {
  if (barramento.begin(sda, scl, 100000)) {
    return true;
  }
  Serial.printf("[I2C] FALHA ao iniciar SDA=%d e SCL=%d.\n", sda, scl);
  return false;
}

static bool lerRegistrador(TwoWire& barramento, uint8_t endereco,
                           uint8_t registrador, uint8_t& valor) {
  barramento.beginTransmission(endereco);
  barramento.write(registrador);
  const uint8_t erro = barramento.endTransmission(false);
  if (erro != 0) {
    Serial.printf("[I2C] 0x%02X nao respondeu ao acesso (erro %u).\n", endereco, erro);
    return false;
  }

  if (barramento.requestFrom(endereco, size_t(1)) != 1) {
    Serial.printf("[I2C] 0x%02X: leitura incompleta.\n", endereco);
    return false;
  }

  valor = barramento.read();
  return true;
}

bool executarDiagnosticoUSB(const String& comando) {
  if (comando == "diag:ajuda") {
    Serial.println("[USB] diag:boot | diag:tft | rosto:feliz | rosto:normal");
    if (DIAGNOSTICO_SO_BOOT_E_TFT) {
      Serial.println("[USB] Primeira etapa: somente inicializacao e TFT.");
    } else {
      Serial.println(
        "[USB] diag:wifi | diag:os | diag:movimento\n"
        "[MPU6050] SDA=17, SCL=18: diag:mpu vcc-ok\n"
        "[PCA9685] SDA=39, SCL=40: diag:pca vcc-ok\n"
        "[USB] Use vcc-ok somente apos confirmar a alimentacao logica do modulo."
      );
    }
  } else if (comando == "diag:boot") {
    Serial.printf("[BOOT] OK: %s, revisao %u, heap livre %lu bytes, uptime %lu ms.\n",
      ESP.getChipModel(), static_cast<unsigned int>(ESP.getChipRevision()),
      static_cast<unsigned long>(ESP.getFreeHeap()), millis());
    Serial.println("[USB] Motores e bracos em simulacao.");
  } else if (comando == "diag:tft") {
    iniciarRostinho();
    Serial.println("[TFT] rosto:normal/feliz/triste/surpreso/sono/bravo/esquerda/direita");
  } else if (DIAGNOSTICO_SO_BOOT_E_TFT) {
    if (comando.startsWith("rosto:")) return false;
    Serial.println("[USB] Comando desativado na primeira etapa. Consulte diag:ajuda.");
  } else if (comando == "diag:mpu vcc-ok") {
    if (!iniciarBarramento(Wire, PinagemMontagem::MPU_SDA, PinagemMontagem::MPU_SCL)) {
      return true;
    }
    bool identificado = false;
    for (uint8_t endereco : {0x68, 0x69}) {
      uint8_t id;
      if (lerRegistrador(Wire, endereco, 0x75, id)) {
        Serial.printf("[MPU6050] endereco 0x%02X, WHO_AM_I=0x%02X: %s\n",
          endereco, id, id == 0x68 ? "OK" : "identidade inesperada");
        if (id == 0x68) {
          identificado = true;
          break;
        }
      }
    }
    if (!identificado) Serial.println("[MPU6050] FALHA: identidade nao confirmada.");
  } else if (comando == "diag:pca vcc-ok") {
    if (!iniciarBarramento(Wire1, PinagemMontagem::PCA_SDA, PinagemMontagem::PCA_SCL)) {
      return true;
    }
    uint8_t modo;
    if (lerRegistrador(Wire1, 0x40, 0x00, modo)) {
      Serial.printf("[PCA9685] OK: 0x40 respondeu, MODE1=0x%02X.\n", modo);
    } else {
      Serial.println("[PCA9685] FALHA na leitura de MODE1.");
    }
  } else if (comando == "diag:wifi") {
    iniciarComunicacao();
    Serial.println(wifiEstaConectado() ? "[Wi-Fi] OK, IP: " + obterIPBibou()
                                     : "[Wi-Fi] Sem conexao. Acompanhe o status no serial.");
  } else if (comando == "diag:os") {
    if (wifiEstaConectado()) {
      Serial.println("[BIBOU OS] Use http://" + obterIPBibou() + " no BIBOU OS.");
      Serial.println("[BIBOU OS] Aguardando GET /ping, GET /status ou POST /comando.");
    } else {
      Serial.println("[BIBOU OS] Pendente: execute diag:wifi e aguarde o IP.");
    }
  } else if (comando == "diag:movimento") {
    Serial.println("[SIMULACAO] Envie motor:frente, motor:parar ou braco:acenar pelo serial ou BIBOU OS.");
    Serial.println("[SIMULACAO] Movimento: " + obterMovimento() + " | Bracos: " + obterAcaoBracos());
  } else if (comando.startsWith("diag:")) {
    Serial.println("[USB] Teste nao iniciado. Consulte diag:ajuda.");
  } else {
    return false;
  }
  return true;
}
#endif
