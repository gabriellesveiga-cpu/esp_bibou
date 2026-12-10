import os
import json
import sys
import tempfile
import unittest
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
from threading import Thread
from unittest.mock import Mock, patch

from simulador.esp32_virtual import Bibou, Requisicao


sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "Bibo-rob-"))


class IntegracaoBibouOS(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        pasta = cls.enterClassContext(tempfile.TemporaryDirectory())
        cls.enterClassContext(patch.dict(os.environ, BIBOU_DADOS_DIR=pasta, BIBOU_IA_ONLINE="0"))
        from cerebro import api
        from cerebro.esp32_http import Esp32HTTP

        cls.api = api
        with patch.dict(os.environ, BIBOU_ESP32_MODO="virtual_externo"):
            cls.canal = Esp32HTTP()
        servidor = cls.enterClassContext(HTTPServer(("127.0.0.1", 0), Requisicao))
        servidor.bibou = Bibou()
        cls.canal.porta = servidor.server_port
        thread = Thread(target=servidor.serve_forever, daemon=True)
        thread.start()
        cls.addClassCleanup(thread.join)
        cls.addClassCleanup(servidor.shutdown)

    def setUp(self):
        self.enterContext(patch.object(self.api, "esp32_http", self.canal))
        self.cliente = self.api.app.test_client()

    def test_status_e_expressao_manual_confirmada(self):
        self.assertEqual(self.cliente.get("/api/esp32/status").status_code, 200)
        resposta = self.cliente.post("/api/rosto", json={"expressao": "feliz"})
        self.assertEqual(resposta.json["expressao"], "feliz")
        self.assertEqual(self.canal.status()["expressao"], "feliz")

    def test_resposta_offline_e_fluxo_do_rosto_no_navegador(self):
        resposta = self.cliente.post("/api/conversar", json={
            "mensagem": "Tenho uma notícia", "rosto_no_cliente": True,
        })
        self.assertEqual(resposta.status_code, 200, resposta.json)
        expressao = resposta.json["expressao_conversa"]
        self.assertEqual(self.cliente.post("/api/rosto", json={
            "expressao": expressao, "conversa": True,
        }).status_code, 200)
        self.assertEqual(self.canal.status()["expressao"], "normal")

    def test_chave_recusada_preserva_expressao_local(self):
        anterior = self.cliente.get("/api/rosto").json["expressao"]
        with patch.object(self.canal, "chave", "invalida"):
            self.assertEqual(self.cliente.post("/api/rosto", json={"expressao": "triste"}).status_code, 502)
        self.assertEqual(self.cliente.get("/api/rosto").json["expressao"], anterior)

    def test_api_encaminha_movimentos_e_piscadas_para_tft_fisica(self):
        canal = Mock(modo="fisico", expressoes=True)
        with patch.object(self.api, "esp32_http", canal):
            olhar = self.cliente.post("/api/rosto", json={"direcao": "esquerda"})
            piscar = self.cliente.post("/api/rosto", json={"piscar": True})
        self.assertEqual(olhar.status_code, 200, olhar.json)
        self.assertEqual(piscar.status_code, 200, piscar.json)
        canal.enviar_olhar.assert_called_once_with("esquerda")
        canal.piscar.assert_called_once_with()

    def test_modo_fisico_bloqueado_e_comando_fora_da_lista(self):
        from cerebro.esp32_http import Esp32HTTP

        with patch.dict(os.environ, BIBOU_ESP32_MODO="fisico", BIBOU_ESP32_IP="192.168.1.12",
                        BIBOU_ESP32_CHAVE="teste", BIBOU_EXPRESSOES_FISICAS="0"):
            fisico = Esp32HTTP()
        with patch.object(fisico, "_requisitar") as requisitar:
            with self.assertRaises(ValueError):
                fisico.enviar_expressao("feliz")
            requisitar.assert_not_called()
        with patch.object(fisico, "expressoes", True), patch.object(
            fisico, "_requisitar", return_value={"rosto_inicializado": True}
        ) as requisitar:
            with self.assertRaises(ValueError):
                fisico.enviar_expressao("feliz")
            requisitar.assert_called_once_with("GET", "/status")
        with self.assertRaises(ValueError):
            self.canal.enviar_expressao("motor:frente")

    def test_animacoes_fisicas_usam_comandos_autenticados_e_lista_feita(self):
        from cerebro.esp32_http import Esp32HTTP

        with patch.dict(os.environ, BIBOU_ESP32_MODO="fisico", BIBOU_ESP32_IP="192.168.1.12",
                        BIBOU_ESP32_CHAVE="teste", BIBOU_EXPRESSOES_FISICAS="1"):
            fisico = Esp32HTTP()
        estado = {"online": True, "expressao": "normal", "http_somente_rosto": True,
                  "rosto_inicializado": True}
        with patch.object(fisico, "status", return_value=estado), patch.object(
            fisico, "_requisitar", return_value=estado
        ) as requisitar:
            fisico.enviar_olhar("esquerda")
            fisico.piscar()
        self.assertEqual(requisitar.call_args_list[0].args,
                         ("POST", "/comando", "comando=rosto%3Aolhar%3Aesquerda"))
        self.assertEqual(requisitar.call_args_list[1].args,
                         ("POST", "/comando", "comando=rosto%3Apiscar"))
        with self.assertRaises(ValueError):
            fisico.enviar_olhar("motor:frente")

    def test_resposta_divergente_e_request_externo_recusados(self):
        with patch.object(self.canal, "_requisitar", return_value={"expressao": "normal"}):
            self.assertEqual(self.cliente.post("/api/rosto", json={"expressao": "triste"}).status_code, 502)
        resposta = self.cliente.post("/api/rosto", json={"expressao": "triste"},
                                     headers={"Origin": "https://example.com"})
        self.assertEqual(resposta.status_code, 403)

    def test_diagnostico_http_repassa_snapshot_sem_escritas(self):
        from cerebro.esp32_http import Esp32HTTP

        requisicoes = []
        diagnostico = {
            "perfil": "diagnostico_wifi", "somente_leitura": True, "ip": "192.168.1.12",
            "i2c": {"mpu": {"estado": "concluido", "enderecos": [105]},
                    "pca": {"estado": "linha_baixa", "enderecos": []}},
            "mpu6050": {"who_am_i_0x68": None, "who_am_i_0x69": 112},
            "imu": [{"endereco": 105, "who_am_i": 112, "modelo": "MPU6500", "estado": "ok",
                     "aceleracao_bruta": [-1, 1, 16384], "giroscopio_bruto": [1, -1, 0],
                     "temperatura_c": 21.0}],
            "pca9685": {"mode1_0x40": None}
        }

        class PlacaDuble(BaseHTTPRequestHandler):
            def do_GET(self):
                requisicoes.append((self.command, self.path))
                autorizado = self.headers.get("X-Bibou-Key") == "chave-ficticia"
                corpo = json.dumps({"online": True, "expressao": "normal", "diagnostico": diagnostico}).encode()
                self.send_response(200 if autorizado else 401)
                self.send_header("Content-Length", str(len(corpo)))
                self.end_headers()
                self.wfile.write(corpo)

            def log_message(self, *_args):
                pass

        servidor = self.enterContext(HTTPServer(("127.0.0.1", 0), PlacaDuble))
        thread = Thread(target=servidor.serve_forever, daemon=True)
        thread.start()
        self.addCleanup(thread.join)
        self.addCleanup(servidor.shutdown)
        with patch.dict(os.environ, BIBOU_ESP32_MODO="diagnostico", BIBOU_ESP32_IP="192.168.1.12",
                        BIBOU_ESP32_CHAVE="chave-ficticia", BIBOU_EXPRESSOES_FISICAS="1"):
            canal = Esp32HTTP()
        canal.host = "127.0.0.1"
        canal.porta = servidor.server_port
        with patch.object(self.api, "esp32_http", canal):
            resposta = self.cliente.get("/api/esp32/status")
            self.assertEqual(resposta.status_code, 200)
            self.assertEqual(resposta.headers["Cache-Control"], "no-store")
            self.assertEqual(resposta.json["esp32"]["diagnostico"], diagnostico)
            self.assertFalse(resposta.json["expressoes_remotas"])
            self.assertNotIn("chave-ficticia", resposta.get_data(as_text=True))
            self.assertEqual(self.cliente.post("/api/rosto", json={"expressao": "feliz"}).status_code, 200)
            self.assertEqual(requisicoes, [("GET", "/status")])
            with patch.object(canal, "chave", "invalida"):
                recusada = self.cliente.get("/api/esp32/status")
                self.assertEqual(recusada.status_code, 502)
                self.assertIn("401", recusada.json["erro"])
