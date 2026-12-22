#!/usr/bin/env python3
"""Monta a instância de 2026/2 a partir da alocação manual do ICEB.

    alocacao_manual.py ler-pdfs PASTA_PDFS CELULAS.csv
        Lê os PDFs da alocação manual (um por dia e prédio, em PASTA_PDFS/*/) e grava uma linha
        por célula ocupada.

    alocacao_manual.py montar PASTA_OFERTA CELULAS.csv INSTANCIA_BASE.json PASTA_SAIDA
        Cruza as células com os CSVs de oferta de disciplinas e grava instance-2026-2.json,
        alocacao_manual_2026_2.csv (a alocação manual, para pas_solver --avaliar) e
        relatorio_montagem.txt.

Regras da montagem:
  - são aulas as células de disciplinas presentes nos CSVs de oferta; as demais (Medicina,
    Educação Física etc.) viram reservas da sala;
  - horários seguidos da mesma turma, na mesma sala e dia, formam uma aula;
  - turmas juntas na mesma célula formam uma aula, com a soma das vagas;
  - uma turma em mais de uma sala no mesmo horário é tratada como dividida: cada sala tem a sua
    aula, com uma parte igual das vagas;
  - a demanda é o número de vagas, pois as matrículas ainda não constavam nos CSVs.
"""
import argparse
import csv
import json
import re
import statistics
from collections import Counter, defaultdict
from pathlib import Path

DIAS = {"segunda": 2, "terca": 3, "quarta": 4, "quinta": 5, "sexta": 6, "sabado": 7}

HORARIO = re.compile(r"^\s*(\d{2}:\d{2})\s*-\s*(\d{2}:\d{2})\s*$")
SALA = {"ICEB": re.compile(r"^\s*SALA\s+(\d+)\s*$", re.I), "PSA": re.compile(r"^\s*([12]\d{2})\s*$")}
LARGURA_CARACTERE = 5.0  # média, em pontos
TOLERANCIA_LINHA = 6     # diferença máxima de altura, em pontos, entre textos da mesma linha


# ----------------------------------------------------------------------------- leitura dos PDFs

def ler_textos(pdf):
    """Textos do PDF com a altura (y) e o centro horizontal (x) aproximado."""
    import pypdf

    textos = []

    def visitar(texto, cm, tm, _fonte, _tamanho):
        if texto.strip():
            x = tm[4] * cm[0] + cm[4]
            y = tm[5] * cm[3] + cm[5]
            textos.append((y, x + len(texto.strip()) * LARGURA_CARACTERE / 2, texto.strip()))

    for pagina in pypdf.PdfReader(pdf).pages:
        pagina.extract_text(visitor_text=visitar)
    return textos


def agrupar_cabecalhos(textos, padrao_sala):
    """Linhas de cabeçalho, de cima para baixo: [(y, [(x, sala), ...])]. Cada uma inicia um bloco."""
    linhas = []
    salas = [(y, x, m.group(1)) for y, x, t in textos if (m := padrao_sala.match(t))]
    for y, x, sala in sorted(salas, key=lambda s: -s[0]):
        if linhas and abs(linhas[-1][0] - y) <= TOLERANCIA_LINHA:
            linhas[-1][1].append((x, sala))
        else:
            linhas.append((y, [(x, sala)]))
    return [(y, sorted(colunas)) for y, colunas in linhas if len(colunas) >= 2]


def ler_celulas(pdf, predio):
    """Associa cada texto ao horário mais próximo em altura e à sala mais próxima na horizontal,
    dentro do bloco da tabela em que ele está."""
    textos = ler_textos(pdf)
    blocos = agrupar_cabecalhos(textos, SALA[predio])
    horarios = [(y, m.group(1)) for y, _, t in textos if (m := HORARIO.match(t))]
    horarios.sort(key=lambda h: -h[0])

    celulas = []
    for y, x, texto in textos:
        if (HORARIO.match(texto) or SALA[predio].match(texto) or "HORÁRIO" in texto.upper()
                or texto in ("-", "HORA", "Hora", "Hho", "ora")):
            continue
        acima = [b for b in blocos if b[0] > y]
        if not acima:
            continue
        y_bloco, colunas = min(acima, key=lambda b: b[0] - y)
        candidatos = [h for h in horarios if h[0] < y_bloco + 1]
        if not candidatos:
            continue
        y_horario, horario = min(candidatos, key=lambda h: abs(h[0] - y))
        if abs(y_horario - y) <= TOLERANCIA_LINHA:
            sala = min(colunas, key=lambda c: abs(c[0] - x))[1]
            celulas.append((horario, sala, texto))
    return celulas


