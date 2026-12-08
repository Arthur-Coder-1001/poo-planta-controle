"""Testes autorais: RegistroAquisicao (supervisor/registro.py).

Responsabilidade verificada: so existir registro que cumpre o contrato, e
traduzir telemetria.json para a entidade do historico.
"""

import copy
import json
from pathlib import Path
import tempfile
import unittest

from supervisor.registro import (
    RegistroAquisicao,
    TelemetriaInvalida,
    carregar_telemetria,
)

TELEMETRIA_BOA = {
    "versao": 1,
    "sessao": "sessao-teste",
    "ciclo": 4,
    "timestamp": "2026-01-01T00:00:00Z",
    "leituras": [
        {"tag": "LT-01", "tipo": "nivel", "valor": 63.25, "unidade": "%", "status": "operando"},
        {"tag": "TT-01", "tipo": "temperatura", "valor": 24.455, "unidade": "C", "status": "operando"},
    ],
    "atuadores": {"bomba": 100.0, "aquecedor": 0.0},
    "ultimo_comando": 3,
    "alarmes": [{"codigo": "NIVEL_ALTO", "mensagem": "x", "severidade": "alta"}],
}


def telemetria(**alteracoes):
    documento = copy.deepcopy(TELEMETRIA_BOA)
    documento.update(alteracoes)
    return documento


class TestRegistroValido(unittest.TestCase):
    def test_caso_comum_le_as_duas_grandezas(self):
        registro = RegistroAquisicao.da_telemetria(telemetria())
        self.assertEqual(registro.chave, ("sessao-teste", 4))
        self.assertEqual(registro.nivel, 63.25)
        self.assertEqual(registro.temperatura, 24.455)
        self.assertEqual(registro.bomba, 100.0)
        self.assertEqual(registro.ultimo_comando, 3)
        self.assertEqual(registro.alarmes, ("NIVEL_ALTO",))

    def test_fronteiras_zero_e_cem_sao_validas(self):
        documento = telemetria()
        documento["leituras"][0]["valor"] = 0.0
        documento["leituras"][1]["valor"] = 100.0
        documento["atuadores"] = {"bomba": 0.0, "aquecedor": 100.0}
        registro = RegistroAquisicao.da_telemetria(documento)
        self.assertEqual(registro.nivel, 0.0)
        self.assertEqual(registro.temperatura, 100.0)
        self.assertEqual(registro.aquecedor, 100.0)

    def test_telemetria_sem_alarmes_e_valida(self):
        registro = RegistroAquisicao.da_telemetria(telemetria(alarmes=[]))
        self.assertEqual(registro.alarmes, ())

    def test_diagnostico_de_obsolescencia_nao_entra_no_registro(self):
        # Com a planta parada o controlador republica o MESMO ciclo e acrescenta
        # AQUISICAO_OBSOLETA. Esse codigo depende do relogio, nao da aquisicao:
        # se entrasse no registro, o mesmo (sessao, ciclo) teria dois conteudos.
        obsoleta = {"codigo": "AQUISICAO_OBSOLETA", "mensagem": "y", "severidade": "media"}
        recente = RegistroAquisicao.da_telemetria(telemetria())
        republicada = RegistroAquisicao.da_telemetria(
            telemetria(alarmes=TELEMETRIA_BOA["alarmes"] + [obsoleta])
        )
        self.assertEqual(republicada.alarmes, ("NIVEL_ALTO",),
                         "o alarme do processo fica; o diagnostico de comunicacao nao")
        self.assertEqual(republicada, recente, "a mesma aquisicao deve virar o mesmo registro")

    def test_identidade_e_o_par_sessao_ciclo(self):
        # O timestamp NAO entra na identidade: ciclos rapidos podem repetir o
        # mesmo segundo, e por isso ele nao serve como chave.
        mesma_chave = RegistroAquisicao.da_telemetria(
            telemetria(timestamp="2026-01-01T00:00:09Z")
        )
        self.assertEqual(mesma_chave.chave,
                         RegistroAquisicao.da_telemetria(telemetria()).chave)


