from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]

class ServosFisicosContract(unittest.TestCase):
    def test_pinagem_e_mapeamento(self):
        config = (ROOT / "include/config.h").read_text(encoding="utf-8")
        driver = (ROOT / "src/braco.cpp").read_text(encoding="utf-8")
        for expected in ("PCA_SDA = 39", "PCA_SCL = 40"):
            self.assertIn(expected, config)
        for expected in ("ENDERECO_PCA = 0x40", "SERVO_ESQUERDO = 0", "SERVO_DIREITO = 1", "SERVO_CABECA = 2"):
            self.assertIn(expected, driver)

    def test_boot_sem_i2c_ou_pulsos(self):
        source = (ROOT / "src/teste_servos.cpp").read_text(encoding="utf-8")
        setup = source.split("void setup()", 1)[1].split("void loop()", 1)[0]
        boot = setup.split("#if BIBOU_SERVOS_FISICOS", 1)[1].split("#else", 1)[0]
        self.assertNotIn("iniciarBracos()", boot)
        driver = (ROOT / "src/braco.cpp").read_text(encoding="utf-8")
        init = driver.split("void iniciarBracos()", 1)[1].split("\n}", 1)[0]
        for forbidden in ("escreverServo(", "Wire1.", "armarServosFisicos("):
            self.assertNotIn(forbidden, init)

    def test_limites_locais_bloqueiam_movimento_por_padrao(self):
        cfg = (ROOT / "include/servos_config.h").read_text(encoding="utf-8")
        driver = (ROOT / "src/braco.cpp").read_text(encoding="utf-8")
        self.assertIn("#define BIBOU_SERVO_LIMITES_CONFIRMADOS 0", cfg)
        self.assertIn("servos.local.h", cfg)
        self.assertIn("SIMULAR || !BIBOU_SERVO_LIMITES_CONFIRMADOS || !movimentoLiberado", driver)

    def test_comando_individual_suave_e_parada(self):
        source = (ROOT / "src/teste_servos.cpp").read_text(encoding="utf-8")
        driver = (ROOT / "src/braco.cpp").read_text(encoding="utf-8")
        for expected in ("servo:canal", 'comando == "servo:parar"', "diag:servos vcc-ok"):
            self.assertIn(expected, driver)
        self.assertIn("processarComandoServoSerial(comando)", source)
        self.assertIn("PASSO_GRAUS = 1", driver)
        self.assertIn("INTERVALO = 20", driver)
        self.assertIn("Perfil fisico aceita apenas", driver)

    def test_pca_diagnostico_so_le_modos_prescaler_e_canais_0_a_2(self):
        source = (ROOT / "src/perifericos.cpp").read_text(encoding="utf-8")
        diagnostico = source.split("} else {", 1)[1].split("  }\n  wire.end();", 1)[0]
        for expected in ('0x00, &modo1', '0x01, &modo2', '0xFE, &prescale', '0x06 + canal * 4', "canal < 3"):
            self.assertIn(expected, diagnostico)
        self.assertIn("Diagnostico somente leitura", diagnostico)
        self.assertNotIn("wire.write(", diagnostico)

    def test_firmware_do_rosto_habilita_apenas_controle_serial_calibrado(self):
        platformio = (ROOT / "platformio.ini").read_text(encoding="utf-8")
        main = (ROOT / "src/main.cpp").read_text(encoding="utf-8")
        driver = (ROOT / "src/braco.cpp").read_text(encoding="utf-8")
        self.assertIn("[env:bancada_rosto_http]", platformio)
        integrated = platformio.split("[env:integrado]", 1)[1].split("\n[", 1)[0]
        self.assertIn("-DBIBOU_SERVOS_FISICOS=0", integrated)
        self.assertIn("-DBIBOU_MICROFONE_FISICO=0", integrated)
        face_profile = platformio.split("[env:bancada_rosto_http]", 1)[1].split("\n[", 1)[0]
        self.assertIn("-DBIBOU_SERVOS_FISICOS=0", face_profile)
        self.assertIn("iniciarBracos();", main)
        self.assertIn("atualizarBracos();", main)
        self.assertIn("SIMULAR =\n    !BIBOU_SERVOS_FISICOS", driver)
        self.assertIn("-DBIBOU_SERVOS_SERIAIS=1", face_profile)
        self.assertIn("processarComandoServoSerial(comando,", main)
        cfg = (ROOT / "include/servos_config.h").read_text(encoding="utf-8")
        self.assertIn("BIBOU_SERVO_LIMITES_CONFIRMADOS == 1", cfg)
        self.assertIn('if (comando == "diag:pca vcc-ok")', main)
        communication = (ROOT / "src/comunicacao.cpp").read_text(encoding="utf-8")
        self.assertIn('if (!comando.startsWith("rosto:"))', communication)

    def test_primeiro_pulso_e_calibrado_e_precede_alvo(self):
        driver = (ROOT / "src/braco.cpp").read_text(encoding="utf-8")
        inicio = driver.split("if (iniciar) {", 1)[1].split("const int prefixo", 1)[0]
        self.assertIn("canalAtivo >= 0", inicio)
        self.assertIn("ANGULOS_INICIAIS_SERVOS[canal]", inicio)
        self.assertLess(inicio.index("escreverServo(canal, inicial)"), inicio.index("canalAtivo = canal"))
        alvo = driver.split("static bool testarServoCanal", 1)[1].split("void iniciarBracos", 1)[0]
        self.assertIn("canalAtivo != canal", alvo)
        self.assertIn("angulo < limite.minGraus || angulo > limite.maxGraus", alvo)

    def test_emergencia_e_falha_desarmam_sem_retomada(self):
        driver = (ROOT / "src/braco.cpp").read_text(encoding="utf-8")
        seguranca = (ROOT / "src/seguranca.cpp").read_text(encoding="utf-8")
        emergencia = seguranca.split("void ativarEmergencia()", 1)[1].split("void liberarEmergencia()", 1)[0]
        self.assertIn("desarmarServosFisicos()", emergencia)
        desarme = driver.split("void desarmarServosFisicos()", 1)[1].split("\n}", 1)[0]
        for expected in ("fisicosArmados = false", "canalAtivo = -1", "desligarSaidasServo()", "Corte V+"):
            self.assertIn(expected, desarme)
        rampa = driver.split("void atualizarBracos()", 1)[1]
        self.assertIn("if (!escreverServo(servo.canal, proximo))", rampa)
        self.assertLess(rampa.index("desarmarServosFisicos()"), rampa.index("servo.atual = proximo"))

if __name__ == "__main__":
    unittest.main()
