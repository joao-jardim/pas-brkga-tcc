#!/usr/bin/env python3
"""
Monta a instância do semestre 2026/2 a partir dos dados da alocação manual e
grava a alocação manual no formato de solução do solver.

Entradas:
  - CSVs de oferta (grade_manual/*.csv): turmas dos cursos do ICEB, com horários e vagas
  - celulas.csv (gerado por ler_alocacao_pdf.py): o que a alocação manual colocou em cada sala
  - Instancias/instance.json: salas, horários, professores, preferências e restrições

Regras:
  - Só entram como aulas a alocar as turmas que estão nos CSVs (cursos do ICEB) E que a
    alocação manual colocou em alguma das 36 salas da instância.
  - Uma "aula" é um bloco de horários seguidos da mesma turma no mesmo dia, na mesma sala.
    Turmas da mesma disciplina que a alocação manual juntou na mesma sala e horário viram
    uma aula só (demanda = soma das vagas).
  - Tudo o que ocupa sala na alocação manual e NÃO é turma dos CSVs (Medicina, Educação
    Física etc.) vira reserva fixa da sala naquele horário.
  - Demanda = VAGAS (as matrículas ainda estão zeradas nos CSVs).

Saídas (pasta de saída):
  - instance-2026-2.json            instância no formato do solver
  - alocacao_manual_2026_2.csv      meeting_index,room_index da alocação manual
  - relatorio_montagem.txt          o que entrou, o que ficou de fora e por quê

Uso: python3 grade_manual_tools/montar_instancia_manual.py <pasta_csvs> <celulas.csv> <instance.json> <pasta_saida>
"""
import collections
import csv
import glob
import json
import os
import re
import sys

DIAS_COL = {"SEGUNDA": 2, "TERCA": 3, "QUARTA": 4, "QUINTA": 5, "SEXTA": 6, "SABADO": 7}


def norm(s):
    return re.sub(r"\s+", " ", s.strip().upper())


def ler_csvs(pasta):
    rows = []
    for f in sorted(glob.glob(os.path.join(pasta, "*.csv"))):
        txt = open(f, encoding="utf-8", errors="replace").read()
        sep = ";" if txt.count(";") > txt.count(",") else ","
        hdr = None
        for r in csv.reader(txt.splitlines(), delimiter=sep):
            if r and r[0] == "ANO":
                hdr = r
                continue
            if hdr and r and r[0].strip() and r[2].strip():
                d = dict(zip(hdr, r))
                d["_arquivo"] = os.path.basename(f)
                rows.append(d)
    return rows


def parse_cell(texto):
    """'CBI002- 21-22T' -> ('CBI002', {'21','22'}, 'T');  'BEV214' -> ('BEV214', set(), '')"""
    t = norm(texto)
    m = re.match(r"^([A-Z]{3})\s?(\d{3})(.*)$", t)
    if not m:
        return None, set(), ""
    code, rest = m.group(1) + m.group(2), m.group(3)
    tipo = ""
    mt = re.search(r"([TP])\s*(?:[TP])?\s*$", rest)
    if mt:
        tipo = mt.group(1)
        rest = rest[: mt.start()]
    turmas = set()
    rng = re.search(r"(\d+)\s*A\s*(\d+)", rest)
    if rng:
        a, b = int(rng.group(1)), int(rng.group(2))
        if 0 < b - a < 20:
            turmas.update(str(k) for k in range(a, b + 1))
        rest = rest[: rng.start()] + rest[rng.end():]
    turmas.update(re.findall(r"\d+", rest))
    return code, turmas, tipo


