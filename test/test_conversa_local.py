import os
import sys
import unittest
from pathlib import Path
from unittest.mock import patch

PROJETO = Path(__file__).resolve().parents[2] / "Bibo-rob-"
sys.path[:0] = [str(PROJETO / "cerebro"), str(PROJETO)]

from conversa import ConversaBibo


class ConversaLocalTest(unittest.TestCase):
    def setUp(self):
        ambiente = patch.dict(os.environ, BIBOU_IA_ONLINE="0")
        ambiente.start()
        self.addCleanup(ambiente.stop)
        self.conversa = ConversaBibo()

    def responder(self, mensagem, expressao, **opcoes):
        with patch.object(self.conversa.inteligencia, "responder", side_effect=AssertionError("intenção local ignorada")) as ia:
            resposta = self.conversa.responder(mensagem, **opcoes)
            ia.assert_not_called()
        self.assertEqual(resposta["origem"], "personalidade_local")
        self.assertEqual(resposta["expressao"], expressao)
        return resposta["texto"]

    def test_identidade_e_capacidades(self):
        for pergunta in ("Olá, BIBOU! Quem é você?", "Oi BIBOU quem é vc?", "Poderia se apresentar?", "Me fala quem é você."):
            with self.subTest(pergunta=pergunta):
                texto = self.responder(pergunta, "feliz")
                self.assertIn("BIBOU", texto)
                self.assertIn("robô companheiro", texto)
        for pergunta in ("Quais são suas habilidades?", "O que você consegue fazer?", "Como você pode me ajudar?"):
            with self.subTest(pergunta=pergunta):
                self.assertIn("simular", self.responder(pergunta, "feliz"))

    def test_saudacoes_nome_e_despedida(self):
        for frase in ("Oiii!", "Bom dia!", "E aí, BIBOU?"):
            with self.subTest(frase=frase):
                self.responder(frase, "feliz")
        for frase in ("Muito obrigada!", "Valeu mesmo.", "Até a próxima!", "Preciso ir embora."):
            with self.subTest(frase=frase):
                self.responder(frase, "calmo")
        for frase in ("Qual é o teu nome?", "Como posso te chamar?", "Como se chama?"):
            self.assertIn("BIBOU", self.responder(frase, "feliz"))

    def test_memoria_do_perfil_ativo(self):
        self.assertIn("Ana", self.responder("Você recorda do meu nome?", "normal", perfil={"nome": "Ana"}))
        self.assertIn("Bia", self.responder("Como eu me chamo?", "normal", perfil={"nome": "Bia"}))
        self.assertIn("Ainda", self.responder("Como eu me chamo?", "normal", perfil={}))

    def test_sentimentos_e_contexto(self):
        self.responder("Estou triste hoje.", "calmo")
        self.assertIn("conte", self.conversa.historico[-1]["texto"])
        self.assertIn("aconteceu", self.responder("Sim, quero falar.", "calmo"))
        self.responder("Passei na prova!", "feliz")

    def test_entretenimento_e_contexto(self):
        self.responder("Poderia me contar uma piada, por favor?", "feliz")
        self.assertNotIn("Não encontrei", self.responder("Não entendi a piada.", "calmo"))

    def test_fallback_permanece_disponivel(self):
        with patch.object(self.conversa.inteligencia, "responder", return_value={
            "texto": "Resposta externa simulada", "expressao": "normal", "origem": "gemini"
        }) as ia:
            resposta = self.conversa.responder("Como funciona um telescópio?")
        ia.assert_called_once()
        self.assertEqual(resposta["origem"], "gemini")


if __name__ == "__main__":
    unittest.main()
