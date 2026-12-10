"""Simulador local do contrato HTTP do BIBOU."""

import json
import logging
import os
from http.server import BaseHTTPRequestHandler, HTTPServer
from time import monotonic
from urllib.parse import parse_qs, urlsplit

HOST = "127.0.0.1"
PORTA = 8080
CHAVE_TESTE = "bibou-local-simulador"
LIMITE_FORMULARIO = 4096

MOVIMENTOS = {"frente", "tras", "esquerda", "direita", "parar"}
EXPRESSOES = {
    "normal", "feliz", "triste", "surpreso", "sono", "bravo", "esquerda", "direita"
}
# Soma das durações dos passos em braco.cpp, em segundos.
DURACAO_BRACOS = {
    "acenar": 1.85, "levantar": 1.0, "abaixar": 0.5, "abrir": 0.6, "dancar": 1.6
}


def comando_valido(grupo, valor):
    if grupo == "velocidade":
        numero = valor.lstrip("0") or "0"
        return (
            valor.isascii() and valor.isdecimal()
            and len(numero) <= 3 and int(numero) <= 100
        )
    return (
        grupo == "motor" and valor in MOVIMENTOS
        or grupo == "rosto" and valor in EXPRESSOES
        or grupo == "braco" and (valor == "parar" or valor in DURACAO_BRACOS)
        or grupo == "base" and valor in {"retornar", "cancelar"}
    )


class Bibou:
    def __init__(self, bateria_inicial=100.0):
        self.status = {
            "nome": "BIBOU",
            "online": True,
            "wifi": {"conectado": True, "ip": HOST},
            "expressao": "normal",
            "motores": {"movimento": "parado", "velocidade": 50.0},
            "bracos": "parados",
            "sensores": {
                "simulados": True, "distancia": 100.0, "obstaculo": False,
                "inclinacao": 0.0, "encoder_esquerdo": 0, "encoder_direito": 0,
            },
            "energia": {
                "simulada": True, "bateria": bateria_inicial, "carregando": False,
                "baixa": bateria_inicial <= 25, "critica": bateria_inicial <= 10,
            },
            "seguranca": {"emergencia": False},
            "base": {"estado": "aguardando", "retorno_ativo": False},
        }
        self.fim_movimento = None
        self.fim_bracos = None
        self.inicio_retorno = None
        self.ultima_atualizacao = monotonic()

    def parar_motores(self):
        self.status["motores"]["movimento"] = "parado"
        self.fim_movimento = None

    def parar_bracos(self):
        self.status["bracos"] = "parados"
        self.fim_bracos = None

    def atualizar(self):
        agora = monotonic()
        energia = self.status["energia"]
        base = self.status["base"]
        delta = agora - self.ultima_atualizacao
        self.ultima_atualizacao = agora
        if energia["carregando"]:
            energia["bateria"] = min(100.0, energia["bateria"] + 4 * delta)
            if energia["bateria"] >= 100:
                energia["carregando"] = False
                base["estado"] = "carregada"
        elif base["estado"] != "carregada":
            ativo = self.fim_movimento is not None or self.fim_bracos is not None or base["retorno_ativo"]
            energia["bateria"] = max(0.0, energia["bateria"] - delta * (0.6 if ativo else 0.15))

        nivel = energia["bateria"]
        energia.update(baixa=nivel <= 25, critica=nivel <= 10)
        if energia["critica"]:
            self.parar_motores()
            self.parar_bracos()

        if base["retorno_ativo"]:
            decorrido = agora - self.inicio_retorno
            if decorrido >= 9:
                base.update(estado="carregando", retorno_ativo=False)
                energia["carregando"] = True
                self.inicio_retorno = None
            elif decorrido >= 6:
                base["estado"] = "encaixando"
            elif decorrido >= 3:
                base["estado"] = "aproximando"

        if self.fim_movimento is not None and agora >= self.fim_movimento:
            self.parar_motores()
            logging.info("EVENTO motores parados: comando expirou")
        if self.fim_bracos is not None and agora >= self.fim_bracos:
            self.parar_bracos()
            logging.info("EVENTO sequencia dos bracos concluida")

    def motivo_bloqueio_motor(self, movimento):
        energia = self.status["energia"]
        sensores = self.status["sensores"]
        if self.status["seguranca"]["emergencia"]:
            return "emergencia"
        if energia["critica"]:
            return "bateria critica"
        if energia["carregando"]:
            return "carregando"
        if self.status["base"]["retorno_ativo"] or self.status["base"]["estado"] == "carregada":
            return "base ocupada"
        if movimento == "frente" and sensores["obstaculo"] and sensores["distancia"] <= 15:
            return "obstaculo"
        return None

    def executar(self, grupo, valor):
        """Aplica o despacho simulado e devolve um motivo se a ação for bloqueada."""
        base = self.status["base"]
        emergencia = self.status["seguranca"]

        if grupo == "motor":
            if valor == "parar":
                self.parar_motores()
                return None
            motivo = self.motivo_bloqueio_motor(valor)
            if motivo:
                return motivo
            self.status["motores"]["movimento"] = valor
            self.fim_movimento = monotonic() + 1.0
        elif grupo == "velocidade":
            self.status["motores"]["velocidade"] = float(valor.lstrip("0") or "0")
        elif grupo == "rosto":
            self.status["expressao"] = valor
        elif grupo == "braco":
            if valor == "parar":
                self.parar_bracos()
            elif self.motivo_bloqueio_motor("braco"):
                return self.motivo_bloqueio_motor("braco")
            else:
                self.status["bracos"] = valor
                self.fim_bracos = monotonic() + DURACAO_BRACOS[valor]
        elif grupo == "emergencia":
            emergencia["emergencia"] = True
            self.parar_motores()
            self.parar_bracos()
            if base["retorno_ativo"] or self.status["energia"]["carregando"]:
                base.update(estado="interrompido", retorno_ativo=False)
                self.status["energia"]["carregando"] = False
                self.inicio_retorno = None
        elif grupo == "base":
            if valor == "retornar":
                if emergencia["emergencia"]:
                    return "emergencia"
                if self.status["energia"]["carregando"] or base["estado"] == "carregada":
                    return "na base"
                if not base["retorno_ativo"]:
                    self.inicio_retorno = monotonic()
                    base.update(estado="procurando", retorno_ativo=True)
                    self.parar_bracos()
            else:
                base.update(estado="aguardando", retorno_ativo=False)
                self.status["energia"]["carregando"] = False
                self.inicio_retorno = None
            self.parar_motores()
        return None


