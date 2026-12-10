# Diagnóstico do PCA9685 e integração simulada dos servos

O comando serial `diag:pca vcc-ok` inicia temporariamente o barramento I2C da montagem (SDA GPIO39, SCL GPIO40) e faz leituras no endereço `0x40`: ACK, MODE1 (`0x00`), MODE2 (`0x01`), PRE_SCALE (`0xFE`) e registradores LED dos canais 0, 1 e 2 (`0x06` a `0x11`). O diagnóstico não inicializa a biblioteca de servos, não escreve registradores PCA e não gera pulsos. Com a alimentação lógica e as conexões confirmadas pelo professor, executá-lo com V+ dos SG90 desligado permite observar estado/configuração sem movimento.

O relatório inclui contadores ON/OFF e flags FULL_ON/FULL_OFF de cada canal. Ele mostra o estado encontrado no momento, sem presumir calibração ou afirmar que algum PWM corresponde a um ângulo mecânico. MODE1/MODE2/PRE_SCALE também são apresentados literalmente; não altere valores com base apenas neste relatório.

O perfil `bancada_rosto_http` compila o controlador de braços junto do rosto e declara `BIBOU_SERVOS_FISICOS=0` explicitamente. Assim, mantém `SIMULAR=true`: o boot e `atualizarBracos()` não escrevem no PCA. O HTTP desse perfil continua aceitando somente comandos de rosto. Os comandos dos braços e cabeça permanecem disponíveis na simulação do BIBOU OS e no parser serial da integração, sem encaminhamento de movimentos físicos pelo endpoint de rosto.

## Verificações disponíveis

Compilar o diagnóstico read-only, os ambientes de servo e o firmware do rosto:

```powershell
$env:PLATFORMIO_CORE_DIR = Join-Path $PWD '.pio/core-local'
$env:PLATFORMIO_SETTING_ENABLE_TELEMETRY = 'no'
python -m platformio run -e teste_pca -e teste_servos -e teste_servos_fisicos -e bancada_rosto_http
python -m unittest discover -s test -p 'test_*.py' -v
```

Para conferir I2C/registros em bancada, sem movimento: carregue manualmente o ambiente aprovado para diagnóstico, mantenha V+ dos servos desligado e envie `diag:pca vcc-ok` no monitor serial. `diag:pca scan vcc-ok` no ambiente `teste_pca` procura endereços, sem escrever registradores. O firmware integrado do rosto também aceita `diag:pca vcc-ok` por serial, depois de carregado; o comando HTTP `/comando` não permite diagnósticos nem ações de servo.

Na simulação do BIBOU OS, os controles existentes são `bracos`, `cabeca`, `acenar`, `dancar` e `cumprimentar`; use `parar` para interromper a animação virtual. A confirmação desses comandos representa somente o estado do simulador virtual. Para validar registros reais, requer a placa conectada e execução supervisionada do comando serial. Nenhum movimento físico deve ser tentado antes de calibração por canal aprovada pelo professor.
