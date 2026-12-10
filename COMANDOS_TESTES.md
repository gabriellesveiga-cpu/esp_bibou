# Comandos de teste do BIBOU

Execute no PowerShell na raiz de `bibou_ESP`.

```powershell
python -m platformio --version
python -m platformio run -e esp32s3 -e integrado -e teste_esp32s3 -e teste_tela -e teste_expressoes -e rostinho -e diagnostico_usb -e teste_rgb -e teste_pca -e teste_servos -e teste_servos_fisicos -e teste_motores -e teste_tb6612 -e teste_mpu -e teste_max98357a -e teste_microfone -e teste_wifi -e teste_servidor -e bancada_rosto_http
```

## Bancada supervisionada

Para consultar dois barramentos I²C via Wi-Fi sem inicializar tela, servos, motores ou I²S, use o perfil [diagnostico_wifi](DIAGNOSTICO_WIFI.md).

Confira primeiro se o módulo instalado corresponde ao perfil de 16 MB documentado em [PINAGEM_FINAL.md](PINAGEM_FINAL.md). Com a montagem e a alimentação conferidas com o professor ou responsável, escolha um ambiente por vez. Substitua `COMx` pela porta listada. O comando com `-t upload` grava a placa e deve ser iniciado manualmente.

```powershell
python -m platformio device list
$ambiente = 'teste_esp32s3'
$porta = 'COMx'
python -m platformio run -e $ambiente -t upload --upload-port $porta
python -m platformio device monitor --port $porta --baud 115200 --eol LF
```

| Ambiente | Comando no monitor e resultado esperado |
| --- | --- |
| `teste_esp32s3` | `diag:boot` informa modelo, revisão, flash, PSRAM e heap. |
| `teste_tela` | `diag:tft vcc-ok` inicia o ciclo vermelho, verde, azul, branco e preto. |
| `teste_expressoes` | `diag:tft vcc-ok`, depois `rosto:normal`, `rosto:feliz`, `rosto:triste`, `rosto:surpreso`, `rosto:sono`, `rosto:bravo`, `rosto:esquerda`, `rosto:direita`. Confira desenho e piscada no modo normal. |
| `teste_pca` | `diag:pca vcc-ok` lê MODE1 em 0x40. Use `diag:pca scan vcc-ok` para procurar outros endereços. Mantenha V+ dos servos desligado durante este teste. |
| `teste_servos` | `status`, `acenar`, `centralizar`, `parar` exercitam a lógica em simulação. |
| `teste_servos_fisicos` | Com curso e alimentação validados, `diag:servos vcc-ok` centraliza os três canais. `status`, `levantar_esquerdo`, `levantar_direito`, `olhar_esquerda`, `centralizar`, `parar` exercitam a montagem. `parar` interrompe a sequência e mantém a posição. |
| `teste_motores` | `velocidade:20`, `frente`, `status`, `parar`. Sem comando novo, o movimento expira em 1 s. |
| `teste_tb6612` | Após validar o mapa, com rodas suspensas e acesso ao corte de alimentação, `diag:tb6612 vcc-ok` arma em standby. Use `velocidade:20`, `esquerdo`, `parar`, `direito`, `parar`. Confira cada lado e a parada automática. Reinicie a placa para desarmar. |
| `teste_mpu` | `diag:mpu vcc-ok` identifica MPU6050 ou MPU6500 e lê aceleração e giroscópio brutos em XYZ e temperatura do chip. Repita com orientação diferente e compare os eixos. |
| `teste_max98357a` | `diag:audio vcc-ok` emite um tom curto. |
| `teste_microfone` | `diag:mic vcc-ok` mede o pico de uma janela PCM ou informa bloqueio. Compare silêncio e som próximo. |
| `teste_wifi` | Após configurar o cabeçalho local, acompanhe associação e IP na serial. |
| `teste_servidor` | Consulte HTTP pelo computador conforme abaixo. |
| `diagnostico_usb` | `diag:ajuda`, `diag:boot`, `diag:tft vcc-ok` e comandos de rosto. |
| `teste_rgb` | `diag:rgb vcc-ok` inicia o ciclo do LED interno após conferir a revisão da placa. |
| `integrado` ou `rostinho` | `status`, `energia`, `sensores`, `base:status` e os diagnósticos seriais de tela, MPU, PCA e áudio listados acima. `esp32s3` é o ambiente padrão de simulação embarcada, com rede quando configurada. |

### Configuração local

O arquivo ignorado `include/wifi_config.local.h` define `WIFI_CELULAR`, `SENHA_CELULAR` e `CHAVE_API` como strings C. Em uma cópia nova, crie-o a partir da estrutura do cabeçalho público. Use rede privada e uma chave nova. Mantenha os binários que carregam esses dados em armazenamento local.

Após aprovação da pinagem, `include/tb6612.local.h` define os sete inteiros `BIBOU_TB_STBY`, `BIBOU_TB_AIN1`, `BIBOU_TB_AIN2`, `BIBOU_TB_PWMA`, `BIBOU_TB_BIN1`, `BIBOU_TB_BIN2` e `BIBOU_TB_PWMB`. Para um microfone PCM I2S validado, `include/microfone.local.h` define `BIBOU_MIC_BCLK`, `BIBOU_MIC_WS`, `BIBOU_MIC_DOUT` e `BIBOU_MIC_DIREITO` (0 para esquerdo, 1 para direito). Recompile após editar. Consulte [PINAGEM_FINAL.md](PINAGEM_FINAL.md).

### HTTP e BIBOU OS

No mesmo Wi-Fi da placa, substitua o endereço pelo IP serial. Execute o bloco com `teste_servidor`. O prompt oculta a digitação da chave. `/ping` e o status autorizado devem retornar 200. O status sem chave deve retornar 401.

```powershell
$url = 'http://IP-DA-PLACA'
Invoke-RestMethod "$url/ping"
curl.exe -s -o NUL -w "%{http_code}" "$url/status"
$chaveSegura = Read-Host 'Chave HTTP local' -AsSecureString
$chave = ([pscredential]::new('BIBOU', $chaveSegura)).GetNetworkCredential().Password
Invoke-RestMethod "$url/status" -Headers @{'X-Bibou-Key' = $chave}
# Em teste_servidor, um envio autenticado deve retornar 403.
try {
    Invoke-RestMethod "$url/comando" -Method Post -Headers @{'X-Bibou-Key' = $chave} -Body @{comando = 'rosto:feliz'}
} catch {
    if (-not $_.Exception.Response -or [int]$_.Exception.Response.StatusCode -ne 403) { throw }
    'POST bloqueado (403)'
}
Remove-Variable chave,chaveSegura
```

A API e a interface estão em `..\Bibo-rob-`. Consulte o [guia de início e testes](../INICIAR_E_TESTAR.md) para executar a suíte atual. Os scripts de navegador deste diretório registram os fluxos da interface legada. Na versão atual, use a suíte JavaScript e o teste `Bibo-rob-/tests/conversar_responsivo.py` para os fluxos do navegador.

`bancada_rosto_http` exige autorização local e inicialização serial da tela antes do primeiro POST de expressão. O perfil `teste_servidor` continua bloqueando todos os POSTs.