def ler_pdfs(args):
    linhas = []
    for pdf in sorted(args.pdfs.glob("*/*.pdf")):
        nome = pdf.name.lower().replace("ç", "c")
        dia = next(numero for texto, numero in DIAS.items() if texto in nome)
        predio = "ICEB" if "iceb" in nome else "PSA"
        linhas += [(dia, hora, predio, sala, texto, pdf.name) for hora, sala, texto in ler_celulas(pdf, predio)]
    gravar_csv(args.celulas, ["dia", "hora", "predio", "sala", "texto", "arquivo"], linhas)
    print(f"{len(linhas)} células ocupadas em {args.celulas}")


# ------------------------------------------------------------------------ montagem da instância

def normalizar(texto):
    return re.sub(r"\s+", " ", texto.strip().upper())


def interpretar_celula(texto):
    """'CBI002- 21-22T' -> ('CBI002', {'21', '22'}, 'T'). Sem código de disciplina, (None, set(), '')."""
    partes = re.match(r"^([A-Z]{3})\s?(\d{3})(.*)$", normalizar(texto))
    if not partes:
        return None, set(), ""
    disciplina, resto = partes.group(1) + partes.group(2), partes.group(3)

    tipo = ""  # T (teórica) ou P (prática)
    if m := re.search(r"([TP])\s*(?:[TP])?\s*$", resto):
        tipo, resto = m.group(1), resto[:m.start()]

    turmas = set()
    if m := re.search(r"(\d+)\s*A\s*(\d+)", resto):  # intervalo, como "61 A 66"
        primeira, ultima = int(m.group(1)), int(m.group(2))
        if 0 < ultima - primeira < 20:
            turmas.update(str(t) for t in range(primeira, ultima + 1))
        resto = resto[:m.start()] + resto[m.end():]
    turmas.update(re.findall(r"\d+", resto))
    return disciplina, turmas, tipo


def ler_oferta(pasta):
    """Linhas dos CSVs de oferta. O separador varia entre os arquivos e o cabeçalho começa em ANO."""
    linhas = []
    for arquivo in sorted(pasta.glob("*.csv")):
        texto = arquivo.read_text(encoding="utf-8", errors="replace")
        separador = ";" if texto.count(";") > texto.count(",") else ","
        cabecalho = None
        for campos in csv.reader(texto.splitlines(), delimiter=separador):
            if campos and campos[0] == "ANO":
                cabecalho = campos
            elif cabecalho and campos and campos[0].strip() and campos[2].strip():
                linhas.append(dict(zip(cabecalho, campos)))
    return linhas


def ler_turmas(pasta, id_horario, professores):
    """{(disciplina, turma): {vagas, professores, horarios}} e os professores ausentes da base."""
    codigos = {normalizar(p["name"]): p["code"] for p in professores}
    novos, turmas = {}, {}
    for linha in ler_oferta(pasta):
        codigos_turma = []
        for nome in re.split(r"\s*/\s*", linha.get("PROFESSORES", "")):
            nome = normalizar(re.sub(r"\(.*?\)", "", nome))
            if not nome or nome == "NULL":
                continue
            if nome not in codigos:
                novos[nome] = codigos[nome] = f"NOVO.{len(novos) + 1:03d}"
            codigos_turma.append(codigos[nome])

        horarios = {(dia, id_horario[inicio]) for coluna, dia in DIAS.items()
                    for inicio in re.findall(r"(\d{2}:\d{2}):\d{2}-\d{2}:\d{2}:\d{2}", linha.get(coluna.upper()) or "")
                    if inicio in id_horario}
        vagas = linha["VAGAS"].strip()
        turmas[normalizar(linha["DISCIPLINA"]), linha["TURMA"].strip()] = {
            "vagas": int(vagas) if vagas.isdigit() else 0, "professores": codigos_turma, "horarios": horarios}
    return turmas, novos


