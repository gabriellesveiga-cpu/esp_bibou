import json
import unittest
from http.client import HTTPConnection
from http.server import HTTPServer
from threading import Thread
from time import monotonic
from urllib.parse import urlencode

from simulador.esp32_virtual import Bibou, CHAVE_TESTE, Requisicao


class ContratoHTTPTest(unittest.TestCase):
    def setUp(self):
        self.servidor = HTTPServer(("127.0.0.1", 0), Requisicao)
        self.addCleanup(self.servidor.server_close)
        self.servidor.bibou = Bibou()
        worker = Thread(target=self.servidor.serve_forever, kwargs={"poll_interval": 0.01})
        worker.start()
        self.addCleanup(worker.join)
        self.addCleanup(self.servidor.shutdown)

    def consulta(self, metodo, rota, esperado, comando=None, chave=CHAVE_TESTE):
        conexao = HTTPConnection("127.0.0.1", self.servidor.server_port, timeout=3)
        cabecalhos = {"Content-Type": "application/x-www-form-urlencoded"}
        if chave is not None:
            cabecalhos["X-Bibou-Key"] = chave
        corpo = None if comando is None else urlencode({"comando": comando})
        try:
            conexao.request(metodo, rota, corpo, cabecalhos)
            resposta = conexao.getresponse()
            self.assertEqual(resposta.status, esperado)
            return json.load(resposta)
        finally:
            conexao.close()

    def test_status_e_expressao(self):
        self.consulta("GET", "/ping", 200, chave=None)
        self.consulta("GET", "/status", 401, chave=None)
        self.consulta("GET", "/status", 200)
        self.consulta("POST", "/comando", 401, "rosto:feliz", chave="incorreta")
        self.consulta("POST", "/comando", 400, "rosto:invalido")
        status = self.consulta("POST", "/comando", 200, "rosto:feliz")
        self.assertEqual(status["expressao"], "feliz")

    def test_parada_e_emergencia(self):
        status = self.consulta("POST", "/comando", 200, "motor:frente")
        self.assertEqual(status["motores"]["movimento"], "frente")
        self.servidor.bibou.fim_movimento = monotonic() - 1
        status = self.consulta("GET", "/status", 200)
        self.assertEqual(status["motores"]["movimento"], "parado")
        status = self.consulta("POST", "/comando", 200, "emergencia")
        self.assertTrue(status["seguranca"]["emergencia"])
        status = self.consulta("POST", "/comando", 200, "motor:frente")
        self.assertEqual(status["motores"]["movimento"], "parado")


if __name__ == "__main__":
    unittest.main()
