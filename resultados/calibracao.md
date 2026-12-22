# Comparação das configurações calibradas

Gerado por `irace/comparar_configuracoes.py tabelas`. Instâncias sintéticas 1 a 7, com
10 sementes por instância e limite de 100 gerações. Menor custo é melhor.

## Custo médio por instância (desvio padrão entre parênteses)

| Instância | BRKGA padrão (original) | BRKGA inteligente pela nota (original) | BRKGA padrão (irace) | BRKGA inteligente pela nota (irace) | Só blocos, chance fixa 67% | Só blocos, chance fixa (irace) | BRKGA inteligente por comparação de pais (irace) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | 135.902,6 (320,7) | 135.954,2 (402,5) | 134.882,2 (172,0) | 135.002,7 (198,9) | 134.829,5 (130,9) | 134.857,1 (130,0) | **134.417,8 (205,6)** |
| 2 | 36.187,9 (158,6) | 36.370,4 (277,0) | 35.603,0 (135,8) | 35.642,8 (97,3) | 35.638,3 (56,7) | 35.643,8 (94,1) | **35.182,9 (92,2)** |
| 3 | 112.927,2 (441,7) | 112.915,8 (171,0) | 112.065,2 (217,5) | 111.933,2 (166,3) | 112.054,2 (247,6) | 111.975,8 (115,9) | **111.489,7 (146,9)** |
| 4 | 9.998,1 (143,8) | 10.044,8 (113,8) | 9.426,0 (126,3) | 9.398,6 (94,3) | 9.352,5 (94,5) | 9.329,0 (44,3) | **8.931,3 (85,0)** |
| 5 | 34.548,7 (79,9) | 34.658,2 (225,3) | 34.091,0 (76,1) | 34.031,8 (80,6) | 34.050,3 (47,0) | 34.054,1 (68,1) | **33.663,4 (66,8)** |
| 6 | 10.567,2 (96,4) | 10.597,8 (138,6) | 10.094,6 (121,0) | 10.006,7 (115,0) | 10.047,0 (112,2) | 10.003,3 (96,5) | **9.527,6 (57,3)** |
| 7 | 110.723,1 (250,1) | 110.830,1 (186,8) | 110.075,8 (101,4) | 110.148,3 (114,8) | 110.103,4 (74,2) | 110.036,3 (80,7) | **109.671,2 (62,2)** |

## Cada configuração contra o BRKGA padrão (irace)

Diferença média relativa pareada por instância e semente e teste de Wilcoxon pareado bilateral.

| Configuração | Diferença média | Vitórias | p | Conclusão (5%) |
| --- | --- | --- | --- | --- |
| BRKGA padrão (original) | +2,27% | 0/70 | 3,6 × 10^-13 | pior |
| BRKGA inteligente pela nota (original) | +2,52% | 0/70 | 3,6 × 10^-13 | pior |
| BRKGA inteligente pela nota (irace) | -0,17% | 38/70 | 0,615 | empate |
| Só blocos, chance fixa 67% | -0,18% | 38/70 | 0,364 | empate |
| Só blocos, chance fixa (irace) | -0,29% | 44/70 | 0,018 | melhor |
| BRKGA inteligente por comparação de pais (irace) | -2,07% | 70/70 | 3,6 × 10^-13 | melhor |

## Tempo médio por execução, com 6 execuções em paralelo (s)

| Configuração | Tempo médio |
| --- | --- |
| BRKGA padrão (original) | 8,8 |
| BRKGA inteligente pela nota (original) | 9,4 |
| BRKGA padrão (irace) | 21,8 |
| BRKGA inteligente pela nota (irace) | 18,4 |
| Só blocos, chance fixa 67% | 24,1 |
| Só blocos, chance fixa (irace) | 23,5 |
| BRKGA inteligente por comparação de pais (irace) | 21,2 |
