
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>

#include "wifi_config.h"
#include "comunicacao.h"
#include "rostinho.h"
#include "expressoes.h"
#include "motores.h"
#include "bracos.h"
#include "sensores.h"
#include "energia.h"
#include "seguranca.h"
#include "base_carregamento.h"
#include "perifericos.h"
#include "audio_wifi.h"

// =====================================
// BIBOU - COMUNICACAO COM BIBOU OS
// =====================================

static WebServer servidor(80);

static unsigned long ultimaTentativaWiFi = 0;
static bool servidorIniciado = false;

static const unsigned long INTERVALO_WIFI = 10000;

#ifdef BIBOU_AUDIO_FISICO
static bool audioBlocoAutorizado = false;
static bool audioBlocoPreparado = false;
static bool audioBlocoComErro = false;
static bool audioBlocoCheio = false;
static String audioBlocoSessao;
static uint32_t audioBlocoSequencia = 0;
static size_t audioBlocoTamanho = 0;
static constexpr unsigned long TIMEOUT_CORPO_AUDIO_MS = 12000;

static bool chaveAudioValida() {
  const String chave = servidor.header("X-Bibou-Key");
  return chave.length() && chave == CHAVE_API &&
         chave != "SUA_CHAVE_PRIVADA_LONGA_E_ALEATORIA" &&
         chave != "COLOQUE_UMA_CHAVE_LONGA_E_ALEATORIA";
}

static void receberBlocoAudio() {
  HTTPRaw& bruto = servidor.raw();
  if (bruto.status == RAW_START) {
    servidor.client().setTimeout(TIMEOUT_CORPO_AUDIO_MS);
    audioBlocoAutorizado = chaveAudioValida();
    audioBlocoPreparado = audioBlocoComErro = audioBlocoCheio = false;
    const int tamanhoDeclarado = servidor.clientContentLength();
    audioBlocoTamanho = tamanhoDeclarado > 0 ? static_cast<size_t>(tamanhoDeclarado) : 0;
    audioBlocoSessao = servidor.header("X-Bibou-Audio-Session");
    const String sequencia = servidor.header("X-Bibou-Audio-Seq");
    audioBlocoSequencia = sequencia.toInt();
    if (!audioBlocoAutorizado) {
      Serial.println("[AUDIO] etapa=autenticacao falha=chave_invalida");
      return;
    }
    bool sequenciaNumerica = sequencia.length() > 0 && sequencia.length() <= 3;
    for (unsigned int i = 0; i < sequencia.length(); ++i) {
      if (sequencia[i] < '0' || sequencia[i] > '9') sequenciaNumerica = false;
    }
    if (!sequenciaNumerica || audioBlocoSequencia > 511 || !audioBlocoTamanho ||
        audioBlocoTamanho > 8192 || (audioBlocoTamanho & 1)) {
      audioBlocoComErro = true;
      Serial.printf("[AUDIO] etapa=validacao_bloco falha=seq_ou_tamanho seq=%lu bytes=%u\n",
                    static_cast<unsigned long>(audioBlocoSequencia), static_cast<unsigned int>(audioBlocoTamanho));
      return;
    }
    audioBlocoPreparado = audioWifiPrepararBloco(audioBlocoSessao, audioBlocoSequencia, audioBlocoTamanho);
    audioBlocoCheio = audioWifiBlocoBufferCheio();
    if (audioBlocoCheio) {
      Serial.printf("[AUDIO] etapa=buffer_pcm falha=buffer_sem_espaco seq=%lu bytes=%u\n",
                    static_cast<unsigned long>(audioBlocoSequencia), static_cast<unsigned int>(audioBlocoTamanho));
    } else if (audioBlocoPreparado) {
      Serial.printf("[AUDIO] etapa=bloco_inicio seq=%lu bytes=%u declarado=%d\n",
                    static_cast<unsigned long>(audioBlocoSequencia), static_cast<unsigned int>(audioBlocoTamanho),
                    tamanhoDeclarado);
    } else {
      Serial.printf("[AUDIO] etapa=validacao_bloco falha=sessao_ou_sequencia_invalida seq=%lu bytes=%u\n",
                    static_cast<unsigned long>(audioBlocoSequencia), static_cast<unsigned int>(audioBlocoTamanho));
    }
  } else if (bruto.status == RAW_WRITE) {
    if (audioBlocoPreparado && !audioWifiEscreverBloco(bruto.buf, bruto.currentSize)) {
      audioBlocoComErro = true;
      Serial.printf("[AUDIO] etapa=recepcao_http falha=ringbuffer bytes=%u\n",
                    static_cast<unsigned int>(bruto.currentSize));
    }
  } else if (bruto.status == RAW_END) {
    if (audioBlocoPreparado && !audioBlocoComErro && !audioWifiConcluirBloco()) audioBlocoComErro = true;
    if (audioBlocoComErro) Serial.printf("[AUDIO] etapa=recepcao_http falha=bloco_incompleto seq=%lu\n",
                                        static_cast<unsigned long>(audioBlocoSequencia));
    if (audioBlocoComErro && audioBlocoPreparado) audioWifiParar(audioBlocoSessao);
    audioWifiAbortarBloco();
  } else if (bruto.status == RAW_ABORTED) {
    Serial.printf("[AUDIO] etapa=recepcao_http falha=cliente_abortou seq=%lu recebido=%u esperado=%u estado=%s\n",
                  static_cast<unsigned long>(audioBlocoSequencia), static_cast<unsigned int>(bruto.totalSize),
                  static_cast<unsigned int>(audioBlocoTamanho), audioBlocoPreparado ? "preparado" : "recusado");
    if (audioBlocoPreparado) audioWifiParar(audioBlocoSessao);
    audioWifiAbortarBloco();
    audioBlocoComErro = true;
  }
}
#endif

