# Teste independente da TFT

O ambiente `teste_tft_id` usa USB serial e o barramento paralelo de 8 bits já registrado. A pinagem continua D0–D7 em GPIO4–11, WR em GPIO12, RS/DC em GPIO13, RST em GPIO15 e CS em GPIO16. RD permanece no nível alto da montagem e nenhum GPIO é atribuído a ele. No boot o programa só abre a serial. O perfil isola os testes do Wi-Fi, do BIBOU OS, dos motores, dos servos, do microfone e do alto-falante.

## Compilação e uso em bancada

No PowerShell, na raiz de `bibou_ESP`:

```powershell
$env:PLATFORMIO_BUILD_DIR = Join-Path $PWD '.pio/build-tft-id'
python -m platformio run -e teste_tft_id
python -m platformio device list
```

A pasta de build separada preserva os binários dos outros ambientes. A gravação é manual e substitui temporariamente o firmware que estiver instalado na placa de teste. Para manter a placa integrada disponível, use uma ESP32 de bancada com a mesma pinagem. Após aprovação e conferência da porta, execute manualmente no mesmo terminal:

```powershell
python -m platformio run -e teste_tft_id -t upload --upload-port COM3
python -m platformio device monitor --port COM3 --baud 115200 --eol LF
```

No monitor, envie um comando por linha. Aguarde o fim de cada ensaio antes de enviar o próximo.

```text
diag:tft bus
diag:tft id
diag:tft cores ili9341
diag:tft cores ili9340
diag:tft cores ili9325
diag:tft cores ili9486
diag:tft cores hx8347-d
diag:tft cores st7789
```

- **Barramento.** O painel fica em reset. Após a configuração dos pinos, CS e WR permanecem altos e D0 a D7 sobem uma linha por vez por um segundo. No conector, espere `01 02 04 08 10 20 40 80`. Ao final, as oito linhas voltam para baixo e o painel fica em reset até o próximo ensaio de cores.
- **Identificação.** O comando informa que a leitura está bloqueada e retorna sem tocar nos GPIOs. A montagem continua com RD em alto. Para habilitar a leitura numa revisão futura, valide um circuito que permita pulsar RD com segurança e confirme que o módulo consegue devolver dados por D0–D7.
- **Cores.** Cada comando seleciona apenas o perfil informado e faz reset de hardware no GPIO15 antes de inicializar. O ciclo imprime o nome do perfil e os valores RGB565 de preto, vermelho, verde, azul e branco, com 3,5 s após cada preenchimento. O último quadro permanece visível até o próximo ensaio. ILI9486 usa a janela nominal de 320 × 480 e ST7789 usa 240 × 320 com deslocamentos zero. Um ciclo visível é evidência de compatibilidade com a sequência ensaiada. A identificação eletrônica continua pendente.

Anote as cores efetivamente exibidas e se elas preenchem a área visível. Se todos os perfis permanecerem brancos, use a captura do teste de barramento para conferir a continuidade e a ordem dos fios. As sequências ILI9340 e ILI9325 usam como referência os perfis Adafruit correspondentes. [ILI9340](https://github.com/adafruit/Adafruit_ILI9340/blob/master/Adafruit_ILI9340.cpp) · [ILI932x](https://github.com/adafruit/TFTLCD-Library/blob/master/Adafruit_TFTLCD.cpp)
