"""Entidade do historico: um registro de aquisicao que se valida sozinho."""

from __future__ import annotations

from dataclasses import dataclass, field
import json
from typing import Any


# Onde entra no sistema: o Streamlit le dados/telemetria.json, transforma o
# documento num RegistroAquisicao (validando tudo de novo) e entrega o registro
# ao repositorio, que grava no SQLite. Este modulo nao sabe nada de banco nem
# de tela: so sabe o que e uma aquisicao valida.


# Excecao propria: a tela captura ESTE tipo e mostra "telemetria fora do
# contrato", sem confundir com erro de arquivo ou de banco.
class TelemetriaInvalida(ValueError):
    """A telemetria existe mas nao cumpre o contrato."""


# Diagnosticos de comunicacao NAO entram no historico. Eles dependem de QUANDO
# o controlador publicou, e nao da aquisicao: com a planta parada, o
# controlador rele o ultimo planta.json e republica o MESMO (sessao, ciclo),
# agora com AQUISICAO_OBSOLETA. Se esse codigo fosse gravado, a mesma aquisicao
# teria dois conteudos e o repositorio acusaria conflito justamente na falha
# que a tela precisa mostrar. O diagnostico continua aparecendo ao vivo na
# tela; o historico guarda os alarmes do processo (NIVEL_ALTO,
# TEMPERATURA_ALTA), que so dependem das leituras daquele ciclo.
DIAGNOSTICOS_DE_COMUNICACAO = frozenset({"AQUISICAO_OBSOLETA"})


# Funcoes auxiliares (o "_" no nome indica uso interno do modulo).
# Cada uma confere um campo e devolve o valor ja convertido, ou lanca
# TelemetriaInvalida com o nome do problema.
def _numero_na_faixa(valor: Any, minimo: float, maximo: float) -> float:
    # type(...) in (int, float) recusa bool de proposito: True vale 1 em Python,
    # e aceitar isso deixaria passar um documento errado.
    if type(valor) not in (int, float) or not minimo <= valor <= maximo:
        raise TelemetriaInvalida(f"esperava numero entre {minimo} e {maximo}, veio {valor!r}")
    return float(valor)


def _texto(valor: Any, campo: str) -> str:
    if not isinstance(valor, str) or not valor:
        raise TelemetriaInvalida(f"campo '{campo}' deve ser texto nao vazio")
    return valor


def _inteiro(valor: Any, campo: str, minimo: int) -> int:
    if type(valor) is not int or valor < minimo:
        raise TelemetriaInvalida(f"campo '{campo}' deve ser inteiro >= {minimo}")
    return valor


