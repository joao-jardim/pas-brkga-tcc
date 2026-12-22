# PAS-BRKGA: alocação de salas do ICEB/UFOP

Implementação em C++17 do método apresentado na monografia *Um BRKGA com cruzamento orientado pelo
custo para a alocação de salas do ICEB/UFOP*, de João Victor Ramalho de Sousa Pereira Jardim,
orientada por Pablo Munhoz (UFOP, 2026).

O dia e o horário de cada aula já vêm definidos na instância. O método escolhe a sala de cada aula
de forma a minimizar a soma das penalidades abaixo.

| Situação | Penalidade |
|---|---|
| Aula sem sala (alocada na sala virtual) | 25.000 |
| Aluno acima da capacidade da sala | 20 por aluno |
| Lugar que falta para a sala atingir 60% de ocupação | 1 por lugar |
| Preferência não atendida | 10 por atributo |
| Aulas consecutivas em salas diferentes do mesmo prédio | 35 |
| Aulas consecutivas em prédios diferentes | 35 + 25, mais 50 se têm alunos em comum e 20 se têm professor em comum |
| Aulas consecutivas com ao menos uma delas sem sala | 35 + 25 |

Os pesos estão em [evaluator.hpp](include/problem/evaluator.hpp).

## Início rápido

É preciso um compilador com C++17 e o `make`. Os scripts usam Python 3.9 ou mais recente.

```bash
make
./bin/pas_solver Instancias/input-seed-4-size-1000.json --seed 7
python3 scripts/grade.py html saida/grade_horarios.csv
```

O programa roda todos os métodos, mostra a comparação e grava a grade final em
`saida/grade_horarios.csv`. O último comando gera uma página para consultar essa grade no navegador.
`make run` faz tudo isso com a instância padrão (`input-seed-9`).

Em um Apple M2, com quatro execuções em paralelo, cada BRKGA leva cerca de 25 segundos nas instâncias
sintéticas e dois minutos em `instance.json` e `instance-2026-2.json`.

## Método

1. **Cromossomo.** Cada aula tem uma chave aleatória em [0, 1), que define a sua prioridade.
2. **Decodificador.** As aulas são alocadas da maior chave para a menor, cada uma na sala livre de menor
   custo marginal. Sem sala viável, a aula vai para a sala virtual.
3. **Cruzamento.**
   - No **BRKGA padrão**, cada gene vem do pai elite com probabilidade `rho_e`.
   - No **BRKGA inteligente**, aulas consecutivas com alunos em comum formam blocos herdados inteiros. O
     custo de cada bloco é comparado nos dois pais, e a probabilidade de herdar do elite é `rho_max` se o
     bloco dele for melhor, `rho_e` se for igual e `rho_min` se for pior.
4. **Busca local.** A melhor solução do BRKGA inteligente é refinada movendo aulas para salas livres e
   trocando as salas de duas aulas de mesmo horário.

O first-fit e o best-fit, que percorrem as aulas na ordem da instância, servem de referência. O código
mantém ainda a primeira versão do cruzamento inteligente (`--no-compare-parents`), guiada por uma nota
heurística de cada gene no pai elite, que aparece na calibração.

## Organização

| Pasta | Conteúdo |
|---|---|
| `include/`, `src/` | código em C++, dividido nos módulos abaixo |
| `Instancias/` | instâncias e `curriculum.json`, com as disciplinas de cada curso e período |
| `scripts/` | experimentos, montagem da instância de 2026/2 e visualização da grade |
| `irace/` | calibração dos parâmetros |
| `resultados/` | resultados apresentados na monografia |

| Módulo | Responsabilidade |
|---|---|
| `problem` | leitura da instância, solução, função de custo e limite inferior |
| `decoder` | first-fit, best-fit e decodificador |
| `brkga` | população, cruzamentos e formação dos blocos, sem conhecer o problema |
| `localsearch` | busca local |
| `app` | opções da linha de comando e relatórios |
| `utils` | gerador aleatório e cronômetro |