class TestRegistroRecusa(unittest.TestCase):
    def recusa(self, documento, motivo):
        with self.subTest(motivo=motivo):
            with self.assertRaises(TelemetriaInvalida, msg=motivo):
                RegistroAquisicao.da_telemetria(documento)

    def test_envelope_fora_do_contrato(self):
        for documento in [None, [], "texto", 7]:
            self.recusa(documento, f"{type(documento).__name__} nao e objeto")
        self.recusa({}, "objeto vazio")
        self.recusa(telemetria(sessao=""), "sessao vazia")
        self.recusa(telemetria(ciclo=0), "ciclo zero")
        self.recusa(telemetria(ciclo=-1), "ciclo negativo")
        self.recusa(telemetria(ciclo=1.5), "ciclo fracionario")
        self.recusa(telemetria(ciclo=True), "ciclo booleano")
        self.recusa(telemetria(ultimo_comando=-1), "ultimo_comando negativo")
        self.recusa(telemetria(timestamp=""), "timestamp vazio")

    def test_leituras_fora_do_contrato(self):
        self.recusa(telemetria(leituras=[]), "sem leituras")
        self.recusa(telemetria(leituras="LT-01"), "leituras nao e lista")

        sem_temperatura = telemetria()
        sem_temperatura["leituras"] = sem_temperatura["leituras"][:1]
        self.recusa(sem_temperatura, "falta a segunda grandeza")

        unidade_errada = telemetria()
        unidade_errada["leituras"][0]["unidade"] = "C"
        self.recusa(unidade_errada, "unidade incompativel com o tipo")

        tipo_errado = telemetria()
        tipo_errado["leituras"][0]["tipo"] = "vazao"
        self.recusa(tipo_errado, "tipo desconhecido")

        fora_da_faixa = telemetria()
        fora_da_faixa["leituras"][0]["valor"] = 101.0
        self.recusa(fora_da_faixa, "valor acima de 100")

        texto_no_valor = telemetria()
        texto_no_valor["leituras"][0]["valor"] = "63.25"
        self.recusa(texto_no_valor, "valor como texto")

        booleano_no_valor = telemetria()
        booleano_no_valor["leituras"][0]["valor"] = True
        self.recusa(booleano_no_valor, "valor booleano (True vale 1 em Python)")

        # Mesmas regras de significado do controlador.
        em_falha = telemetria()
        em_falha["leituras"][0]["status"] = "falha"
        self.recusa(em_falha, "leitura com status falha")

        nivel_repetido = telemetria()
        nivel_repetido["leituras"].append(dict(nivel_repetido["leituras"][0], tag="LT-02"))
        self.recusa(nivel_repetido, "duas leituras de nivel")

        tag_repetida = telemetria()
        tag_repetida["leituras"][1]["tag"] = "LT-01"
        self.recusa(tag_repetida, "tag repetida")

    def test_alarmes_fora_do_contrato(self):
        sem_alarmes = telemetria()
        del sem_alarmes["alarmes"]
        self.recusa(sem_alarmes, "campo alarmes e obrigatorio")
        self.recusa(telemetria(alarmes=["NIVEL_ALTO"]),
                    "alarme que nao e objeto nao pode sumir em silencio")
        self.recusa(telemetria(alarmes=[{"mensagem": "x"}]), "alarme sem codigo")

    def test_atuadores_fora_do_contrato(self):
        self.recusa(telemetria(atuadores={"bomba": 0.0}), "atuadores incompletos")
        self.recusa(telemetria(atuadores={"bomba": 0.0, "aquecedor": 0.0, "x": 1.0}),
                    "atuador desconhecido")
        self.recusa(telemetria(atuadores={"bomba": 101.0, "aquecedor": 0.0}),
                    "atuador acima de 100")

    def test_construcao_direta_tambem_valida(self):
        # A entidade se protege mesmo sem passar por da_telemetria.
        with self.assertRaises(TelemetriaInvalida):
            RegistroAquisicao(sessao="", ciclo=1, timestamp="t", nivel=1.0,
                              temperatura=1.0, bomba=0.0, aquecedor=0.0,
                              ultimo_comando=0)
        with self.assertRaises(TelemetriaInvalida):
            RegistroAquisicao(sessao="s", ciclo=1, timestamp="t", nivel=120.0,
                              temperatura=1.0, bomba=0.0, aquecedor=0.0,
                              ultimo_comando=0)


class TestCarregarTelemetria(unittest.TestCase):
    def test_arquivo_ausente_e_json_invalido_tem_causas_distintas(self):
        with tempfile.TemporaryDirectory() as diretorio:
            caminho = Path(diretorio) / "telemetria.json"

            with self.assertRaises(FileNotFoundError):
                carregar_telemetria(caminho)

            caminho.write_text("{", encoding="utf-8")
            with self.assertRaises(TelemetriaInvalida):
                carregar_telemetria(caminho)

            # Arquivo estranho vira TelemetriaInvalida, que a tela sabe mostrar,
            # e nao uma excecao que derruba a pagina.
            caminho.write_bytes(b"\xff\xfe{}")
            with self.assertRaises(TelemetriaInvalida):
                carregar_telemetria(caminho)
            caminho.write_text("[" * 200000, encoding="utf-8")
            with self.assertRaises(TelemetriaInvalida):
                carregar_telemetria(caminho)

            caminho.write_text(json.dumps(TELEMETRIA_BOA), encoding="utf-8")
            self.assertEqual(carregar_telemetria(caminho)["ciclo"], 4)


if __name__ == "__main__":
    unittest.main()
