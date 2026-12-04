"""Exercise conversation memory in a fresh Edge profile via DevTools."""
import json
import sys
import time
from urllib.request import urlopen

from websockets.sync.client import connect

PORT = sys.argv[1]
MOVEL = "--mobile" in sys.argv
ORIGIN = sys.argv[sys.argv.index("--mobile") + 1] if MOVEL else "http://127.0.0.1:5500"
CHAT = ORIGIN + "/site/html/conversar.html"
MEMORY = ORIGIN + "/site/html/memoria.html"


def wait_for(check, timeout=12):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        result = check()
        if result:
            return result
        time.sleep(0.1)
    raise AssertionError("Tempo esgotado")


def target():
    try:
        with urlopen(f"http://127.0.0.1:{PORT}/json/list", timeout=1) as response:
            return next((x for x in json.load(response) if x["type"] == "page"), None)
    except OSError:
        return None


with connect(wait_for(target)["webSocketDebuggerUrl"]) as ws:
    sequence = 0
    console_errors = []

    def command(method, **params):
        global sequence
        sequence += 1
        ws.send(json.dumps(dict(id=sequence, method=method, params=params)))
        while True:
            result = json.loads(ws.recv(timeout=15))
            if result.get("id") == sequence:
                return result.get("result", {})
            if result.get("method") == "Runtime.exceptionThrown":
                console_errors.append(result["params"]["exceptionDetails"].get("text"))
            if result.get("method") == "Runtime.consoleAPICalled" and result["params"]["type"] == "error":
                console_errors.append(str(result["params"]["args"]))

    def js(expression):
        result = command("Runtime.evaluate", expression=expression, returnByValue=True, awaitPromise=True, userGesture=True)
        assert "exceptionDetails" not in result, result.get("exceptionDetails")
        return result.get("result", {}).get("value")

    def navigate(url):
        command("Page.navigate", url=url)
        wait_for(lambda: js("location.href === " + json.dumps(url) + " && document.readyState !== 'loading'"))
        wait_for(lambda: js("!!window.BibouPreferencias"))
        time.sleep(0.3)

    def send(message):
        js("document.querySelector('#entradaMensagem').value = " + json.dumps(message))
        js("document.querySelector('#formConversa').requestSubmit()")
        wait_for(lambda: js("!document.querySelector('#enviarMensagem').disabled"))
        return js("document.querySelector('#mensagens').innerText").split(message)[-1].lower()

    command("Network.enable")
    command("Runtime.enable")
    command("Network.setBlockedURLs", urls=["https://fonts.googleapis.com/*", "https://fonts.gstatic.com/*"])
    if MOVEL:
        command("Emulation.setDeviceMetricsOverride", width=390, height=844, deviceScaleFactor=3, mobile=True)
        command("Emulation.setTouchEmulationEnabled", enabled=True, maxTouchPoints=5)
        command("Page.addScriptToEvaluateOnNewDocument", source="""
            Object.defineProperty(crypto, 'randomUUID', {value: undefined});
            Object.defineProperty(AbortSignal, 'any', {value: undefined});
        """)
    navigate(CHAT)
    failures = []

    def report(label, answer, expected, absent=None):
        passed = expected in answer and (absent is None or absent not in answer)
        print(label, "PASS" if passed else "FAIL", ascii(answer.strip()), flush=True)
        if not passed:
            failures.append(label)

    report("1 aprender", send("Meu nome é Marina"), "marina")
    report("2 recordar", send("Qual é meu nome?"), "marina")
    report("3 preferência", send("Minha cor favorita é verde"), "verde")
    report("4 recordar cor", send("Você lembra da minha cor favorita?"), "verde")
    command("Page.reload", ignoreCache=True)
    time.sleep(0.5)
    wait_for(lambda: js("!!document.querySelector('#formConversa') && document.readyState !== 'loading'"))
    report("5 recarregar", send("Você lembra meu nome?"), "marina")
    js("window.tokenAntigo = JSON.parse(sessionStorage.getItem('bibou_os_sessao_conversa_v1')).sessao; window.confirm = () => true; document.querySelector('#limparConversa').click()")
    wait_for(lambda: js("!document.querySelector('#limparConversa').disabled"))
    assert "marina" not in js("document.querySelector('#mensagens').innerText").lower()
    if "--extra" in sys.argv:
        assert js("""fetch(BibouRede.api + '/api/conversar', {
            method: 'POST', headers: {'Content-Type': 'application/json'},
            body: JSON.stringify({sessao: tokenAntigo, mensagem: 'Qual é meu nome?'})
        }).then(r => r.status)""") == 404
    report("6 limpar", send("Qual é meu nome?"), "ainda", "marina")
    if "--extra" in sys.argv:
        report("corrigir cor", send("Na verdade, minha cor favorita é azul"), "azul")
        report("cor atualizada", send("De que cor eu mais gosto?"), "azul")
        report("hobby", send("Meu hobby é desenhar"), "desenhar")
        report("recordar hobby", send("Qual é o meu hobby?"), "desenhar")
        navigate(MEMORY)
        js("document.querySelector('#nomeUsuario').value='PerfilTeste'; document.querySelector('#corFavorita').value='Amarelo'; document.querySelector('#usarPerfilNaConversa').checked=true; document.querySelector('#formPreferencias').requestSubmit()")
        assert js("BibouPreferencias.obterPerfilConversa().nome") == "PerfilTeste"
        navigate(CHAT)
        report("perfil salvo", send("Qual é meu nome?"), "perfilteste")
        js("sessionStorage.clear()")
        navigate(CHAT + "?isolada=1")
        report("sessão isolada", send("Qual é o meu hobby?"), "ainda", "desenhar")
        js("""
            window.confirmaFetch = window.fetch.bind(window);
            window.fetch = async (url, options) => {
              const resposta = await confirmaFetch(url, options);
              if (url.endsWith('/api/conversar') && JSON.parse(options.body).mensagem === 'Me chamo NomeAtrasado') {
                await new Promise(resolve => { window.liberarResposta = resolve; });
              }
              return resposta;
            };
            document.querySelector('#entradaMensagem').value = 'Me chamo NomeAtrasado';
            document.querySelector('#formConversa').requestSubmit();
        """)
        wait_for(lambda: js("typeof window.liberarResposta === 'function'"))
        js("window.confirm = () => true; document.querySelector('#limparConversa').click()")
        wait_for(lambda: js("!document.querySelector('#limparConversa').disabled"))
        js("window.liberarResposta()")
        report("resposta tardia", send("Qual é meu nome?"), "perfilteste", "nomeatrasado")
        assert "nomeatrasado" not in js("document.querySelector('#mensagens').innerText").lower()
        navigate(MEMORY)
        js("document.querySelector('#usarPerfilNaConversa').checked=false; document.querySelector('#formPreferencias').requestSubmit()")
        navigate(CHAT)
        report("perfil desativado", send("Qual é meu nome?"), "ainda", "perfilteste")
    if "--compat" in sys.argv:
        navigate(CHAT)
        js("""
            window.falasTeste = [];
            window.preferenciasTeste = {...window.BibouPreferencias};
            Object.defineProperty(speechSynthesis, 'getVoices', {value: () => [{localService:true, lang:'pt-BR'}]});
            window.SpeechSynthesisUtterance = function(text) { this.text = text; };
            Object.defineProperty(speechSynthesis, 'speak', {value: fala => {
                const expressao = fetch('http://127.0.0.1:5000/estado').then(r => r.json()).then(r => r.expressao);
                falasTeste.push({texto: fala.text, expressao});
            }});
        """)
        casos = [
            ("saudação", "Olá, BIBOU! Quem é você?", "conversar", "feliz"),
            ("nome", "Como posso te chamar?", "bibou", "feliz"),
            ("capacidades", "O que você consegue fazer?", "simular", "feliz"),
            ("agradecimento", "Muito obrigada!", "!", "feliz"),
            ("despedida", "Até amanhã!", "!", "feliz"),
            ("felicidade", "Hoje estou muito feliz!", "!", "feliz"),
            ("tristeza", "Hoje estou muito triste.", ".", "triste"),
        ]
        for indice, (rotulo, mensagem, trecho, expressao) in enumerate(casos):
            if indice == 5:
                js("delete window.BibouPreferencias.obterPerfilConversa")
            if indice == 6:
                js("delete window.BibouPreferencias; window.dispatchEvent(new Event('bibou:preferencias'))")
            resposta = send(mensagem)
            report(rotulo, resposta, trecho, "is not a function")
            assert js("falasTeste.length") == indice + 1
            fala = js("falasTeste.at(-1).texto")
            assert fala.lower() in resposta
            assert js("falasTeste.at(-1).expressao") == expressao
        js("window.BibouPreferencias = window.preferenciasTeste; localStorage.setItem('bibou_os_configuracoes_v1', JSON.stringify({sons:false}))")
        send("Oi!")
        assert js("falasTeste.length") == len(casos)
        js("window.fetch = () => Promise.reject(new TypeError('erro-tecnico-de-teste'))")
        report("mensagem amigável", send("Você está aí?"), "pode tentar de novo", "erro-tecnico-de-teste")
        command("Page.reload")
        time.sleep(0.5)
        wait_for(lambda: js("typeof window.BibouPreferencias?.obterPerfilConversa === 'function'"))
        report("após recarregar sessão", send("Hoje estou muito feliz!"), "!", "is not a function")
        assert "Inteligência local" in js("document.querySelector('#mensagens .chat-message.bot:last-child').innerText")
        print("PASS voz, rosto e opção de som", flush=True)
    if "--voz" in sys.argv:
        settings = ORIGIN + "/site/html/configuracoes.html"
        js("localStorage.removeItem('bibou_os_configuracoes_v1')")
        navigate(settings)
        time.sleep(1)
        print("Vozes reais do Edge:", ascii(js("speechSynthesis.getVoices().filter(v => /pt[-_]br/i.test(v.lang)).map(v => [v.name,v.lang,v.localService])")), flush=True)
        js("""
            window.eventosVozReal = [];
            const SpeechOriginal = window.SpeechSynthesisUtterance;
            window.SpeechSynthesisUtterance = function(text) {
              const fala = new SpeechOriginal(text);
              for (const tipo of ['start','end','error']) {
                fala.addEventListener(tipo, evento => eventosVozReal.push([tipo, evento.error || '']));
              }
              return fala;
            };
            document.querySelector('#demonstrarVoz').click();
        """)
        try:
            wait_for(lambda: js("eventosVozReal.some(([tipo]) => tipo === 'end' || tipo === 'error')"), timeout=8)
        except AssertionError:
            pass
        print("Eventos do motor de voz real:", js("eventosVozReal"), flush=True)
        js("BibouVoz.parar()")
        js("""
            window.inventario = [
              {name:'Microsoft Daniel', lang:'pt-BR', voiceURI:'daniel', localService:true},
              {name:'Microsoft Maria', lang:'pt-BR', voiceURI:'maria', localService:true},
              {name:'Voz remota', lang:'pt-BR', voiceURI:'remota', localService:false},
            ];
            window.falas = [];
            Object.defineProperty(speechSynthesis, 'getVoices', {value: () => inventario});
            window.SpeechSynthesisUtterance = function(text) { this.text = text; };
            Object.defineProperty(speechSynthesis, 'speak', {value: fala => { falas.push(fala); fala.onstart(); }});
            speechSynthesis.dispatchEvent(new Event('voiceschanged'));
        """)
        assert js("Array.from(document.querySelector('#vozBibou').options).map(o=>o.value)") == ["", "daniel", "maria"]
        js("document.querySelector('#demonstrarVoz').click()")
        wait_for(lambda: js("falas.length === 1"))
        assert js("[falas[0].voice.name, falas[0].rate, falas[0].pitch, falas[0].volume]") == ["Microsoft Daniel", 0.98, 1.12, 0.85]
        js("""
            const vozTeste = document.querySelector('#vozBibou');
            vozTeste.value = 'maria';
            vozTeste.dispatchEvent(new Event('change'));
            for (const [nome, valor] of Object.entries({velocidade:1.1, tonalidade:1.2, volume:0.5})) {
              const campo = document.querySelector('#voz-' + nome);
              campo.value = valor;
              campo.dispatchEvent(new Event('input'));
            }
            document.querySelector('#demonstrarVoz').click();
        """)
        wait_for(lambda: js("falas.length === 2"))
        assert js("[falas[1].voice.name, falas[1].rate, falas[1].pitch, falas[1].volume]") == ["Microsoft Maria", 1.1, 1.2, 0.5]
        navigate(settings + "?recarga=1")
        assert js("document.querySelector('#voz-volume').valueAsNumber") == 0.5
        js("document.querySelector('#restaurarVoz').click()")
        assert js("document.querySelector('#voz-volume').valueAsNumber") == 0.85
        print("PASS vozes, demo, controles, autosave e restaurar", flush=True)

        navigate(CHAT)
        js("""
            window.falas = [];
            window.cancelamentos = 0;
            Object.defineProperty(speechSynthesis, 'getVoices', {value: () => [{name:'Daniel',lang:'pt-BR',voiceURI:'daniel',localService:true}]});
            window.SpeechSynthesisUtterance = function(text) { this.text = text; };
            Object.defineProperty(speechSynthesis, 'speak', {value: fala => {
                if (falas.some(anterior => !anterior.encerrada)) throw Error('sobreposição');
                falas.push(fala); fala.onstart();
            }});
            Object.defineProperty(speechSynthesis, 'cancel', {value: () => {
                cancelamentos++;
                if (falas.length) falas.at(-1).encerrada = true;
            }});
            window.telaTeste = document.createElement('iframe');
            telaTeste.src = '/rosto/';
            document.body.append(telaTeste);
        """)
        wait_for(lambda: js("!!telaTeste.contentDocument?.querySelector('#telaRobo')"))
        send("Hoje estou muito feliz!")
        wait_for(lambda: js("telaTeste.contentDocument.querySelector('#telaRobo').classList.contains('falando')"))
        assert js("telaTeste.contentDocument.querySelector('#olhos').classList.contains('feliz')")
        js("falas[0].encerrada=true; falas[0].onend()")
        wait_for(lambda: js("!telaTeste.contentDocument.querySelector('#telaRobo').classList.contains('falando')"))
        send("Hoje estou muito triste.")
        wait_for(lambda: js("falas.length === 2"))
        send("Muito obrigada!")
        wait_for(lambda: js("falas.length === 3"))
        assert js("falas[1].encerrada && cancelamentos >= 1")
        js("window.confirm=()=>true; document.querySelector('#limparConversa').click()")
        wait_for(lambda: js("falas[2].encerrada && !telaTeste.contentDocument.querySelector('#telaRobo').classList.contains('falando')"))
        wait_for(lambda: js("!document.querySelector('#limparConversa').disabled"))
        send("Oi!")
        wait_for(lambda: js("falas.length === 4"))
        js("localStorage.setItem('bibou_os_configuracoes_v1', JSON.stringify({sons:false})); dispatchEvent(new Event('bibou:preferencias'))")
        wait_for(lambda: js("falas[3].encerrada && !telaTeste.contentDocument.querySelector('#telaRobo').classList.contains('falando')"))
        send("Olá!")
        assert js("falas.length") == 4
        print("PASS início/fim no rosto, cancelamento, limpeza e som desligado", flush=True)
    if MOVEL:
        for pagina in ("index", "dashboard", "controle", "sensores", "expressoes", "conversar", "memoria", "configuracoes", "rosto"):
            url = ORIGIN + ("/rosto/" if pagina == "rosto" else f"/site/html/{pagina}.html")
            if pagina == "index":
                command("Page.navigate", url=url)
                wait_for(lambda: js(r"document.readyState !== 'loading' && /index\.html|dashboard\.html/.test(location.pathname)"))
            else:
                navigate(url) if pagina != "rosto" else command("Page.navigate", url=url)
                if pagina == "rosto":
                    wait_for(lambda: js("!!document.querySelector('#telaRobo')"))
            largura = js("[document.documentElement.scrollWidth, document.documentElement.clientWidth]")
            assert largura[0] <= largura[1] + 1, (pagina, largura)
            print("PASS layout", pagina, largura, flush=True)

        navigate(ORIGIN + "/site/html/controle.html")
        wait_for(lambda: js("document.querySelector('#joystick')?.getAttribute('aria-disabled') === 'false'"))
        js("document.querySelector('#joystick').scrollIntoView({block:'center'})")
        x, y = js("(() => {const r=joystick.getBoundingClientRect(); return [r.left+r.width/2, r.top+r.height/2]})()")
        command("Input.dispatchTouchEvent", type="touchStart", touchPoints=[dict(x=x, y=y)])
        command("Input.dispatchTouchEvent", type="touchMove", touchPoints=[dict(x=x, y=y - 40)])
        movimento = "fetch('/api/status').then(r=>r.json()).then(x=>x.esp32.estado.motores.movimento)"
        wait_for(lambda: js(movimento) == "frente")
        command("Input.dispatchTouchEvent", type="touchEnd", touchPoints=[])
        wait_for(lambda: js(movimento) == "parado")
        print("PASS joystick por toque e parada ao soltar", flush=True)
        navigate(ORIGIN + "/site/html/expressoes.html")
        js("document.querySelector('[data-expressao=triste]').click()")
        wait_for(lambda: js("fetch('/estado').then(r=>r.json()).then(x=>x.expressao==='triste')"))
        print("PASS expressão via API e rosto na rede privada", flush=True)
        navigate(ORIGIN + "/site/html/configuracoes.html")
        assert js("!!document.querySelector('#vozBibou') && !!document.querySelector('#formConfiguracoes')")
    assert not console_errors, console_errors
    print("Console sem exceções ou erros de JavaScript", flush=True)
    sys.exit(bool(failures))
