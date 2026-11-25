# Gera as tabelas finais do TCC em Markdown a partir de irace/test_results.csv
# Uso (a partir da pasta codigo/):  Rscript irace/tabelas_finais.R
# Saída: resultados_finais.md (na pasta codigo/)

args <- commandArgs(trailingOnly = FALSE)
script_dir <- dirname(normalizePath(sub("--file=", "", args[grep("--file=", args)])))
root <- normalizePath(file.path(script_dir, ".."))
d <- read.csv(file.path(script_dir, "test_results.csv"))
d$inst <- as.integer(gsub("\\D", "", sub("-size.*", "", d$instance)))

# Ordem e nomes legíveis das configurações
nomes <- c(
  std_default         = "BRKGA padrão (original)",
  smart_default       = "BRKGA inteligente pela nota (original)",
  std_irace           = "BRKGA padrão (irace)",
  smart_irace         = "BRKGA inteligente pela nota (irace)",
  smart_blocks_fixed  = "Só blocos, chance fixa 67%",
  smart_blocks_irace  = "Só blocos, chance fixa (irace)",
  smart_compare_irace = "BRKGA inteligente por comparação de pais (irace)"
)
cfgs <- names(nomes)[names(nomes) %in% unique(d$config)]
ref <- "std_irace"
n_seeds <- length(unique(d$seed))

out <- character()
add <- function(...) out <<- c(out, paste0(...))
fmt <- function(x, dig = 1) formatC(x, format = "f", digits = dig, big.mark = ".", decimal.mark = ",")
pct <- function(x) paste0(ifelse(x >= 0, "+", ""), fmt(x, 2), "%")
pval <- function(p) if (p < 0.001) sub("e", " × 10^", formatC(p, format = "e", digits = 1, decimal.mark = ",")) else fmt(p, 3)
md_table <- function(header, rows) {
  add("| ", paste(header, collapse = " | "), " |")
  add("|", paste(rep("---", length(header)), collapse = "|"), "|")
  for (r in rows) add("| ", paste(r, collapse = " | "), " |")
  add("")
}

add("# Resultados finais: BRKGA para o Problema de Alocação de Salas (ICEB/UFOP)")
add("")
add("Gerado por `irace/tabelas_finais.R` a partir de `irace/test_results.csv`.")
add("")
add(sprintf("Instâncias de teste: seeds %s (as seeds 8, 9 e 10 foram usadas só na calibração). ",
            paste(sort(unique(d$inst)), collapse = ", ")),
    sprintf("%d sementes por (configuração, instância), limite de 100 gerações.", n_seeds))
add("")

# ---------------------------------------------------------------- Tabela 1
add("## Tabela 1: custo médio por instância (desvio padrão entre parênteses)")
add("")
add("Menor é melhor. Em negrito, o menor custo médio da instância.")
add("")
m <- aggregate(cost ~ inst + config, d, mean)
s <- aggregate(cost ~ inst + config, d, sd)
rows <- list()
for (i in sort(unique(d$inst))) {
  mi <- m[m$inst == i, ]
  best <- min(mi$cost[mi$config %in% cfgs])
  cel <- sapply(cfgs, function(c) {
    v <- mi$cost[mi$config == c]; sd_v <- s$cost[s$inst == i & s$config == c]
    txt <- sprintf("%s (%s)", fmt(v), fmt(sd_v))
    if (abs(v - best) < 1e-9) paste0("**", txt, "**") else txt
  })
  rows[[length(rows) + 1]] <- c(sprintf("seed %d", i), cel)
}
md_table(c("Instância", nomes[cfgs]), rows)

# ---------------------------------------------------------------- Tabela 2
add(sprintf("## Tabela 2: cada configuração contra o %s", nomes[ref]))
add("")
add("Diferença média relativa pareada por (instância, semente); teste de Wilcoxon pareado bilateral.")
add("")
ord <- function(x) x[order(x$inst, x$seed), ]
r <- ord(d[d$config == ref, ])
rows <- list()
for (c in setdiff(cfgs, ref)) {
  x <- ord(d[d$config == c, ])
  dif <- 100 * mean((x$cost - r$cost) / r$cost)
  p <- wilcox.test(x$cost, r$cost, paired = TRUE, exact = FALSE)$p.value
  concl <- if (p >= 0.05) "empate" else if (dif < 0) "melhor" else "pior"
  rows[[length(rows) + 1]] <- c(nomes[c], pct(dif),
                                sprintf("%d/%d", sum(x$cost < r$cost), nrow(x)),
                                pval(p), concl)
}
md_table(c("Configuração", "Diferença média", "Vitórias", "p", "Conclusão (5%)"), rows)

