from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]


class MotoresTB6612Contract(unittest.TestCase):
    def test_pinagem_local_ausente_continua_fechada_por_padrao(self):
        source = (ROOT / "src/motores.cpp").read_text(encoding="utf-8")
        self.assertIn('static constexpr int BIBOU_TB_STBY = -1;', source)
        setup = (ROOT / "src/teste_motores.cpp").read_text(encoding="utf-8").split("void setup()", 1)[1]
        self.assertNotIn("armarTesteTB6612()", setup.split("void loop()", 1)[0])
        self.assertIn("if (!driverArmado) return;", source)

    def test_conflitos_fisicos_sao_rejeitados_antes_de_configurar_gpio(self):
        source = (ROOT / "src/motores.cpp").read_text(encoding="utf-8")
        validacao = source.split("bool armarTesteTB6612()", 1)[1].split("// ====================================", 1)[0]
        self.assertLess(validacao.index("pinoJaUsadoNaMontagem(pino)"), validacao.index("pinMode(BIBOU_TB_STBY"))
        self.assertIn("pino >= 4 && pino <= 18", source)
        self.assertIn("pino >= 22 && pino <= 37", source)
        self.assertIn("pino == 21", source)
        self.assertIn("pino == 39 || pino == 40", source)
        self.assertIn("pino == 47 || pino == 48", source)

    def test_teste_individual_tem_direcao_parada_e_watchdog(self):
        source = (ROOT / "src/motores.cpp").read_text(encoding="utf-8")
        teste = (ROOT / "src/teste_motores.cpp").read_text(encoding="utf-8")
        for comando in ("esquerdo:frente", "esquerdo:tras", "direito:frente", "direito:tras"):
            self.assertIn(comando, source)
            self.assertIn(comando, teste)
        self.assertIn("TEMPO_SEGURANCA = 1000", source)
        self.assertIn('if (comando == "parar")', source)
        self.assertIn("esquerdo != 0 || direito != 0", source)

    def test_mistura_das_oito_direcoes_do_joystick_e_apenas_local_de_bancada(self):
        source = (ROOT / "src/motores.cpp").read_text(encoding="utf-8")
        config = (ROOT / "platformio.ini").read_text(encoding="utf-8")
        for direcao in ("frente_esquerda", "frente_direita", "tras_esquerda", "tras_direita"):
            self.assertIn(direcao, source)
        self.assertIn("#ifdef BIBOU_BANCADA_TB6612", source)
        perfil = config.split("[env:teste_tb6612]", 1)[1].split("\n[", 1)[0]
        self.assertIn("-DBIBOU_BANCADA_TB6612=1", perfil)
        rosto_http = config.split("[env:bancada_rosto_http]", 1)[1].split("\n[", 1)[0]
        self.assertIn("-DBIBOU_HTTP_SOMENTE_ROSTO=1", rosto_http)
        comunicacao = (ROOT / "src/comunicacao.cpp").read_text(encoding="utf-8")
        self.assertIn('if (!comando.startsWith("rosto:"))', comunicacao)


if __name__ == "__main__":
    unittest.main()
