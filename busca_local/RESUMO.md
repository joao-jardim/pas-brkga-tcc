# Busca local de pós-otimização no BRKGA inteligente

## O que foi feito

- `src/localsearch/local_search.cpp` (+ `include/localsearch/local_search.hpp`): busca local
  de primeira melhora, repetida até uma passada inteira não melhorar nada. Vizinhanças:
  1. **mover** uma aula para outra sala física livre em todos os horários dela
     (`Solution::is_room_available` + `Evaluator::violates_hard_restrictions`); inclui tirar
     aulas da sala virtual;
  2. **trocar** as salas de duas aulas do mesmo dia com exatamente os mesmos horários,
     se nenhuma das duas violar restrição dura na sala da outra.
- Só aceita movimentos que reduzem o custo. O ganho é calculado por um **delta local**
  (custo próprio da aula + transições consecutivas de que ela participa), com duas funções
  novas no `Evaluator` (`meeting_room_cost`, `transition_cost`) que usam as mesmas fórmulas de
  `compute_cost`. No fim, a soma dos deltas é conferida com `compute_cost` completo: bateu
  nas 100 execuções.
- `src/main.cpp`: opções `--busca-local` / `--sem-busca-local` (**desligada por padrão**).
  Ligada, roda só sobre a melhor solução do BRKGA inteligente, depois que ele termina. O BRKGA
  (crossover, decodificador, parâmetros) não mudou. Modo normal: coluna
  "BRKGA Intel. + busca local" na tabela e `grade_horarios.csv` gravada com a solução após a
  busca. Modo `--irace`: a última linha é o custo após a busca; uma linha de diagnóstico vai
  para stderr (custo antes/depois, tempos, número de movimentos e trocas).

## Como foi medido

`busca_local/rodar_testes.py`: configuração padrão do programa (`smart_compare_irace`,
100 gerações), sementes 1001 a 1010, 5 execuções em paralelo. Como o BRKGA é determinístico
pela semente e a busca roda só no fim, cada execução com `--busca-local` dá o par
(sem busca, com busca). Na instância real também rodamos sem a opção: o custo foi
idêntico ao "antes" nas 10 sementes. Wilcoxon pareado exato (bilateral), 10 pares por
instância. Dados brutos: `busca_local/resultados.csv`; análise: `busca_local/analisar.py`.

## Resultados (custo, menor é melhor)

| Instância | Sem busca local | Com busca local | Diferença média | Vitórias (com/empate/sem) | Wilcoxon p | Tempo BRKGA (s) | Tempo da busca (ms) | Movimentos / trocas (média) |
|---|---|---|---|---|---|---|---|---|
| **instance-2026-2 (real)** | −16.994,5 ± 160,7 | **−17.553,7 ± 138,4** | −559,2 (3,3%) | 10/0/0 | 0,00195 | 104,6 | 5,9 | 3,3 / 50,1 |
| input-seed-1 | 131.876,2 ± 220,0 | 131.613,0 ± 156,5 | −263,2 (0,20%) | 10/0/0 | 0,00195 | 24,3 | 1,8 | 0,4 / 45,8 |
| input-seed-2 | 33.148,1 ± 160,0 | 32.975,7 ± 111,8 | −172,4 (0,52%) | 10/0/0 | 0,00195 | 18,4 | 2,0 | 0,0 / 57,2 |
| input-seed-3 | 109.491,5 ± 187,9 | 109.207,6 ± 154,5 | −283,8 (0,26%) | 10/0/0 | 0,00195 | 18,1 | 1,7 | 0,3 / 64,6 |
| input-seed-4 | 6.341,1 ± 75,9 | 6.202,1 ± 74,3 | −139,0 (2,19%) | 10/0/0 | 0,00195 | 21,0 | 2,1 | 0,3 / 41,3 |
| input-seed-5 | 32.126,2 ± 92,4 | 31.974,4 ± 67,5 | −151,8 (0,47%) | 10/0/0 | 0,00195 | 16,6 | 1,7 | 0,0 / 52,5 |
| input-seed-6 | 6.834,6 ± 58,3 | 6.670,1 ± 55,7 | −164,5 (2,41%) | 10/0/0 | 0,00195 | 21,5 | 1,7 | 0,1 / 54,8 |
| input-seed-7 | 107.914,5 ± 97,2 | 107.717,2 ± 86,8 | −197,2 (0,18%) | 10/0/0 | 0,00195 | 17,5 | 1,7 | 0,0 / 42,1 |
| instance.json | 1.015.251,3 ± 506,9 | 1.014.360,0 ± 297,6 | −891,3 (0,09%) | 10/0/0 | 0,00195 | 112,2 | 3,8 | 8,5 / 70,4 |

p = 0,00195 = 2/2¹⁰ é o menor valor possível do teste exato com 10 pares: a busca local
melhorou **todas as 90 execuções**. Nas instâncias de teste e na `instance.json`, a
porcentagem parece pequena porque o custo total é dominado pelas aulas que ficam na sala
virtual (25.000 cada), que a busca não consegue tirar de lá (0 saídas da sala virtual em
todas as execuções: quando o BRKGA termina, não há sala livre para elas). Em valor
absoluto, o ganho é de 140 a 890 pontos por execução.

### Quebra da instância real, semente 1001 (modo normal)

| Métrica | BRKGA Inteligente | + busca local |
|---|---|---|
| Aulas na sala virtual | 0 | 0 |
| Alunos em pé | 40 | 40 |
| Salas ociosas (< 60% da capacidade) | 156 | 149 |
| Preferências violadas | 0 | 0 |
| Trocas de prédio (alunos) | 6 | 5 |
| Trocas de prédio (professores) | 0 | 1 |
| Mesma sala mantida | 188 | 200 |
| **Custo total** | **−17.048,2** | **−17.594,0** |
| Tempo | 109 s | + 6 ms |

A busca fez 3 movimentos e 49 trocas em 4 passadas. O ganho vem quase todo de manter a
turma na mesma sala em aulas seguidas (+12) e de salas menos ociosas (−7). A grade manual da
UFOP custa 4.903 nessa instância; o BRKGA padrão fez −16.522 nesta semente.

## Conclusão

A busca local **melhora o BRKGA inteligente em todas as instâncias e sementes**
(90/90, p = 0,002 em cada instância), a um custo de tempo desprezível: 2 a 6 ms, contra
17 a 112 s do BRKGA (menos de 0,01% do tempo). Na instância real, a média passa de
−16.995 ± 161 para −17.554 ± 138 (3,3% melhor). O ganho é pequeno em termos relativos nas
instâncias com muitas aulas na sala virtual, mas é consistente.

A opção continua **desligada por padrão**, para não mudar os resultados da tag `v1.0-tcc`
sem decisão do autor. Para ligá-la por padrão, basta trocar `use_local_search = false`
para `true` em `src/main.cpp`.

Observações: a busca não foi recalibrada com o irace (só pós-otimização, como combinado);
o `grade_horarios.csv` do repositório não foi regravado (continua o da versão `v1.0-tcc`).
`saida_2026-2_seed1001.txt` e `quebra_2026-2_seed1001.json` são a saída completa da execução
da quebra acima.
