#!/usr/bin/env python3
"""Converte a grade exportada pelo pas_solver (--csv-out).

    grade.py html GRADE.csv [SAIDA.html]           página para consultar a grade por curso e período ou por sala
    grade.py matriz GRADE.csv [SAIDA.csv]          planilha com os dias nas colunas e os horários nas linhas
    grade.py latex GRADE.csv INSTANCIA.json        tabelas do Apêndice B da monografia, na saída padrão
"""
import argparse
import csv
import json
import re
from collections import defaultdict
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
CURRICULO = RAIZ / "Instancias" / "curriculum.json"
MODELO_HTML = Path(__file__).with_name("grade_modelo.html")

DIAS = {2: "Segunda-feira", 3: "Terça-feira", 4: "Quarta-feira", 5: "Quinta-feira", 6: "Sexta-feira", 7: "Sábado"}
CURSOS = {
    "COM": "Ciência da Computação",
    "BIA": "Inteligência Artificial",
    "EST": "Estatística",
    "MTB": "Matemática (Bacharelado)",
    "MTL": "Matemática (Licenciatura)",
    "FSB": "Física (Bacharelado)",
    "FSL": "Física (Licenciatura)",
    "QUI": "Química Industrial",
    "QLI": "Química (Licenciatura)",
    "CBB": "Ciências Biológicas (Bacharelado)",
    "CBL": "Ciências Biológicas (Licenciatura)",
}


