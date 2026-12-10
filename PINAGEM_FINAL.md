# Pinagem final do BIBOU

## Mapa instalado e mantido

| Componente | Conexoes registradas | Estado no firmware integrado |
| --- | --- | --- |
| ESP32-S3-WROOM-1 N16R8 | Flash 16 MB, PSRAM Octal 8 MB | PlatformIO usa `qio_opi`, flash 16 MB e particoes 16 MB. Confirmar no proximo boot que `ESP.getPsramSize()` reporta 8 MB. |
| TFT ILI9341 paralelo | CS 16, DC/RS 13, RST 15, WR 12, D0-D7 em GPIO 4-11, RD mantido alto fora da ESP32 | Driver ILI9341 e reset aprovados. O perfil `bancada_rosto_http` inicializa a tela no boot sem monitor serial. |
| MPU6500 | SDA 17, SCL 18, endereco 0x68 | Modelo e WHO_AM_I foram validados fisicamente. No perfil integrado, a leitura detalhada continua disponivel pelo diagnostico serial; leituras gerais exibidas no status seguem simuladas. |
| PCA9685 | SDA 39, SCL 40, endereco 0x40; 0x70 pode ser ALLCALL | I2C validado. A leitura diagnostica de registradores permanece somente leitura e serial. |
| Servos | PCA9685 canais 0 esquerdo, 1 direito, 2 cabeca | Comandos e sequencias existem em simulacao. Controle fisico pela serial depende de calibracao aprovada e armamento explicito. |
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
- Manter ausente `include/tb6612-integrado.local.h` até a aprovação do mapa proposto e da montagem. A pinagem instalada continua imprópria para armar.
- Manter a alimentacao VM dos motores desligada. Validar pull-down fisico em STBY, alimentacao, GND comum, corrente e rodas suspensas antes de qualquer ensaio futuro.
- Manter V+ dos servos desligado ate calibrar limites mecanicos, pulsos e fonte. O perfil final inicia desarmado e exige calibracao local aprovada para armar pela serial.
- Testar o MAX98357A por voz real depois da gravacao e confirmar audibilidade, interrupcao e recuperacao de Wi-Fi.
- Confirmar no boot `flash=16777216` e `PSRAM=8388608`; o diagnostico antigo com PSRAM=0 foi produzido com modo QSPI e nao confirma o SKU N16R8.

No boot, o perfil HTTP inicia com servos desarmados e mantem motores e microfone bloqueados. Nenhum teste de software substitui a validacao eletrica ou mecanica supervisionada.

## Mapa proposto do TB6612FNG para o firmware definitivo

| Sinal | Montagem registrada | Proposta |
| --- | --- | --- |
| STBY | GPIO44 | GPIO42, com pull-down externo verificado |
| PWMA | GPIO38 | GPIO2 |
| PWMB | GPIO48 | GPIO41 |
| AIN1 | GPIO1 | GPIO1 |
| AIN2 | GPIO2 | PCA9685 canal 3 |
| BIN1 | GPIO41 | PCA9685 canal 4 |
| BIN2 | GPIO42 | PCA9685 canal 5 |

Com GPIO44 reservado à UART0 e GPIO38/48 reservados à compatibilidade com as duas revisões do LED RGB, os quatro GPIOs diretos disponíveis já estão ocupados. O mapa move os três sinais em conflito e três sinais de direção. Os motores mantêm suas saídas A/B e o PCA preserva os canais 0–2 dos servos. As saídas dos canais 3–5 são estáticas e o driver de motores não reconfigura o prescaler.

Mantenha VM desligado durante a revisão. Antes da aprovação, confira a revisão da ESP32, o mapa com continuidade, o terra comum, as alimentações e níveis lógicos, o estado de OE e o nível real das saídas do PCA, a corrente dos motores e o corte independente de VM. Confirme STBY baixo durante energização, reset e perda de I²C. A simulação do canal 3 como STBY representa outro arranjo e não valida o circuito real. Faça o primeiro ensaio supervisionado com rodas suspensas.

### Firmware e ensaio supervisionado

Depois das aprovações elétrica e mecânica, registre o mapa em `include/tb6612-integrado.local.h` a partir do modelo e coloque as calibrações aprovadas em `include/servos.local.h`. Compile `bancada_rosto_http` com ambos os arquivos para uma única gravação definitiva. O perfil separado `teste_tb6612` mantém o mapa legado de GPIOs diretos e não é necessário para esse ensaio.

- `diag:tb6612 status` consulta o estado pela serial. O HTTP mantém o contrato do rosto e do BIBOU OS.
- `diag:tb6612 vcc-ok` arma em standby, com PWM zero. Para o ensaio aprovado, configure `velocidade:<percentual aprovado>` e use `motor:fisico:<movimento>` pela serial. Um novo ajuste de velocidade diferente de zero é aplicado no próximo comando de movimento.
- `motor:fisico:parar` baixa STBY e zera PWM. `diag:tb6612 desarmar` bloqueia novos movimentos até outro armamento. Emergência, perda de Wi-Fi, expiração do comando e falhas detectadas de direção no PCA também desarmam. O corte físico de VM continua disponível se o firmware travar.
- Um temporizador do ESP32 baixa STBY no vencimento do comando mesmo quando o laço principal aguarda um bloco HTTP de áudio. A tarefa de áudio usa I²S0, reservado ao áudio HTTP nesse perfil. O teste de tom serial continua disponível no perfil dedicado.
- Arme os servos antes dos motores se ambos precisarem estar disponíveis. Armar os servos configura a frequência global do PCA, por isso essa operação desarma os motores primeiro. O diagnóstico somente leitura do PCA requer ambos desarmados.
