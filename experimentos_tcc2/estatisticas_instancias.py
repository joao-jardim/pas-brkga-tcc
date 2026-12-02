"""Estatísticas das instâncias para o Cap. 3 (aulas, demanda, reservas, aulas consecutivas,
limite inferior de aulas sem sala por excesso de aulas em um mesmo horário)."""
import json, os, collections
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
cur = json.load(open(os.path.join(RAIZ, "Instancias", "curriculum.json")))
coh = {k: {(x["course"], x["period"]) for x in v if x.get("period", 0) > 0} for k, v in cur.items()}
nomes = ["instance-2026-2", "instance"] + [f"input-seed-{i}-size-1000" for i in range(1, 11)]
print("inst;aulas;horarios_aula;demanda;dem_media;profs_dist;aulas_com_prof;salas;cap_total;reservas;prefs;restr;trans_total;trans_alunos;trans_prof;trans_ambos;sem_sala_min;slots_sobrecarga;aulas_por_dia;cap_min;cap_max;dem_max;demanda_acima_maior_sala")
for n in nomes:
    d = json.load(open(os.path.join(RAIZ, "Instancias", n + ".json")))
    M, C = d["meetings"], d["classrooms"]
    caps = [c["capacity"] for c in C]
    res = collections.Counter((r["dayOfWeek"], r["scheduleID"]) for r in d.get("reservations", []))
    uso = collections.Counter((m["dayOfWeek"], s) for m in M for s in m["schedules"])
    exc = {k: v - (len(C) - res.get(k, 0)) for k, v in uso.items() if v > len(C) - res.get(k, 0)}
    # limite inferior de aulas sem sala: agrupa os horários sobrecarregados seguidos de cada dia
    # e soma o maior excesso de cada grupo (uma aula não ocupa dois grupos separados)
    sem_sala_min = 0
    for dia in {k[0] for k in exc}:
        hs = sorted(h for (dd, h) in exc if dd == dia)
        grupo = [hs[0]]
        for h in hs[1:] + [None]:
            if h is not None and h == grupo[-1] + 1:
                grupo.append(h)
                continue
            sem_sala_min += max(exc[(dia, x)] for x in grupo)
            if h is not None:
                grupo = [h]
    # aulas consecutivas (mesma regra do código)
    byday = collections.defaultdict(list)
    for i, m in enumerate(M):
        if m["schedules"]: byday[m["dayOfWeek"]].append(i)
    ta = tp = tb = tt = 0
    for day, L in byday.items():
        for a in L:
            ma = M[a]; mx = max(ma["schedules"]); ca = coh.get(ma["subjectCode"], set())
            for b in L:
                if a == b: continue
                mb = M[b]
                if min(mb["schedules"]) != mx + 1: continue
                st = bool(ca & coh.get(mb["subjectCode"], set()))
                pr = bool(set(p for p in ma["professors"] if p) & set(p for p in mb["professors"] if p))
                if st or pr:
                    tt += 1; ta += st; tp += pr; tb += st and pr
    dias = collections.Counter(m["dayOfWeek"] for m in M)
    dem = [m["demand"] for m in M]
    profs = {p for m in M for p in m["professors"] if p}
    print(";".join(map(str, [n, len(M), sum(len(m["schedules"]) for m in M), sum(dem), round(sum(dem)/len(M),1),
        len(profs), sum(1 for m in M if any(m["professors"])), len(C), sum(caps), len(d.get("reservations", [])),
        len(d.get("preferences", [])), len(d.get("restrictions", [])), tt, ta, tp, tb,
        sem_sala_min, len(exc), dict(sorted(dias.items())), min(caps), max(caps), max(dem), sum(1 for x in dem if x > max(caps))])))