`include/nlohmann/json.hpp` é a biblioteca [JSON for Modern C++](https://github.com/nlohmann/json).

### Instâncias

| Arquivo | Descrição |
|---|---|
| `instance-2026-2.json` | instância real, montada a partir da alocação manual do ICEB de 2026/2 |
| `instance.json` | instância do ICEB de 2020/1, em que ao menos 41 aulas ficam sem sala |
| `input-seed-1` a `7-size-1000.json` | sintéticas usadas nos testes |
| `input-seed-8` a `10-size-1000.json` | sintéticas usadas só na calibração |
| `input-seed-1-size-2.json` | duas aulas, para testes rápidos |

O `curriculum.json` precisa estar na mesma pasta da instância. É por ele que o programa sabe quais
turmas têm alunos em comum.

## Uso

`./bin/pas_solver --help` lista todas as opções. Além do modo normal, há três outros:

```bash
./bin/pas_solver Instancias/instance.json --resumo
```

```bash
./bin/pas_solver Instancias/instance-2026-2.json --avaliar resultados/alocacao_manual/alocacao_manual_2026_2.csv
```

```bash
./bin/pas_solver Instancias/input-seed-4-size-1000.json --irace --algo smart
```

- `--resumo` descreve a instância e calcula o mínimo de aulas sem sala e o limite inferior do custo, os
  números das tabelas de características e de limites do Capítulo 5 da monografia.
- `--avaliar` calcula o custo de uma alocação pronta.
- `--irace` roda um único BRKGA e imprime só o custo.

Os parâmetros padrão são os calibrados pelo irace:

| Parâmetro | Opção | BRKGA padrão | BRKGA inteligente |
|---|---|---|---|
| População | `--pop` | 194 | 198 |
| Fração de elite | `--elite` | 0,1573 | 0,2096 |
| Fração de mutantes | `--mutant` | 0,0601 | 0,0808 |
| Gerações sem melhora até parar | `--stagnation` | 36 | 15 |
| `rho_e` | `--rho-e` | 0,6703 | 0,6028 |
| `rho_min` | `--rho-min` | | 0,518 |
| `rho_max` | `--rho-max` | | 0,7306 |
| Tamanho máximo do bloco | `--max-block` | | 4 |
| Limite de gerações | `--gen` | 100 | 100 |

## Reprodução dos resultados

```bash
pip install -r requirements.txt
```

Os experimentos usam 9 instâncias e as sementes 1001 a 1010.

| Comando | Resultado |
|---|---|
| `python3 scripts/experimentos.py tabelas` | médias por instância e testes de Wilcoxon |
| `python3 scripts/experimentos.py convergencia saida/convergencia` | dados dos gráficos de convergência |
| `python3 scripts/experimentos.py conferir` | repete as 90 execuções e compara com os resultados salvos |
| `python3 scripts/experimentos.py --resultados PASTA rodar` | executa tudo e grava em outra pasta |

Para conferir só uma parte:

```bash
python3 scripts/experimentos.py conferir --instancias input-seed-4-size-1000 --sementes 1001 1002
```

Em `resultados/`:

| Arquivo | Conteúdo |
|---|---|
| `execucoes.csv` | métricas de cada método em cada execução |
| `historico.csv` | melhor custo, pior custo da elite e custo médio por geração |
| `calibracao.md` | comparação das configurações calibradas |
| `alocacao_manual/` | alocação manual de 2026/2, sua avaliação e a grade do método no Apêndice B |

A mesma semente gera sempre o mesmo resultado no mesmo ambiente. Os resultados salvos foram obtidos com o
Apple Clang 17 em um Apple M2. Outro compilador ou processador pode levar a soluções diferentes,
porque a ordenação de empates e o arredondamento das somas variam. Os tempos dependem da máquina e foram
medidos com quatro execuções em paralelo.

### Alocação manual de 2026/2

A instância real foi montada a partir dos PDFs da alocação manual e dos CSVs de oferta de disciplinas,
que não estão no repositório. Com eles em `PASTA`:

```bash
python3 scripts/alocacao_manual.py ler-pdfs PASTA/alocacoes saida/celulas.csv
```

```bash
python3 scripts/alocacao_manual.py montar PASTA saida/celulas.csv Instancias/instance.json saida
```

As regras usadas estão descritas no início do script, e os casos estimados, em
`resultados/alocacao_manual/relatorio_montagem.txt`. As tabelas do Apêndice B são geradas por:

```bash
python3 scripts/grade.py latex resultados/alocacao_manual/grade_metodo_semente1006_2026_2.csv Instancias/instance-2026-2.json
```

### Calibração

Requer R com o pacote irace. Cada variante teve 1000 execuções nas instâncias sintéticas 8, 9 e 10, e os
registros estão em `irace/exec-<variante>/`.

| Comando | Resultado |
|---|---|
| `irace/run_irace.sh --check std` | testa a configuração sem calibrar |
| `irace/run_irace.sh std` | calibra uma variante, se não houver calibração salva dela |
| `python3 irace/comparar_configuracoes.py conferir` | repete os testes das configurações e compara com `test_results.csv` |
| `python3 irace/comparar_configuracoes.py tabelas` | gera `resultados/calibracao.md` |

As variantes são `std` (BRKGA padrão), `smart` (nota heurística), `blocks` (blocos com probabilidade fixa)
e `compare` (comparação de pais).

A calibração foi feita com uma versão anterior da função de custo, em que manter a sala ou o prédio entre
aulas consecutivas dava um bônus. A versão atual equivale à anterior somada a 60 por par de aulas
consecutivas, portanto ordena as soluções da mesma forma. Os testes das configurações calibradas foram
refeitos com a versão atual.
