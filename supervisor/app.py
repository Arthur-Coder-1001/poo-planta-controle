"""Supervisorio: apresenta e registra. Nao decide controle.

Limite de responsabilidade (tabela do enunciado): valida a telemetria,
apresenta e registra o historico. Nao recalcula a politica de controle e nao
escreve na entrada da planta -- quem escreve comando_planta.json e o
controlador em C++.

Esta tela nao contem SQL: toda a persistencia passa pelo repositorio.
"""

from __future__ import annotations

from datetime import datetime, timezone
import os
from pathlib import Path
import sqlite3
import sys

import pandas as pd
import streamlit as st

# Garante que "supervisor" seja importavel tanto por "streamlit run" quanto
# pelo AppTest dos testes, que carregam este arquivo por caminho.
RAIZ = Path(__file__).resolve().parents[1]
if str(RAIZ) not in sys.path:
    sys.path.insert(0, str(RAIZ))

from supervisor.registro import (  # noqa: E402
    RegistroAquisicao,
    TelemetriaInvalida,
    carregar_telemetria,
)
from supervisor.repositorio import (  # noqa: E402
    RegistroConflitante,
    RepositorioSQLite,
    exportar_csv,
)

# Severidades mostradas em vermelho (st.error); as demais, em amarelo.
SEVERIDADE_GRAVE = {"alta", "critica"}

# De quantos em quantos segundos o painel rele telemetria.json sozinho
# (modulo 02 do curso: @st.fragment(run_every=1.0)). Sem isto a tela so muda
# quando alguem recarrega a pagina: a idade e o aviso de obsolescencia ficam
# congelados, um alarme que dura um ciclo passa despercebido e o historico so
# grava os ciclos em que alguem clicou. 1 s acompanha o intervalo padrao do
# controlador.
INTERVALO_ATUALIZACAO_S = 1.0


# Pasta dos JSON do contrato. POO_DADOS permite apontar para outra pasta
# (os testes usam uma pasta temporaria).
def _diretorio_dados() -> Path:
    return Path(os.environ.get("POO_DADOS", "dados"))


def _caminho_banco(dados: Path) -> str:
    """Onde o historico e persistido.

    Separado do diretorio de dados de proposito: a pasta de dados e o contrato
    de integracao entre os tres processos, enquanto o banco e uma preocupacao de
    implantacao. POO_BANCO permite move-lo.

    Isso nao e teoria: o SQLite precisa de travamento de arquivo, e algumas
    montagens nao oferecem isso -- numa pasta do Windows montada no Linux
    (/mnt/c no WSL, por exemplo) ele falha com "disk I/O error" enquanto
    arquivos comuns gravam normalmente. Nesse caso basta apontar POO_BANCO para
    um caminho nativo do Linux; os JSON do contrato continuam onde estao.
    """
    return os.environ.get("POO_BANCO", str(dados / "historico.sqlite3"))


@st.cache_resource(show_spinner=False)
def _repositorio(caminho_banco: str) -> RepositorioSQLite:
    # cache_resource mantem um repositorio por caminho de banco. O Streamlit
    # reexecuta o script a cada interacao; sem isto, o esquema seria recriado a
    # cada clique. Nao substitui a chave primaria: o que impede duplicata e a
    # chave (sessao, ciclo), nunca o cache nem o session_state.
    return RepositorioSQLite(caminho_banco)


# Monta a tabela "Leituras": uma linha por instrumento, com unidade e status.
def _tabela_leituras(documento: dict) -> pd.DataFrame:
    linhas = []
    for leitura in documento.get("leituras", []):
        linhas.append({
            "tag": leitura.get("tag"),
            "grandeza": leitura.get("tipo"),
            # str() preserva o valor como veio na telemetria. Formatar aqui
            # faria a tela mentir sobre a precisao do instrumento.
            "valor": str(leitura.get("valor")),
            "unidade": leitura.get("unidade"),
            "status": leitura.get("status"),
        })
    return pd.DataFrame(linhas)


def _idade_pelo_relogio_da_tela(timestamp) -> int | None:
    """Segundos entre o timestamp da aquisicao (UTC) e agora; None se ilegivel."""
    try:
        instante = datetime.strptime(timestamp, "%Y-%m-%dT%H:%M:%SZ")
    except (TypeError, ValueError):
        return None
    agora = datetime.now(timezone.utc)
    return int((agora - instante.replace(tzinfo=timezone.utc)).total_seconds())


def _mostrar_cabecalho(dados: Path) -> None:
    st.title("Supervisorio da planta didatica")
    st.caption(f"Diretorio de integracao: {dados} | fonte: telemetria.json (escrita pelo controlador C++)")


