"""Padrao Repository: isola a persistencia do historico de aquisicoes.

O problema que resolve: sem ele, a tela do Streamlit conheceria o nome da
tabela e das colunas, e nenhum teste de historico rodaria sem abrir a interface.

O contrato fala a linguagem do dominio (salvar, listar, contar, sessoes) e nao
a linguagem do banco: nao existe executar_sql(texto) aqui. Todo o SQL mora em
RepositorioSQLite; RepositorioMemoria existe para os testes de regra rodarem
sem arquivo nenhum.
"""

from __future__ import annotations

from abc import ABC, abstractmethod
from contextlib import closing
import csv
import io
import sqlite3
from typing import Iterable, Optional

from supervisor.registro import RegistroAquisicao

# Esquema da tabela. A chave primaria composta (sessao, ciclo) e a identidade
# da aquisicao; os CHECK repetem as faixas do contrato como ultima defesa.
ESQUEMA = """
CREATE TABLE IF NOT EXISTS aquisicoes (
    sessao          TEXT    NOT NULL,
    ciclo           INTEGER NOT NULL,
    timestamp       TEXT    NOT NULL,
    nivel           REAL    NOT NULL CHECK (nivel BETWEEN 0 AND 100),
    temperatura     REAL    NOT NULL CHECK (temperatura BETWEEN 0 AND 100),
    bomba           REAL    NOT NULL CHECK (bomba BETWEEN 0 AND 100),
    aquecedor       REAL    NOT NULL CHECK (aquecedor BETWEEN 0 AND 100),
    ultimo_comando  INTEGER NOT NULL CHECK (ultimo_comando >= 0),
    alarmes         TEXT    NOT NULL,
    PRIMARY KEY (sessao, ciclo)
);
"""

# Ordem das colunas usada em todo INSERT e SELECT deste modulo.
COLUNAS = (
    "sessao",
    "ciclo",
    "timestamp",
    "nivel",
    "temperatura",
    "bomba",
    "aquecedor",
    "ultimo_comando",
    "alarmes",
)


class RegistroConflitante(ValueError):
    """Mesma chave (sessao, ciclo) com conteudo diferente.

    Repetir a MESMA aquisicao e inofensivo: a tela so atualizou. Repetir a
    chave com outro valor significa defeito, e defeito nao deve ser engolido.
    """


# ABC + @abstractmethod: classe abstrata em Python. Nao pode ser instanciada,
# e toda implementacao e obrigada a definir os quatro metodos.
class RepositorioHistorico(ABC):
    """Contrato do repositorio, em linguagem de dominio."""

    @abstractmethod
    def salvar(self, registro: RegistroAquisicao) -> bool:
        """Grava o registro. Devolve True se inseriu, False se ja existia igual.

        Lanca RegistroConflitante quando a chave existe com conteudo diferente.
        """

    @abstractmethod
    def listar(self, sessao: Optional[str] = None,
               limite: Optional[int] = None) -> list[RegistroAquisicao]:
        """Devolve os registros em ordem de sessao e ciclo."""

    @abstractmethod
    def contar(self) -> int:
        """Quantidade de registros guardados."""

    @abstractmethod
    def sessoes(self) -> list[str]:
        """Sessoes presentes no historico, da mais recente para a mais antiga."""


# Campos que precisam ser iguais para dois registros com a mesma chave serem
# "a mesma aquisicao" (repeticao inofensiva) e nao um conflito.
def _comparaveis(registro: RegistroAquisicao) -> tuple:
    return (
        registro.timestamp,
        registro.nivel,
        registro.temperatura,
        registro.bomba,
        registro.aquecedor,
        registro.ultimo_comando,
        registro.alarmes_em_texto(),
    )


class RepositorioMemoria(RepositorioHistorico):
    """Implementacao em memoria, para testar a regra sem banco nem arquivo."""

    def __init__(self) -> None:
        self._registros: dict[tuple[str, int], RegistroAquisicao] = {}

    def salvar(self, registro: RegistroAquisicao) -> bool:
        existente = self._registros.get(registro.chave)
        if existente is not None:
            if _comparaveis(existente) != _comparaveis(registro):
                raise RegistroConflitante(
                    f"ciclo {registro.ciclo} da sessao {registro.sessao} ja existe com outro conteudo"
                )
            return False
        self._registros[registro.chave] = registro
        return True

    def listar(self, sessao: Optional[str] = None,
               limite: Optional[int] = None) -> list[RegistroAquisicao]:
        selecionados = [
            registro
            for registro in self._registros.values()
            if sessao is None or registro.sessao == sessao
        ]
        selecionados.sort(key=lambda registro: registro.chave)
        # limite = quantos registros do FIM manter (os mais novos). limite=0
        # devolve lista vazia; None devolve tudo.
        if limite is not None:
            selecionados = selecionados[-limite:] if limite > 0 else []
        return selecionados

    def contar(self) -> int:
        return len(self._registros)

    # Ordem de gravacao invertida: a sessao gravada por ultimo vem primeiro.
    def sessoes(self) -> list[str]:
        # dict preserva a ordem de insercao: guarda a ULTIMA posicao de cada sessao.
        ultima: dict[str, int] = {}
        for posicao, registro in enumerate(self._registros.values()):
            ultima[registro.sessao] = posicao
        return sorted(ultima, key=ultima.__getitem__, reverse=True)


