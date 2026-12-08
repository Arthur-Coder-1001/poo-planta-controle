# Passo a passo — do zero ao trabalho rodando

Tempo total estimado: **1 h** para instalar e ver rodando, **4 a 6 h** para
estudar e documentar. Siga na ordem.

---

## Hoje (quinta) — 1 hora: colocar para rodar

### 1. Fork e clone (10 min)

No GitHub, faça fork de `rafaelrezo/poo-planta-controle` para a sua conta.
Se o trabalho for em dupla, **cada integrante faz o seu fork**.

```bash
git clone https://github.com/SEU_USUARIO/poo-planta-controle.git
cd poo-planta-controle
git remote -v          # precisa mostrar SOMENTE origin (seu fork)
```

Não configure `upstream`. Todas as PRs vão para a `main` do seu próprio fork.

### 2. Aplique os arquivos (5 min)

Extraia o pacote `projeto-poo-completo.tar.gz` por cima do clone:

```bash
tar -xzf projeto-poo-completo.tar.gz -C .
```

Isso adiciona `controlador/*`, `supervisor/*`, `tests/cpp/*`,
`tests/autorais_*.py`, `README.md`, `AI_LOG.md` e `docs/*.md`.
Não altera `planta/`, `tools/`, `Makefile`, `tests/test_*.py` nem `.github/`.

### 3. Instale e compile (15 min)

```bash
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements-dev.txt
make build
```

### 4. Rode a suíte (2 min)

```bash
make test ETAPA=03 PYTHON=.venv/bin/python
```

Esperado na última linha:

```
Resumo: PASSOU; 6 executaveis autorais C++ e 30 casos autorais Python.
```

### 5. Veja o sistema funcionando (20 min)

Três terminais, na raiz do repositório:

```bash
# terminal 1
make planta

# terminal 2
./build/controlador --dados dados --intervalo 1

# terminal 3
make supervisor PYTHON=.venv/bin/python
```

Abra `http://localhost:8501`. Deixe rodando uns 2 minutos e observe: o nível
cai cerca de 1 % por ciclo até 45 %, aí a bomba liga em 100 % e ele sobe. É a
histerese funcionando.

### 6. Gere a cobertura (5 min)

```bash
make cobertura ETAPA=03 PYTHON=.venv/bin/python
```

Abra `build/relatorios/cpp/index.html` e `build/relatorios/python/index.html`.

### 7. Commits por etapa (15 min)

O enunciado exige uma branch por incremento, com PR para a main do seu fork.
Faça os commits separados, para o histórico mostrar a progressão:

```bash
echo "00" > ETAPA_ATUAL
git switch -c projeto/00-ambiente
git add ETAPA_ATUAL PASSO_A_PASSO.md
git commit -m "etapa 00: ambiente e leitura do contrato"
git push -u origin projeto/00-ambiente
# abra a PR no GitHub, para a main do SEU fork, e faça o merge

git switch main && git pull
echo "01" > ETAPA_ATUAL
git switch -c projeto/01-aquisicao
git add controlador/json.* controlador/arquivo.* controlador/relogio.* \
        controlador/medicao.* controlador/aquisicao.* controlador/telemetria.* \
        tests/cpp/verificar.hpp tests/cpp/fixtura_aquisicao.hpp \
        tests/cpp/autorais_medicao.cpp tests/cpp/autorais_json.cpp \
        tests/cpp/autorais_aquisicao.cpp ETAPA_ATUAL
git commit -m "etapa 01: aquisicao validada e telemetria"
git push -u origin projeto/01-aquisicao
# PR e merge

git switch main && git pull
echo "02" > ETAPA_ATUAL
git switch -c projeto/02-controle
git add controlador/politica.hpp controlador/politicas.* controlador/comando.* \
        controlador/alarmes.* controlador/controlador.* controlador/main.cpp \
        tests/cpp/autorais_politicas.cpp tests/cpp/autorais_comando.cpp \
        tests/cpp/autorais_alarmes.cpp ETAPA_ATUAL
git commit -m "etapa 02: politicas, comando com confirmacao e alarmes"
git push -u origin projeto/02-controle
# PR e merge

git switch main && git pull
echo "03" > ETAPA_ATUAL
git switch -c projeto/03-supervisor
git add supervisor/ tests/autorais_*.py ETAPA_ATUAL
git commit -m "etapa 03: supervisorio, SQLite e Repository"
git push -u origin projeto/03-supervisor
# PR e merge

git switch main && git pull
git switch -c projeto/04-entrega
git add README.md AI_LOG.md docs/
git commit -m "etapa 04: README, UML, matriz de testes e registro de IA"
git push -u origin projeto/04-entrega
# PR e merge
```

Confira a aba **Actions** do seu fork: a CI roda a mesma suíte a cada push.

### 8. Agende a apresentação (agora)

Mande a mensagem para o professor hoje. É o item de maior risco do
cronograma e não depende de código.

---

## Sexta — 3 a 4 horas: entender

Abra `docs/GUIA_DEFESA.md` e siga a **Parte 0**: leia os 12 arquivos na ordem
indicada, do menor para o maior. Depois:

1. Responda em voz alta as perguntas das Partes 1 a 4 do guia, sem olhar.
2. Faça os **5 exercícios da Parte 5** (mudar, prever, rodar, desfazer). São
   obrigatórios: o professor vai pedir exatamente isso.
3. Marque no código tudo que você não souber explicar e volte nessas partes.

---

## Sábado — 2 a 3 horas: fechar

1. Preencha a **seção 9 do README** (divisão de trabalho) e a tabela final do
   `AI_LOG.md` com o que vocês fizeram. Em dupla, cada um revisa o código do
   outro e registra isso na PR.
2. Ensaie a demonstração da **Parte 6 do guia**, com cronômetro. São 10 a 12
   minutos e eles passam rápido.
3. Rode a suíte e a cobertura uma última vez e confira a CI do commit final.

Pronto. Daí em diante você está livre para estudar para a prova de quarta.

---

## Se algo der errado

| Sintoma | Causa provável | O que fazer |
|---|---|---|
| `make build` falha com erro de C++17 | compilador antigo | `g++ --version` precisa ser 9 ou maior |
| `make test` reclama de `streamlit` | venv não usada | acrescente `PYTHON=.venv/bin/python` |
| `make cobertura` reclama de `gcov` | gcov ausente ou de outra versão | instale o `gcov` da mesma versão do `g++` |
| Tela mostra "Telemetria ainda não encontrada" | controlador não rodou | rode a planta e o controlador antes da tela |
| Controlador diz "aquisicao recusada" | `planta.json` ausente ou inválido | confira se a planta está rodando no mesmo `--dados` |
| A bomba nunca liga | o nível ainda está na banda morta (45 a 55 %) | espere alguns ciclos, ou use `--politica proporcional` |
