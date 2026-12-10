# Pinagem final do BIBOU

Os números abaixo foram conferidos no código. A montagem, a revisão da placa e a alimentação permanecem pendentes de verificação em bancada.

| Componente | Conexões registradas no código | Situação |
| --- | --- | --- |
| ESP32-S3 | Perfil DevKitC-1, USB CDC a 115200, flash 16 MB e perfil sem PSRAM | O diagnóstico fornecido reportou 16 MiB de flash e PSRAM=0. Conferir a etiqueta do módulo e confirmar o boot após a validação supervisionada. Preservar GPIO19/20 para USB nativo. |
| ILI9341 paralelo | CS 16, DC/RS 13, RST 15, WR 12, D0–D7 em 4–11 | Confirmar interface de 8 bits, RD e alimentação do módulo e do backlight. Inicialização por comando serial. |
| ILI9341 SPI legado | CS 5, DC 2, RST 4, SCK 18, MOSI 23 | Mapa preservado e desabilitado. GPIO23 não existe no ESP32-S3. GPIO18 colide com SCL do MPU6050 e GPIO4/5 colidem com o mapa paralelo. |
| MPU6050/MPU6500 | SDA 17, SCL 18, endereço 0x68 ou 0x69 | Conferir AD0, alimentação e pull-ups compatíveis com lógica de 3,3 V. O teste de bancada reportado encontrou WHO_AM_I 0x70 em 0x68, compatível com MPU6500. |
| PCA9685 | SDA 39, SCL 40, endereço esperado 0x40 | Conferir endereço, alimentação lógica VCC e pull-ups. GPIO39/40 também são sinais JTAG externos. |
| Três servos | PCA canais 0 esquerdo, 1 direito, 2 cabeça | Confirmar polaridade, fonte V+ separada com terra comum, corrente e curso mecânico. O teste físico inicializa os três em 90°. |
| TB6612FNG | STBY, AIN1/2, BIN1/2, PWMA/B sem GPIO atribuído | Confirmar VCC, VM, terra comum e STBY mantido baixo por hardware enquanto a placa reinicia. Só depois criar o arquivo local de pinagem. |
| Dois motores DC | Lado esquerdo em A e direito em B, conforme lógica do teste | Confirmar saídas AO1/AO2 e BO1/BO2 da placa, polaridade, corrente e alimentação, com rodas suspensas no ensaio. |
| MAX98357A | DIN 14, BCLK 21, LRC/WS 47 | Conferir alimentação e configuração do módulo. Ligar o alto-falante aos dois terminais de saída do amplificador. Teste emite um tom curto sob comando serial. |
| Microfone I2S | BCLK, WS, DOUT e seleção L/R pendentes | O teste espera um microfone PCM I2S, com slots de 32 bits. Confirmar modelo, alimentação, canal e GPIOs antes de configurar. O integrado reserva os pinos já usados pelos demais módulos. |
| LED RGB da placa | Variante Arduino GPIO48, revisão v1.1 indicada no projeto GPIO38 | Conferir a revisão antes de gravar o ambiente opcional. |

Considere os GPIOs de boot/strapping, flash e PSRAM, USB, UART e JTAG ao aprovar um novo mapa. Compare qualquer pinagem local com todos os periféricos já conectados. O firmware integrado mantém os motores e os braços em simulação e tem diagnósticos seriais separados para a tela, o MPU, o PCA e o áudio. O microfone e o TB6612FNG continuam bloqueados sem configuração local.

Referências da placa e das funções de GPIO. [DevKitC-1 v1.1](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html) · [GPIO do ESP32-S3](https://docs.espressif.com/projects/esp-idf/en/v5.3/esp32s3/api-reference/peripherals/gpio.html)
