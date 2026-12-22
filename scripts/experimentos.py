#!/usr/bin/env python3
"""Experimentos da monografia: execução, conferência, tabelas e curvas de convergência.

Cada execução roda todos os métodos em uma instância com uma semente. Os resultados ficam em
execucoes.csv (métricas de cada método) e historico.csv (custo por geração dos BRKGAs).

    experimentos.py rodar                    executa o que ainda não está nos resultados
    experimentos.py conferir                 repete execuções e compara com os resultados salvos
    experimentos.py tabelas                  médias por instância e testes de Wilcoxon
    experimentos.py convergencia PASTA       média do melhor custo por geração, um CSV por instância
"""
import argparse
import csv
import json
import statistics
import subprocess
import sys
import tempfile
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
SOLVER = RAIZ / "bin" / "pas_solver"
INSTANCIAS = ["instance-2026-2", "instance"] + [f"input-seed-{i}-size-1000" for i in range(1, 8)]
SEMENTES = list(range(1001, 1011))
METODOS = ["first_fit", "best_fit", "brkga_padrao", "brkga_inteligente", "brkga_inteligente_bl"]
METRICAS = ["custo", "sem_sala", "alunos_excedentes", "baixa_ocupacao", "preferencias",
            "trocas_alunos", "trocas_professores", "mesma_sala", "mesmo_predio", "tempo_s"]
COLUNAS_EXECUCOES = ["instancia", "semente", "metodo"] + METRICAS
COLUNAS_HISTORICO = ["instancia", "semente", "metodo", "geracao", "melhor", "pior_elite", "media"]


def executar(instancia, semente):
    """Roda o programa e devolve as linhas de execucoes.csv e de historico.csv."""
    with tempfile.TemporaryDirectory() as pasta:
        saida = Path(pasta) / "execucao.json"
        subprocess.run([SOLVER, RAIZ / "Instancias" / f"{instancia}.json", "--seed", str(semente),
                        "--quiet", "--json-out", saida, "--csv-out", Path(pasta) / "grade.csv"], check=True)
        metodos = json.loads(saida.read_text())["metodos"]

    execucoes, historico = [], []
    for metodo, valores in metodos.items():
        chave = {"instancia": instancia, "semente": semente, "metodo": metodo}
        execucoes.append(chave | {m: round(valores[m], 6) for m in METRICAS})
        for geracao in valores.get("historico", []):
            historico.append(chave | {c: round(v, 2) for c, v in geracao.items()})
    return execucoes, historico


def executar_todas(tarefas, jobs):
    """Executa as tarefas em paralelo e devolve os resultados conforme terminam."""
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        futuros = {pool.submit(executar, *tarefa): tarefa for tarefa in tarefas}
        for i, futuro in enumerate(as_completed(futuros), 1):
            instancia, semente = futuros[futuro]
            yield futuro.result()
            print(f"{i}/{len(tarefas)}  {instancia}  semente {semente}", flush=True)


