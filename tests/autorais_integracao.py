"""Testes autorais de integracao: o caminho completo do sistema.

Cobre o que o enunciado pede como "um caminho completo da planta ate a
telemetria e a tela", mais a confirmacao de atuacao, a troca de politica e a
recuperacao depois de uma falha.

Usa o executavel real do controlador em C++, nao um substituto.
"""

from datetime import datetime, timedelta, timezone
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
import unittest.mock

from planta.simulador import Planta, gravar_json
from supervisor.registro import RegistroAquisicao
from supervisor.repositorio import RepositorioSQLite

RAIZ = Path(__file__).resolve().parents[1]
CONTROLADOR = Path(os.environ.get("POO_CONTROLADOR", RAIZ / "build/controlador")).resolve()
APP = RAIZ / "supervisor" / "app.py"


class CaminhoCompleto(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.dados = Path(self.tmp.name)
        self.planta = Planta(seed=7, sessao="integracao")

    def passo_da_planta(self):
        estado = self.planta.passo(self.dados / "comando_planta.json")
        gravar_json(self.dados / "planta.json", estado)
        return estado

    def rodar_controlador(self, politica="histerese"):
        return subprocess.run(
            [str(CONTROLADOR), "--dados", str(self.dados), "--uma-vez",
             "--politica", politica],
            capture_output=True, text=True, timeout=15,
        )

    def ler(self, nome):
        return json.loads((self.dados / nome).read_text(encoding="utf-8"))

    # ------------------------------------------------------------------
    def test_planta_controlador_telemetria_registro_e_banco(self):
        estado = self.passo_da_planta()
        self.assertEqual(self.rodar_controlador().returncode, 0)

        telemetria = self.ler("telemetria.json")

        # A telemetria preserva a origem, valor por valor.
        for campo in ["versao", "sessao", "ciclo", "timestamp", "leituras",
                      "atuadores", "ultimo_comando"]:
            self.assertEqual(telemetria[campo], estado[campo],
                             f"campo {campo} perdeu o significado da origem")
        self.assertIsInstance(telemetria["alarmes"], list)

        # O supervisorio revalida e transforma em entidade do historico.
        registro = RegistroAquisicao.da_telemetria(telemetria)
        self.assertEqual(registro.sessao, "integracao")
        self.assertEqual(registro.ciclo, estado["ciclo"])
        self.assertEqual(registro.nivel, estado["leituras"][0]["valor"])

        # E o repositorio persiste.
        repositorio = RepositorioSQLite(self.dados / "historico.sqlite3")
        self.assertTrue(repositorio.salvar(registro))
        self.assertEqual(repositorio.contar(), 1)

    def test_comando_e_confirmado_no_ciclo_seguinte(self):
        # Ciclo 1: nivel comeca perto de 50, dentro da banda morta.
        self.passo_da_planta()
        self.rodar_controlador()
        comando = self.ler("comando_planta.json")
        self.assertEqual(comando["sessao"], "integracao")
        self.assertIs(type(comando["id"]), int)

        # A planta le o comando e reporta o resultado no estado seguinte.
        estado = self.passo_da_planta()
        self.assertIsNone(estado["erro_comando"], "a planta recusou nosso comando")
        self.assertEqual(estado["ultimo_comando"], comando["id"])
        self.assertEqual(estado["atuadores"], comando["atuadores"])

        # Agora o controlador reconhece a confirmacao e publica isso.
        self.rodar_controlador()
        self.assertTrue(self.ler("telemetria.json")["confirmacao"]["confirmado"])
        self.assertEqual(self.ler("telemetria.json")["confirmacao"]["id_confirmado"],
                         comando["id"])

        # Releitura do MESMO ciclo (comum no modo continuo): nao ha comando
        # novo, mas a confirmacao e da aquisicao e nao pode desaparecer.
        self.rodar_controlador()
        releitura = self.ler("telemetria.json")
        self.assertIsNone(releitura["atuacao_solicitada"])
        self.assertEqual(releitura["confirmacao"],
                         {"confirmado": True, "id_confirmado": comando["id"]})

    def test_linha_de_comando_recusa_numero_invalido(self):
        for opcao, valor in [("--intervalo", "abc"), ("--intervalo", "nan"),
                             ("--intervalo", "1e300"), ("--intervalo", "1.5x"),
                             ("--limite-obsolescencia", "10abc"),
                             ("--limite-obsolescencia", "abc")]:
            with self.subTest(opcao=opcao, valor=valor):
                resultado = subprocess.run(
                    [str(CONTROLADOR), "--dados", str(self.dados), opcao, valor],
                    capture_output=True, text=True, timeout=15,
                )
                self.assertEqual(resultado.returncode, 2)
                self.assertTrue(resultado.stderr.strip())

    def test_atuacao_muda_as_leituras_seguintes(self):
        # Esvazia o tanque ate a histerese ligar a bomba, e confirma que a
        # leitura reage. E a malha fechada funcionando.
        nivel_anterior = None
        ligou = False
        for _ in range(12):
            estado = self.passo_da_planta()
            self.rodar_controlador()
            comando = self.ler("comando_planta.json")
            if comando["atuadores"]["bomba"] > 0:
                ligou = True
                nivel_anterior = estado["leituras"][0]["valor"]
                break
        self.assertTrue(ligou, "a bomba deveria ter ligado ao cair abaixo de 45%")

        self.passo_da_planta()
        estado = self.passo_da_planta()
        self.assertGreater(estado["leituras"][0]["valor"], nivel_anterior,
                           "com a bomba ligada o nivel deveria subir")

    def test_histerese_mantem_a_banda_morta_entre_processos(self):
        """O teste que prova que a banda morta existe de verdade.

        O controlador roda com --uma-vez: o processo morre a cada ciclo. Se a
        memoria da politica nao atravessasse essa fronteira, a histerese
        viraria um comparador simples e o atuador chavearia a cada ciclo --
        exatamente o que ela existe para evitar.
        """
        pedidos = []
        for _ in range(14):
            self.passo_da_planta()
            self.rodar_controlador()
            pedidos.append(self.ler("comando_planta.json")["atuadores"]["bomba"])

        self.assertIn(100.0, pedidos, "a bomba deveria ligar ao cair abaixo de 45%")

        # Conta quantas vezes a decisao mudou de estado.
        trocas = sum(1 for anterior, atual in zip(pedidos, pedidos[1:])
                     if anterior != atual)
        self.assertLessEqual(
            trocas, 2,
            f"a banda morta deveria limitar o chaveamento, houve {trocas} trocas "
            f"em 14 ciclos: {pedidos}"
        )

        # E a memoria tem de estar visivel no arquivo de estado.
        estado = self.ler("controlador_estado.json")
        self.assertEqual(estado["politica"], "histerese")
        self.assertIn("bomba_ligada", estado["memoria_politica"])

    def test_trocar_de_politica_nao_injeta_memoria_alheia(self):
        # Liga a bomba pela histerese e grava a memoria.
        for _ in range(8):
            self.passo_da_planta()
            self.rodar_controlador(politica="histerese")
        self.assertEqual(self.ler("controlador_estado.json")["politica"], "histerese")

        # Agora roda a proporcional: ela nao tem memoria, e nao pode receber a
        # da histerese. O estado passa a pertencer a ela.
        self.passo_da_planta()
        self.rodar_controlador(politica="proporcional")
        estado = self.ler("controlador_estado.json")
        self.assertEqual(estado["politica"], "proporcional")
        self.assertEqual(estado["memoria_politica"], {},
                         "politica sem memoria deveria gravar memoria vazia")

    def test_politicas_diferentes_pedem_atuacoes_diferentes(self):
        # Mesma aquisicao, duas politicas: o comando emitido tem de diferir.
        self.passo_da_planta()
        self.rodar_controlador(politica="histerese")
        por_histerese = self.ler("comando_planta.json")["atuadores"]

        # Apaga a memoria para o segundo controlador tratar o ciclo como novo.
        (self.dados / "controlador_estado.json").unlink()
        self.rodar_controlador(politica="proporcional")
        por_proporcional = self.ler("comando_planta.json")["atuadores"]

        self.assertNotEqual(por_histerese, por_proporcional,
                            "as duas politicas deveriam pedir atuacoes diferentes")
        self.assertEqual(self.ler("telemetria.json")["politica"], "proporcional")

    def test_falha_e_recuperacao_sem_perder_o_snapshot(self):
        self.passo_da_planta()
        self.assertEqual(self.rodar_controlador().returncode, 0)
        telemetria_boa = self.ler("telemetria.json")

        # Corrompe a aquisicao: o controlador precisa sinalizar e NAO publicar.
        (self.dados / "planta.json").write_text("{", encoding="utf-8")
        falha = self.rodar_controlador()
        self.assertNotEqual(falha.returncode, 0, "falha precisa chegar ao codigo de saida")
        self.assertTrue(falha.stderr.strip(), "falha precisa produzir diagnostico")
        self.assertEqual(self.ler("telemetria.json"), telemetria_boa,
                         "o snapshot anterior nao pode ser sobrescrito")

        # Recupera sozinho no ciclo seguinte, sem reiniciar nada.
        self.passo_da_planta()
        self.assertEqual(self.rodar_controlador().returncode, 0)
        self.assertGreater(self.ler("telemetria.json")["ciclo"], telemetria_boa["ciclo"])

    def test_reinicio_da_planta_gera_sessao_nova_e_reinicia_ids(self):
        self.passo_da_planta()
        self.rodar_controlador()
        self.assertEqual(self.ler("comando_planta.json")["sessao"], "integracao")

        # Planta reiniciada: sessao nova, ciclo volta a 1.
        self.planta = Planta(seed=7, sessao="integracao-2")
        self.passo_da_planta()
        self.rodar_controlador()
        comando = self.ler("comando_planta.json")
        self.assertEqual(comando["sessao"], "integracao-2")
        self.assertEqual(comando["id"], 1, "sessao nova deveria reiniciar os ids")


class CaminhoDoBanco(unittest.TestCase):
    """O banco e uma preocupacao de implantacao, separavel do contrato.

    Existe porque o SQLite precisa de travamento de arquivo e algumas montagens
    nao oferecem isso: numa pasta do Windows montada no Linux ele falha com
    "disk I/O error" enquanto os JSON do contrato gravam normalmente.
    """

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.dados = Path(self.tmp.name)

    def test_padrao_fica_dentro_da_pasta_de_dados(self):
        from supervisor.app import _caminho_banco
        with unittest.mock.patch.dict(os.environ, {}, clear=False):
            os.environ.pop("POO_BANCO", None)
            self.assertEqual(_caminho_banco(self.dados),
                             str(self.dados / "historico.sqlite3"))

    def test_poo_banco_move_o_banco_para_fora(self):
        from supervisor.app import _caminho_banco
        outro = str(Path(self.tmp.name) / "fora" / "h.sqlite3")
        with unittest.mock.patch.dict(os.environ, {"POO_BANCO": outro}):
            self.assertEqual(_caminho_banco(self.dados), outro)

    def test_banco_inacessivel_mostra_erro_e_nao_quebra_a_tela(self):
        from streamlit.testing.v1 import AppTest

        # Telemetria valida, para a tela chegar ate a persistencia.
        estado = Planta(seed=7, sessao="banco-ruim").passo(self.dados / "ausente")
        estado["alarmes"] = []
        estado["confirmacao"] = {"confirmado": False, "id_confirmado": 0}
        estado["atuacao_solicitada"] = None
        estado["idade_segundos"] = 0
        estado["limite_obsolescencia_segundos"] = 10
        estado["politica"] = "histerese"
        gravar_json(self.dados / "telemetria.json", estado)

        inacessivel = str(self.dados / "pasta_que_nao_existe" / "h.sqlite3")
        with unittest.mock.patch.dict(
            os.environ, {"POO_DADOS": str(self.dados), "POO_BANCO": inacessivel}
        ):
            tela = AppTest.from_file(str(APP)).run(timeout=30)

        self.assertFalse(tela.exception,
                         "a tela nao pode quebrar por causa do banco")
        self.assertTrue(tela.error, "deveria mostrar erro visivel")
        self.assertTrue(any("POO_BANCO" in e.value for e in tela.error),
                        "o erro deveria instruir o conserto")
        # O estado atual continua visivel mesmo sem historico.
        self.assertTrue(tela.metric, "as metricas do estado atual devem continuar")


class TelaDoSupervisorio(unittest.TestCase):
    """Verifica a tela pelo AppTest, sem subir servidor."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.dados = Path(self.tmp.name)

    def publicar_telemetria(self, ciclo=1, nivel=63.25, alarmes=None):
        estado = Planta(seed=7, sessao="tela-autoral").passo(self.dados / "ausente")
        estado["ciclo"] = ciclo
        estado["leituras"][0]["valor"] = nivel
        estado["alarmes"] = alarmes if alarmes is not None else []
        estado["confirmacao"] = {"confirmado": True, "id_confirmado": 3}
        estado["atuacao_solicitada"] = {"id": 4, "bomba": 100.0, "aquecedor": 0.0}
        estado["idade_segundos"] = 0
        estado["limite_obsolescencia_segundos"] = 10
        estado["politica"] = "histerese"
        gravar_json(self.dados / "telemetria.json", estado)
        return estado

    def rodar_tela(self):
        from streamlit.testing.v1 import AppTest
        from unittest.mock import patch

        with patch.dict(os.environ, {"POO_DADOS": str(self.dados)}):
            return AppTest.from_file(str(APP)).run(timeout=30)

    def test_tela_mostra_o_valor_recebido_e_nao_duplica_ao_atualizar(self):
        self.publicar_telemetria(ciclo=1, nivel=63.25)

        tela = self.rodar_tela()
        self.assertFalse(tela.exception)
        conteudo = " ".join(tabela.value.to_string() for tabela in tela.dataframe)
        self.assertIn("63.25", conteudo, "a tabela deveria mostrar o valor recebido")
        self.assertIn("LT-01", conteudo, "a tabela deveria mostrar a tag")

        banco = RepositorioSQLite(self.dados / "historico.sqlite3")
        self.assertEqual(banco.contar(), 1)

        # Requisito central: atualizar a tela nao duplica registro.
        for _ in range(3):
            self.assertFalse(self.rodar_tela().exception)
        self.assertEqual(banco.contar(), 1,
                         "reexecutar a tela nao pode duplicar o historico")

        # Ciclo novo: ai sim entra mais um registro.
        self.publicar_telemetria(ciclo=2, nivel=64.0)
        self.rodar_tela()
        self.assertEqual(banco.contar(), 2)

    def test_tela_marca_obsoleto_o_snapshot_congelado(self):
        # Controlador parado ha 1 hora: o snapshot ficou com idade_segundos=0.
        # So o relogio da propria tela percebe que o dado envelheceu.
        estado = self.publicar_telemetria()
        uma_hora_atras = datetime.now(timezone.utc) - timedelta(hours=1)
        estado["timestamp"] = uma_hora_atras.strftime("%Y-%m-%dT%H:%M:%SZ")
        gravar_json(self.dados / "telemetria.json", estado)

        tela = self.rodar_tela()
        self.assertFalse(tela.exception)
        self.assertTrue(any("obsoleta" in aviso.value for aviso in tela.warning),
                        "snapshot de 1 hora atras deveria ser marcado como obsoleto")
        idade = next(m.value for m in tela.metric if m.label == "Idade da aquisicao")
        self.assertGreaterEqual(int(idade.rstrip("s")), 3600)
        self.assertTrue(any("tela-autoral" in legenda.value and estado["timestamp"] in legenda.value
                            for legenda in tela.caption),
                        "a tela deveria mostrar a origem: sessao, ciclo e timestamp")

    def test_tela_se_atualiza_sozinha_a_cada_segundo(self):
        # Sem releitura automatica a tela fica parada no ciclo em que foi
        # aberta: idade, aviso de obsoleto e alarmes curtos so mudam se alguem
        # recarregar a pagina, e o historico so grava esses ciclos. O modulo 02
        # do curso usa @st.fragment(run_every=1.0); o espiao confere o pedido.
        import streamlit as st
        from unittest.mock import patch

        pedidos = []
        original = st.fragment

        def espiao(func=None, **opcoes):
            pedidos.append(opcoes.get("run_every"))
            return original(func, **opcoes)

        self.publicar_telemetria()
        with patch.object(st, "fragment", espiao):
            tela = self.rodar_tela()
        self.assertFalse(tela.exception)
        self.assertTrue(any(intervalo is not None and float(intervalo) <= 1.0 for intervalo in pedidos),
                        "a tela deveria pedir ao Streamlit para reler a telemetria a cada segundo")
        conteudo = " ".join(tabela.value.to_string() for tabela in tela.dataframe)
        self.assertIn("63.25", conteudo, "a parte que se atualiza continua mostrando as leituras")

    def test_planta_parada_nao_gera_conflito_no_historico(self):
        # Caso real da demonstracao: a tela grava o ciclo 5 enquanto ele e
        # recente; a planta para; o controlador republica o MESMO ciclo com
        # AQUISICAO_OBSOLETA. Antes da correcao, a tela mostrava "Conflito de
        # historico" justamente na falha que a apresentacao precisa mostrar.
        estado = self.publicar_telemetria(ciclo=5)
        self.assertFalse(self.rodar_tela().exception)

        estado["alarmes"] = [{"codigo": "AQUISICAO_OBSOLETA",
                              "mensagem": "Aquisicao com 14s, acima do limite de 10s",
                              "severidade": "media"}]
        gravar_json(self.dados / "telemetria.json", estado)
        tela = self.rodar_tela()

        self.assertFalse(tela.exception)
        self.assertFalse(any("Conflito" in erro.value for erro in tela.error),
                         "republicar o mesmo ciclo com o diagnostico nao e conflito")
        self.assertTrue(any("AQUISICAO_OBSOLETA" in aviso.value for aviso in tela.warning),
                        "o diagnostico continua aparecendo ao vivo na tela")
        banco = RepositorioSQLite(self.dados / "historico.sqlite3")
        self.assertEqual(banco.contar(), 1, "continua um registro so para o ciclo 5")
        self.assertEqual(banco.listar()[0].alarmes, (), "o historico guarda so alarmes do processo")

    def test_tela_avisa_quando_a_telemetria_falta_ou_esta_invalida(self):
        sem_arquivo = self.rodar_tela()
        self.assertFalse(sem_arquivo.exception)
        self.assertTrue(sem_arquivo.warning or sem_arquivo.error,
                        "arquivo ausente deveria gerar aviso visivel")

        (self.dados / "telemetria.json").write_text("{", encoding="utf-8")
        invalido = self.rodar_tela()
        self.assertFalse(invalido.exception)
        self.assertTrue(invalido.error, "JSON invalido deveria gerar erro visivel")

    def test_tela_mostra_alarme_recebido(self):
        self.publicar_telemetria(
            alarmes=[{"codigo": "NIVEL_ALTO", "mensagem": "Nivel em 95.0%",
                      "severidade": "alta"}]
        )
        tela = self.rodar_tela()
        self.assertFalse(tela.exception)
        textos = " ".join(elemento.value for elemento in tela.error)
        self.assertIn("NIVEL_ALTO", textos, "alarme de severidade alta deveria virar erro na tela")


if __name__ == "__main__":
    unittest.main()
