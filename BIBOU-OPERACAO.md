# BIBOU OS em simulação

Na pasta `bibou_ESP`, abra o PowerShell e execute o bloco abaixo. Ele inicia os quatro serviços com o mesmo Python e usa apenas o simulador externo. A pasta irmã `Bibou_robo\Bibo-rob-` contém a API e a interface.

```powershell
$robo = (Resolve-Path '..\Bibou_robo\Bibo-rob-').Path
$python = (Get-Command python).Source
$env:BIBOU_ESP32_MODO = 'virtual_externo'
$env:BIBOU_ESP32_VIRTUAL_CHAVE = 'bibou-local-simulador'

Start-Process $python -ArgumentList '-B','simulador/esp32_virtual.py' -WorkingDirectory (Get-Location).Path -WindowStyle Hidden -PassThru
Start-Process $python -ArgumentList '-B','servidor.py' -WorkingDirectory "$robo\cerebro" -WindowStyle Hidden -PassThru
Start-Process $python -ArgumentList '-B','api.py' -WorkingDirectory "$robo\cerebro" -WindowStyle Hidden -PassThru
Start-Process $python -ArgumentList '-B','-m','http.server','5500','--bind','127.0.0.1' -WorkingDirectory "$robo\bibo-os" -WindowStyle Hidden -PassThru
```

