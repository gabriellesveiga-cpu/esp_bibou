# Diagnóstico Wi-Fi de bancada

O perfil `diagnostico_wifi` inicializa USB serial e rede. A consulta HTTP exige `X-Bibou-Key`. Ela devolve o último resultado em RAM e não inicializa, repete ou arma testes de hardware. O firmware não vincula os módulos de motores, servos, tela, áudio I²S ou microfone. A API do BIBOU OS opera em modo somente leitura da ESP32 com `-Modo diagnostico`. Controle virtual continua independente.

## Conferência da montagem

| Circuito | GPIOs no projeto | Comportamento neste perfil |
| --- | --- | --- |
| MPU6050 ou MPU6500 | SDA 17, SCL 18, endereços 0x68/0x69 | Sondagem após confirmação serial. Identifica o modelo e lê aceleração, giroscópio e temperatura se o sensor estiver acordado. |
| PCA9685 | SDA 39, SCL 40, endereço esperado 0x40 | Barramento só é sondado após confirmação serial. Lê MODE1 sem configurar PWM. Mantenha V+ de servos desligado. |
| TFT paralelo | CS 16, DC 13, RST 15, WR 12, D0 a D7 nos GPIOs 4 a 11 | Tela permanece desinicializada. |
| TFT SPI legado | SCK 18 compartilha pino com MPU, GPIO 23 indisponível e GPIOs 4/5 colidem com o paralelo | Mantido fora deste perfil. |
| MAX98357A | GPIOs 14, 21 e 47 | I²S TX permanece desligado. |
| Microfone | Pinagem/canal e ligações pendentes | I²S RX permanece desligado mesmo com cabeçalho local presente. |
| TB6612FNG e motores | Mapa local dependente da montagem | Nenhuma saída é configurada. Mantenha VM desligado e STBY baixo por hardware. |
| USB e JTAG | USB em GPIO 19/20. GPIO 39/40 também são JTAG externo. | Use a serial USB em COM3. Desconecte o JTAG externo antes de testar o PCA. |
| Energia e base | Sem telemetria física neste perfil | Exibidas como não medidas ou não testadas. |

Antes de sondar o MPU, confira com o responsável VCC conforme o módulo, GND comum, continuidade SDA/SCL nos GPIOs 17/18, pull-ups para lógica de 3,3 V e estado de AD0. Faça a mesma conferência para o barramento independente do PCA. Revise [a pinagem registrada](PINAGEM_FINAL.md).

## Compilar e validar na bancada

Na pasta `bibou_ESP`, confirme a configuração local ignorada `include/wifi_config.local.h` com rede privada, senha e chave próprias. Guarde os binários localmente. A ausência de rede ou chave válida desliga o HTTP e preserva a serial.

```powershell
python -m platformio run -e diagnostico_wifi -e integrado -e teste_tela -e teste_mpu -e teste_pca -e teste_servidor
python -m platformio device list
```

Somente após aprovação na bancada e conferência da COM3, grave manualmente o ambiente `diagnostico_wifi` e abra o monitor. A linha com `-t upload` grava a placa.

```powershell
python -m platformio run -e diagnostico_wifi -t upload --upload-port COM3
python -m platformio device monitor --port COM3 --baud 115200 --eol LF
```

O IP aparece na mensagem `[DIAG] IP:` e no campo `diagnostico.ip` de `diag:status`. Sem conexão, o campo contém `null`. Use `diag:status` também para verificar que ambos os barramentos aguardam autorização. Após conferir a ligação e a alimentação de cada barramento, digite seu comando respectivo. Cada comando coleta uma amostra. O reset apaga os resultados.

```text
diag:i2c mpu vcc-ok
diag:i2c pca vcc-ok
diag:status
```

