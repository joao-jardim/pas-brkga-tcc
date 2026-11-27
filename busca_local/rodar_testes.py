#!/usr/bin/env python3
"""
Mede o efeito da busca local de pós-otimização (--busca-local) no BRKGA inteligente
(configuração padrão do programa = smart_compare_irace, 100 gerações).

Como o BRKGA é determinístico pela semente e a busca só roda depois dele, uma execução
com --busca-local já dá o par (custo sem busca, custo com busca): o custo "antes" vem
na linha de diagnóstico em stderr. Na instância real também rodamos a versão sem a
opção, para conferir que o custo "antes" é idêntico.

Saída: busca_local/resultados.csv
Uso: python3 busca_local/rodar_testes.py [--jobs 6]
"""
import argparse
import csv
import os
import re
import subprocess
import time
from concurrent.futures import ThreadPoolExecutor, as_completed

BASE = os.path.dirname(os.path.abspath(__file__))
SOLVER = os.path.join(BASE, "..", "bin", "pas_solver")
INST_DIR = os.path.join(BASE, "..", "Instancias")
SEEDS = range(1001, 1011)
INSTANCES = ["instance-2026-2.json"] + [f"input-seed-{i}-size-1000.json" for i in range(1, 8)] + ["instance.json"]
# Mesma configuração de smart_compare_irace em irace/test_configs.py
SMART = ["--algo", "smart", "--pop", "198", "--elite", "0.2096", "--mutant", "0.0808",
         "--stagnation", "15", "--rho-min", "0.518", "--rho-e", "0.6028",
         "--rho-max", "0.7306", "--max-block", "4", "--compare-parents", "--no-guided-mut"]
FIELDS = ["instance", "seed", "mode", "cost_brkga", "cost_ls", "time_brkga", "time_ls",
          "moves", "from_virtual", "swaps", "passes", "delta_ok", "wall_time"]


def run_one(instance, seed, mode):
    cmd = [SOLVER, os.path.join(INST_DIR, instance), "--irace", "--gen", "100",
           "--seed", str(seed)] + SMART + (["--busca-local"] if mode == "ls" else [])
    start = time.perf_counter()
    out = subprocess.run(cmd, capture_output=True, text=True, check=True)
    wall = time.perf_counter() - start
    cost = float(out.stdout.strip().splitlines()[-1])
    row = {"instance": instance, "seed": seed, "mode": mode, "wall_time": round(wall, 3)}
    if mode == "ls":
        kv = dict(re.findall(r"(\w+)=(\S+)", out.stderr))
        row.update(cost_brkga=float(kv["antes"]), cost_ls=float(kv["depois"]),
                   time_brkga=float(kv["tempo_brkga"]), time_ls=float(kv["tempo_busca"]),
                   moves=int(kv["movimentos"]), from_virtual=int(kv["saidas_virtual"]),
                   swaps=int(kv["trocas"]), passes=int(kv["passadas"]), delta_ok=int(kv["delta_ok"]))
        assert abs(row["cost_ls"] - cost) < 1e-6
    else:
        row.update(cost_brkga=cost)
    return row


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--jobs", type=int, default=6)
    args = ap.parse_args()
    tasks = [(inst, s, "ls") for inst in INSTANCES for s in SEEDS]
    tasks += [("instance-2026-2.json", s, "sem") for s in SEEDS]
    results = []
    with ThreadPoolExecutor(max_workers=args.jobs) as ex:
        futures = [ex.submit(run_one, *t) for t in tasks]
        for i, f in enumerate(as_completed(futures), 1):
            results.append(f.result())
            print(f"{i}/{len(tasks)} execuções concluídas", flush=True)
    results.sort(key=lambda r: (r["instance"], r["mode"], r["seed"]))
    out_path = os.path.join(BASE, "resultados.csv")
    with open(out_path, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=FIELDS)
        w.writeheader()
        w.writerows(results)
    print(f"Resultados salvos em {out_path}")


if __name__ == "__main__":
    main()
