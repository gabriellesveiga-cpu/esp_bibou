"""Validate the accelerated simulator through the real Sensors and Control pages."""
import json
import sys
import time
from urllib.request import urlopen

from websockets.sync.client import connect


def aguardar(condicao, limite=15, descricao="condição"):
    prazo = time.monotonic() + limite
    while time.monotonic() < prazo:
        if resultado := condicao():
            return resultado
        time.sleep(0.15)
    raise AssertionError(descricao)


def janela():
    try:
        with urlopen(f"http://127.0.0.1:{sys.argv[1]}/json/list", timeout=1) as resposta:
            return next((item for item in json.load(resposta) if item["type"] == "page"), None)
    except OSError:
        return None


with connect(aguardar(janela)["webSocketDebuggerUrl"]) as websocket:
    sequencia = 0

    def comando(metodo, **params):
        global sequencia
        sequencia += 1
        websocket.send(json.dumps(dict(id=sequencia, method=metodo, params=params)))
        while True:
            resposta = json.loads(websocket.recv(timeout=10))
            if resposta.get("id") == sequencia:
                return resposta.get("result", {})

    def js(expressao):
        dados = comando("Runtime.evaluate", expression=expressao, awaitPromise=True, returnByValue=True)
        assert "exceptionDetails" not in dados, dados
        return dados.get("result", {}).get("value")

    def texto(id_elemento, esperado, limite=15):
        aguardar(
            lambda: esperado.lower() in (js(f"document.getElementById({id_elemento!r})?.textContent") or "").lower(),
            limite, f"{id_elemento}: {esperado}",
        )

    origem = "http://127.0.0.1:5500/site/html/"
    comando("Network.enable")
    comando("Network.setBlockedURLs", urls=["https://fonts.googleapis.com/*", "https://fonts.gstatic.com/*"])
    comando("Page.navigate", url=origem + "sensores.html")
    texto("bateriaStatus", "Bateria baixa", 30)
    aguardar(lambda: js("document.querySelector('#iniciarRecarga')?.disabled===false"))
    nivel = js("parseFloat(document.querySelector('#bateriaValor').textContent.replace(',','.'))")
    js("document.querySelector('#iniciarRecarga').click()")
    texto("estadoRecarga", "procurando")
    texto("estadoRecarga", "aproximando")
    texto("estadoRecarga", "encaixando")
    texto("autonomiaValor", "carregando")
    texto("estadoRecarga", "carregada", 35)
    texto("bateriaValor", "100")
    assert nivel < 25
    print("PASS aviso de bateria, retorno e recarga completa na interface", flush=True)
    js("document.querySelector('#sairBase').click()")
    texto("estadoRecarga", "aguardando")
    comando("Page.navigate", url=origem + "controle.html")
    aguardar(lambda: js("document.querySelector('#emergenciaSimulada')?.disabled===false"))
    js("document.querySelector('#emergenciaSimulada').click()")
    aguardar(lambda: js("""
        fetch(BibouRede.api + '/api/status').then(r => r.json()).then(({esp32}) => {
            const e = esp32.estado;
            return e.simulado && e.seguranca.emergencia && e.motores.movimento === 'parado'
                && e.bracos === 'parados' && !e.base.retorno_ativo;
        })
    """), descricao="emergência confirmada")
    print("PASS saída da base e emergência pela interface", flush=True)
