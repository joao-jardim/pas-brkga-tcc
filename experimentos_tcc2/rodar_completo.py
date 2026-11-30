"""
Roda o programa no modo normal (first-fit, best-fit, BRKGA padrão calibrado, BRKGA
inteligente por comparação de pais e busca local) em todas as instâncias de teste e nas
duas reais, com as sementes 1001 a 1010, e grava as métricas de cada execução em JSON.
Uso: python3 experimentos_tcc2/rodar_completo.py [--jobs 4]
"""
import argparse, os, subprocess, tempfile
from concurrent.futures import ThreadPoolExecutor

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SOLVER = os.path.join(RAIZ, "bin", "pas_solver")
SAIDA = os.path.join(RAIZ, "experimentos_tcc2", "json")
INSTANCIAS = ["instance-2026-2.json", "instance.json"] + [f"input-seed-{i}-size-1000.json" for i in range(1, 8)]

def rodar(inst, seed):
    out = os.path.join(SAIDA, f"{inst[:-5]}_{seed}.json")
    if os.path.exists(out):
        return
    with tempfile.TemporaryDirectory() as tmp:  # o programa grava grade_horarios.csv no diretório atual
        subprocess.run([SOLVER, os.path.join(RAIZ, "Instancias", inst), "--seed", str(seed),
                        "--quiet", "--json-out", out], cwd=tmp, check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    print("ok", inst, seed, flush=True)

if __name__ == "__main__":
    ap = argparse.ArgumentParser(); ap.add_argument("--jobs", type=int, default=4)
    a = ap.parse_args(); os.makedirs(SAIDA, exist_ok=True)
    tarefas = [(i, s) for i in INSTANCIAS for s in range(1001, 1011)]
    with ThreadPoolExecutor(max_workers=a.jobs) as ex:
        list(ex.map(lambda t: rodar(*t), tarefas))
