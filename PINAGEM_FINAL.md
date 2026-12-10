# Pinagem final do BIBOU

## Mapa instalado e mantido

| Componente | Conexoes registradas | Estado no firmware integrado |
| --- | --- | --- |
| ESP32-S3-WROOM-1 N16R8 | Flash 16 MB, PSRAM Octal 8 MB | PlatformIO usa `qio_opi`, flash 16 MB e particoes 16 MB. Confirmar no proximo boot que `ESP.getPsramSize()` reporta 8 MB. |
| TFT ILI9341 paralelo | CS 16, DC/RS 13, RST 15, WR 12, D0-D7 em GPIO 4-11, RD mantido alto fora da ESP32 | Driver ILI9341 e reset aprovados. O perfil `bancada_rosto_http` inicializa a tela no boot sem monitor serial. |
| MPU6500 | SDA 17, SCL 18, endereco 0x68 | Modelo e WHO_AM_I foram validados fisicamente. No perfil integrado, a leitura detalhada continua disponivel pelo diagnostico serial; leituras gerais exibidas no status seguem simuladas. |
| PCA9685 | SDA 39, SCL 40, endereco 0x40; 0x70 pode ser ALLCALL | I2C validado. A leitura diagnostica de registradores permanece somente leitura e serial. |
| Servos | PCA9685 canais 0 esquerdo, 1 direito, 2 cabeca | Comandos e sequencias existem em simulacao. Saidas fisicas continuam bloqueadas. |
| MAX98357A | DIN 14, BCLK 21, WS/LRC 47 | Audio I2S por HTTP autenticado, preparado sob demanda. A reproducao fisica ainda requer teste supervisionado. |
| Microfone fisico | Desativado | Captura continua no computador. |
| TB6612FNG instalado | AIN1 1, AIN2 2, PWMA 38, BIN1 41, BIN2 42, PWMB 48, STBY 44 | Driver permanece bloqueado no firmware integrado. GPIO38/48 sao reservados por conflito com LED RGB/revisao da placa; GPIO44 conflita com RX/UART e e recusado pelo validador. GPIO41/42 podem substituir JTAG externo; USB nativo usa GPIO19/20. |
| Motores DC | TB6612FNG canais A e B | Sem saidas fisicas no perfil integrado. O ensaio de bancada recusa a pinagem instalada em conflito. |
| GPIO 33-37 | Nenhum componente do BIBOU | Reservados pela flash/PSRAM Octal do modulo N16R8. O validador tambem rejeita GPIO22-37. |

## Boot, USB e comunicacao

O firmware inicia a TFT aprovada automaticamente no perfil HTTP de rosto. Wi-Fi usa credenciais locais em `include/wifi_config.local.h`, arquivo ignorado pelo Git; o fallback versionado fica vazio. O firmware ativa `WiFi.setAutoReconnect(true)` e tenta reconectar a cada 10 segundos. O servidor HTTP autenticado fica na porta 80 e atende status, expressoes de rosto e audio.

O BIBOU OS apresenta no diagnostico os estados reportados pelo perfil: tela inicializada, audio habilitado sob demanda, MPU/PCA com diagnostico serial, sensores gerais simulados, microfone bloqueado e servos/motores bloqueados. USB/serial continua necessario para diagnosticos detalhados de MPU/PCA e para atualizacao do firmware, nao para iniciar rosto e Wi-Fi.

## Protecoes e pendencias de bancada

- Nao usar GPIO35, GPIO36 ou GPIO37 para qualquer sinal externo no N16R8.
- Nao criar `include/tb6612.local.h` com a pinagem conectada. GPIO38/48 e 44 conflitam com sinais reservados; a funcao de armar o driver deve continuar recusando a configuracao.
- Manter a alimentacao VM dos motores desligada. Validar pull-down fisico em STBY, alimentacao, GND comum, corrente e rodas suspensas antes de qualquer ensaio futuro.
- Manter V+ dos servos desligado ate calibrar limites mecanicos, pulsos e fonte. O perfil final define `BIBOU_SERVOS_FISICOS=0`.
- Testar o MAX98357A por voz real depois da gravacao e confirmar audibilidade, interrupcao e recuperacao de Wi-Fi.
- Confirmar no boot `flash=16777216` e `PSRAM=8388608`; o diagnostico antigo com PSRAM=0 foi produzido com modo QSPI e nao confirma o SKU N16R8.

O perfil HTTP integrado nao inicializa servos, motores ou microfone. Nenhum teste de software substitui a validacao eletrica ou mecanica supervisionada.