def incluir_sala_20(salas):
    """A sala 20 do ICEB está na alocação manual, mas não na instância base. A sua capacidade não é
    conhecida e foi estimada pela mediana das salas do prédio."""
    capacidade = int(statistics.median(s["capacity"] for s in salas if s["buildingID"] == 1))
    sala = {"ID": max(s["ID"] for s in salas) + 1, "isLab": False, "capacity": capacidade, "buildingID": 1,
            "description": "ICEB-SL020", "floor": 0, "board": "N", "projector": True}
    return salas + [sala]


def identificar_aulas(ocupacao, turmas):
    """{(dia, horario, sala): (disciplina, turmas)} das células de disciplinas da oferta.

    Se a célula não informa a turma, são usadas as turmas da disciplina com aula naquele horário e,
    se não houver, a primeira turma da disciplina. Devolve também o número de células neste caso."""
    turmas_da_disciplina = defaultdict(list)
    for disciplina, turma in turmas:
        turmas_da_disciplina[disciplina].append(turma)

    celulas, estimadas = {}, 0
    for (dia, horario, sala), (disciplina, turmas_celula, _, _) in ocupacao.items():
        ofertadas = turmas_da_disciplina.get(disciplina)
        if not ofertadas:
            continue
        escolhidas = sorted(t for t in turmas_celula if (disciplina, t) in turmas)
        if not escolhidas:
            escolhidas = sorted(t for t in ofertadas if (dia, horario) in turmas[disciplina, t]["horarios"])
        if not escolhidas:
            escolhidas = sorted(ofertadas)[:1]
            estimadas += 1
        celulas[dia, horario, sala] = (disciplina, tuple(escolhidas))
    return celulas, estimadas


def formar_aulas(celulas, ocupacao, turmas):
    """Junta os horários seguidos de cada aula. Devolve as aulas, a sala de cada uma e os horários
    em que uma turma aparece em mais de uma sala."""
    salas_da_turma = defaultdict(list)
    for dia, horario, sala in sorted(celulas):
        salas_da_turma[(dia, horario) + celulas[dia, horario, sala]].append(sala)

    aulas, salas, usadas = [], [], set()
    for dia, horario, sala in sorted(celulas, key=lambda c: (c[0], c[2], c[1])):
        if (dia, horario, sala) in usadas:
            continue
        aula = disciplina, turmas_aula = celulas[dia, horario, sala]
        horarios = [horario]
        while celulas.get((dia, horarios[-1] + 1, sala)) == aula:
            horarios.append(horarios[-1] + 1)
        usadas.update((dia, h, sala) for h in horarios)

        dados = [turmas[disciplina, t] for t in turmas_aula]
        partes = max(len(salas_da_turma[(dia, h) + aula]) for h in horarios)
        demanda = round(sum(d["vagas"] for d in dados) / partes)
        aulas.append({
            "isPractical": {ocupacao[dia, h, sala][2] for h in horarios} == {"P"},
            "professors": sorted({p for d in dados for p in d["professores"]}),
            "subjectCode": disciplina,
            "classes": list(turmas_aula),
            "schedules": horarios,
            "demand": demanda,
            "vacancies": demanda,
            "dayOfWeek": dia,
        })
        salas.append(sala)

    divididas = [(dia, horario, s) for (dia, horario, *_), s in salas_da_turma.items() if len(s) > 1]
    return aulas, salas, divididas


def filtrar_regras(regras, aulas):
    """Preferências ou restrições de professores e turmas presentes nas aulas."""
    alvos = {
        "professor": {p for a in aulas for p in a["professors"]},
        "class": {a["subjectCode"] for a in aulas} | {f"{a['subjectCode']}-{t}" for a in aulas for t in a["classes"]},
    }
    return [r for r in regras if r["categoryCode"] in alvos.get(r["category"], ())]