class RepositorioSQLite(RepositorioHistorico):
    """Implementacao em SQLite. Todo o SQL do projeto esta nesta classe."""

    def __init__(self, caminho: str) -> None:
        self._caminho = str(caminho)
        with closing(self._conectar()) as conexao:
            with conexao:
                conexao.executescript(ESQUEMA)

    # Uma conexao curta por operacao, fechada com closing(): a tela do
    # Streamlit roda o script inteiro a cada atualizacao e nao guarda conexao.
    def _conectar(self) -> sqlite3.Connection:
        return sqlite3.connect(self._caminho)

    def salvar(self, registro: RegistroAquisicao) -> bool:
        valores = (
            registro.sessao,
            registro.ciclo,
            registro.timestamp,
            registro.nivel,
            registro.temperatura,
            registro.bomba,
            registro.aquecedor,
            registro.ultimo_comando,
            registro.alarmes_em_texto(),
        )
        with closing(self._conectar()) as conexao:
            # "with conexao" confirma em sucesso e desfaz em erro.
            with conexao:
                cursor = conexao.execute(
                    f"INSERT INTO aquisicoes ({', '.join(COLUNAS)}) "
                    f"VALUES ({', '.join('?' * len(COLUNAS))}) "
                    "ON CONFLICT (sessao, ciclo) DO NOTHING",
                    valores,
                )
                # Valores sempre por '?': montar SQL com f-string de dado quebra
                # com apostrofo e abre injecao de SQL.
                if cursor.rowcount == 1:
                    return True
                existente = conexao.execute(
                    f"SELECT {', '.join(COLUNAS)} FROM aquisicoes "
                    "WHERE sessao = ? AND ciclo = ?",
                    registro.chave,
                ).fetchone()
        if existente is None:
            raise RegistroConflitante("conflito sem registro existente")
        if _comparaveis(_do_banco(existente)) != _comparaveis(registro):
            raise RegistroConflitante(
                f"ciclo {registro.ciclo} da sessao {registro.sessao} ja existe com outro conteudo"
            )
        return False

    def listar(self, sessao: Optional[str] = None,
               limite: Optional[int] = None) -> list[RegistroAquisicao]:
        consulta = f"SELECT {', '.join(COLUNAS)} FROM aquisicoes"
        parametros: list = []
        if sessao is not None:
            consulta += " WHERE sessao = ?"
            parametros.append(sessao)
        consulta += " ORDER BY sessao, ciclo"
        with closing(self._conectar()) as conexao:
            linhas = conexao.execute(consulta, parametros).fetchall()
        registros = [_do_banco(linha) for linha in linhas]
        # Mesma regra da versao em memoria: limite=0 -> vazio, None -> tudo.
        if limite is not None:
            registros = registros[-limite:] if limite > 0 else []
        return registros

    def contar(self) -> int:
        with closing(self._conectar()) as conexao:
            return int(conexao.execute("SELECT COUNT(*) FROM aquisicoes").fetchone()[0])

    # Mais recente primeiro pela ORDEM DE GRAVACAO (rowid), igual a versao em
    # memoria. Ordenar pelo maior ciclo poria uma sessao antiga e longa na
    # frente da sessao nova que acabou de comecar depois de um reinicio.
    def sessoes(self) -> list[str]:
        with closing(self._conectar()) as conexao:
            linhas = conexao.execute(
                "SELECT sessao FROM aquisicoes "
                "GROUP BY sessao ORDER BY MAX(rowid) DESC"
            ).fetchall()
        return [linha[0] for linha in linhas]


# Converte uma linha do SELECT de volta em RegistroAquisicao (que se valida
# de novo no __post_init__: dado corrompido no banco tambem e recusado).
def _do_banco(linha: Iterable) -> RegistroAquisicao:
    (sessao, ciclo, timestamp, nivel, temperatura, bomba, aquecedor,
     ultimo_comando, alarmes) = linha
    return RegistroAquisicao(
        sessao=sessao,
        ciclo=int(ciclo),
        timestamp=timestamp,
        nivel=float(nivel),
        temperatura=float(temperatura),
        bomba=float(bomba),
        aquecedor=float(aquecedor),
        ultimo_comando=int(ultimo_comando),
        alarmes=tuple(codigo for codigo in alarmes.split(",") if codigo),
    )


