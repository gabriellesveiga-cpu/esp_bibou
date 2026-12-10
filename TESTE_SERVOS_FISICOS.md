# Teste supervisionado dos servos SG90

## Estado da integração no BIBOU OS

O controle dos três servos também está disponível no simulador virtual do BIBOU OS: canais 0 (braço esquerdo), 1 (braço direito) e 2 (cabeça horizontal), posição neutra, levantar/abaixar, acenar, gestos de conversa e dança. A simulação limita o modelo a 40–140 graus e move 1 grau a cada 20 ms. Esses valores são limites do simulador, não calibração mecânica dos SG90. A rota virtual exige sessão ativa e sequência crescente; modo físico é recusado. A parada interrompe a rampa no último estado simulado.

O perfil `integrado` compila explicitamente com `BIBOU_SERVOS_FISICOS=0` e `BIBOU_MICROFONE_FISICO=0`. A compilação não habilita pulsos. A futura validação de bancada continua sujeita à calibração local por canal, aprovação do professor e às condições elétricas abaixo.

O ambiente `teste_servos_fisicos` usa o PCA9685 em `0x40`, nos pinos registrados no projeto: SDA GPIO39 e SCL GPIO40. GPIO17/18 pertencem ao barramento do MPU. Os canais são 0 braço esquerdo, 1 braço direito e 2 cabeça.

No boot, o firmware não inicia I2C nem envia pulsos. A inicialização do PCA exige o comando explícito `diag:servos vcc-ok`; ela configura 50 Hz e não escreve nos canais. Sem calibração local aprovada, todos os comandos de movimento são bloqueados. Motores DC e áudio não fazem parte deste ambiente.

## Preparação e calibração

Antes de energizar V+ ou permitir qualquer movimento, o professor deve conferir em bancada: modelo e orientação do PCA9685; SDA/SCL e endereço `0x40`; VCC lógico e níveis de pull-up compatíveis com 3,3 V; polaridade e tensão da fonte externa dos servos; terra comum entre fonte, PCA e ESP32; capacidade de corrente da fonte; conectores e canal de cada servo; alinhamento dos braços e da cabeça; curso livre sem batentes, cabos ou estrutura prendendo o mecanismo; e um meio imediato de cortar V+ acessível ao operador. Comece com o mecanismo sem carga e, quando possível, com os braços desconectados da articulação. Mantenha motores DC e áudio desconectados/desabilitados.

O professor deve determinar separadamente, para cada canal, ângulos e largura de pulso mínimos/máximos medidos na montagem. Não há valores mecânicos presumidos no firmware. Somente após essa validação, copie `include/servos.local.example.h` para `include/servos.local.h` e preencha os macros de cada canal. Esse arquivo é ignorado pelo Git. Os limites físicos precisam ser estritos (`min < max`); compilação recusa valores inválidos.

## Compilar e carregar manualmente

Na raiz de `bibou_ESP`:

```powershell
python -m platformio run -e teste_servos_fisicos
python -m platformio run -e teste_servos_fisicos -t upload --upload-port COM3
python -m platformio device monitor --port COM3 --baud 115200 --eol LF
```

O segundo comando grava a placa e deve ser executado manualmente, somente após revisão supervisionada. A compilação normal sem `servos.local.h` produz um firmware que mantém movimento bloqueado.

## Comandos seriais

Depois de conectar o monitor, confirme o aviso de boot sem inicialização e consulte `status`. Com a fonte e a bancada verificadas pelo professor, envie `diag:servos vcc-ok` para conferir/inicializar o PCA sem pulsos de servo. Teste um canal por vez, informando somente ângulos dentro da faixa local aprovada:

```text
status
diag:servos vcc-ok
servo:canal0:<angulo_aprovado>   # braço esquerdo
servo:parar
servo:canal1:<angulo_aprovado>   # braço direito
servo:parar
servo:canal2:<angulo_aprovado>   # cabeça
servo:parar
```

O motor avança no máximo 1 grau a cada 20 ms. `servo:parar` ou `parar` cancela o alvo e mantém o último ângulo comandado; isso não corta a alimentação do servo. Se houver ruído de esforço, aquecimento, travamento ou movimento inesperado, corte fisicamente V+ imediatamente. O firmware físico rejeita coreografias e comandos que movimentariam vários canais.