class Servidor(HTTPServer):
    def __init__(self):
        super().__init__((HOST, PORTA), Requisicao)
        self.bibou = Bibou(bateria_inicial=max(0, min(100, int(os.getenv("BIBOU_BATERIA_INICIAL", "100")))))
        self.timeout = 0.05

    def get_request(self):
        conexao, endereco = super().get_request()
        conexao.settimeout(1)
        return conexao, endereco


class Requisicao(BaseHTTPRequestHandler):
    timeout = 2

    def log_message(self, formato, *args):
        # Registra apenas métodos e rotas conhecidos, sem a URL ou cabeçalhos brutos.
        pass

    def origem_permitida(self):
        origem = self.headers.get("Origin", "")
        return not origem or origem.startswith(("http://localhost:", "http://127.0.0.1:"))

    def responder(self, codigo, dados=None, cors=False):
        corpo = json.dumps(dados, ensure_ascii=False).encode("utf-8") if dados is not None else b""
        self.send_response(codigo)
        origem = self.headers.get("Origin", "")
        if cors and origem and self.origem_permitida():
            self.send_header("Access-Control-Allow-Origin", origem)
            self.send_header("Vary", "Origin")
            self.send_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS")
            self.send_header("Access-Control-Allow-Headers", "Content-Type, X-Bibou-Key")
        if dados is not None:
            self.send_header("Content-Type", "application/json")
        if codigo != 204:
            self.send_header("Content-Length", str(len(corpo)))
        self.end_headers()
        rota = self.rota if self.rota in {"/ping", "/status", "/comando"} else "(desconhecida)"
        logging.info("HTTP %s %s %d", self.command, rota, codigo)
        if corpo:
            self.wfile.write(corpo)

    def autorizado(self):
        if self.headers.get("X-Bibou-Key") == CHAVE_TESTE:
            return True
        if self.command == "POST":
            logging.info("REJEITADO POST /comando: acesso nao autorizado")
        self.responder(401, {"erro": "Acesso nao autorizado"}, cors=True)
        return False

    def despachar(self):
        url = urlsplit(self.path)
        self.rota = url.path
        bibou = self.server.bibou
        bibou.atualizar()

        if self.command == "GET" and self.rota == "/ping":
            self.responder(200, {"mensagem": "BIBOU ONLINE"}, cors=True)
        elif self.command == "OPTIONS" and self.rota in {"/status", "/comando"}:
            self.responder(204 if self.origem_permitida() else 403, cors=True)
        elif self.command == "GET" and self.rota == "/status":
            if self.autorizado():
                self.responder(200, bibou.status, cors=True)
        elif self.command == "POST" and self.rota == "/comando":
            comando = self.ler_comando(url.query)
            if self.autorizado():
                self.receber_comando(comando)
        else:
            self.responder(404, {"erro": "Rota nao encontrada"})

    do_GET = do_POST = do_OPTIONS = despachar

    def ler_comando(self, consulta):
        tamanho = self.headers.get("Content-Length", "0")
        try:
            tamanho = int(tamanho)
            if not 0 <= tamanho <= LIMITE_FORMULARIO:
                return ""
            corpo = self.rfile.read(tamanho)
        except (ValueError, TimeoutError):
            return ""
        if len(corpo) != tamanho:
            return ""
        if self.headers.get_content_type() == "application/x-www-form-urlencoded":
            consulta += "&" + corpo.decode("utf-8", errors="replace")
        return parse_qs(consulta, keep_blank_values=True).get("comando", [""])[0].strip().lower()

    def receber_comando(self, comando):
        grupo, separador, valor = comando.partition(":")
        emergencia = comando == "emergencia"
        if not emergencia and not (separador and comando_valido(grupo, valor)):
            logging.info("RECEBIDO POST /comando: valor ausente ou invalido")
            logging.info("REJEITADO POST /comando: comando invalido")
            self.responder(400, {"erro": "Comando invalido"}, cors=True)
            return
        rotulo = f"velocidade:{valor.lstrip('0') or '0'}" if grupo == "velocidade" else comando
        logging.info("RECEBIDO %s", rotulo)
        bibou = self.server.bibou
        bibou.atualizar()
        motivo = bibou.executar(grupo, valor)
        if motivo:
            logging.info("REJEITADO %s: %s", rotulo, motivo)
        else:
            logging.info("EXECUTADO %s", rotulo)
        self.responder(200, bibou.status, cors=True)


def main():
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(message)s", datefmt="%H:%M:%S")
    with Servidor() as servidor:
        logging.info("ESP32 virtual do BIBOU em http://%s:%d", HOST, PORTA)
        try:
            while True:
                servidor.bibou.atualizar()
                servidor.handle_request()
        except KeyboardInterrupt:
            logging.info("ESP32 virtual encerrada")


if __name__ == "__main__":
    main()