# Topo da tela: ciclo, politica, idade e ultimo comando, mais a ORIGEM da
# aquisicao (sessao, ciclo e timestamp) e o aviso de obsolescencia.
#
# A idade e calculada AQUI, pelo relogio do supervisorio (agora - timestamp),
# e nao apenas copiada de "idade_segundos": esse campo e a idade no instante
# em que o controlador publicou. Se o controlador parar, o snapshot fica
# congelado com a idade antiga, e so o relogio da tela percebe que o dado
# envelheceu (enunciado: "o supervisor deve sinalizar obsolescencia").
def _mostrar_estado(documento: dict) -> None:
    publicada = documento.get("idade_segundos")
    idade = _idade_pelo_relogio_da_tela(documento.get("timestamp"))
    if isinstance(publicada, int) and (idade is None or publicada > idade):
        idade = publicada  # vale a maior: e a estimativa mais conservadora
    limite = documento.get("limite_obsolescencia_segundos")
    colunas = st.columns(4)
    colunas[0].metric("Ciclo", documento.get("ciclo"))
    colunas[1].metric("Politica ativa", documento.get("politica", "?"))
    colunas[2].metric("Idade da aquisicao", f"{idade}s" if idade is not None else "?")
    colunas[3].metric("Ultimo comando aceito", documento.get("ultimo_comando"))
    st.caption(
        f"Origem da aquisicao: sessao {documento.get('sessao')} | "
        f"ciclo {documento.get('ciclo')} | timestamp {documento.get('timestamp')} (UTC)"
    )

    # Obsolescencia: o dado pode ser mostrado, mas precisa ser marcado como
    # antigo. E um prazo diferente do timeout de atuacao da planta, que conta
    # ciclos e nao segundos.
    if isinstance(idade, int) and isinstance(limite, int) and idade > limite:
        st.warning(
            f"Aquisicao obsoleta: {idade}s desde o timestamp, acima do limite de {limite}s. "
            "Os valores abaixo podem nao refletir a planta agora."
        )


# Atuacao OBSERVADA (o que a planta aplicou, campo "atuadores") lado a lado
# com a SOLICITADA (o que o controlador pediu, "atuacao_solicitada"), e a
# confirmacao. O contrato exige nao confundir as duas.
def _mostrar_atuacao(documento: dict) -> None:
    st.subheader("Atuacao")
    observada = documento.get("atuadores", {})
    solicitada = documento.get("atuacao_solicitada")
    confirmacao = documento.get("confirmacao", {})

    esquerda, direita = st.columns(2)
    with esquerda:
        st.markdown("**Observada na planta**")
        st.dataframe(
            pd.DataFrame([{"atuador": nome, "percentual": str(valor)}
                          for nome, valor in observada.items()]),
            hide_index=True,
        )
    with direita:
        st.markdown("**Solicitada neste ciclo**")
        if isinstance(solicitada, dict):
            st.dataframe(
                pd.DataFrame([
                    {"atuador": "bomba", "percentual": str(solicitada.get("bomba"))},
                    {"atuador": "aquecedor", "percentual": str(solicitada.get("aquecedor"))},
                ]),
                hide_index=True,
            )
            st.caption(f"id do comando solicitado: {solicitada.get('id')}")
        else:
            st.caption("Nenhum comando novo neste ciclo (ciclo ja processado).")

    if confirmacao.get("confirmado"):
        st.success(
            f"Comando id {confirmacao.get('id_confirmado')} confirmado pela planta: "
            "o ultimo_comando da aquisicao bate com o id emitido."
        )
    else:
        st.info(
            "Sem confirmacao nesta aquisicao. Escrever o arquivo de comando nao prova "
            "que a planta o aplicou; a confirmacao aparece no proximo planta.json."
        )


# Lista de alarmes ativos publicada pelo controlador. A tela nao recalcula
# alarme: so mostra (responsabilidade do controlador, nao do supervisorio).
def _mostrar_alarmes(documento: dict) -> None:
    st.subheader("Alarmes")
    alarmes = documento.get("alarmes", [])
    if not alarmes:
        st.success("Nenhum alarme ativo.")
        return
    for alarme in alarmes:
        texto = f"**{alarme.get('codigo')}** ({alarme.get('severidade')}): {alarme.get('mensagem')}"
        if alarme.get("severidade") in SEVERIDADE_GRAVE:
            st.error(texto)
        else:
            st.warning(texto)


