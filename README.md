# PAS-BRKGA: Problema de Alocação de Salas (ICEB/UFOP)

Implementação em C++17 de um Algoritmo Genético de Chaves Aleatórias Enviesadas (BRKGA) para o
Problema de Alocação de Salas (PAS) do Instituto de Ciências Exatas e Biológicas da UFOP.

O dia e o horário de cada aula são dados pela instância. O algoritmo decide **em qual sala** cada aula
acontece, minimizando uma função de custo (aulas sem sala, alunos acima da capacidade, cadeiras
ociosas, preferências não atendidas e trocas de prédio entre aulas seguidas).

## Visão geral do método

- **Cromossomo:** um vetor de chaves aleatórias em [0, 1), uma por aula (prioridade da aula).
- **Decodificador:** ordena as aulas pela chave (maior primeiro) e aloca cada uma, de forma gulosa,
  na sala livre de menor custo marginal (best-fit). Se nenhuma sala servir, a aula vai para a sala
  virtual (não alocada).
- **Duas variantes do BRKGA:**
  - **Padrão:** crossover uniforme, gene a gene, com chance fixa `rho_e` de herdar do pai elite.
  - **Inteligente por comparação de pais (padrão do programa):** aulas consecutivas da mesma turma
    formam blocos indivisíveis (até `max_block` aulas). Para cada bloco, o custo real do bloco
    (a fatia do fitness que cabe àquelas aulas) é comparado nos dois pais:
    - bloco melhor no elite: herda do elite com chance `rho_max`;
    - empate: herda do elite com chance `rho_e`;
    - bloco pior no elite: herda do elite com chance `rho_min`.
- **Custo por gene** (`Evaluator::compute_gene_cost`): cada aula recebe as próprias penalidades e
  metade do bônus ou penalidade de cada transição consecutiva de que participa. A soma é exatamente
  o fitness.
- **Busca local de pós-otimização** (`src/localsearch/`): depois que o BRKGA inteligente termina,
  a melhor solução passa por uma busca de primeira melhora com dois movimentos, mover uma aula
  para uma sala livre no mesmo horário e trocar as salas de duas aulas do mesmo horário. O custo
  de cada movimento é calculado de forma incremental. Resultados em `busca_local/RESUMO.md`.
- **Variantes antigas, mantidas para reprodutibilidade** (`--no-compare-parents`): o crossover
  inteligente guiado por uma nota heurística de 0 a 1 por gene, com mutação guiada opcional
  (`--guided-mut`). Nos testes, nenhuma delas superou o BRKGA padrão calibrado.

## Estrutura do projeto

```
codigo/
├── include/
│   ├── brkga/        brkga.hpp (motor do BRKGA e crossovers), population.hpp
│   ├── problem/      instance.hpp, solution.hpp, evaluator.hpp (função de custo e custo por gene)
│   ├── decoder/      pas_decoder.hpp (cromossomo -> solução)
│   ├── utils/        random.hpp, timer.hpp
│   └── nlohmann/     biblioteca JSON (header-only)
├── src/              main.cpp (linha de comando) e implementações .cpp
├── Instancias/       instâncias JSON (seeds 1 a 10, instance.json) e curriculum.json
├── irace/            calibração com o irace e teste final (ver abaixo)
├── export_matriz.py  gera grade_matriz.csv e grade_horarios.html a partir de grade_horarios.csv
├── run_experiments.py + gerar_dashboard.py   bateria com todas as instâncias -> dashboard HTML
├── resultados_finais.md   tabelas finais do TCC (geradas por irace/tabelas_finais.R)
└── antigos/          resultados de versões anteriores, mantidos para registro
```

## Como compilar

```bash
make
```

Gera `bin/pas_solver` (requer `clang++` com C++17).

## Como executar

```bash
./bin/pas_solver                                   # instância padrão (seed 9), semente 42
./bin/pas_solver Instancias/input-seed-4-size-1000.json --seed 7
make run                                           # roda e já gera a grade em HTML
```

No modo normal, o programa roda first-fit, best-fit, BRKGA padrão e BRKGA inteligente, aplica a
busca local à melhor solução do inteligente, imprime a tabela comparativa (com a coluna
"BRKGA Intel. + busca local") e grava essa grade final em `grade_horarios.csv`. Para gerar a visualização:

```bash
python3 export_matriz.py      # -> grade_matriz.csv e grade_horarios.html
```

### Opções de linha de comando

