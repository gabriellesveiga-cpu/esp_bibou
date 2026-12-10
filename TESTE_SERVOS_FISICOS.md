# Teste supervisionado dos servos SG90

## Estado da integração no BIBOU OS

O controle dos três servos também está disponível no simulador virtual do BIBOU OS: canais 0 (braço esquerdo), 1 (braço direito) e 2 (cabeça horizontal), posição neutra, levantar/abaixar, acenar, gestos de conversa e dança. A simulação limita o modelo a 40–140 graus e move 1 grau a cada 20 ms. Esses valores são limites do simulador, não calibração mecânica dos SG90. A rota virtual exige sessão ativa e sequência crescente; modo físico é recusado. A parada interrompe a rampa no último estado simulado.

O perfil `integrado` compila explicitamente com `BIBOU_SERVOS_FISICOS=0` e `BIBOU_MICROFONE_FISICO=0`. A compilação não habilita pulsos. A futura validação de bancada continua sujeita à calibração local por canal, aprovação do professor e às condições elétricas abaixo.

O ambiente `teste_servos_fisicos` usa o PCA9685 em `0x40`, nos pinos registrados no projeto: SDA GPIO39 e SCL GPIO40. GPIO17/18 pertencem ao barramento do MPU. Os canais são 0 braço esquerdo, 1 braço direito e 2 cabeça.

No boot, o firmware não inicia I2C nem envia pulsos. A inicialização do PCA exige o comando explícito `diag:servos vcc-ok`; ela configura 50 Hz e não escreve nos canais. Sem calibração local aprovada, todos os comandos de movimento são bloqueados. Motores DC e áudio não fazem parte deste ambiente.

## Preparação e calibração

Antes de energizar V+ ou permitir qualquer movimento, o professor deve conferir em bancada: modelo e orientação do PCA9685; SDA/SCL e endereço `0x40`; VCC lógico e níveis de pull-up compatíveis com 3,3 V; polaridade e tensão da fonte externa dos servos; terra comum entre fonte, PCA e ESP32; capacidade de corrente da fonte; conectores e canal de cada servo; alinhamento dos braços e da cabeça; curso livre sem batentes, cabos ou estrutura prendendo o mecanismo; e um meio imediato de cortar V+ acessível ao operador. Comece com o mecanismo sem carga e, quando possível, com os braços desconectados da articulação. Mantenha motores DC e áudio desconectados/desabilitados.

O professor deve determinar separadamente, para cada canal, ângulos e largura de pulso mínimos/máximos medidos na montagem. Não há valores mecânicos presumidos no firmware. Somente após essa validação, copie `include/servos.local.example.h` para `include/servos.local.h` e preencha, para cada canal, os limites em graus e microssegundos e o ângulo seguro do primeiro pulso. A posição física deve ser preparada e conferida pelo supervisor antes do primeiro pulso, pois o software trabalha com ângulos comandados. Esse arquivo é ignorado pelo Git. Os limites físicos precisam ser estritos (`min < max`); compilação recusa valores inválidos.

## Compilar e carregar manualmente

Na raiz de `bibou_ESP`:

```powershell
python -m platformio run -e teste_servos_fisicos
python -m platformio run -e teste_servos_fisicos -t upload --upload-port COM3
python -m platformio device monitor --port COM3 --baud 115200 --eol LF
```

O segundo comando grava a placa e deve ser executado manualmente, somente após revisão supervisionada. A compilação normal sem `servos.local.h` produz um firmware que mantém movimento bloqueado.

## Comandos seriais

O perfil definitivo `bancada_rosto_http` usa os mesmos comandos de bancada na serial. O HTTP do rosto e a comunicação com o BIBOU OS seguem com as rotas existentes. Use `diag:pca vcc-ok` com os servos desarmados e V+ desligado para a leitura diagnóstica do PCA. Depois de validar a montagem e registrar a calibração, compile o perfil definitivo uma vez. Se esse perfil estiver instalado, a sequência de ensaio abaixo dispensa gravar o perfil de bancada.

1. Com V+ desligado, deixe conectado apenas o servo a ensaiar. Verifique a posição inicial e envie `diag:servos vcc-ok`. Confirme as três saídas desligadas antes de energizar V+.
2. Com a bancada liberada pelo supervisor, use `servo:iniciar:0`, `servo:iniciar:1` ou `servo:iniciar:2` para aplicar o primeiro pulso do canal escolhido no ângulo inicial calibrado. Confirme que o servo estabilizou antes de enviar o alvo.
3. Use `servo:canal0:<graus>`, `servo:canal1:<graus>` ou `servo:canal2:<graus>`, conforme o canal ativo. A rampa comanda 1 grau por atualização, com intervalo mínimo de 20 ms. `servo:status` informa o estado e os ângulos comandados.
4. `servo:parar` cancela o alvo e mantém o último pulso. `servo:desarmar` cancela o alvo e solicita FULL_OFF nos três canais. Para trocar de servo, desligue V+, desarme e repita a sequência.
5. Em falha de I²C ou movimento inesperado, corte fisicamente V+. O PCA pode conservar a saída se a comunicação com a ESP32 falhar. Após reset ou perda de comunicação, mantenha V+ desligado até confirmar novamente as saídas.
