from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]


class ContratoTFTIntegrada(unittest.TestCase):
    def test_rostinho_reusa_perfil_ili9341_validado(self):
        header = (ROOT / "include" / "tela_paralela.h").read_text(encoding="utf-8")
        runtime = (ROOT / "src" / "rostinho.cpp").read_text(encoding="utf-8")
        diagnostico = (ROOT / "src" / "teste_tft_id.cpp").read_text(encoding="utf-8")
        self.assertIn("class PainelILI9341 final : public Arduino_ILI9341", header)
        self.assertIn("PainelILI9341 tela(barramento)", runtime)
        self.assertIn("PainelILI9341 ili9341(barramento)", diagnostico)

    def test_reset_e_assertado_antes_de_begin_no_runtime_e_no_teste(self):
        runtime = (ROOT / "src" / "rostinho.cpp").read_text(encoding="utf-8")
        diagnostico = (ROOT / "src" / "teste_tft_id.cpp").read_text(encoding="utf-8")
        self.assertLess(runtime.index("TelaParalela::manterResetBaixo();"), runtime.index("tela.begin();"))
        inicio_cores = diagnostico.index("void testarCores")
        self.assertLess(diagnostico.index("manterResetBaixo();", inicio_cores),
                        diagnostico.index("perfil.painel->begin()", inicio_cores))

    def test_pinagem_paralela_permanece_a_montagem_aprovada_e_rd_nao_e_gpio(self):
        pins = (ROOT / "include" / "pinagem_tft_paralela.h").read_text(encoding="utf-8")
        self.assertIn("#define LCD_CS   16", pins)
        self.assertIn("#define LCD_DC   13", pins)
        self.assertIn("#define LCD_RST  15", pins)
        self.assertIn("#define LCD_WR   12", pins)
        data_pins = [line.split()[1:] for line in pins.splitlines()
                     if line.startswith("#define LCD_D") and line.split()[1][5:].isdigit()]
        self.assertEqual([[f"LCD_D{i}", str(i + 4)] for i in range(8)], data_pins)
        self.assertNotIn("LCD_RD", pins)

    def test_todas_as_expressoes_aprovadas_tem_renderizador(self):
        runtime = (ROOT / "src" / "rostinho.cpp").read_text(encoding="utf-8")
        expressoes = (ROOT / "src" / "espressoes.cpp").read_text(encoding="utf-8")
        for nome in ("normal", "feliz", "triste", "surpreso", "sono", "bravo", "esquerda", "direita"):
            self.assertIn(f'"{nome}"', expressoes)
            self.assertIn(f'"{nome}"', runtime)

    def test_estetica_original_transicoes_sem_limpeza_visivel_e_movimento(self):
        runtime = (ROOT / "src" / "rostinho.cpp").read_text(encoding="utf-8")
        css = (ROOT.parent / "Bibo-rob-" / "bibo-os" / "rosto" / "style.css").read_text(encoding="utf-8")
        js = (ROOT.parent / "Bibo-rob-" / "bibo-os" / "rosto" / "script.js").read_text(encoding="utf-8")
        self.assertIn("#b66aff", css)
        self.assertIn("75px", css)
        self.assertIn("115px", css)
        self.assertIn("transition: transform 0.45s ease-in-out", css)
        self.assertIn("constexpr uint16_t ROXO_NEON = 0xB35F", runtime)
        self.assertIn("constexpr uint16_t DURACAO_TRANSICAO_EXPRESSAO = 350", runtime)
        self.assertIn("constexpr uint16_t DURACAO_TRANSICAO_OLHAR = 450", runtime)
        self.assertIn("tela.draw16bitRGBBitmap(FACE_X, FACE_Y, pixels, FACE_W, FACE_H)", runtime)
        self.assertIn("sequenciaDeOlhar", js)
        self.assertIn("publicarRosto({ piscar: true })", js)
        self.assertNotIn("tela.fillRect", runtime)

    def test_comandos_remotos_de_olhar_e_piscada_continuam_face_only(self):
        comms = (ROOT / "src" / "comunicacao.cpp").read_text(encoding="utf-8")
        main = (ROOT / "src" / "main.cpp").read_text(encoding="utf-8")
        self.assertIn('comando == "rosto:piscar"', comms)
        self.assertIn('comando.startsWith("rosto:olhar:")', comms)
        self.assertIn('comando == "rosto:piscar"', main)
        self.assertIn('definirOlhar(comando.substring', main)

    def test_perfil_http_de_rosto_inicializa_tela_no_boot_sem_serial(self):
        main = (ROOT / "src" / "main.cpp").read_text(encoding="utf-8")
        setup = main.split("void setup()", 1)[1].split("void loop()", 1)[0]
        self.assertIn("#if defined(BIBOU_HTTP_SOMENTE_ROSTO)", setup)
        self.assertIn("iniciarRostinho();", setup)
        self.assertLess(setup.index("iniciarRostinho();"), setup.index("iniciarComunicacao();"))


if __name__ == "__main__":
    unittest.main()