| Opção | Efeito |
|---|---|
| `--seed N` | Semente do gerador aleatório (padrão 42) |
| `--gen N` | Limite de gerações (padrão 100) |
| `--pop N`, `--elite X`, `--mutant X`, `--stagnation N` | Sobrescrevem população, fração elite, fração de mutantes e gerações sem melhora (nos dois BRKGAs) |
| `--rho-e X` | Chance de herdar do elite no BRKGA padrão e no empate do modo por comparação |
| `--rho-min X`, `--rho-max X` | Chances do crossover inteligente (ver visão geral) |
| `--max-block N` | Tamanho máximo dos blocos indivisíveis |
| `--compare-parents` / `--no-compare-parents` | Liga (padrão) ou desliga o crossover por comparação de pais |
| `--guided-mut` / `--no-guided-mut`, `--gm-rate X`, `--gm-threshold X` | Mutação guiada (só no modo pela nota) |
| `--busca-local` / `--sem-busca-local` | Liga (padrão) ou desliga a busca local de pós-otimização no BRKGA inteligente. No modo `--irace` ela fica desligada, a menos que `--busca-local` seja passado |
| `--quiet` | Menos saída na tela |
| `--json-out arquivo` | Grava métricas da execução em JSON |
| `--irace --algo std\|smart` | Roda um só algoritmo, sem gravar arquivos, e imprime apenas o custo final |

### Parâmetros padrão (calibrados pelo irace)

| | BRKGA padrão | BRKGA inteligente por comparação |
|---|---|---|
| População | 194 | 198 |
| Fração elite | 0,1573 | 0,2096 |
| Fração de mutantes | 0,0601 | 0,0808 |
| Gerações sem melhora | 36 | 15 |
| Herança do elite | `rho_e` 0,6703 | melhor 0,7306 / empate 0,6028 / pior 0,518 |
| Bloco máximo | — | 4 |
| Limite de gerações | 100 | 100 |

## Calibração e teste (pasta `irace/`)

Requer R e o pacote irace (`install.packages("irace")`).

- **Treino:** instâncias seed 8, 9 e 10. **Teste:** seeds 1 a 7, nunca vistas pelo irace.
- Orçamento de 1000 execuções por variante, teste de Friedman, 6 execuções em paralelo, 100 gerações.

| Variante | Arquivos | Comando |
|---|---|---|
| BRKGA padrão | `parameters-std.txt`, `scenario-std.txt` | `bash irace/run_irace.sh std` |
| Inteligente pela nota | `parameters-smart.txt`, `scenario-smart.txt` | `bash irace/run_irace.sh smart` |
| Só blocos (chance fixa) | `parameters-blocks.txt`, `scenario-blocks.txt` | `bash irace/run_irace.sh blocks` |
| Inteligente por comparação | `parameters-compare.txt`, `scenario-compare.txt` | `bash irace/run_irace.sh compare` |

Os registros de cada calibração ficam em `irace/exec-<variante>/irace.log`. Cada calibração leva
de 1 a 7 horas.

Teste final e tabelas:

```bash
python3 irace/test_configs.py --runs 10        # roda todas as configurações -> irace/test_results.csv
Rscript irace/analyze_test.R                   # resumo e testes de Wilcoxon no terminal
Rscript irace/tabelas_finais.R                 # tabelas em Markdown -> resultados_finais.md
```

`test_configs.py --only <config>` roda só uma configuração e mantém as demais já salvas no CSV.

## Resultados principais

Instâncias de teste (seeds 1 a 7), 10 sementes cada, comparação pareada com o BRKGA padrão calibrado
(detalhes em `resultados_finais.md`):

| Configuração | Diferença média de custo | Vitórias | p (Wilcoxon) |
|---|---|---|---|
| BRKGA padrão (parâmetros originais) | +2,75% | 0/70 | 3,6 × 10⁻¹³ |
| Inteligente pela nota (irace) | −0,33% | 35/70 | 0,69 |
| Só blocos (irace) | −0,36% | 43/70 | 0,16 |
| **Inteligente por comparação de pais (irace)** | **−2,67%** | **70/70** | **3,6 × 10⁻¹³** |

O ganho do crossover por comparação de pais é maior nas instâncias com folga de salas (cerca de
−7,5% nas seeds 4 e 6), onde o custo vem de cadeiras ociosas e trocas de prédio.

## Reprodutibilidade

Todas as execuções usam sementes fixas: o mesmo comando gera sempre o mesmo resultado. As
configurações antigas continuam disponíveis com `--no-compare-parents` (já incluído em
`irace/test_configs.py` e nos wrappers `target-runner-smart` e `target-runner-blocks`).
