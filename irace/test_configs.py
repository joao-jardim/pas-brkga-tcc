#!/usr/bin/env python3
"""
Teste final das configurações calibradas pelo irace nas instâncias de TESTE
(seeds 1 a 7, que não foram usadas no treino).

Compara 4 configurações, todas com limite de 100 gerações:
  - std_default   : BRKGA padrão com os parâmetros originais
  - smart_default : BRKGA inteligente com os parâmetros originais
  - std_irace     : BRKGA padrão calibrado pelo irace
  - smart_irace   : BRKGA inteligente calibrado pelo irace

Cada (configuração, instância) roda com várias sementes. Saída: test_results.csv
Uso: python3 irace/test_configs.py [--runs 5] [--jobs 6]
"""
import argparse
import csv
import os
import subprocess
import time
from concurrent.futures import ThreadPoolExecutor, as_completed

BASE = os.path.dirname(os.path.abspath(__file__))
SOLVER = os.path.join(BASE, "..", "bin", "pas_solver")
INST_DIR = os.path.join(BASE, "..", "Instancias")
TEST_INSTANCES = [f"input-seed-{i}-size-1000.json" for i in range(1, 8)]
GENERATIONS = 100

CONFIGS = {
    # Configuração original (antes do irace), passada explicitamente porque o
    # programa agora usa por padrão os valores calibrados.
    "std_default": ["--algo", "std", "--pop", "80", "--elite", "0.20", "--mutant", "0.15",
                    "--stagnation", "20", "--rho-e", "0.70"],
    "smart_default": ["--algo", "smart", "--pop", "80", "--elite", "0.20", "--mutant", "0.15",
                      "--stagnation", "20", "--rho-min", "0.45", "--rho-max", "0.95",
                      "--max-block", "3", "--no-guided-mut", "--no-compare-parents"],
    "std_irace": ["--algo", "std", "--pop", "194", "--elite", "0.1573", "--mutant", "0.0601",
                  "--stagnation", "36", "--rho-e", "0.6703"],
    "smart_irace": ["--algo", "smart", "--pop", "190", "--elite", "0.2189", "--mutant", "0.0615",
                    "--stagnation", "16", "--rho-min", "0.49", "--rho-max", "0.8369",
                    "--max-block", "4", "--no-guided-mut", "--no-compare-parents"],
    # Diagnóstico: blocos indivisíveis SEM probabilidade adaptativa (chance fixa
    # igual ao rho_e calibrado do padrão), demais parâmetros do inteligente calibrado
    "smart_blocks_fixed": ["--algo", "smart", "--pop", "190", "--elite", "0.2189", "--mutant", "0.0615",
                           "--stagnation", "16", "--rho-min", "0.6703", "--rho-max", "0.6703",
                           "--max-block", "4", "--no-guided-mut", "--no-compare-parents"],
    # Blocos com chance fixa CALIBRADO pelo irace (configuração 123)
    "smart_blocks_irace": ["--algo", "smart", "--pop", "183", "--elite", "0.1836", "--mutant", "0.0652",
                           "--stagnation", "40", "--rho-min", "0.5815", "--rho-max", "0.5815",
                           "--max-block", "4", "--no-guided-mut", "--no-compare-parents"],
    # Crossover por comparação de pais (custo real do bloco), calibrado pelo irace (configuração 132)
    "smart_compare_irace": ["--algo", "smart", "--pop", "198", "--elite", "0.2096", "--mutant", "0.0808",
                            "--stagnation", "15", "--rho-min", "0.518", "--rho-e", "0.6028",
                            "--rho-max", "0.7306", "--max-block", "4", "--compare-parents", "--no-guided-mut"],
}


def run_one(config, instance, seed):
    cmd = [SOLVER, os.path.join(INST_DIR, instance), "--irace", "--gen", str(GENERATIONS),
           "--seed", str(seed)] + CONFIGS[config]
    start = time.perf_counter()
    out = subprocess.run(cmd, capture_output=True, text=True, check=True)
    elapsed = time.perf_counter() - start
    cost = float(out.stdout.strip().splitlines()[-1])
    return {"config": config, "instance": instance, "seed": seed, "cost": cost,
            "time_sec": round(elapsed, 3)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--runs", type=int, default=5, help="sementes por (config, instância)")
    ap.add_argument("--jobs", type=int, default=6, help="execuções em paralelo")
    ap.add_argument("--only", nargs="+", choices=list(CONFIGS),
                    help="roda só estas configurações e mantém as demais já salvas no CSV")
    args = ap.parse_args()
    selected = args.only or list(CONFIGS)

    tasks = [(c, inst, s) for c in selected for inst in TEST_INSTANCES
             for s in range(1001, 1001 + args.runs)]
    results = []
    with ThreadPoolExecutor(max_workers=args.jobs) as ex:
        futures = [ex.submit(run_one, *t) for t in tasks]
        for i, f in enumerate(as_completed(futures), 1):
            results.append(f.result())
            if i % 20 == 0 or i == len(tasks):
                print(f"{i}/{len(tasks)} execuções concluídas", flush=True)

    out_path = os.path.join(BASE, "test_results.csv")
    if args.only and os.path.exists(out_path):
        with open(out_path, newline="") as f:
            for row in csv.DictReader(f):
                if row["config"] not in selected:
                    results.append(row)
    results.sort(key=lambda r: (r["config"], r["instance"], int(r["seed"])))
    with open(out_path, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=["config", "instance", "seed", "cost", "time_sec"])
        w.writeheader()
        w.writerows(results)
    print(f"Resultados salvos em {out_path}")


if __name__ == "__main__":
    main()
