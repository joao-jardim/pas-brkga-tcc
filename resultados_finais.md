# Resultados finais: BRKGA para o Problema de Alocação de Salas (ICEB/UFOP)

Gerado por `irace/tabelas_finais.R` a partir de `irace/test_results.csv`.

Instâncias de teste: seeds 1, 2, 3, 4, 5, 6, 7 (as seeds 8, 9 e 10 foram usadas só na calibração). 10 sementes por (configuração, instância), limite de 100 gerações.

## Tabela 1: custo médio por instância (desvio padrão entre parênteses)

Menor é melhor. Em negrito, o menor custo médio da instância.

| Instância | BRKGA padrão (original) | BRKGA inteligente pela nota (original) | BRKGA padrão (irace) | BRKGA inteligente pela nota (irace) | Só blocos, chance fixa 67% | Só blocos, chance fixa (irace) | BRKGA inteligente por comparação de pais (irace) |
|---|---|---|---|---|---|---|---|
| seed 1 | 133.377,4 (317,7) | 133.475,1 (358,6) | 132.317,2 (173,1) | 132.525,2 (235,3) | 132.338,0 (92,3) | 132.386,2 (117,0) | **131.876,2 (220,0)** |
| seed 2 | 34.087,9 (158,6) | 34.270,4 (277,0) | 33.503,0 (135,8) | 33.542,8 (97,3) | 33.531,6 (66,5) | 33.543,8 (94,1) | **33.148,1 (160,0)** |
| seed 3 | 111.027,3 (379,2) | 110.691,7 (258,3) | 109.973,7 (128,3) | 109.982,5 (181,6) | 110.110,2 (223,5) | 109.981,8 (101,4) | **109.491,5 (187,9)** |
| seed 4 | 7.372,0 (159,0) | 7.445,3 (112,0) | 6.871,6 (116,4) | 6.779,2 (91,4) | 6.779,2 (94,2) | 6.770,9 (60,9) | **6.341,1 (75,9)** |
| seed 5 | 32.988,7 (79,9) | 33.098,2 (225,3) | 32.531,0 (76,1) | 32.471,8 (80,6) | 32.490,3 (47,0) | 32.494,1 (68,1) | **32.126,2 (92,4)** |
| seed 6 | 7.867,2 (96,4) | 7.897,8 (138,6) | 7.394,6 (121,0) | 7.306,7 (115,0) | 7.347,0 (112,2) | 7.311,9 (100,6) | **6.834,6 (58,3)** |
| seed 7 | 108.927,3 (245,2) | 109.033,5 (189,1) | 108.292,5 (111,5) | 108.386,8 (112,7) | 108.300,9 (87,2) | 108.250,4 (62,0) | **107.914,5 (97,2)** |

## Tabela 2: cada configuração contra o BRKGA padrão (irace)

Diferença média relativa pareada por (instância, semente); teste de Wilcoxon pareado bilateral.

| Configuração | Diferença média | Vitórias | p | Conclusão (5%) |
|---|---|---|---|---|
| BRKGA padrão (original) | +2,75% | 0/70 | 3,6 × 10^-13 | pior |
| BRKGA inteligente pela nota (original) | +3,07% | 0/70 | 3,6 × 10^-13 | pior |
| BRKGA inteligente pela nota (irace) | -0,33% | 35/70 | 0,695 | empate |
| Só blocos, chance fixa 67% | -0,26% | 36/70 | 0,806 | empate |
| Só blocos, chance fixa (irace) | -0,36% | 43/70 | 0,162 | empate |
| BRKGA inteligente por comparação de pais (irace) | -2,67% | 70/70 | 3,6 × 10^-13 | melhor |

## Tabela 3: diferença por instância do BRKGA por comparação de pais vs BRKGA padrão (irace)

| Instância | Padrão (irace) | Comparação de pais (irace) | Diferença | Vitórias | p |
|---|---|---|---|---|---|
| seed 1 | 132.317,2 | 131.876,2 | -0,33% | 10/10 | 0,006 |
| seed 2 | 33.503,0 | 33.148,1 | -1,06% | 10/10 | 0,006 |
| seed 3 | 109.973,7 | 109.491,5 | -0,44% | 10/10 | 0,006 |
| seed 4 | 6.871,6 | 6.341,1 | -7,72% | 10/10 | 0,006 |
| seed 5 | 32.531,0 | 32.126,2 | -1,24% | 10/10 | 0,006 |
| seed 6 | 7.394,6 | 6.834,6 | -7,57% | 10/10 | 0,006 |
| seed 7 | 108.292,5 | 107.914,5 | -0,35% | 10/10 | 0,006 |

## Tabela 4: parâmetros escolhidos pelo irace

Treino nas seeds 8, 9 e 10; 1000 execuções por variante; teste de Friedman; limite de 100 gerações.

| Parâmetro | Original | Padrão (irace) | Nota (irace) | Só blocos (irace) | Comparação (irace) |
|---|---|---|---|---|---|
| População | 80 | 194 | 190 | 183 | 198 |
| Fração elite | 0,20 | 0,1573 | 0,2189 | 0,1836 | 0,2096 |
| Fração mutantes | 0,15 | 0,0601 | 0,0615 | 0,0652 | 0,0808 |
| Gerações sem melhora | 20 | 36 | 16 | 40 | 15 |
| rho_e (padrão) / chance fixa (só blocos) / empate (comparação) | 0,70 | 0,6703 | — | 0,5815 | 0,6028 |
| rho_min (nota 0 / elite pior) | 0,45 | — | 0,49 | — | 0,518 |
| rho_max (nota 1 / elite melhor) | 0,95 | — | 0,8369 | — | 0,7306 |
| Tamanho máximo do bloco | 3 | — | 4 | 4 | 4 |
| Mutação guiada | não | — | não | não | — |

Faixas de busca do irace (comuns a todas): população 50 a 200, elite 0,10 a 0,30, mutantes 0,05 a 0,30, gerações sem melhora 10 a 50.

- Padrão: rho_e 0,55 a 0,85.
- Nota: rho_min 0,30 a 0,60; rho_max 0,80 a 0,99; bloco 2 a 5; mutação guiada sim/não (taxa 0 a 0,15; limiar 0,10 a 0,50).
- Só blocos: chance fixa 0,55 a 0,85; bloco 2 a 5.
- Comparação: rho_min 0,10 a 0,60; empate 0,50 a 0,90; rho_max 0,70 a 0,99; bloco 1 a 5.

## Tempo médio por execução (s)

Atenção: medido com 6 execuções em paralelo, então os valores absolutos estão inflados. Rodando uma por vez, as versões calibradas levam cerca de 16 a 21 s por execução.

| Configuração | Tempo médio (s) |
|---|---|
| BRKGA padrão (original) | 7,9 |
| BRKGA inteligente pela nota (original) | 8,3 |
| BRKGA padrão (irace) | 22,2 |
| BRKGA inteligente pela nota (irace) | 19,8 |
| Só blocos, chance fixa 67% | 20,7 |
| Só blocos, chance fixa (irace) | 22,3 |
| BRKGA inteligente por comparação de pais (irace) | 33,5 |