def exportar_csv(registros: list[RegistroAquisicao]) -> str:
    """Gera o CSV dos registros CONSULTADOS, nao da tabela inteira."""
    saida = io.StringIO()
    escritor = csv.writer(saida)
    escritor.writerow(COLUNAS)
    for registro in registros:
        escritor.writerow([
            registro.sessao, registro.ciclo, registro.timestamp, registro.nivel,
            registro.temperatura, registro.bomba, registro.aquecedor,
            registro.ultimo_comando, registro.alarmes_em_texto(),
        ])
    return saida.getvalue()


def verificar_contrato(criar_repositorio) -> None:
    """Roda as mesmas checagens contra QUALQUER implementacao do contrato.

    E o teste de contrato da aula de Repository: uma implementacao nova que
    passe por aqui pode substituir as outras. A versao em memoria nao verifica
    chave primaria nem CHECK do esquema, por isso este mesmo teste tambem roda
    contra o SQLite.
    """
    repositorio = criar_repositorio()
    base = RegistroAquisicao(
        sessao="contrato", ciclo=1, timestamp="2026-01-01T00:00:00Z",
        nivel=50.0, temperatura=26.0, bomba=0.0, aquecedor=0.0,
        ultimo_comando=0, alarmes=(),
    )
    assert repositorio.contar() == 0, "repositorio novo deveria estar vazio"
    assert repositorio.salvar(base) is True, "primeira gravacao deveria inserir"
    assert repositorio.contar() == 1, "deveria ter um registro"

    # Repetir a MESMA aquisicao nao duplica: e a atualizacao da tela.
    assert repositorio.salvar(base) is False, "repeticao identica deveria devolver False"
    assert repositorio.contar() == 1, "repeticao identica nao pode duplicar"

    # Repetir a chave com OUTRO conteudo e defeito, nao atualizacao de tela.
    conflitante = RegistroAquisicao(
        sessao="contrato", ciclo=1, timestamp="2026-01-01T00:00:00Z",
        nivel=77.0, temperatura=26.0, bomba=0.0, aquecedor=0.0,
        ultimo_comando=0, alarmes=(),
    )
    try:
        repositorio.salvar(conflitante)
        raise AssertionError("chave repetida com outro conteudo deveria levantar")
    except RegistroConflitante:
        pass
    assert repositorio.contar() == 1, "conflito nao pode ter gravado nada"

    # O mesmo ciclo em outra sessao e outro registro: a chave e o PAR.
    outra = RegistroAquisicao(
        sessao="outra-sessao", ciclo=1, timestamp="2026-01-01T00:00:01Z",
        nivel=51.0, temperatura=26.5, bomba=100.0, aquecedor=0.0,
        ultimo_comando=1, alarmes=("NIVEL_ALTO",),
    )
    assert repositorio.salvar(outra) is True, "mesma ciclo em outra sessao deveria inserir"
    assert repositorio.contar() == 2, "deveria ter dois registros"

    # Consulta por sessao e ordenacao.
    assert len(repositorio.listar(sessao="contrato")) == 1, "filtro por sessao falhou"
    assert [r.ciclo for r in repositorio.listar()] == [1, 1], "listar deveria trazer os dois"
    assert repositorio.listar(limite=1)[0].sessao == "outra-sessao", "limite deveria pegar o fim"
    assert set(repositorio.sessoes()) == {"contrato", "outra-sessao"}, "sessoes() falhou"

    # Ordem de sessoes(): a gravada por ultimo vem primeiro, mesmo que a
    # sessao antiga tenha ciclos maiores (caso tipico de reinicio da planta).
    antiga_longa = RegistroAquisicao(
        sessao="contrato", ciclo=500, timestamp="2026-01-01T00:08:20Z",
        nivel=50.0, temperatura=26.0, bomba=0.0, aquecedor=0.0,
        ultimo_comando=0, alarmes=(),
    )
    assert repositorio.salvar(antiga_longa) is True
    nova_curta = RegistroAquisicao(
        sessao="reiniciada", ciclo=2, timestamp="2026-01-01T00:08:21Z",
        nivel=50.0, temperatura=26.0, bomba=0.0, aquecedor=0.0,
        ultimo_comando=0, alarmes=(),
    )
    assert repositorio.salvar(nova_curta) is True
    assert repositorio.sessoes()[0] == "reiniciada", "sessoes() deveria comecar pela mais recente"
    assert repositorio.listar(limite=0) == [], "limite=0 deveria devolver lista vazia"

    # Os alarmes sobrevivem a ida e volta.
    recuperada = repositorio.listar(sessao="outra-sessao")[0]
    assert recuperada.alarmes == ("NIVEL_ALTO",), "alarmes deveriam voltar iguais"
