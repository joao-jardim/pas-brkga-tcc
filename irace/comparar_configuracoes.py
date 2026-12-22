#!/usr/bin/env python3
"""Compara as configurações calibradas pelo irace e as originais nas instâncias de teste.

As instâncias sintéticas 1 a 7 não foram usadas na calibração. Cada configuração roda com várias
sementes em cada instância, e os custos ficam em test_results.csv.

    comparar_configuracoes.py rodar [--configs C ...]      executa e atualiza test_results.csv
    comparar_configuracoes.py conferir [--configs C ...]   repete as execuções e compara com os custos salvos
    comparar_configuracoes.py tabelas                      gera resultados/calibracao.md
"""
import argparse
import csv
import statistics
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

RAIZ = Path(__file__).resolve().parent.parent
SOLVER = RAIZ / "bin" / "pas_solver"
ARQUIVO = Path(__file__).with_name("test_results.csv")
TABELAS = RAIZ / "resultados" / "calibracao.md"
INSTANCIAS = [f"input-seed-{i}-size-1000.json" for i in range(1, 8)]
SEMENTES = list(range(1001, 1011))
REFERENCIA = "std_irace"

# Nome nas tabelas e parâmetros. As configurações "original" são as anteriores à calibração.
CONFIGS = {
    "std_default": (
        "BRKGA padrão (original)",
        "--algo std --pop 80 --elite 0.20 --mutant 0.15 --stagnation 20 --rho-e 0.70"),
    "smart_default": (
        "BRKGA inteligente pela nota (original)",
        "--algo smart --no-compare-parents --pop 80 --elite 0.20 --mutant 0.15 --stagnation 20 "
        "--rho-min 0.45 --rho-max 0.95 --max-block 3"),
    "std_irace": (
        "BRKGA padrão (irace)",
        "--algo std --pop 194 --elite 0.1573 --mutant 0.0601 --stagnation 36 --rho-e 0.6703"),
    "smart_irace": (
        "BRKGA inteligente pela nota (irace)",
        "--algo smart --no-compare-parents --pop 190 --elite 0.2189 --mutant 0.0615 --stagnation 16 "
        "--rho-min 0.49 --rho-max 0.8369 --max-block 4"),
    # Os parâmetros de smart_irace, mas com a chance fixa de herdar do elite do BRKGA padrão.
    "smart_blocks_fixed": (
        "Só blocos, chance fixa 67%",
        "--algo smart --no-compare-parents --pop 190 --elite 0.2189 --mutant 0.0615 --stagnation 16 "
        "--rho-min 0.6703 --rho-max 0.6703 --max-block 4"),
    "smart_blocks_irace": (
        "Só blocos, chance fixa (irace)",
        "--algo smart --no-compare-parents --pop 183 --elite 0.1836 --mutant 0.0652 --stagnation 40 "
        "--rho-min 0.5815 --rho-max 0.5815 --max-block 4"),
    "smart_compare_irace": (
        "BRKGA inteligente por comparação de pais (irace)",
        "--algo smart --compare-parents --pop 198 --elite 0.2096 --mutant 0.0808 --stagnation 15 "
        "--rho-min 0.518 --rho-e 0.6028 --rho-max 0.7306 --max-block 4"),
}


def ler_resultados():
    """{(configuração, instância, semente): (custo, tempo)}"""
    with open(ARQUIVO, newline="", encoding="utf-8") as f:
        return {(l["config"], l["instance"], int(l["seed"])): (float(l["cost"]), float(l["time_sec"]))
                for l in csv.DictReader(f)}


def executar(config, instancia, semente):
    comando = [SOLVER, RAIZ / "Instancias" / instancia, "--irace", "--gen", "100", "--seed", str(semente)]
    inicio = time.perf_counter()
    saida = subprocess.run(comando + CONFIGS[config][1].split(), capture_output=True, text=True, check=True)
    return float(saida.stdout), round(time.perf_counter() - inicio, 3)


def executar_todas(args):
    tarefas = [(c, i, s) for c in args.configs for i in INSTANCIAS for s in args.sementes]
    resultados = {}
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        futuros = {pool.submit(executar, *t): t for t in tarefas}
        for n, futuro in enumerate(as_completed(futuros), 1):
            resultados[futuros[futuro]] = futuro.result()
            if n % 20 == 0 or n == len(tarefas):
                print(f"{n}/{len(tarefas)}", flush=True)
    return resultados


def rodar(args):
    resultados = ler_resultados() if ARQUIVO.exists() else {}
    resultados.update(executar_todas(args))
    with open(ARQUIVO, "w", newline="", encoding="utf-8") as f:
        escritor = csv.writer(f)
        escritor.writerow(["config", "instance", "seed", "cost", "time_sec"])
        escritor.writerows((*chave, *valores) for chave, valores in sorted(resultados.items()))


