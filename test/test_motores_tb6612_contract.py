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

    def test_perfil_integrado_tem_mapa_explicito_e_aprovacao_local(self):
        source = (ROOT / "src/motores.cpp").read_text(encoding="utf-8")
        perfil = (ROOT / "platformio.ini").read_text(encoding="utf-8").split("[env:bancada_rosto_http]", 1)[1]
        self.assertIn("-DBIBOU_TB6612_INTEGRADO=1", perfil)
        self.assertNotIn("-DBIBOU_TB6612_PINAGEM_APROVADA", perfil)
        for esperado in ("AIN1 = 1", "PWMA = 2", "PWMB = 41", "STBY = 42",
                         "AIN2 = 3", "BIN1 = 4", "BIN2 = 5"):
            self.assertIn(esperado + ";", source)
        armamento = source.split("bool armarTB6612Integrado()", 1)[1].split("void desarmarTB6612()", 1)[0]
        self.assertLess(armamento.index("BIBOU_TB6612_PINAGEM_APROVADA != 1"), armamento.index("pinMode("))
        self.assertLess(armamento.index("digitalWrite(STBY, LOW)"), armamento.index("pinMode(STBY"))
        self.assertNotIn("digitalWrite(STBY, HIGH)", armamento)
        self.assertNotIn("armarTB6612Integrado()", source.split("void iniciarMotores()", 1)[1].split("void pararMotores()", 1)[0])

    def test_falhas_e_perda_de_wifi_desarmam_stby_direto(self):
        source = (ROOT / "src/motores.cpp").read_text(encoding="utf-8")
        aplicacao = source.split("void aplicarDriver(int esquerdo, int direito)", 1)[1].split("#endif", 1)[0]
        self.assertLess(aplicacao.index("baixarStby()"), aplicacao.index("aplicarDirecaoPca"))
        self.assertLess(aplicacao.index("desarmarTB6612()"), aplicacao.index("digitalWrite(STBY, HIGH)"))
        watchdog = source.split("void atualizarMotores()", 1)[1].split("String obterMovimento()", 1)[0]
        self.assertIn("desarmarTB6612()", watchdog)
        self.assertIn("conferirDirecaoPca", watchdog)
        seguranca = (ROOT / "src/seguranca.cpp").read_text(encoding="utf-8")
        self.assertIn("desarmarTB6612()", seguranca.split("void ativarEmergencia()", 1)[1].split("void liberarEmergencia()", 1)[0])
        self.assertIn("desarmarTB6612()", seguranca.split("if (!wifiEstaConectado()", 1)[1])

    def test_pca_compartilhado_e_controle_fisico_exclusivo_da_serial(self):
        main = (ROOT / "src/main.cpp").read_text(encoding="utf-8")
        source = (ROOT / "src/motores.cpp").read_text(encoding="utf-8")
        servos = (ROOT / "src/braco.cpp").read_text(encoding="utf-8")
        barramento = (ROOT / "include/barramento_pca.h").read_text(encoding="utf-8")
        self.assertIn('comando.startsWith("motor:fisico:")', main)
        self.assertIn("fisico != driverArmado", source)
        self.assertIn("BarramentoPca::fechar(BarramentoPca::Motores)", source)
        self.assertIn("BarramentoPca::fechar(BarramentoPca::Servos)", servos)
        self.assertIn("if (usuarios() == 0) Wire1.end()", barramento)
        self.assertIn("servosFisicosArmados() || tb6612Armado()", main)
        self.assertNotIn("setPWMFreq", source)

    def test_vigia_de_stby_independe_do_loop_http(self):
        source = (ROOT / "src/motores.cpp").read_text(encoding="utf-8")
        vigia = source.split("void vigiarStby(void*)", 1)[1].split("bool prepararVigiaStby()", 1)[0]
        self.assertIn("esp_timer_get_time() >= prazoStby", vigia)
        self.assertIn("digitalWrite(STBY, LOW)", vigia)
        self.assertIn("prazoStbyExpirou = true", vigia)
        for operacao in ("Wire1", "Serial", "ledcWrite"):
            self.assertNotIn(operacao, vigia)
        self.assertIn("esp_timer_start_periodic", source)
        self.assertIn("!prazoStbyExpirou && (!prazoStby || agora < prazoStby)", source)


if __name__ == "__main__":
    unittest.main()