# ---------------------------------------------------------------- Tabela 3
add("## Tabela 3: diferença por instância do BRKGA por comparação de pais vs BRKGA padrão (irace)")
add("")
if ("smart_compare_irace" %in% cfgs) {
  rows <- list()
  for (i in sort(unique(d$inst))) {
    x <- ord(d[d$config == "smart_compare_irace" & d$inst == i, ])
    y <- ord(d[d$config == ref & d$inst == i, ])
    p <- wilcox.test(x$cost, y$cost, paired = TRUE, exact = FALSE)$p.value
    rows[[length(rows) + 1]] <- c(sprintf("seed %d", i), fmt(mean(y$cost)), fmt(mean(x$cost)),
                                  pct(100 * (mean(x$cost) - mean(y$cost)) / mean(y$cost)),
                                  sprintf("%d/%d", sum(x$cost < y$cost), nrow(x)), pval(p))
  }
  md_table(c("Instância", "Padrão (irace)", "Comparação de pais (irace)", "Diferença", "Vitórias", "p"), rows)
}

# ---------------------------------------------------------------- Tabela 4
add("## Tabela 4: parâmetros escolhidos pelo irace")
add("")
add("Treino nas seeds 8, 9 e 10; 1000 execuções por variante; teste de Friedman; limite de 100 gerações.")
add("")
md_table(c("Parâmetro", "Original", "Padrão (irace)", "Nota (irace)", "Só blocos (irace)", "Comparação (irace)"),
  list(
    c("População", "80", "194", "190", "183", "198"),
    c("Fração elite", "0,20", "0,1573", "0,2189", "0,1836", "0,2096"),
    c("Fração mutantes", "0,15", "0,0601", "0,0615", "0,0652", "0,0808"),
    c("Gerações sem melhora", "20", "36", "16", "40", "15"),
    c("rho_e (padrão) / chance fixa (só blocos) / empate (comparação)", "0,70", "0,6703", "—", "0,5815", "0,6028"),
    c("rho_min (nota 0 / elite pior)", "0,45", "—", "0,49", "—", "0,518"),
    c("rho_max (nota 1 / elite melhor)", "0,95", "—", "0,8369", "—", "0,7306"),
    c("Tamanho máximo do bloco", "3", "—", "4", "4", "4"),
    c("Mutação guiada", "não", "—", "não", "não", "—")
  ))
add("Faixas de busca do irace (comuns a todas): população 50 a 200, elite 0,10 a 0,30, mutantes 0,05 a 0,30, ",
    "gerações sem melhora 10 a 50.")
add("")
add("- Padrão: rho_e 0,55 a 0,85.")
add("- Nota: rho_min 0,30 a 0,60; rho_max 0,80 a 0,99; bloco 2 a 5; mutação guiada sim/não (taxa 0 a 0,15; limiar 0,10 a 0,50).")
add("- Só blocos: chance fixa 0,55 a 0,85; bloco 2 a 5.")
add("- Comparação: rho_min 0,10 a 0,60; empate 0,50 a 0,90; rho_max 0,70 a 0,99; bloco 1 a 5.")
add("")

# ---------------------------------------------------------------- Tempo
add("## Tempo médio por execução (s)")
add("")
add("Atenção: medido com 6 execuções em paralelo, então os valores absolutos estão inflados. ",
    "Rodando uma por vez, as versões calibradas levam cerca de 16 a 21 s por execução.")
add("")
t <- aggregate(time_sec ~ config, d, mean)
md_table(c("Configuração", "Tempo médio (s)"),
         lapply(cfgs, function(c) c(nomes[c], fmt(t$time_sec[t$config == c]))))

writeLines(out, file.path(root, "resultados_finais.md"))
cat("Tabelas salvas em", file.path(root, "resultados_finais.md"), "\n")