// Funcao definida no main.cpp
extern void executarComando(String comando);

// =====================================
// FUNCOES AUXILIARES
// =====================================

String textoJSON(String texto) {
  String resultado = "";

  for (unsigned int i = 0; i < texto.length(); i++) {
    char c = texto[i];

    if (c == '"' || c == '\\') {
      resultado += '\\';
      resultado += c;
    }
    else if (c == '\n') {
      resultado += "\\n";
    }
    else if (c == '\r') {
      resultado += "\\r";
    }
    else if ((uint8_t)c >= 32) {
      resultado += c;
    }
  }

  return resultado;
}

String campoTexto(String nome, String valor) {
  return "\"" + nome + "\":\"" +
         textoJSON(valor) + "\"";
}

String campoBool(String nome, bool valor) {
  return "\"" + nome + "\":" +
         String(valor ? "true" : "false");
}

String campoNumero(String nome, float valor) {
  return "\"" + nome + "\":" +
         String(valor, 1);
}

// =====================================
// SEGURANCA DA API
// =====================================

bool autorizado() {
  String chave = servidor.header("X-Bibou-Key");

  return (
    chave.length() > 0 &&
    chave == CHAVE_API &&
    chave != "SUA_CHAVE_PRIVADA_LONGA_E_ALEATORIA" &&
    chave != "COLOQUE_UMA_CHAVE_LONGA_E_ALEATORIA"
  );
}

bool verificarAcesso() {
  if (autorizado()) {
    return true;
  }
#ifdef BIBOU_DIAGNOSTICO_USB
  Serial.println("[HTTP] Acesso recusado (401).");
#endif

  servidor.send(
    401,
    "application/json",
    "{\"erro\":\"Acesso nao autorizado\"}"
  );

  return false;
}

// =====================================
// CORS PARA DESENVOLVIMENTO LOCAL
// =====================================

bool origemPermitida(String origem) {
  if (origem.length() == 0) {
    return true;
  }

  // Somente desenvolvimento local no PC.
  return (
    origem.startsWith("http://localhost:") ||
    origem.startsWith("http://127.0.0.1:")
  );
}

void adicionarCORS() {
  String origem = servidor.header("Origin");

  if (
    origem.length() > 0 &&
    origemPermitida(origem)
  ) {
    servidor.sendHeader(
      "Access-Control-Allow-Origin",
      origem
    );

    servidor.sendHeader(
      "Vary",
      "Origin"
    );

    servidor.sendHeader(
      "Access-Control-Allow-Methods",
      "GET, POST, OPTIONS"
    );

    servidor.sendHeader(
      "Access-Control-Allow-Headers",
      "Content-Type, X-Bibou-Key"
    );
  }
}

// =====================================
// STATUS DO BIBOU
// =====================================