def ler_grade(caminho):
    with open(caminho, newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def ler_horarios(linhas):
    """{id: 'início-fim'} dos horários com alguma aula."""
    return dict(sorted({int(l["HorarioID"]): f"{l['Inicio']}-{l['Fim']}" for l in linhas}.items()))


def gerar_html(args):
    linhas = ler_grade(args.grade)
    curriculo = json.loads(CURRICULO.read_text(encoding="utf-8"))
    aulas = [{
        "codigo": l["CodigoDisciplina"], "nome": l["NomeDisciplina"], "turma": l["Turma"],
        "dia": int(l["DiaSemana"]), "horario": int(l["HorarioID"]),
        "sala": "Sem sala" if l["SalaVirtual"] == "SIM" else l["NomeSala"],
        "demanda": int(l["Demanda"]), "capacidade": int(l["Capacidade"]),
        "cursos": sorted({f"{c['course']}-{c['period']}" for c in curriculo.get(l["CodigoDisciplina"], [])}),
    } for l in linhas]
    dados = {"dias": DIAS, "horarios": ler_horarios(linhas), "cursos": CURSOS, "aulas": aulas}

    # "</" é escapado para que nenhum texto dos dados encerre o bloco <script>.
    texto = json.dumps(dados, ensure_ascii=False).replace("</", "<\\/")
    saida = args.saida or args.grade.with_suffix(".html")
    saida.write_text(MODELO_HTML.read_text(encoding="utf-8").replace("/*DADOS*/", texto), encoding="utf-8")
    print(f"Página gravada em {saida}")


def gerar_matriz(args):
    linhas = ler_grade(args.grade)
    celulas = defaultdict(list)
    for l in linhas:
        if l["SalaVirtual"] == "NAO":
            celulas[l["NomeSala"], int(l["HorarioID"]), int(l["DiaSemana"])].append(
                f"{l['NomeDisciplina']} ({l['CodigoDisciplina']} - Turma {l['Turma']})")

    saida = args.saida or args.grade.with_name(args.grade.stem + "_matriz.csv")
    with open(saida, "w", newline="", encoding="utf-8") as f:
        escritor = csv.writer(f)
        escritor.writerow(["Sala", "Horario"] + list(DIAS.values()))
        for sala in sorted({sala for sala, _, _ in celulas}):
            for horario, rotulo in ler_horarios(linhas).items():
                escritor.writerow([sala, rotulo] + [" / ".join(celulas[sala, horario, dia]) for dia in DIAS])
    print(f"Planilha gravada em {saida}")


def abreviar_turmas(texto):
    """'61/62/63' -> '61--63'; turmas que não são seguidas são separadas por vírgula."""
    turmas = texto.split("/")
    if len(turmas) > 1 and all(t.isdigit() for t in turmas):
        numeros = sorted(int(t) for t in turmas)
        if numeros == list(range(numeros[0], numeros[0] + len(numeros))):
            return f"{numeros[0]}--{numeros[-1]}"
    return ", ".join(turmas)


def formatar_linha_latex(celulas):
    """Une as colunas seguidas de mesmo conteúdo. Cada célula é None ou (identificador, texto)."""
    partes, i = [], 0
    while i < len(celulas):
        colunas = 1
        while celulas[i] is not None and celulas[i:i + colunas + 1] == [celulas[i]] * (colunas + 1):
            colunas += 1
        if celulas[i] is None:
            partes.append("")
        elif celulas[i][0] == "reserva":
            partes.append("\\textcolor{gray}{res.}" if colunas == 1
                          else f"\\multicolumn{{{colunas}}}{{c|}}{{\\textcolor{{gray}}{{reservada}}}}")
        else:
            partes.append(f"\\multicolumn{{{colunas}}}{{c|}}{{{celulas[i][1]}}}")
        i += colunas
    return " & ".join(partes)


def gerar_latex(args):
    instancia = json.loads(args.instancia.read_text(encoding="utf-8"))
    horarios = sorted(instancia["schedules"], key=lambda h: h["ID"])
    salas = []
    for sala in instancia["classrooms"]:
        predio, numero = re.match(r"(ICEB|PSA)-SL0*(\d+)", sala["description"]).groups()
        salas.append((predio, int(numero), sala["ID"]))

    celulas = {(r["classroomID"], r["dayOfWeek"], r["scheduleID"]): ("reserva", "")
               for r in instancia["reservations"]}
    for l in ler_grade(args.grade):
        if l["SalaVirtual"] == "NAO":
            celulas[int(l["SalaID"]), int(l["DiaSemana"]), int(l["HorarioID"])] = (
                l["MeetingID"], f"{l['CodigoDisciplina']} {abreviar_turmas(l['Turma'])}")

    for dia, nome in DIAS.items():
        if nome == "Sábado":
            continue
        print("\\begin{landscape}\n\\begin{table}[p]\n\\centering\n"
              f"\\caption{{Alocação do método proposto para 2026/2: {nome.lower()}}}\n"
              f"\\label{{tab:ap_metodo_{dia}}}\n\\tiny\n\\setlength{{\\tabcolsep}}{{1pt}}\n"
              "\\renewcommand{\\arraystretch}{1.05}\n"
              "\\begin{tabular}{|l|*{16}{>{\\centering\\arraybackslash}p{1.33cm}|}}\n\\hline\n"
              "Sala & " + " & ".join(h["startTime"] for h in horarios) + " \\\\ \\hline")
        for predio, numero, id_sala in sorted(salas):
            linha = formatar_linha_latex([celulas.get((id_sala, dia, h["ID"])) for h in horarios])
            print(f"{predio} {numero} & {linha} \\\\ \\hline")
        print("\\end{tabular}\n\\fonte{Elaborada pelo autor.}\n\\end{table}\n\\end{landscape}\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    comandos = parser.add_subparsers(required=True)
    for nome, funcao in (("html", gerar_html), ("matriz", gerar_matriz)):
        comando = comandos.add_parser(nome)
        comando.add_argument("grade", type=Path)
        comando.add_argument("saida", type=Path, nargs="?")
        comando.set_defaults(funcao=funcao)
    comando = comandos.add_parser("latex")
    comando.add_argument("grade", type=Path)
    comando.add_argument("instancia", type=Path)
    comando.set_defaults(funcao=gerar_latex)
    args = parser.parse_args()
    args.funcao(args)


if __name__ == "__main__":
    main()
