#!/usr/bin/env python3
"""
Lê os PDFs da alocação manual de salas (um por dia e prédio) e gera um CSV
com uma linha por célula ocupada: dia, horário, prédio, sala, texto da célula.

Os PDFs são tabelas (horário x sala). O texto é extraído com a posição (x, y)
de cada fragmento: a linha é o horário mais próximo em y e a coluna é a sala
cujo cabeçalho está mais próximo em x, dentro do bloco de tabela atual
(cada página tem mais de um bloco de salas, um abaixo do outro).

Uso: python3 grade_manual_tools/ler_alocacao_pdf.py <pasta_alocacoes> <saida.csv>
"""
import csv
import glob
import os
import re
import sys

import pypdf

DIAS = {"segunda": 2, "terca": 3, "quarta": 4, "quinta": 5, "sexta": 6, "sabado": 7}
HORA_RE = re.compile(r"^\s*(\d{2}:\d{2})\s*-\s*(\d{2}:\d{2})\s*$")
SALA_ICEB_RE = re.compile(r"^\s*SALA\s+(\d+)\s*$", re.I)
SALA_BLOCO_RE = re.compile(r"^\s*([12]\d{2})\s*$")


CHAR_W = 5.0  # largura média estimada de um caractere, em pontos


def centro(x, texto):
    return x + len(texto) * CHAR_W / 2


def fragmentos(pdf_path):
    frs = []
    for page in pypdf.PdfReader(pdf_path).pages:
        def v(text, cm, tm, fd, fs):
            if text.strip():
                x = tm[4] * cm[0] + cm[4]
                y = tm[5] * cm[3] + cm[5]
                frs.append((y, x, text.strip()))
        page.extract_text(visitor_text=v)
    return frs


def ler_pdf(pdf_path, predio):
    frs = fragmentos(pdf_path)
    sala_re = SALA_ICEB_RE if predio == "ICEB" else SALA_BLOCO_RE
    # Cabeçalhos de sala agrupados por linha (y) -> cada grupo inicia um bloco de tabela
    heads = [(y, x, sala_re.match(t).group(1)) for y, x, t in frs if sala_re.match(t)]
    # Agrupa cabeçalhos com y próximo (alguns números de sala ficam 2 a 3 pontos acima dos outros).
    # A posição de cada sala é o CENTRO aproximado do texto (x inicial + metade da largura estimada).
    linhas_cab = []
    for y, x, s in sorted(heads, key=lambda h: -h[0]):
        if linhas_cab and abs(linhas_cab[-1][0] - y) <= 6:
            linhas_cab[-1][1].append((centro(x, s), s))
        else:
            linhas_cab.append([y, [(centro(x, s), s)]])
    blocos = sorted(((y, sorted(v)) for y, v in linhas_cab if len(v) >= 2), key=lambda b: -b[0])
    horas = sorted(((y, HORA_RE.match(t).group(1)) for y, x, t in frs if HORA_RE.match(t)), key=lambda h: -h[0])
    out = []
    for y, x, t in frs:
        if HORA_RE.match(t) or sala_re.match(t) or t in ("-", "HORA", "Hora", "Hho", "ora") or "HORÁRIO" in t.upper():
            continue
        # bloco de tabela: o cabeçalho mais próximo acima do fragmento
        acima = [b for b in blocos if b[0] > y]
        if not acima:
            continue
        by, cols = min(acima, key=lambda b: b[0] - y)
        # horário: o mais próximo em y, que esteja abaixo do cabeçalho deste bloco
        cand = [h for h in horas if h[0] < by + 1]
        if not cand:
            continue
        hy, hora = min(cand, key=lambda h: abs(h[0] - y))
        if abs(hy - y) > 6:
            continue
        cx = centro(x, t)
        sala = min(cols, key=lambda c: abs(c[0] - cx))[1]
        out.append((hora, sala, t, round(x, 1)))
    return out


def main():
    pasta, saida = sys.argv[1], sys.argv[2]
    rows = []
    for pdf in sorted(glob.glob(os.path.join(pasta, "*", "*.pdf"))):
        nome = os.path.basename(pdf).lower().replace("ç", "c")
        dia = next(d for k, d in DIAS.items() if k in nome)
        predio = "ICEB" if "iceb" in nome else "PSA"
        for hora, sala, texto, x in ler_pdf(pdf, predio):
            rows.append({"dia": dia, "hora": hora, "predio": predio, "sala": sala, "texto": texto, "arquivo": os.path.basename(pdf)})
    with open(saida, "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=["dia", "hora", "predio", "sala", "texto", "arquivo"])
        w.writeheader()
        w.writerows(rows)
    print(f"{len(rows)} células ocupadas -> {saida}")


if __name__ == "__main__":
    main()