String gerarStatusJSON() {

  String json = "{";

  json += campoTexto("nome", "BIBOU") + ",";
  json += campoBool("online", true) + ",";
  json += "\"imu\":" + obterDiagnosticoMpuJSON() + ",";

  // WIFI
  json += "\"wifi\":{";
  json += campoBool(
    "conectado",
    wifiEstaConectado()
  ) + ",";
  json += campoTexto(
    "ip",
    obterIPBibou()
  );
  json += "},";

  // ROSTO
  json += campoTexto(
    "expressao",
    obterExpressao()
  ) + ",";
  json += campoBool("rosto_inicializado", rostoInicializado()) + ",";
#ifdef BIBOU_HTTP_SOMENTE_ROSTO
  json += campoBool("http_somente_rosto", true) + ",";
  json += "\"componentes_fisicos\":{";
  json += campoTexto("tela", rostoInicializado() ? "operacional" : "nao_inicializada") + ",";
#ifdef BIBOU_AUDIO_FISICO
  json += campoTexto("audio", "habilitado_sob_demanda") + ",";
#else
  json += campoTexto("audio", "bloqueado") + ",";
#endif
  json += campoTexto("mpu6500", "leitura_apenas_serial") + ",";
  json += campoTexto("pca9685", "leitura_apenas_serial") + ",";
  json += campoTexto("sensores_gerais", "simulados") + ",";
  json += campoTexto("servos", "bloqueados") + ",";
  json += campoTexto("motores", "bloqueados") + ",";
  json += campoTexto("microfone", "bloqueado");
  json += "},";
#endif

  // MOTORES
  json += "\"motores\":{";
  json += campoTexto(
    "movimento",
    obterMovimento()
  ) + ",";
  json += campoNumero(
    "velocidade",
    obterVelocidade()
  );
  json += "},";

  // BRACOS
  json += campoTexto(
    "bracos",
    obterAcaoBracos()
  ) + ",";

  // SENSORES
  json += "\"sensores\":{";
  json += campoBool("simulados", true) + ",";
  json += campoNumero(
    "distancia",
    obterDistancia()
  ) + ",";
  json += campoBool(
    "obstaculo",
    detectarObstaculo()
  ) + ",";
  json += campoNumero(
    "inclinacao",
    obterInclinacao()
  ) + ",";
  json += "\"encoder_esquerdo\":" +
          String(obterEncoderEsquerdo()) + ",";
  json += "\"encoder_direito\":" +
          String(obterEncoderDireito());
  json += "},";

  // ENERGIA
  json += "\"energia\":{";
  json += campoBool("simulada", true) + ",";
  json += campoNumero(
    "bateria",
    obterNivelBateria()
  ) + ",";
  json += campoBool(
    "carregando",
    estaCarregando()
  ) + ",";
  json += campoBool(
    "baixa",
    bateriaBaixa()
  ) + ",";
  json += campoBool(
    "critica",
    bateriaCritica()
  );
  json += "},";

  // SEGURANCA
  json += "\"seguranca\":{";
  json += campoBool(
    "emergencia",
    emergenciaAtiva()
  );
  json += "},";

  // BASE
  json += "\"base\":{";
  json += campoTexto(
    "estado",
    obterEstadoBase()
  ) + ",";
  json += campoBool(
    "retorno_ativo",
    retornoBaseAtivo()
  );
  json += "}";

  json += "}";

  return json;
}

// =====================================
// VALIDACAO DE COMANDOS
// =====================================

bool comandoPermitido(String comando) {

  comando.trim();
  comando.toLowerCase();

  // Comandos exatos: movimentos
  if (
    comando == "motor:frente" ||
    comando == "motor:tras" ||
    comando == "motor:esquerda" ||
    comando == "motor:direita" ||
    comando == "motor:parar"
  ) {
    return true;
  }

  if (comando.startsWith("rosto:")) {
    if (expressaoValida(comando.substring(6))) return true;
    if (comando == "rosto:piscar") return true;
    if (comando.startsWith("rosto:olhar:")) {
      const String direcao = comando.substring(sizeof("rosto:olhar:") - 1);
      return direcao == "centro" || direcao == "esquerda" || direcao == "direita" ||
             direcao == "cima" || direcao == "baixo";
    }
    return false;
  }

  // Bracos
  if (
    comando == "braco:acenar" ||
    comando == "braco:levantar" ||
    comando == "braco:abaixar" ||
    comando == "braco:abrir" ||
    comando == "braco:dancar" ||
    comando == "braco:parar"
  ) {
    return true;
  }

  // Velocidade
  if (comando.startsWith("velocidade:")) {

    String numero = comando.substring(11);

    if (numero.length() == 0) return false;

    for (unsigned int i = 0; i < numero.length(); i++) {
      if (!isDigit(numero[i])) return false;
    }

    return numero.toInt() <= 100;
  }

  // Seguranca
  if (comando == "emergencia") {
    return true;
  }

  // Base de carregamento
  if (
    comando == "base:retornar" ||
    comando == "base:cancelar"
  ) {
    return true;
  }

  return false;
}

