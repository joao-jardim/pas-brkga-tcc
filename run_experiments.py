import os
import sys
import glob
import json
import time
import subprocess
from concurrent.futures import ThreadPoolExecutor, as_completed

base_dir = os.path.dirname(os.path.abspath(__file__))
bin_solver = os.path.join(base_dir, "bin", "pas_solver")
instances_dir = os.path.join(base_dir, "Instancias")
output_json = os.path.join(base_dir, "resultados_experimentos.json")

instance_files = sorted(glob.glob(os.path.join(instances_dir, "input-seed-*-size-1000.json")))
real_instance = os.path.join(instances_dir, "instance.json")
if os.path.exists(real_instance):
    instance_files.append(real_instance)

seeds = [42, 101, 102, 103, 104, 105, 106, 107, 108, 109]

tasks = []
for inst_path in instance_files:
    inst_name = os.path.basename(inst_path)
    for s_idx, s_val in enumerate(seeds, 1):
        tasks.append((inst_path, inst_name, s_idx, s_val))

print("=" * 80)
print(f"INICIANDO BATERIA DE EXPERIMENTOS BRKGA: {len(instance_files)} INSTANCIAS x {len(seeds)} REPETICOES")
print(f"Total de execucoes: {len(tasks)} (em paralelo com ThreadPoolExecutor)")
print("=" * 80 + "\n")

tmp_dir = os.path.join(base_dir, "build", "tmp_runs")
os.makedirs(tmp_dir, exist_ok=True)

def run_single_experiment(task):
    inst_path, inst_name, s_idx, s_val = task
    tmp_out = os.path.join(tmp_dir, f"{inst_name}_run{s_idx}_{s_val}.json")
    
    cmd = [
        bin_solver,
        inst_path,
        # Usa os parâmetros padrão do programa (calibrados pelo irace, 100 gerações)
        "--seed", str(s_val),
        "--quiet",
        "--json-out", tmp_out
    ]
    
    t0 = time.time()
    res = subprocess.run(cmd, cwd=base_dir, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    elapsed = time.time() - t0
    
    if res.returncode != 0 or not os.path.exists(tmp_out):
        print(f"[ERRO] Falha em {inst_name} run {s_idx} (seed {s_val}): {res.stderr[:100]}")
        return None
        
    with open(tmp_out, "r", encoding="utf-8") as f:
        run_data = json.load(f)
        
    try:
        os.remove(tmp_out)
    except:
        pass
        
    run_data["instance_name"] = inst_name
    run_data["run_index"] = s_idx
    run_data["total_wall_time"] = elapsed
    return run_data

start_all = time.time()
completed = 0
all_results = []

max_workers = min(6, os.cpu_count() or 4)
print(f"Executando com {max_workers} processos simultaneos...\n")

with ThreadPoolExecutor(max_workers=max_workers) as executor:
    futures = {executor.submit(run_single_experiment, t): t for t in tasks}
    for f in as_completed(futures):
        t = futures[f]
        inst_name, s_idx, s_val = t[1], t[2], t[3]
        try:
            res_data = f.result()
            if res_data:
                all_results.append(res_data)
                completed += 1
                smart_fit = res_data.get("brkga_smart", {}).get("fitness", 0.0)
                std_fit = res_data.get("brkga_std", {}).get("fitness", 0.0)
                bf_fit = res_data.get("best_fit", {}).get("fitness", 0.0)
                disp = res_data.get("brkga_smart", {}).get("student_displacements", 0)
                print(f"[{completed:3d}/{len(tasks)}] Concluido: {inst_name} | Run #{s_idx:02d} | Fit Smart: {smart_fit:.1f} (Padrao: {std_fit:.1f}, BestFit: {bf_fit:.1f}) | Trocas: {disp}")
        except Exception as e:
            print(f"[EXCECAO] Erro na execucao de {inst_name}: {e}")

total_elapsed = time.time() - start_all
print("\n" + "=" * 80)
print(f"TODAS AS {completed} EXECUCOES FORAM CONCLUIDAS COM SUCESSO EM {total_elapsed:.1f} SEGUNDOS ({total_elapsed/60:.2f} min)!")
print("=" * 80)

with open(output_json, "w", encoding="utf-8") as f:
    json.dump({"total_runs": len(all_results), "runs": all_results}, f, indent=2)

print(f"Resultados consolidados salvos em: {output_json}")

print("\nGerando dashboard interativo com graficos e relacao de cursos...")
subprocess.run([sys.executable, os.path.join(base_dir, "gerar_dashboard.py")], cwd=base_dir)

print("\nProcesso 100% finalizado! O arquivo dashboard_experimentos.html esta pronto.")
