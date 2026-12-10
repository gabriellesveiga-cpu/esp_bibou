from pathlib import Path
import unittest


RAIZ = Path(__file__).resolve().parents[1]


class AudioWifiContract(unittest.TestCase):
    def test_alvo_n16r8_usa_flash_16mb_psram_octal_sem_mapear_gpio35_a_37(self):
        config = (RAIZ / "platformio.ini").read_text(encoding="utf-8")
        self.assertIn("board_build.arduino.memory_type = qio_opi", config)
        self.assertIn("board_upload.flash_size = 16MB", config)
        motores = (RAIZ / "src" / "motores.cpp").read_text(encoding="utf-8")
        self.assertIn("pino >= 22 && pino <= 37", motores)

    def test_pinagem_i2s_preservada(self):
        config = (RAIZ / "include" / "config.h").read_text(encoding="utf-8")
        self.assertIn("MAX98357A_DIN = 14", config)
        self.assertIn("MAX98357A_BCLK = 21", config)
        self.assertIn("MAX98357A_LRC = 47", config)

    def test_transporte_tem_limites_e_buffer_de_memoria(self):
        audio = (RAIZ / "src" / "audio_wifi.cpp").read_text(encoding="utf-8")
        self.assertIn("TAM_BUFFER_PCM = 32768", audio)
        self.assertIn("MAX_BLOCO_PCM = 8192", audio)
        self.assertIn("bytes > 2 * 1024 * 1024", audio)
        self.assertIn("I2S_BITS_PER_SAMPLE_16BIT", audio)
        for diagnostico in ("i2s_driver_install", "i2s_set_pin", "pcm_recebido", "bytes_i2s",
                            "volume_digital", "buffer_livre", "registrarFalhaAudio"):
            self.assertIn(diagnostico, audio)
        self.assertIn("audioWifiBlocoBufferCheio", audio)
        self.assertIn("O callback HTTP pode entregar um fragmento de um byte", audio)
        self.assertIn("vRingbufferReturnItem(bufferAudio, item);\n        continue;", audio)

    def test_rotas_exigem_chave_e_perfil_mantem_bloqueios_fisicos(self):
        http = (RAIZ / "src" / "comunicacao.cpp").read_text(encoding="utf-8")
        config = (RAIZ / "platformio.ini").read_text(encoding="utf-8")
        for rota in ("/audio/iniciar", "/audio/finalizar", "/audio/status", "/audio/parar"):
            trecho = http.split(f'servidor.on("{rota}"', 1)[1].split("});", 1)[0]
            self.assertIn("verificarAcesso()", trecho)
        self.assertIn("chaveAudioValida()", http)
        self.assertIn("audioBlocoSequencia > 511", http)
        self.assertIn("cliente_abortou seq=%lu recebido=%u esperado=%u", http)
        self.assertIn("servidor.client().setTimeout(TIMEOUT_CORPO_AUDIO_MS)", http)
        self.assertIn("TIMEOUT_CORPO_AUDIO_MS = 12000", http)
        self.assertRegex(config, r"\[env:bancada_rosto_http\][\s\S]*?-DBIBOU_SERVOS_FISICOS=0")
        self.assertRegex(config, r"\[env:bancada_rosto_http\][\s\S]*?-DBIBOU_MICROFONE_FISICO=0")

    def test_status_http_identifica_capacidades_reais_do_perfil(self):
        http = (RAIZ / "src" / "comunicacao.cpp").read_text(encoding="utf-8")
        for campo in ("componentes_fisicos", "habilitado_sob_demanda", "leitura_apenas_serial",
                      "sensores_gerais", "servos", "motores", "microfone"):
            self.assertIn(campo, http)

    def test_teste_independente_de_som_nao_dispara_sem_comando(self):
        config = (RAIZ / "platformio.ini").read_text(encoding="utf-8")
        perifericos = (RAIZ / "src" / "perifericos.cpp").read_text(encoding="utf-8")
        self.assertIn("[env:teste_alto_falante]", config)
        self.assertIn("diag:audio vcc-ok", perifericos)
        self.assertIn("pico_pcm=400/32768", perifericos)
        self.assertIn("tom=400Hz", perifericos)


if __name__ == "__main__":
    unittest.main()