# Historico da sessao atual lido do SQLite (via repositorio), com os graficos
# das duas grandezas e da atuacao, a tabela e o botao de exportar CSV.
def _mostrar_historico(repositorio, sessao: str) -> None:
    st.subheader("Historico persistido")
    registros = repositorio.listar(sessao=sessao)
    if not registros:
        st.caption("Sem historico para esta sessao ainda.")
        return

    quadro = pd.DataFrame([{
        "ciclo": registro.ciclo,
        "timestamp": registro.timestamp,
        "nivel": registro.nivel,
        "temperatura": registro.temperatura,
        "bomba": registro.bomba,
        "aquecedor": registro.aquecedor,
        "alarmes": registro.alarmes_em_texto(),
    } for registro in registros])

    st.caption(
        f"{len(registros)} ciclos nesta sessao | {repositorio.contar()} no banco todo. "
        "Atualizar a tela nao duplica: a chave primaria e o par (sessao, ciclo)."
    )

    grafico = quadro.set_index("ciclo")
    st.line_chart(grafico[["nivel"]], y_label="nivel (%)", x_label="ciclo")
    st.line_chart(grafico[["temperatura"]], y_label="temperatura (C)", x_label="ciclo")
    st.line_chart(grafico[["bomba", "aquecedor"]], y_label="atuacao (%)", x_label="ciclo")

    st.dataframe(quadro, hide_index=True)
    st.download_button(
        "Baixar CSV dos dados consultados",
        data=exportar_csv(registros),
        file_name=f"historico_{sessao}.csv",
        mime="text/csv",
    )


# A pagina tem duas partes: o cabecalho, desenhado uma vez, e o painel, que o
# Streamlit reexecuta sozinho a cada INTERVALO_ATUALIZACAO_S.
def main() -> None:
    dados = _diretorio_dados()
    _mostrar_cabecalho(dados)
    _painel(dados)


# @st.fragment(run_every=...) transforma a funcao num "fragmento": o Streamlit
# reexecuta so ESTA funcao no intervalo pedido, sem recarregar a pagina toda.
# Cada reexecucao rele o arquivo, recalcula a idade pelo relogio da tela e
# tenta gravar o ciclo; a chave (sessao, ciclo) impede duplicata, entao reler
# o mesmo ciclo varias vezes nao muda o historico.
#
# Fluxo do painel, de cima para baixo. Cada etapa que pode falhar mostra uma
# mensagem e para (return), sem derrubar a pagina; no proximo segundo o painel
# tenta de novo, e por isso a tela se recupera sozinha quando o arquivo volta:
#   1. ler telemetria.json  (ausente / ilegivel)
#   2. revalidar o contrato (fora do contrato)
#   3. mostrar estado, leituras, atuacao e alarmes
#   4. gravar no historico  (banco inacessivel / conflito)
#   5. mostrar historico e graficos
@st.fragment(run_every=INTERVALO_ATUALIZACAO_S)
def _painel(dados: Path) -> None:
    caminho = dados / "telemetria.json"
    try:
        documento = carregar_telemetria(caminho)
    except FileNotFoundError:
        st.warning(
            f"Telemetria ainda nao encontrada em {caminho}. "
            "Inicie a planta e o controlador para que o arquivo seja publicado."
        )
        return
    except OSError as erro:
        st.error(f"Nao foi possivel ler a telemetria: {erro}")
        return
    except TelemetriaInvalida as erro:
        st.error(
            f"Telemetria ilegivel: {erro}. "
            "O snapshot anterior continua no disco; nada foi sobrescrito."
        )
        return

    try:
        # O supervisorio revalida mesmo recebendo do proprio controlador.
        registro = RegistroAquisicao.da_telemetria(documento)
    except TelemetriaInvalida as erro:
        st.error(f"Telemetria fora do contrato: {erro}")
        return

    _mostrar_estado(documento)
    st.subheader("Leituras")
    st.dataframe(_tabela_leituras(documento), hide_index=True)
    _mostrar_atuacao(documento)
    _mostrar_alarmes(documento)

    caminho_banco = _caminho_banco(dados)
    try:
        repositorio = _repositorio(caminho_banco)
    except sqlite3.Error as erro:
        # A tela nao pode quebrar por causa da persistencia: o estado atual
        # acima continua visivel, e o operador recebe a instrucao do conserto.
        st.error(
            f"Nao foi possivel abrir o historico em {caminho_banco}: {erro}. "
            "Se esta pasta estiver numa montagem sem travamento de arquivo "
            "(por exemplo /mnt/c no WSL), defina POO_BANCO para um caminho "
            "nativo do Linux e recarregue."
        )
        return

    try:
        inseriu = repositorio.salvar(registro)
    except RegistroConflitante as erro:
        st.error(f"Conflito de historico: {erro}")
    else:
        if inseriu:
            st.caption(f"Ciclo {registro.ciclo} gravado no historico.")
        else:
            st.caption(f"Ciclo {registro.ciclo} ja estava no historico; nada foi duplicado.")

    _mostrar_historico(repositorio, registro.sessao)


# O Streamlit executa o script inteiro a cada interacao, com __name__ valendo
# "__main__". Uma unica chamada, sem guarda, serve tanto para "streamlit run"
# quanto para o AppTest dos testes -- e evita renderizar a tela duas vezes, o
# que geraria widgets com o mesmo id.
main()