// =====================================
// ROTAS HTTP
// =====================================

void configurarRotas() {

  const char* headers[] = {
    "X-Bibou-Key", "Origin",
#ifdef BIBOU_AUDIO_FISICO
    "X-Bibou-Audio-Session", "X-Bibou-Audio-Seq", "X-Bibou-Audio-Rate",
    "X-Bibou-Audio-Bytes", "X-Bibou-Audio-Volume"
#endif
  };

  servidor.collectHeaders(headers, sizeof(headers) / sizeof(headers[0]));

  // Teste de conexao
  servidor.on("/ping", HTTP_GET, []() {
#ifdef BIBOU_DIAGNOSTICO_USB
    Serial.println("[HTTP] GET /ping -> 200");
#endif

    adicionarCORS();

    servidor.send(
      200,
      "application/json",
      "{\"mensagem\":\"BIBOU ONLINE\"}"
    );
  });

  // Status completo
  servidor.on("/status", HTTP_GET, []() {

    adicionarCORS();

    if (!verificarAcesso()) return;
#ifdef BIBOU_DIAGNOSTICO_USB
    Serial.println("[HTTP] GET /status autenticado -> 200");
#endif

    servidor.send(
      200,
      "application/json",
      gerarStatusJSON()
    );
  });

#ifdef BIBOU_AUDIO_FISICO
  servidor.on("/audio/iniciar", HTTP_POST, []() {
    if (!verificarAcesso()) return;
    const String sessao = servidor.header("X-Bibou-Audio-Session");
    const String taxa = servidor.header("X-Bibou-Audio-Rate");
    const String bytes = servidor.header("X-Bibou-Audio-Bytes");
    const String volume = servidor.header("X-Bibou-Audio-Volume");
    if (!taxa.length() || !bytes.length() || !volume.length() ||
        !audioWifiIniciar(sessao, taxa.toInt(), bytes.toInt(), volume.toFloat())) {
      servidor.send(409, "application/json", audioWifiStatus());
      return;
    }
    servidor.send(200, "application/json", "{\"ok\":true}");
  });

  servidor.on("/audio/bloco", HTTP_POST,
    []() {
      if (!chaveAudioValida()) {
        servidor.send(401, "application/json", "{\"erro\":\"Nao autorizado\"}");
      } else if (audioBlocoCheio) {
        servidor.send(429, "application/json", audioWifiStatus());
      } else if (!audioBlocoPreparado || audioBlocoComErro) {
        servidor.send(400, "application/json",
                      "{\"estado\":\"falha\",\"etapa\":\"recepcao_http\",\"detalhe\":\"bloco_pcm_incompleto_ou_invalido\"}");
      } else {
        servidor.send(200, "application/json", "{\"ok\":true}");
      }
    },
    receberBlocoAudio
  );

  servidor.on("/audio/finalizar", HTTP_POST, []() {
    if (!verificarAcesso()) return;
    if (!audioWifiFinalizar(servidor.header("X-Bibou-Audio-Session"))) {
      servidor.send(409, "application/json", "{\"erro\":\"Audio incompleto ou sessao invalida\"}");
      return;
    }
    servidor.send(200, "application/json", "{\"ok\":true}");
  });

  servidor.on("/audio/status", HTTP_GET, []() {
    if (!verificarAcesso()) return;
    servidor.send(200, "application/json", audioWifiStatus());
  });

  servidor.on("/audio/parar", HTTP_POST, []() {
    if (!verificarAcesso()) return;
    const String sessao = servidor.header("X-Bibou-Audio-Session");
    if (!audioWifiParar(sessao)) {
      servidor.send(409, "application/json", "{\"erro\":\"Sessao de audio invalida\"}");
      return;
    }
    servidor.send(200, "application/json", "{\"ok\":true}");
  });
#endif

  // Enviar comando
  servidor.on("/comando", HTTP_POST, []() {

    adicionarCORS();

    if (!verificarAcesso()) return;

#ifdef BIBOU_HTTP_SOMENTE_LEITURA
    servidor.send(403, "application/json", "{\"erro\":\"Modo somente leitura\"}");
    return;
#endif
    String comando = servidor.arg("comando");

    comando.trim();
    comando.toLowerCase();

#ifdef BIBOU_HTTP_SOMENTE_ROSTO
    if (!comando.startsWith("rosto:")) {
      servidor.send(403, "application/json", "{\"erro\":\"Somente comandos de rosto\"}");
      return;
    }
    if (!rostoInicializado()) {
      servidor.send(409, "application/json", "{\"erro\":\"Tela ainda nao inicializada na bancada\"}");
      return;
    }
#endif

    if (!comandoPermitido(comando)) {
      servidor.send(
        400,
        "application/json",
        "{\"erro\":\"Comando invalido\"}"
      );
      return;
    }

#ifdef BIBOU_DIAGNOSTICO_USB
    Serial.println("[HTTP] POST /comando autenticado: " + comando);
#endif
    // Executa no main.cpp
    executarComando(comando);

    servidor.send(
      200,
      "application/json",
      gerarStatusJSON()
    );
  });

  // Preflight do navegador
  servidor.on("/comando", HTTP_OPTIONS, []() {

    String origem = servidor.header("Origin");

    if (!origemPermitida(origem)) {
      servidor.send(403);
      return;
    }

    adicionarCORS();
    servidor.send(204);
  });

  servidor.on("/status", HTTP_OPTIONS, []() {

    String origem = servidor.header("Origin");

    if (!origemPermitida(origem)) {
      servidor.send(403);
      return;
    }

    adicionarCORS();
    servidor.send(204);
  });

  servidor.onNotFound([]() {
    servidor.send(
      404,
      "application/json",
      "{\"erro\":\"Rota nao encontrada\"}"
    );
  });
}

