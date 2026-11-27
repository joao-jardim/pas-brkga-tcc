#!/usr/bin/env python3
"""Resume busca_local/resultados.csv: média ± desvio, vitórias, Wilcoxon pareado exato e tempo."""
import csv
import os
import statistics as st
from collections import defaultdict
from scipy.stats import wilcoxon

BASE = os.path.dirname(os.path.abspath(__file__))
rows = list(csv.DictReader(open(os.path.join(BASE, "resultados.csv"))))
ls = defaultdict(dict)
sem = defaultdict(dict)
for r in rows:
    if r["mode"] == "ls":
        ls[r["instance"]][int(r["seed"])] = r
    else:
        sem[r["instance"]][int(r["seed"])] = float(r["cost_brkga"])

print("| Instância | Sem busca local | Com busca local | Melhora média | Vitórias (com/empates/sem) | Wilcoxon p (exato) | Tempo BRKGA (s) | Tempo busca (ms) | Movimentos / trocas (média) |")
print("|---|---|---|---|---|---|---|---|---|")
order = ["instance-2026-2.json"] + [f"input-seed-{i}-size-1000.json" for i in range(1, 8)] + ["instance.json"]
all_diff = []
for inst in order:
    d = ls[inst]
    seeds = sorted(d)
    a = [float(d[s]["cost_brkga"]) for s in seeds]
    b = [float(d[s]["cost_ls"]) for s in seeds]
    diff = [y - x for x, y in zip(a, b)]
    all_diff += [(x, y) for x, y in zip(a, b)]
    wins = sum(y < x - 1e-9 for x, y in zip(a, b))
    ties = sum(abs(y - x) <= 1e-9 for x, y in zip(a, b))
    nz = [v for v in diff if abs(v) > 1e-9]
    p = wilcoxon(a, b, method="exact").pvalue if nz else float("nan")
    tb = st.mean(float(d[s]["time_brkga"]) for s in seeds)
    tl = st.mean(float(d[s]["time_ls"]) for s in seeds) * 1000
    mv = st.mean(int(d[s]["moves"]) for s in seeds)
    sw = st.mean(int(d[s]["swaps"]) for s in seeds)
    ok = all(d[s]["delta_ok"] == "1" for s in seeds)
    print(f"| {inst} | {st.mean(a):.1f} ± {st.stdev(a):.1f} | {st.mean(b):.1f} ± {st.stdev(b):.1f} | "
          f"{st.mean(diff):.1f} ({100*st.mean(diff)/abs(st.mean(a)):.2f}%) | {wins}/{ties}/{len(seeds)-wins-ties} | "
          f"{p:.4g} | {tb:.1f} | {tl:.1f} | {mv:.1f} / {sw:.1f}{'' if ok else ' (DELTA!)'} |")

# Conferência: execução sem a opção == custo "antes" da execução com a opção
for inst, d in sem.items():
    same = all(abs(d[s] - float(ls[inst][s]["cost_brkga"])) < 1e-6 for s in d)
    print(f"\nConferência {inst}: custo sem --busca-local idêntico ao custo antes da busca nas {len(d)} sementes: {same}")
a = [x for x, _ in all_diff]; b = [y for _, y in all_diff]
print(f"\nTodas as {len(a)} execuções: Wilcoxon pareado p = {wilcoxon(a, b).pvalue:.3g} (aproximação normal)")