- `linha_baixa` indica SDA ou SCL em nível baixo antes de iniciar a sondagem. Confira a linha indicada, os pull-ups, curto, alimentação e terra.
- `sem_resposta` significa que nenhum endereço deu ACK. `erro_i2c` e `limite_tempo` podem apresentar uma lista parcial. O diagnóstico mostra o código Wire e o endereço de erro quando disponíveis.
- O endereço depende de AD0. O registro WHO_AM_I vale 0x68 no MPU6050 e 0x70 no MPU6500, tanto em 0x68 quanto em 0x69. A temperatura é a do chip e usa a conversão do modelo. Os eixos são contagens brutas com sinal. [Mapa MPU6050](https://invensense.tdk.com/wp-content/uploads/2015/02/MPU-6000-Register-Map.pdf) · [Mapa MPU6500](https://www.ic-components.se/files/5b/MPU-6500.pdf) · [Especificação de temperatura MPU6500](https://file01.andesource.com/dkpdf/MPU-6500_002.pdf#page=10)
- Na PCA9685, uma leitura de MODE1 em 0x40 indica acesso ao registrador, sem identificar inequivocamente o componente. 0x70 pode ser o endereço coletivo quando o bit ALLCALL está ligado. [Datasheet NXP](https://www.nxp.com/docs/en/data-sheet/PCA9685.pdf)

## Consultar pela rede

Na raiz que contém os dois repositórios, preencha o IP privado exibido no monitor e informe a chave sem eco. Use a mesma rede privada da placa. HTTP transmite o cabeçalho sem criptografia.

```powershell
$env:BIBOU_ESP32_IP = Read-Host 'IPv4 privado da ESP32'
$chaveSegura = Read-Host 'Chave HTTP local' -AsSecureString
$env:BIBOU_ESP32_CHAVE = ([pscredential]::new('BIBOU', $chaveSegura)).GetNetworkCredential().Password
Remove-Variable chaveSegura
try {
    $url = "http://$env:BIBOU_ESP32_IP"
    curl.exe -s -o NUL -w "%{http_code}" "$url/status"  # Deve retornar 401.
    $cabecalho = @{'X-Bibou-Key' = $env:BIBOU_ESP32_CHAVE}
    Invoke-RestMethod "$url/status" -Headers $cabecalho | ConvertTo-Json -Depth 8
    try {
        Invoke-RestMethod "$url/comando" -Method Post -Headers $cabecalho -Body @{comando = 'teste-bloqueio'}
        throw 'O perfil de diagnóstico aceitou um POST inesperado.'
    } catch {
        if (-not $_.Exception.Response -or [int]$_.Exception.Response.StatusCode -ne 403) { throw }
        'POST bloqueado (403)'
    }
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\iniciar-bibou.ps1 -Modo diagnostico
} finally {
    Remove-Variable cabecalho -ErrorAction SilentlyContinue
    Remove-Item Env:BIBOU_ESP32_CHAVE,Env:BIBOU_ESP32_IP -ErrorAction SilentlyContinue
}
```

Com a API em execução, abra **Configurações → Diagnóstico do BIBOU → Atualizar diagnóstico**. Alternativamente, em outro terminal, consulte `Invoke-RestMethod http://127.0.0.1:5002/api/esp32/status | ConvertTo-Json -Depth 8`. A chave fica no backend. A atualização lê o resultado existente. Repita o comando serial autorizado para gerar uma amostra depois de corrigir uma ligação.

No firmware `integrado`, `diag:mpu vcc-ok` coleta a amostra após confirmação local e pode tirar um sensor reconhecido de sleep. `diag:status` mostra IP e amostra e `GET /status` a publica no campo `imu`, separado dos sensores simulados usados pelo controle. No perfil `diagnostico_wifi`, o estado `em_sleep` preserva a configuração da placa e não gera uma amostra fictícia. A leitura só ocorre em resposta ao comando serial, em ambos os perfis.

## Testes sem placa

```powershell
# Na pasta bibou_ESP
..\Bibo-rob-\.venv\Scripts\python.exe -B -m unittest discover -s test
Set-Location ..\Bibo-rob-
.\.venv\Scripts\python.exe -B -m unittest discover -s tests
node --test (Get-ChildItem tests -Filter *.test.cjs).FullName
```

Na pasta `bibou_ESP`, execute as verificações de identidade, números com sinal, temperatura e modo de energia com o compilador do PlatformIO. Ajuste `$core` se o PlatformIO estiver instalado em outra pasta.

```powershell
$core = if ($env:PLATFORMIO_CORE_DIR) { $env:PLATFORMIO_CORE_DIR } else { Join-Path $env:USERPROFILE '.platformio' }
$compilador = Join-Path $core 'packages/toolchain-xtensa-esp32s3/bin/xtensa-esp32s3-elf-g++.exe'
& $compilador -std=c++11 -Wall -Wextra -Iinclude -fsyntax-only test/mpu_constexpr.cpp
```