// =====================================
// INICIAR COMUNICACAO
// =====================================

void iniciarComunicacao() {
  if (servidorIniciado) return;
  if (WIFI_CELULAR[0] == '\0') {
    Serial.println("[Wi-Fi] Configure include/wifi_config.local.h.");
    return;
  }

  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);

#ifndef BIBOU_WIFI_SEM_HTTP
  configurarRotas();
#endif

  Serial.println("Conectando ao hotspot do iPhone...");

  WiFi.begin(
    WIFI_CELULAR,
    SENHA_CELULAR
  );

#ifndef BIBOU_WIFI_SEM_HTTP
  servidor.begin();
  Serial.println("Servidor BIBOU preparado!");
#endif
  servidorIniciado = true;
}

// =====================================
// ATUALIZACAO
// =====================================

void atualizarComunicacao() {
  if (!servidorIniciado) return;

#if defined(BIBOU_DIAGNOSTICO_USB) || defined(BIBOU_WIFI_SEM_HTTP) || defined(BIBOU_HTTP_SOMENTE_LEITURA)
  static int ultimoStatus = -1;
  const int status = WiFi.status();
  if (status != ultimoStatus) {
    ultimoStatus = status;
    Serial.printf("[Wi-Fi] Status %d, IP: %s\n", status, obterIPBibou().c_str());
  }
#endif

#ifndef BIBOU_WIFI_SEM_HTTP
  servidor.handleClient();
#endif

  unsigned long agora = millis();

  if (
    WiFi.status() != WL_CONNECTED &&
    agora - ultimaTentativaWiFi >= INTERVALO_WIFI
  ) {

    ultimaTentativaWiFi = agora;

    Serial.println("Tentando reconectar Wi-Fi...");

    WiFi.reconnect();
  }
}

// =====================================
// CONSULTAS
// =====================================

bool wifiEstaConectado() {
  return WiFi.status() == WL_CONNECTED;
}

String obterIPBibou() {

  if (!wifiEstaConectado()) {
    return "";
  }

  return WiFi.localIP().toString();
}
