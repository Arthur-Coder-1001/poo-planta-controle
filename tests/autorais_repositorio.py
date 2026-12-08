"""Testes autorais: Repository do historico (supervisor/repositorio.py).

Rodam sem abrir o Streamlit e sem a planta: e esse o ganho do padrao.
"""

import csv
import io
from pathlib import Path
import sqlite3
import tempfile
import unittest

from supervisor.registro import RegistroAquisicao
from supervisor.repositorio import (
    RegistroConflitante,
    RepositorioMemoria,
    RepositorioSQLite,
    exportar_csv,
    verificar_contrato,
)


def registro(ciclo=1, sessao="sessao-teste", nivel=50.0, alarmes=()):
    return RegistroAquisicao(
        sessao=sessao, ciclo=ciclo, timestamp=f"2026-01-01T00:00:{ciclo:02d}Z",
        nivel=nivel, temperatura=26.0, bomba=0.0, aquecedor=0.0,
        ultimo_comando=max(ciclo - 1, 0), alarmes=alarmes,
    )


class TestContratoDoRepositorio(unittest.TestCase):
    """O MESMO teste roda contra as duas implementacoes.

    Se uma implementacao nova passar por aqui, ela pode substituir as outras.
    A versao em memoria nao verifica chave primaria nem CHECK do esquema, por
    isso o contrato tambem roda contra o SQLite.
    """

    def test_memoria_cumpre_o_contrato(self):
        verificar_contrato(RepositorioMemoria)

    def test_sqlite_cumpre_o_contrato(self):
        with tempfile.TemporaryDirectory() as diretorio:
            caminho = Path(diretorio) / "historico.sqlite3"
            verificar_contrato(lambda: RepositorioSQLite(caminho))


class TestDeduplicacao(unittest.TestCase):
    """Requisito: atualizar a tela nao pode duplicar registro."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.banco = Path(self.tmp.name) / "historico.sqlite3"

    def repositorios(self):
        return [("memoria", RepositorioMemoria()),
                ("sqlite", RepositorioSQLite(self.banco))]

    def test_gravar_dez_vezes_o_mesmo_ciclo_guarda_um(self):
        for nome, repositorio in self.repositorios():
            with self.subTest(implementacao=nome):
                primeiro = repositorio.salvar(registro(ciclo=1))
                self.assertTrue(primeiro, "a primeira gravacao deveria inserir")
                for _ in range(9):
                    self.assertFalse(repositorio.salvar(registro(ciclo=1)),
                                     "repeticao identica deveria devolver False")
                self.assertEqual(repositorio.contar(), 1)

    def test_mesma_chave_com_outro_valor_e_defeito(self):
        # Repetir a chave com conteudo diferente nao e atualizacao de tela: e
        # sinal de defeito, e precisa aparecer em vez de ser engolido.
        for nome, repositorio in self.repositorios():
            with self.subTest(implementacao=nome):
                repositorio.salvar(registro(ciclo=1, nivel=50.0))
                with self.assertRaises(RegistroConflitante):
                    repositorio.salvar(registro(ciclo=1, nivel=77.0))
                self.assertEqual(repositorio.contar(), 1,
                                 "o conflito nao pode ter gravado nada")

    def test_mesmo_ciclo_em_sessao_diferente_sao_dois_registros(self):
        for nome, repositorio in self.repositorios():
            with self.subTest(implementacao=nome):
                self.assertTrue(repositorio.salvar(registro(ciclo=1, sessao="a")))
                self.assertTrue(repositorio.salvar(registro(ciclo=1, sessao="b")))
                self.assertEqual(repositorio.contar(), 2)


class TestPersistenciaEConsulta(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.banco = Path(self.tmp.name) / "historico.sqlite3"

    def test_historico_sobrevive_a_reabertura(self):
        # E isto que o "reiniciar a tela" da demonstracao exercita: o dado esta
        # no arquivo, nao na memoria do processo.
        primeiro = RepositorioSQLite(self.banco)
        for ciclo in range(1, 6):
            primeiro.salvar(registro(ciclo=ciclo))

        segundo = RepositorioSQLite(self.banco)
        self.assertEqual(segundo.contar(), 5)
        self.assertEqual([r.ciclo for r in segundo.listar()], [1, 2, 3, 4, 5])

    def test_listar_filtra_ordena_e_limita(self):
        repositorio = RepositorioSQLite(self.banco)
        for ciclo in (3, 1, 2):
            repositorio.salvar(registro(ciclo=ciclo, sessao="a"))
        repositorio.salvar(registro(ciclo=1, sessao="b"))

        self.assertEqual([r.ciclo for r in repositorio.listar(sessao="a")], [1, 2, 3])
        self.assertEqual(len(repositorio.listar()), 4)
        self.assertEqual([r.ciclo for r in repositorio.listar(sessao="a", limite=2)],
                         [2, 3], "limite deveria pegar os ciclos mais recentes")
        self.assertEqual(repositorio.listar(sessao="inexistente"), [])

    def test_alarmes_sobrevivem_ida_e_volta(self):
        repositorio = RepositorioSQLite(self.banco)
        repositorio.salvar(registro(ciclo=1, alarmes=("NIVEL_ALTO", "TEMPERATURA_ALTA")))
        recuperado = repositorio.listar()[0]
        self.assertEqual(recuperado.alarmes, ("NIVEL_ALTO", "TEMPERATURA_ALTA"))

    def test_esquema_recusa_valor_fora_da_faixa(self):
        # O CHECK do esquema e a ultima linha de defesa: mesmo que um objeto
        # invalido escapasse da entidade, o banco recusaria.
        RepositorioSQLite(self.banco)
        with sqlite3.connect(self.banco) as conexao:
            with self.assertRaises(sqlite3.IntegrityError):
                conexao.execute(
                    "INSERT INTO aquisicoes VALUES (?,?,?,?,?,?,?,?,?)",
                    ("s", 1, "t", 150.0, 26.0, 0.0, 0.0, 0, ""),
                )

    def test_criar_duas_vezes_nao_apaga_o_historico(self):
        # CREATE TABLE IF NOT EXISTS: abrir a tela de novo nao pode zerar nada.
        RepositorioSQLite(self.banco).salvar(registro(ciclo=1))
        self.assertEqual(RepositorioSQLite(self.banco).contar(), 1)


class TestExportacaoCsv(unittest.TestCase):
    def test_csv_contem_os_dados_consultados(self):
        registros = [registro(ciclo=1, nivel=50.5), registro(ciclo=2, nivel=51.5)]
        texto = exportar_csv(registros)
        linhas = list(csv.reader(io.StringIO(texto)))

        self.assertEqual(linhas[0][0], "sessao", "a primeira linha deveria ser o cabecalho")
        self.assertEqual(len(linhas), 3, "cabecalho mais dois registros")
        self.assertEqual(linhas[1][1], "1")
        self.assertEqual(linhas[2][3], "51.5")

    def test_csv_de_lista_vazia_tem_somente_cabecalho(self):
        self.assertEqual(len(list(csv.reader(io.StringIO(exportar_csv([]))))), 1)


if __name__ == "__main__":
    unittest.main()