def ler_csv(caminho):
    if not caminho.exists():
        return []
    with open(caminho, newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def gravar_csv(caminho, colunas, linhas):
    ordem = {nome: i for i, nome in enumerate(INSTANCIAS + METODOS)}
    linhas = sorted(linhas, key=lambda l: (ordem[l["instancia"]], int(l["semente"]), ordem[l["metodo"]],
                                           int(l.get("geracao", 0))))
    with open(caminho, "w", newline="", encoding="utf-8") as f:
        escritor = csv.DictWriter(f, fieldnames=colunas)
        escritor.writeheader()
        escritor.writerows(linhas)


def ler_execucoes(pasta):
    """{instancia: {metodo: {semente: {metrica: valor}}}}"""
    dados = defaultdict(lambda: defaultdict(dict))
    for linha in ler_csv(pasta / "execucoes.csv"):
        dados[linha["instancia"]][linha["metodo"]][int(linha["semente"])] = {
            m: float(linha[m]) for m in METRICAS}
    return dados


def rodar(args):
    args.resultados.mkdir(parents=True, exist_ok=True)
    arquivo_execucoes = args.resultados / "execucoes.csv"
    arquivo_historico = args.resultados / "historico.csv"
    execucoes, historico = ler_csv(arquivo_execucoes), ler_csv(arquivo_historico)
    prontas = {(l["instancia"], int(l["semente"])) for l in execucoes}
    tarefas = [(i, s) for i in args.instancias for s in args.sementes if (i, s) not in prontas]
    print(f"{len(tarefas)} execuções a fazer")
    for novas_execucoes, novo_historico in executar_todas(tarefas, args.jobs):
        execucoes += novas_execucoes
        historico += novo_historico
        gravar_csv(arquivo_execucoes, COLUNAS_EXECUCOES, execucoes)
        gravar_csv(arquivo_historico, COLUNAS_HISTORICO, historico)


def conferir(args):
    salvas = ler_execucoes(args.resultados)
    tarefas = [(i, s) for i in args.instancias for s in args.sementes]
    diferencas = 0
    for execucoes, _ in executar_todas(tarefas, args.jobs):
        for linha in execucoes:
            esperado = salvas[linha["instancia"]][linha["metodo"]].get(linha["semente"])
            if esperado is None:
                sys.exit(f"Não há resultado salvo de {linha['instancia']} com a semente {linha['semente']}")
            for metrica in METRICAS[:-1]:  # o tempo varia entre execuções
                if abs(linha[metrica] - esperado[metrica]) > 1e-6:
                    diferencas += 1
                    print(f"DIFERENTE: {linha['instancia']} semente {linha['semente']} {linha['metodo']} "
                          f"{metrica}: {linha[metrica]} (salvo: {esperado[metrica]})")
    if diferencas:
        sys.exit(f"{diferencas} valores diferentes dos salvos")
    print(f"Execuções conferidas: {len(tarefas)}, todas iguais às salvas")


def tabelas(args):
    from scipy.stats import wilcoxon

    def comparar(titulo, a, b):
        """Compara os custos de b com os de a, pareados pela semente."""
        a, b = ([valores[s]["custo"] for s in sorted(valores)] for valores in (a, b))
        relativa = statistics.mean((y - x) / x * 100 for x, y in zip(a, b))
        vitorias = sum(y < x for x, y in zip(a, b))
        p = wilcoxon(a, b, method="exact").pvalue if a != b else 1.0
        print(f"  {titulo}: diferença {relativa:+.2f}%, vitórias {vitorias}/{len(a)}, p = {p:.4g}")

    for instancia, metodos in ler_execucoes(args.resultados).items():
        print(f"\n{instancia}")
        print(f"  {'':20}" + "".join(f"{m:>22}" for m in METODOS))
        for metrica in METRICAS:
            celulas = []
            for metodo in METODOS:
                valores = [v[metrica] for v in metodos[metodo].values()]
                casas = 4 if metrica == "tempo_s" else 1
                celula = f"{statistics.mean(valores):.{casas}f}"
                if metrica == "custo" and len(valores) > 1:
                    celula += f" ± {statistics.stdev(valores):.1f}"
                celulas.append(f"{celula:>22}")
            print(f"  {metrica:20}" + "".join(celulas))
        padrao, inteligente, busca = (metodos[m] for m in METODOS[2:])
        if len(padrao) > 1:
            comparar("inteligente x padrão", padrao, inteligente)
            comparar("busca local x inteligente", inteligente, busca)
            comparar("busca local x padrão", padrao, busca)


def convergencia(args):
    # O melhor custo de cada execução é mantido depois da parada por falta de melhora.
    curvas = defaultdict(lambda: defaultdict(lambda: defaultdict(dict)))
    for l in ler_csv(args.resultados / "historico.csv"):
        curvas[l["instancia"]][l["metodo"]][l["semente"]][int(l["geracao"])] = float(l["melhor"])

    args.pasta.mkdir(parents=True, exist_ok=True)
    for instancia, metodos in curvas.items():
        ultima = max(g for sementes in metodos.values() for curva in sementes.values() for g in curva)
        medias = {}
        for metodo, sementes in metodos.items():
            medias[metodo] = [statistics.mean(curva[min(g, max(curva))] for curva in sementes.values())
                              for g in range(ultima + 1)]
        with open(args.pasta / f"{instancia}.csv", "w", encoding="utf-8") as f:
            f.write("geracao,padrao,proposto\n")
            for g, (p, i) in enumerate(zip(medias["brkga_padrao"], medias["brkga_inteligente"])):
                f.write(f"{g},{p:.2f},{i:.2f}\n")
    print(f"{len(curvas)} curvas gravadas em {args.pasta}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--resultados", type=Path, default=RAIZ / "resultados",
                        help="pasta de execucoes.csv e historico.csv")
    comandos = parser.add_subparsers(dest="comando", required=True)

    for nome, funcao in (("rodar", rodar), ("conferir", conferir)):
        comando = comandos.add_parser(nome)
        comando.add_argument("--instancias", nargs="+", choices=INSTANCIAS, default=INSTANCIAS, metavar="INST")
        comando.add_argument("--sementes", nargs="+", type=int, default=SEMENTES, metavar="N")
        comando.add_argument("--jobs", type=int, default=4, help="execuções em paralelo (padrão 4)")
        comando.set_defaults(funcao=funcao)
    comandos.add_parser("tabelas").set_defaults(funcao=tabelas)
    comando = comandos.add_parser("convergencia")
    comando.add_argument("pasta", type=Path)
    comando.set_defaults(funcao=convergencia)

    args = parser.parse_args()
    args.funcao(args)


if __name__ == "__main__":
    main()
