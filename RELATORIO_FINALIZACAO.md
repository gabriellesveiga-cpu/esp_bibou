# Relatório de finalização do BIBOU ESP32

Este documento registra a etapa anterior do firmware. Veja o [relatório de integração de 09/12/2026](../RELATORIO_INTEGRACAO.md) para a situação de entrega.

## Escopo e resultados

- PlatformIO Core 6.2.0 confirmado. `pio` e `python -m platformio` estavam disponíveis. A unidade do projeto tinha 262.496.632.832 bytes livres, aproximadamente 244,5 GiB, no início.
- O inventário incluiu código C++, cabeçalhos, configuração, documentação, simulador, testes Python e patch do BIBOU OS. Os arquivos vazios `include/expressoes.h` e `src/espressoes.cpp` agora compartilham a validação dos oito nomes de expressão entre a tela e o HTTP.
- O filtro integrado deixava `teste_pca.cpp` entrar junto com o `main.cpp`, duplicando os pontos de entrada Arduino. O teste de motores chamava `obterStatusMotores()` sem uma implementação. Os dois problemas foram corrigidos.
- A pinagem de montagem existente foi preservada. O perfil usa a configuração declarada de flash de 16 MB e PSRAM OPI, pendente de conferência no módulo real. A [pinagem](PINAGEM_FINAL.md) registra o conflito do TFT SPI legado com o MPU6050 e com a variante paralela.
- O ambiente integrado reúne rosto, rede, diagnóstico de MPU6050, PCA9685 e I2S, estados simulados de motores e braços, segurança, energia e base. Os diagnósticos físicos precisam de um comando explícito na serial. A leitura de sensores no status normal continua marcada como simulada. A habilitação física de servos e TB6612 foi isolada em ambientes de bancada.
- Foram preservados o simulador externo, a lógica de simulação no firmware e os testes de navegador. O teste HTTP em loopback passou em dez verificações, incluindo ping, autenticação, expressão válida e inválida, expiração de movimento e bloqueio por emergência. Os arquivos Python versionados passaram na análise sintática.
- O repositório irmão `..\Bibo-rob-` estava ausente durante a verificação anterior. O teste de conversa existente não pôde importar `conversa`. A interface, o backend, a aplicação do patch de expressões e os testes de navegador dependem dessa cópia. A estrutura do patch foi lida pelo Git. O script de hotspot citado na operação, `iniciar-bibou.ps1`, também está ausente.
- Os dois cabeçalhos Wi-Fi versionados continham campos preenchidos de rede e de autenticação. Os valores existentes foram preservados em `include/wifi_config.local.h` e `wifi_config.legacy.local.h`, ignorados pelo Git. Os cabeçalhos públicos agora usam o arquivo local ou valores vazios. A busca pelas mesmas senhas e chaves nos demais arquivos versionados encontrou zero correspondências. O histórico Git ainda contém as versões anteriores. Troque as senhas e gere uma chave HTTP nova antes de reutilizar ou compartilhar o projeto.

## Compilação

Espressif 32 6.13.0 com Arduino-ESP32 2.0.17 e Arduino_GFX 1.5.6. A versão 1.7.0 da biblioteca de tela exigiu um cabeçalho ausente no core. A versão fixada manteve a inicialização personalizada do ILI9341.

Os 18 ambientes compilaram com sucesso. Cada imagem foi conferida em `.pio/build/<ambiente>/firmware.bin`. Restaram 239,82 GiB livres ao final.

| Ambiente | Imagem (bytes) |
| --- | ---: |
| `esp32s3` | 804.336 |
| `teste_tela` | 291.984 |
| `rostinho` | 817.664 |
| `diagnostico_usb` | 492.768 |
| `teste_rgb` | 285.280 |
| `teste_servos` | 274.080 |
| `teste_motores` | 268.432 |
| `teste_tb6612` | 274.912 |
| `teste_pca` | 298.992 |
| `teste_mpu` | 298.736 |
| `teste_max98357a` | 298.736 |
| `teste_microfone` | 298.736 |
| `teste_esp32s3` | 270.928 |
| `teste_wifi` | 765.232 |
| `teste_servidor` | 773.984 |
| `teste_servos_fisicos` | 290.464 |
| `integrado` | 817.664 |
| `teste_expressoes` | 295.248 |

 Consulte os [comandos e critérios de teste](COMANDOS_TESTES.md).

## Pendências de bancada

Conferir a revisão da ESP32-S3, o módulo da tela, as fontes, a pinagem do TB6612 e o modelo e canal do microfone. Testar a montagem em etapas, validar o IP e a autenticação na rede privada e executar a integração com a cópia do BIBOU OS. Nenhum firmware foi gravado e nenhum componente foi acionado. Os resultados físicos permanecem em aberto.
