"""Entidade do historico: um registro de aquisicao que se valida sozinho."""

from __future__ import annotations

from dataclasses import dataclass, field
import json
from typing import Any


class TelemetriaInvalida(ValueError):
    """A telemetria existe mas nao cumpre o contrato."""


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

    @property
    def chave(self) -> tuple[str, int]:
        return (self.sessao, self.ciclo)

    def alarmes_em_texto(self) -> str:
        return ",".join(self.alarmes)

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

        por_tipo: dict[str, float] = {}
        for leitura in leituras:
            if not isinstance(leitura, dict):
                raise TelemetriaInvalida("cada leitura deve ser objeto JSON")
            tipo = _texto(leitura.get("tipo"), "tipo")
            _texto(leitura.get("tag"), "tag")
            unidade = _texto(leitura.get("unidade"), "unidade")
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

        alarmes = documento.get("alarmes", [])
        if not isinstance(alarmes, list):
            raise TelemetriaInvalida("alarmes deve ser lista")
        codigos = tuple(
            _texto(alarme.get("codigo"), "codigo")
            for alarme in alarmes
            if isinstance(alarme, dict)
        )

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
    texto = caminho.read_text(encoding="utf-8")
    try:
        return json.loads(texto)
    except json.JSONDecodeError as erro:
        raise TelemetriaInvalida(f"telemetria nao e JSON valido: {erro}") from erro