def main():
    pasta_csv, celulas_path, inst_path, saida = sys.argv[1:5]
    os.makedirs(saida, exist_ok=True)
    base = json.load(open(inst_path))
    sched = base["schedules"]
    hora_to_id = {s["startTime"]: s["ID"] for s in sched}
    rooms = list(base["classrooms"])
    # A sala 20 do ICEB aparece na alocação manual de 2026/2, mas não existe na instance.json.
    # Sua capacidade não é conhecida: foi ESTIMADA como a mediana das 16 salas do prédio ICEB
    # (50 lugares). Os demais atributos seguem o padrão das salas comuns do ICEB.
    capacidade_sala20 = sorted(c["capacity"] for c in rooms if c["buildingID"] == 1)
    capacidade_sala20 = capacidade_sala20[len(capacidade_sala20) // 2 - 1: len(capacidade_sala20) // 2 + 1]
    capacidade_sala20 = int(sum(capacidade_sala20) / len(capacidade_sala20))
    rooms.append({"ID": max(c["ID"] for c in rooms) + 1, "isLab": False, "capacity": capacidade_sala20,
                  "buildingID": 1, "description": "ICEB-SL020", "floor": 0, "board": "N", "projector": True})
    room_idx = {}
    for i, c in enumerate(rooms):
        pre, num = c["description"].split("-SL")
        room_idx[("ICEB" if pre == "ICEB" else "PSA", str(int(num)))] = i

    # ---------- células da alocação manual
    cel = list(csv.DictReader(open(celulas_path, encoding="utf-8")))
    ocup = {}  # (dia, slot, room) -> célula
    fora_instancia = collections.Counter()
    for c in cel:
        key = (c["predio"], c["sala"])
        if key not in room_idx:
            fora_instancia[f"{c['predio']} sala {c['sala']}"] += 1
            continue
        code, turmas, tipo = parse_cell(c["texto"])
        ocup[(int(c["dia"]), hora_to_id[c["hora"]], room_idx[key])] = {
            "code": code, "turmas": turmas, "tipo": tipo, "texto": c["texto"], "usada": False}

    # ---------- turmas dos CSVs: vagas, professores e horários por (disciplina, turma)
    rows = ler_csvs(pasta_csv)
    prof_code = {norm(p["name"]): p["code"] for p in base["professors"]}
    novos_prof = {}
    turma_info = {}  # (code, turma) -> {vagas, profs, horarios: {(dia, slot)}}
    for r in rows:
        code, turma = norm(r["DISCIPLINA"]), r["TURMA"].strip()
        vagas = int(r["VAGAS"]) if r["VAGAS"].strip().isdigit() else 0
        profs = []
        for p in re.split(r"\s*/\s*", r.get("PROFESSORES", "")):
            nome = norm(re.sub(r"\(.*?\)", "", p))
            if not nome or nome == "NULL":
                continue
            if nome not in prof_code:
                novos_prof.setdefault(nome, f"NOVO.{len(novos_prof) + 1:03d}")
            profs.append(prof_code.get(nome) or novos_prof[nome])
        hs = set()
        for col, dia in DIAS_COL.items():
            v = r.get(col, "null") or "null"
            for m in re.finditer(r"(\d{2}:\d{2}):\d{2}-\d{2}:\d{2}:\d{2}", v):
                if m.group(1) in hora_to_id:
                    hs.add((dia, hora_to_id[m.group(1)]))
        turma_info[(code, turma)] = {"vagas": vagas, "profs": profs, "horarios": hs}
    turmas_por_code = collections.defaultdict(list)
    for (code, turma) in turma_info:
        turmas_por_code[code].append(turma)

    # ---------- aulas = células da alocação manual com disciplina de curso do ICEB (presente nos CSVs).
    # As turmas vêm da célula; se a célula não diz a turma, usam-se as turmas da disciplina com
    # aquele horário no CSV; se nenhuma tiver, a primeira turma da disciplina (demanda estimada).
    demanda_estimada = 0
    celula_aula = {}  # (dia, slot, room) -> (code, turmas)
    for (d, s, ri), c in ocup.items():
        code = c["code"]
        if not code or code not in turmas_por_code:
            continue
        turmas = sorted(t for t in c["turmas"] if (code, t) in turma_info)
        if not turmas:
            turmas = sorted(t for t in turmas_por_code[code] if (d, s) in turma_info[(code, t)]["horarios"])
        if not turmas:
            turmas = sorted(turmas_por_code[code])[:1]
            demanda_estimada += 1
        celula_aula[(d, s, ri)] = (code, tuple(turmas))

    # Mesma (disciplina, turmas) no mesmo dia e horário em mais de uma sala.
    # Decisão (combinada com o autor): considerar que são turmas DIFERENTES, ou seja, a turma
    # foi dividida entre as salas. Cada célula vira uma aula própria, e as vagas da turma são
    # divididas igualmente entre as salas em que ela aparece.
    salas_por_chave = collections.defaultdict(list)
    for (d, s, ri) in sorted(celula_aula):
        salas_por_chave[(d, s) + celula_aula[(d, s, ri)]].append(ri)
    divisao = {}  # (d, s, ri) -> em quantas salas a turma aparece naquele horário
    duplicadas = []
    for k, ris in salas_por_chave.items():
        for ri in ris:
            divisao[(k[0], k[1], ri)] = len(ris)
        if len(ris) > 1:
            duplicadas.append((k[0], k[1], ris, ocup[(k[0], k[1], ris[0])]["texto"]))

    # Junta horários seguidos da mesma (disciplina, turmas) na mesma sala e dia em uma aula
    meetings, manual = [], []
    usados = set()
    for (d, s, ri) in sorted(celula_aula, key=lambda k: (k[0], k[2], k[1])):
        if (d, s, ri) in usados or ocup[(d, s, ri)]["usada"]:
            continue
        code, turmas = celula_aula[(d, s, ri)]
        slots = [s]
        nxt = s + 1
        while (d, nxt, ri) in celula_aula and celula_aula[(d, nxt, ri)] == (code, turmas) \
                and not ocup[(d, nxt, ri)]["usada"] and (d, nxt, ri) not in usados:
            slots.append(nxt)
            nxt += 1
        for x in slots:
            usados.add((d, x, ri))
            ocup[(d, x, ri)]["usada"] = True
        infos = [turma_info[(code, t)] for t in turmas]
        tipos = {ocup[(d, x, ri)]["tipo"] for x in slots}
        partes = max(divisao[(d, x, ri)] for x in slots)
        dem = round(sum(i["vagas"] for i in infos) / partes)
        meetings.append({
            "isPractical": tipos == {"P"},
            "professors": sorted({p for i in infos for p in i["profs"]}),
            "subjectCode": code,
            "classes": list(turmas),
            "schedules": slots,
            "demand": dem,
            "vacancies": dem,
            "dayOfWeek": d,
        })
        manual.append(ri)

    # ---------- o que sobrou ocupado na alocação manual = reserva fixa (outros cursos)
    reservas = []
    externos = collections.Counter()
    for (d, s, ri), c in ocup.items():
        if not c["usada"]:
            reservas.append({"classroomID": rooms[ri]["ID"], "dayOfWeek": d, "scheduleID": s})
            externos[c["code"][:3] if c["code"] else c["texto"]] += 1

    # ---------- professores, preferências e restrições
    profs = list(base["professors"]) + [{"code": c, "name": n.title()} for n, c in novos_prof.items()]
    codigos = {m["subjectCode"] for m in meetings} | {f"{m['subjectCode']}-{t}" for m in meetings for t in m["classes"]}
    prof_usados = {p for m in meetings for p in m["professors"]}
    def aplica(x):
        return (x["category"] == "professor" and x["categoryCode"] in prof_usados) or \
               (x["category"] == "class" and x["categoryCode"] in codigos)
    inst = {
        "schedules": sched,
        "buildings": base["buildings"],
        "classrooms": rooms,
        "professors": profs,
        "subjects": base["subjects"],
        "meetings": meetings,
        "preferences": [p for p in base["preferences"] if aplica(p)],
        "restrictions": [p for p in base["restrictions"] if aplica(p)],
        "reservations": reservas,
    }
    json.dump(inst, open(os.path.join(saida, "instance-2026-2.json"), "w"), ensure_ascii=False, indent=1)
    with open(os.path.join(saida, "alocacao_manual_2026_2.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["meeting_index", "room_index"])
        for i, ri in enumerate(manual):
            w.writerow([i, ri])

    # ---------- relatório
    turmas_csv = set(turma_info)
    turmas_inst = {(m["subjectCode"], t) for m in meetings for t in m["classes"]}
    sem_sala = collections.Counter(c for (c, t) in turmas_csv - turmas_inst)
    with open(os.path.join(saida, "relatorio_montagem.txt"), "w") as f:
        def out(*a):
            print(*a)
            print(*a, file=f)
        out(f"Turmas nos CSVs (cursos do ICEB): {len(turmas_csv)} | presentes na alocação manual: {len(turmas_inst & turmas_csv)}")
        out(f"Aulas na instância 2026/2: {len(meetings)} | horários-aula: {sum(len(m['schedules']) for m in meetings)} | demanda total: {sum(m['demand'] for m in meetings)}")
        out(f"Reservas (ocupação por outros cursos): {len(reservas)} sala-horário | por prefixo: {dict(externos.most_common())}")
        out(f"Células em salas fora da instância: {dict(fora_instancia)}")
        out(f"Sala ICEB-SL020 incluída com capacidade ESTIMADA de {capacidade_sala20} lugares (mediana das salas do ICEB)")
        out(f"Turma em 2+ salas no mesmo horário (tratada como turma dividida, vagas repartidas): {len(duplicadas)} horários")
        for d, s, ris, txt in duplicadas:
            out(f"   dia {d} horário {s}: '{txt}' em " + " e ".join(rooms[r]["description"] for r in ris))
        out(f"Células com demanda estimada (turma não identificada): {demanda_estimada}")
        out(f"Professores novos (não estavam na instance.json): {len(novos_prof)}")
        out(f"Preferências: {len(inst['preferences'])} | restrições: {len(inst['restrictions'])}")
        out(f"Turmas dos CSVs que não aparecem em sala nenhuma (laboratórios, outros prédios): {sum(sem_sala.values())}")


if __name__ == "__main__":
    main()