# @dataclass gera __init__, __repr__ e __eq__ a partir dos campos abaixo.
# frozen=True torna o objeto imutavel: um registro do historico nao muda
# depois de criado (tentar atribuir um campo lanca erro).
@dataclass(frozen=True)
class RegistroAquisicao:
    """Uma aquisicao no historico.

    A identidade e o par (sessao, ciclo), nao o timestamp: ciclos rapidos podem
    compartilhar o mesmo segundo. Esse par e a chave primaria composta da tabela.

    A entidade valida antes de qualquer coisa chegar ao banco. As restricoes do
    esquema (NOT NULL, CHECK, chave) continuam existindo, porque o banco e a
    ultima linha de defesa; mas um objeto invalido nunca deveria ser criado.
    """

    sessao: str
    ciclo: int
    timestamp: str
    nivel: float
    temperatura: float
    bomba: float
    aquecedor: float
    ultimo_comando: int
    alarmes: tuple[str, ...] = field(default=())

    # __post_init__ roda logo depois do __init__ gerado pelo dataclass: e aqui
    # que mora a invariante. Objeto invalido nao chega a existir.
    def __post_init__(self) -> None:
        if not self.sessao:
            raise TelemetriaInvalida("sessao nao pode ser vazia")
        if type(self.ciclo) is not int or self.ciclo <= 0:
            raise TelemetriaInvalida("ciclo deve ser inteiro positivo")
        if not self.timestamp:
            raise TelemetriaInvalida("timestamp nao pode ser vazio")
        for nome in ("nivel", "temperatura", "bomba", "aquecedor"):
            _numero_na_faixa(getattr(self, nome), 0.0, 100.0)
        if type(self.ultimo_comando) is not int or self.ultimo_comando < 0:
            raise TelemetriaInvalida("ultimo_comando deve ser inteiro >= 0")

    # @property: acessado como atributo (registro.chave), sem parenteses.
    @property
    def chave(self) -> tuple[str, int]:
        return (self.sessao, self.ciclo)

    # Formato da coluna "alarmes" no banco: codigos separados por virgula.
    def alarmes_em_texto(self) -> str:
        return ",".join(self.alarmes)

    # @classmethod: "construtor alternativo". Recebe a classe (cls) e devolve
    # um objeto novo a partir do dicionario lido do JSON.
    @classmethod
    def da_telemetria(cls, documento: Any) -> "RegistroAquisicao":
        """Constroi o registro a partir de telemetria.json ja carregada.

        O supervisorio revalida mesmo recebendo do proprio controlador: quem
        consome um arquivo nao sabe quem o escreveu nem quando.
        """
        if not isinstance(documento, dict):
            raise TelemetriaInvalida("telemetria deve ser um objeto JSON")

        leituras = documento.get("leituras")
        if not isinstance(leituras, list) or not leituras:
            raise TelemetriaInvalida("telemetria sem leituras")

        # Mesmas regras de significado que o controlador aplica: so status
        # "operando" e medicao atual, e cada grandeza aparece uma vez so
        # (duas leituras de nivel deixariam o historico sem saber qual vale).
        por_tipo: dict[str, float] = {}
        tags: set[str] = set()
        for leitura in leituras:
            if not isinstance(leitura, dict):
                raise TelemetriaInvalida("cada leitura deve ser objeto JSON")
            tipo = _texto(leitura.get("tipo"), "tipo")
            tag = _texto(leitura.get("tag"), "tag")
            unidade = _texto(leitura.get("unidade"), "unidade")
            status = _texto(leitura.get("status"), "status")
            if status != "operando":
                raise TelemetriaInvalida(
                    f"leitura {tag} com status '{status}': so 'operando' e medicao atual"
                )
            if tipo in por_tipo:
                raise TelemetriaInvalida(f"grandeza repetida nas leituras: {tipo}")
            if tag in tags:
                raise TelemetriaInvalida(f"tag repetida nas leituras: {tag}")
            tags.add(tag)
            esperada = {"nivel": "%", "temperatura": "C"}.get(tipo)
            if esperada is None:
                raise TelemetriaInvalida(f"tipo de grandeza desconhecido: {tipo}")
            if unidade != esperada:
                raise TelemetriaInvalida(
                    f"unidade incompativel para {tipo}: esperava {esperada}, veio {unidade}"
                )
            por_tipo[tipo] = _numero_na_faixa(leitura.get("valor"), 0.0, 100.0)

        faltando = {"nivel", "temperatura"} - set(por_tipo)
        if faltando:
            raise TelemetriaInvalida(f"telemetria sem as grandezas: {sorted(faltando)}")

        atuadores = documento.get("atuadores")
        if not isinstance(atuadores, dict) or set(atuadores) != {"bomba", "aquecedor"}:
            raise TelemetriaInvalida("atuadores deve conter somente bomba e aquecedor")

        # "alarmes" e obrigatorio no contrato da telemetria, e cada item precisa
        # ser objeto com "codigo". Alarme malformado recusa a telemetria: um
        # alarme nao pode sumir do historico em silencio. Todos os codigos sao
        # validados; so depois os diagnosticos de comunicacao sao deixados de
        # fora do registro (ver DIAGNOSTICOS_DE_COMUNICACAO no topo).
        if "alarmes" not in documento:
            raise TelemetriaInvalida("telemetria sem o campo obrigatorio 'alarmes'")
        alarmes = documento["alarmes"]
        if not isinstance(alarmes, list):
            raise TelemetriaInvalida("alarmes deve ser lista")
        if not all(isinstance(alarme, dict) for alarme in alarmes):
            raise TelemetriaInvalida("cada alarme deve ser objeto JSON")
        validados = [_texto(alarme.get("codigo"), "codigo") for alarme in alarmes]
        codigos = tuple(codigo for codigo in validados
                        if codigo not in DIAGNOSTICOS_DE_COMUNICACAO)

        return cls(
            sessao=_texto(documento.get("sessao"), "sessao"),
            ciclo=_inteiro(documento.get("ciclo"), "ciclo", 1),
            timestamp=_texto(documento.get("timestamp"), "timestamp"),
            nivel=por_tipo["nivel"],
            temperatura=por_tipo["temperatura"],
            bomba=_numero_na_faixa(atuadores["bomba"], 0.0, 100.0),
            aquecedor=_numero_na_faixa(atuadores["aquecedor"], 0.0, 100.0),
            ultimo_comando=_inteiro(documento.get("ultimo_comando"), "ultimo_comando", 0),
            alarmes=codigos,
        )


def carregar_telemetria(caminho) -> dict:
    """Le e decodifica telemetria.json.

    Lanca FileNotFoundError quando o arquivo nao existe e TelemetriaInvalida
    quando o texto nao e JSON. As duas causas sao diferentes e a tela mostra
    mensagens diferentes para cada uma.
    """
    # Bytes que nao sao UTF-8 e aninhamento profundo demais tambem viram
    # TelemetriaInvalida: a tela mostra a mensagem em vez de quebrar.
    try:
        texto = caminho.read_text(encoding="utf-8")
    except UnicodeDecodeError as erro:
        raise TelemetriaInvalida(f"telemetria nao e texto UTF-8: {erro}") from erro
    try:
        return json.loads(texto)
    except json.JSONDecodeError as erro:
        raise TelemetriaInvalida(f"telemetria nao e JSON valido: {erro}") from erro
    except RecursionError as erro:
        raise TelemetriaInvalida("telemetria com aninhamento profundo demais") from erro