def montar(args):
    base = json.loads(args.base.read_text(encoding="utf-8"))
    salas = incluir_sala_20(base["classrooms"])
    id_horario = {h["startTime"]: h["ID"] for h in base["schedules"]}
    indice_sala = {}
    for i, sala in enumerate(salas):
        predio, numero = sala["description"].split("-SL")
        indice_sala["ICEB" if predio == "ICEB" else "PSA", str(int(numero))] = i

    # (dia, horario, sala) -> (disciplina, turmas, tipo, texto)
    ocupacao, fora = {}, Counter()
    with open(args.celulas, newline="", encoding="utf-8") as f:
        for c in csv.DictReader(f):
            sala = indice_sala.get((c["predio"], c["sala"]))
            if sala is None:
                fora[f"{c['predio']} sala {c['sala']}"] += 1
            else:
                ocupacao[int(c["dia"]), id_horario[c["hora"]], sala] = (*interpretar_celula(c["texto"]), c["texto"])

    turmas, novos = ler_turmas(args.oferta, id_horario, base["professors"])
    celulas, estimadas = identificar_aulas(ocupacao, turmas)
    aulas, salas_manuais, divididas = formar_aulas(celulas, ocupacao, turmas)
    externas = {c: v for c, v in ocupacao.items() if c not in celulas}

    instancia = {
        "schedules": base["schedules"],
        "buildings": base["buildings"],
        "classrooms": salas,
        "professors": base["professors"] + [{"code": c, "name": n.title()} for n, c in novos.items()],
        "subjects": base["subjects"],
        "meetings": aulas,
        "preferences": filtrar_regras(base["preferences"], aulas),
        "restrictions": filtrar_regras(base["restrictions"], aulas),
        "reservations": [{"classroomID": salas[s]["ID"], "dayOfWeek": d, "scheduleID": h} for d, h, s in externas],
    }
    args.saida.mkdir(parents=True, exist_ok=True)
    (args.saida / "instance-2026-2.json").write_text(json.dumps(instancia, ensure_ascii=False, indent=1), encoding="utf-8")
    gravar_csv(args.saida / "alocacao_manual_2026_2.csv", ["meeting_index", "room_index"], enumerate(salas_manuais))

    presentes = {(a["subjectCode"], t) for a in aulas for t in a["classes"]}
    prefixos = Counter(disciplina[:3] if disciplina else texto for disciplina, _, _, texto in externas.values())
    relatorio = [
        f"Turmas nos CSVs (cursos do ICEB): {len(turmas)} | presentes na alocação manual: {len(presentes)}",
        f"Aulas na instância 2026/2: {len(aulas)} | horários-aula: {sum(len(a['schedules']) for a in aulas)} | "
        f"demanda total: {sum(a['demand'] for a in aulas)}",
        f"Reservas (ocupação por outros cursos): {len(externas)} sala-horário | por prefixo: {dict(prefixos.most_common())}",
        f"Células em salas fora da instância: {dict(fora)}",
        f"Sala ICEB-SL020 incluída com capacidade ESTIMADA de {salas[-1]['capacity']} lugares (mediana das salas do ICEB)",
        f"Turma em 2+ salas no mesmo horário (tratada como turma dividida, vagas repartidas): {len(divididas)} horários",
    ]
    relatorio += [f"   dia {d} horário {h}: '{ocupacao[d, h, s[0]][3]}' em " + " e ".join(salas[i]["description"] for i in s)
                  for d, h, s in divididas]
    relatorio += [
        f"Células com demanda estimada (turma não identificada): {estimadas}",
        f"Professores novos (não estavam na instance.json): {len(novos)}",
        f"Preferências: {len(instancia['preferences'])} | restrições: {len(instancia['restrictions'])}",
        f"Turmas dos CSVs que não aparecem em sala nenhuma (laboratórios, outros prédios): {len(turmas.keys() - presentes)}",
    ]
    (args.saida / "relatorio_montagem.txt").write_text("\n".join(relatorio) + "\n", encoding="utf-8")
    print("\n".join(relatorio))


def gravar_csv(caminho, cabecalho, linhas):
    with open(caminho, "w", newline="", encoding="utf-8") as f:
        escritor = csv.writer(f)
        escritor.writerow(cabecalho)
        escritor.writerows(linhas)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    comandos = parser.add_subparsers(required=True)
    comando = comandos.add_parser("ler-pdfs")
    comando.add_argument("pdfs", type=Path)
    comando.add_argument("celulas", type=Path)
    comando.set_defaults(funcao=ler_pdfs)
    comando = comandos.add_parser("montar")
    comando.add_argument("oferta", type=Path)
    comando.add_argument("celulas", type=Path)
    comando.add_argument("base", type=Path)
    comando.add_argument("saida", type=Path)
    comando.set_defaults(funcao=montar)
    args = parser.parse_args()
    args.funcao(args)


if __name__ == "__main__":
    main()