def conferir(args):
    salvos = ler_resultados()
    novos = executar_todas(args)
    diferentes = [chave for chave, (custo, _) in novos.items() if abs(custo - salvos[chave][0]) > 1e-6]
    for chave in diferentes:
        print("DIFERENTE:", *chave, novos[chave][0], "salvo:", salvos[chave][0])
    if diferentes:
        sys.exit(f"{len(diferentes)} custos diferentes dos salvos")
    print(f"Custos conferidos: {len(novos)}, todos iguais aos salvos")


def formatar(valor, casas=1):
    return f"{valor:,.{casas}f}".translate(str.maketrans(",.", ".,"))


def formatar_p(p):
    return formatar(p, 3) if p >= 0.001 else f"{p:.1e}".replace(".", ",").replace("e", " × 10^")


def tabela(cabecalho, linhas):
    return "\n".join("| " + " | ".join(l) + " |" for l in [cabecalho, ["---"] * len(cabecalho)] + linhas)


def comparar(custos, referencia):
    """Diferença média relativa (%), vitórias sobre a referência e p do teste de Wilcoxon pareado."""
    from scipy.stats import wilcoxon

    diferenca = 100 * statistics.mean((c - r) / r for c, r in zip(custos, referencia))
    vitorias = sum(c < r for c, r in zip(custos, referencia))
    p = wilcoxon(custos, referencia, method="approx", correction=True).pvalue
    texto = f"{'+' if diferenca >= 0 else ''}{formatar(diferenca, 2)}%"
    return diferenca, texto, f"{vitorias}/{len(custos)}", p


def tabelas(_args):
    resultados = ler_resultados()
    custos = {(c, i): [resultados[c, i, s][0] for s in SEMENTES] for c in CONFIGS for i in INSTANCIAS}
    todos = {c: [x for i in INSTANCIAS for x in custos[c, i]] for c in CONFIGS}
    nomes = {c: nome for c, (nome, _) in CONFIGS.items()}

    por_instancia = []
    for n, i in enumerate(INSTANCIAS, 1):
        medias = {c: statistics.mean(custos[c, i]) for c in CONFIGS}
        celulas = []
        for c, media in medias.items():
            celula = f"{formatar(media)} ({formatar(statistics.stdev(custos[c, i]))})"
            celulas.append(f"**{celula}**" if media == min(medias.values()) else celula)
        por_instancia.append([str(n)] + celulas)

    contra_padrao = []
    for c in CONFIGS:
        if c != REFERENCIA:
            diferenca, texto, vitorias, p = comparar(todos[c], todos[REFERENCIA])
            conclusao = "empate" if p >= 0.05 else "melhor" if diferenca < 0 else "pior"
            contra_padrao.append([nomes[c], texto, vitorias, formatar_p(p), conclusao])

    tempos = [[nomes[c], formatar(statistics.mean(t for (config, *_), (_, t) in resultados.items() if config == c))]
              for c in CONFIGS]

    TABELAS.parent.mkdir(exist_ok=True)
    TABELAS.write_text(f"""# Comparação das configurações calibradas

Gerado por `irace/comparar_configuracoes.py tabelas`. Instâncias sintéticas 1 a 7, com
{len(SEMENTES)} sementes por instância e limite de 100 gerações. Menor custo é melhor.

## Custo médio por instância (desvio padrão entre parênteses)

{tabela(["Instância"] + list(nomes.values()), por_instancia)}

## Cada configuração contra o {nomes[REFERENCIA]}

Diferença média relativa pareada por instância e semente e teste de Wilcoxon pareado bilateral.

{tabela(["Configuração", "Diferença média", "Vitórias", "p", "Conclusão (5%)"], contra_padrao)}

## Tempo médio por execução, com 6 execuções em paralelo (s)

{tabela(["Configuração", "Tempo médio"], tempos)}
""", encoding="utf-8")
    print(f"Tabelas gravadas em {TABELAS}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    comandos = parser.add_subparsers(required=True)
    for nome, funcao in (("rodar", rodar), ("conferir", conferir)):
        comando = comandos.add_parser(nome)
        comando.add_argument("--configs", nargs="+", choices=list(CONFIGS), default=list(CONFIGS), metavar="C")
        comando.add_argument("--sementes", nargs="+", type=int, default=SEMENTES, metavar="N")
        comando.add_argument("--jobs", type=int, default=6, help="execuções em paralelo (padrão 6)")
        comando.set_defaults(funcao=funcao)
    comandos.add_parser("tabelas").set_defaults(funcao=tabelas)
    args = parser.parse_args()
    args.funcao(args)


if __name__ == "__main__":
    main()
