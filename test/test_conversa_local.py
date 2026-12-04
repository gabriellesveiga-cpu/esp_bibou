import os
import sys
import unittest
from pathlib import Path
from unittest.mock import patch

PROJETO = Path(__file__).resolve().parents[2] / "Bibou_robo" / "Bibo-rob-"
sys.path[:0] = [str(PROJETO / "cerebro"), str(PROJETO)]

from conversa import ConversaBibo


class ConversaLocalTest(unittest.TestCase):
    def setUp(self):
        ambiente = patch.dict(os.environ, BIBOU_IA_OFFLINE="1")
        ambiente.start()
        self.addCleanup(ambiente.stop)
        self.conversa = ConversaBibo()

    def responder(self, mensagem, expressao):
        with patch.object(self.conversa.inteligencia, "responder", side_effect=AssertionError("intenção local ignorada")) as ia:
            resposta = self.conversa.responder(mensagem)
            ia.assert_not_called()
        self.assertEqual(resposta["origem"], "local")
        self.assertEqual(resposta["expressao"], expressao)
        return resposta["texto"]

    def test_identidade_e_capacidades(self):
        for pergunta in ("Olá, BIBOU! Quem é você?", "Oi BIBOU quem é vc?", "Poderia se apresentar?", "Me fala quem é você."):
            with self.subTest(pergunta=pergunta):
                texto = self.responder(pergunta, "feliz")
                self.assertIn("BIBOU", texto)
                self.assertIn("conversar", texto)
        for pergunta in ("Quais são suas habilidades?", "O que você consegue fazer?", "Como você pode me ajudar?"):
            with self.subTest(pergunta=pergunta):
                self.assertIn("simular", self.responder(pergunta, "feliz"))

    def test_saudacoes_nome_e_despedida(self):
        for frase in ("Oiii!", "Bom dia!", "E aí, BIBOU?", "Muito obrigada!", "Valeu mesmo.", "Até a próxima!", "Preciso ir embora."):
            with self.subTest(frase=frase):
                self.responder(frase, "feliz")
        for frase in ("Qual é o teu nome?", "Como posso te chamar?", "Como se chama?"):
            self.assertIn("BIBOU", self.responder(frase, "feliz"))

    def test_memoria_e_varias_intencoes(self):
        resposta = self.responder("Oi! Pode me chamar de Ana e qual é meu nome?", "feliz")
        self.assertIn("vou lembrar", resposta.lower())
        self.assertIn("seu nome é ana", resposta.lower())
        self.assertIn("ana", self.responder("Você recorda do meu nome?", "feliz").lower())
        self.conversa.limpar()
        self.assertIn("ainda", self.responder("Como eu me chamo?", "normal").lower())

    def test_sentimentos_e_contexto(self):
        self.responder("Oi! Tô super triste hoje.", "triste")
        self.assertIn("ouvir", self.responder("Sim, quero falar.", "triste"))
        self.responder("Hoje eu me sinto muito contente.", "feliz")
        self.assertIn("Parabéns", self.responder("Passei na prova!", "feliz"))

    def test_entretenimento_e_contexto(self):
        self.responder("Poderia me contar uma piada, por favor?", "feliz")
        self.responder("Quero saber um fato curioso.", "surpreso")
        self.responder("Pode me contar uma charada?", "surpreso")
        texto = self.responder("Valeu! Não faço ideia…", "feliz")
        self.assertIn("A resposta é:", texto)

    def test_fallback_permanece_disponivel(self):
        with patch.object(self.conversa.inteligencia, "responder", return_value={
            "texto": "Resposta externa simulada", "expressao": "normal", "origem": "gemini"
        }) as ia:
            resposta = self.conversa.responder("Como funciona um telescópio?")
        ia.assert_called_once()
        self.assertEqual(resposta["origem"], "gemini")


if __name__ == "__main__":
    unittest.main()
