# BIBOU OS em simulação

Use o [guia de início e testes](../INICIAR_E_TESTAR.md) na pasta que contém `Bibo-rob-` e `bibou_ESP`. O Flask serve a interface, a API e o rosto em `http://127.0.0.1:5002/`. Em Expressões, abra o rosto externo em outra janela para acompanhar o mesmo estado digital.

`iniciar-bibou.ps1` inicia a simulação interna por padrão. A opção `-Modo externo` inicia também o ESP32 HTTP em loopback na porta 8080 e espelha as expressões. O simulador externo pode executar sozinho com `python -B simulador/esp32_virtual.py`. Os antigos procedimentos de hotspot e servidores web separados pertencem à versão anterior. A versão atual mantém as páginas de conta e memória vinculadas à origem local do Flask.

A placa usa `GET /ping`, `GET /status` e `POST /comando`. A API do BIBOU OS consulta `/status` com `X-Bibou-Key` e envia apenas formulários de expressão no modo físico supervisionado. Confira as etapas de bancada no guia. O patch antigo foi checado e suas ideias foram adaptadas ao endpoint atual `/api/rosto`.

## Migração futura para as lojas

- **iOS com Capacitor.** Reaproveitar o diretório web como pacote de conteúdo, configurar a entrada para a página inicial e testar em macOS com Xcode e WKWebView. Manter o Python no computador ou em um serviço privado aprovado e conectar o aplicativo a uma origem HTTPS configurável. Validar permissão de rede local, voz, armazenamento e comportamento sem servidor antes de preparar assinatura e revisão. [Capacitor para iOS](https://capacitorjs.com/docs/ios)
- **Windows com Tauri.** Empacotar a mesma interface no WebView2. Decidir se o backend Python será iniciado separadamente ou distribuído como processo auxiliar local. Manter os endpoints de controle no loopback, testar instalação e atualização, e então avaliar assinatura e empacotamento para a Microsoft Store. [Instaladores Windows do Tauri](https://v2.tauri.app/distribute/windows-installer/) · [Distribuição na Microsoft Store](https://v2.tauri.app/distribute/microsoft-store/)