Abra [BIBOU OS](http://127.0.0.1:5500/site/html/index.html) e, para a janela separada, [Rosto digital](http://127.0.0.1:5500/rosto/). O simulador responde em `8080`, o servidor do rosto em `5000` e a API em `5001`. Rode o bloco uma vez por sessão. Para encerrar, use `Stop-Process -Id` com os quatro IDs exibidos pelo bloco.

## Acesso pelo iPhone

Com o computador conectado ao hotspot autorizado, execute `./iniciar-bibou.ps1 -Hotspot` no PowerShell. Abra no Safari a URL que o script imprimir. Ela usa o IPv4 atual de `Wi-Fi 2` e a porta `5500`. O script deixa a API Python, o servidor do rosto e o simulador nas portas locais de sempre. O acesso pelo hotspot aceita apenas a rede privada do iPhone e os comandos disponíveis no simulador.

No iPhone, use **Configurações → Voz do BIBOU → Ouvir demonstração** para conferir a voz disponível no aparelho. Em **Conversar**, **Ouvir resposta** permite reproduzir a última resposta com um toque. Preferências e sessões do navegador são específicas de cada endereço.

## Instalação para a demonstração

Para iniciar um novo simulador com a bateria próxima do aviso, use `./iniciar-bibou.ps1 -Hotspot -BateriaInicial 27`. A opção vale ao iniciar o processo do simulador. Em **Sensores**, observe **Bateria baixa**, solicite o retorno à base e aguarde as etapas de aproximação, encaixe e carga. Ao terminar, use **Sair da base virtual**. Teste a emergência por último. Ela permanece travada até reiniciar somente o simulador.

- **Windows.** Abra [BIBOU OS no Edge](http://127.0.0.1:5500/site/html/index.html) e use **Aplicativos → Instalar este site como aplicativo**. O manifesto define a janela independente, o ícone e a página inicial. [Instalação de PWA no Edge](https://learn.microsoft.com/microsoft-edge/progressive-web-apps/ux)
- **iPhone.** Abra a URL do hotspot no Safari e use **Compartilhar → Adicionar à Tela de Início**. Marque **Abrir como App da Web** se essa opção aparecer. Teste a abertura pelo ícone enquanto o computador estiver no hotspot. [Guia do Safari](https://support.apple.com/guide/iphone/open-as-web-app-iphea86e5236/ios)

No Windows, `http://127.0.0.1` é tratado como contexto seguro. O endereço HTTP privado do hotspot permite a navegação no iPhone, mas não oferece contexto seguro para instalar o service worker. O atalho da Tela de Início depende da versão do iOS e da conexão ao servidor. Se o endereço do computador mudar, adicione o ícone novamente com a nova URL. Para uma PWA com service worker na rede local, será necessário HTTPS com um certificado confiável no dispositivo e um endereço estável aprovado para essa rede. [Contextos seguros](https://developer.mozilla.org/en-US/docs/Web/Security/Defenses/Secure_Contexts)

O service worker guarda somente o aviso de desconexão e seu ícone. As rotas da API, o estado do rosto e os comandos usam a rede. O armazenamento da conversa e das preferências continua sob as regras do próprio BIBOU OS.

## Migração futura para as lojas

- **iOS com Capacitor.** Reaproveitar o diretório web como pacote de conteúdo, configurar a entrada para a página inicial e testar em macOS com Xcode e WKWebView. Manter o Python no computador ou em um serviço privado aprovado e conectar o aplicativo a uma origem HTTPS configurável. Validar permissão de rede local, voz, armazenamento e comportamento sem servidor antes de preparar assinatura e revisão. [Capacitor para iOS](https://capacitorjs.com/docs/ios)
- **Windows com Tauri.** Empacotar a mesma interface no WebView2. Decidir se o backend Python será iniciado separadamente ou distribuído como processo auxiliar local. Manter os endpoints de controle no loopback, testar instalação e atualização, e então avaliar assinatura e empacotamento para a Microsoft Store. [Instaladores Windows do Tauri](https://v2.tauri.app/distribute/windows-installer/) · [Distribuição na Microsoft Store](https://v2.tauri.app/distribute/microsoft-store/)

## Revisão antes de salvar no GitHub

- **Firmware e integração local (`bibou_ESP`).** Revisar `simulador/esp32_virtual.py`, `iniciar-bibou.ps1`, `bibou_hotspot.py`, `BIBOU-OPERACAO.md`, os testes em `test/` e, em um commit próprio, o ambiente RGB. O patch de expressões físicas é um artefato opcional para revisão separada.
- **Backend e interface (`Bibou_robo/Bibo-rob-`).** Revisar em grupos os arquivos do cérebro e do simulador interno em `cerebro/`, `esp32/` e `config.py`, e os arquivos do aplicativo em `bibo-os/`, incluindo as páginas, voz, rede, rosto, PWA e ícones.
- **Credenciais e artefatos locais.** Há arquivos `wifi_config.h` rastreados no repositório do firmware. Revise os conteúdos e o histórico antes de publicar qualquer coisa. Use modelos com valores fictícios e mantenha credenciais reais em arquivos locais ignorados. A pasta `.pio/`, perfis de navegador, logs, binários e arquivos `.env` devem ficar fora da seleção.

Use `git status --short` e `git diff --check` em cada repositório, selecione arquivos por caminho e confira `git diff --cached --stat` antes de criar commits locais.

A conversa responde localmente quando o Gemini não está configurado. A validação online precisa da credencial existente no ambiente do servidor e da confirmação de que ela pertence a um projeto da camada gratuita. Mantenha a credencial no Python. Reinicie a API após disponibilizá-la.

## Mudança preparada para expressões físicas

O arquivo `BIBOU-expressoes-fisicas.patch` foi preparado para o repositório irmão. A opção `BIBOU_EXPRESSOES_FISICAS=1` deve ser usada apenas na sessão de validação supervisionada. A demonstração em simulação usa o procedimento acima.

O firmware já aceita `POST /comando` com `X-Bibou-Key` e formulário `comando=rosto:<expressão>`. A classe `ComunicacaoESP32` já valida a expressão devolvida pela placa. O caminho abaixo reaproveita esse contrato.

1. Em `cerebro/api.py`, publicar uma capacidade separada para expressões manuais, desativada por padrão no modo físico e controlada por configuração local explícita do servidor. Manter `somente_leitura` para as permissões atuais de movimento e reservar a exceção para `POST /api/expressoes`. Exigir a geração de modo atual e usar a lista de expressões existente.
2. Em `cerebro/controlador.py`, encaminhar a expressão física por um método dedicado que aceite somente `rosto:<expressão da lista permitida>`. Manter os bloqueios dos métodos genéricos. Em `cerebro/comunicacao_esp32.py`, aplicar a mesma restrição antes do envio HTTP no modo físico, inclusive para chamadas diretas. Usar a chave existente no cabeçalho e atualizar o rosto digital somente depois da confirmação da ESP32.
3. Em `bibo-os/site/js/expressoes.js`, usar a capacidade anunciada pela API para habilitar os botões manuais. Exibir erro se a resposta não confirmar a expressão. O navegador continua falando apenas com a API local. A IA conserva o caminho atual de resposta local e a restrição de alteração do rosto físico.
4. Validar primeiro em localhost com o simulador no lugar da placa. Cobrir capacidade desligada, expressão permitida confirmada, expressão inválida, geração antiga, chave rejeitada e resposta divergente. Verificar que motor, velocidade, braços e base continuam bloqueados no modo físico e que a parada automática e a emergência dos modos simulados passam.
5. Depois da confirmação da alimentação, testar com o professor a leitura autenticada de `/status`, então habilitar a exceção e enviar uma expressão manual supervisionada. A validação de movimento físico permanece uma etapa separada.
