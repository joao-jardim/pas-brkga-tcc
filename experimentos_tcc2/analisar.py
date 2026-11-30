"""Tabelas do Cap. 5 a partir de experimentos_tcc2/json (saída de rodar_completo.py)."""
import glob, json, os, statistics as st
from scipy.stats import wilcoxon
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
J = os.path.join(RAIZ, "experimentos_tcc2", "json")
ALGS = ["first_fit", "best_fit", "brkga_std", "brkga_smart", "brkga_smart_ls"]
MET = ["fitness", "unallocated", "capacity_violations", "high_waste", "preference_violations",
       "student_displacements", "professor_displacements", "same_room", "same_building", "time_sec"]
dados = {}
for f in sorted(glob.glob(os.path.join(J, "*.json"))):
    d = json.load(open(f)); inst = os.path.basename(d["instance"])[:-5]
    for a in ALGS:
        dados.setdefault(inst, {}).setdefault(a, []).append((d["seed"], d[a]))
def media(inst, a, m):
    v = [x[1][m] for x in sorted(dados[inst][a])]; return st.mean(v), (st.stdev(v) if len(v) > 1 else 0.0), v
print("== custo por instância (média, desvio, n)")
for inst in dados:
    linha = [inst]
    for a in ALGS:
        mu, sd, v = media(inst, a, "fitness"); linha.append(f"{a}={mu:.1f}±{sd:.1f}(n={len(v)})")
    print(" | ".join(linha))
print("== testes pareados")
for inst in dados:
    _, _, s = media(inst, "brkga_std", "fitness"); _, _, c = media(inst, "brkga_smart", "fitness"); _, _, l = media(inst, "brkga_smart_ls", "fitness")
    if len(s) < 2: continue
    rel = st.mean([(ci - si) / abs(si) * 100 for si, ci in zip(s, c)])
    w1 = sum(ci < si for si, ci in zip(s, c)); w2 = sum(li < ci for ci, li in zip(c, l))
    p1 = wilcoxon(s, c, method="exact").pvalue if any(a != b for a, b in zip(s, c)) else 1
    p2 = wilcoxon(c, l, method="exact").pvalue if any(a != b for a, b in zip(c, l)) else 1
    print(f"{inst}: comp vs std dif_rel={rel:.2f}% vitorias={w1}/{len(s)} p={p1:.4g} | busca vs comp vitorias={w2}/{len(c)} p={p2:.4g} dif={st.mean(l)-st.mean(c):.1f}")
print("== métricas médias")
for inst in dados:
    print("#", inst)
    for a in ALGS:
        print(f"  {a:15s} " + " ".join(f"{m}={media(inst, a, m)[0]:.2f}" for m in MET))
