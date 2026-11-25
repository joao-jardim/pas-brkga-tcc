# Análise do teste final (irace/test_results.csv)
# Uso: Rscript irace/analyze_test.R
args <- commandArgs(trailingOnly = FALSE)
script_dir <- dirname(normalizePath(sub("--file=", "", args[grep("--file=", args)])))
d <- read.csv(file.path(script_dir, "test_results.csv"))
d$inst <- sub("input-seed-(\\d+)-size-1000.json", "seed\\1", d$instance)

cat("\n=== Custo médio por instância (menor = melhor) ===\n")
m <- aggregate(cost ~ inst + config, d, mean)
w <- reshape(m, idvar = "inst", timevar = "config", direction = "wide")
names(w) <- sub("cost.", "", names(w))
w <- w[order(as.integer(sub("seed", "", w$inst))), ]
print(format(w, nsmall = 1), row.names = FALSE)

cat("\n=== Tempo médio por execução (s) ===\n")
print(aggregate(time_sec ~ config, d, mean))

# Desvio relativo ao melhor custo médio de cada instância (RPD %), para juntar escalas diferentes
best <- aggregate(cost ~ inst, m, min); names(best)[2] <- "best"
d <- merge(d, best, by = "inst")
d$rpd <- 100 * (d$cost - d$best) / d$best
cat("\n=== RPD médio (% acima do melhor custo médio da instância) ===\n")
print(aggregate(rpd ~ config, d, mean))

# Testes de Wilcoxon pareados por (instância, semente)
pair_test <- function(a, b) {
  x <- d[d$config == a, ]; y <- d[d$config == b, ]
  x <- x[order(x$inst, x$seed), ]; y <- y[order(y$inst, y$seed), ]
  t <- wilcox.test(x$cost, y$cost, paired = TRUE, exact = FALSE)
  cat(sprintf("%-14s vs %-14s | %s melhor em %2d/%d | p = %.4g\n",
              a, b, a, sum(x$cost < y$cost), nrow(x), t$p.value))
}
cat("\n=== Wilcoxon pareado (instância x semente) ===\n")
pair_test("smart_irace", "std_irace")
pair_test("smart_default", "std_default")
pair_test("std_irace", "std_default")
pair_test("smart_irace", "smart_default")
if ("smart_blocks_fixed" %in% d$config) {
  pair_test("smart_blocks_fixed", "std_irace")
  pair_test("smart_blocks_fixed", "smart_irace")
}
if ("smart_blocks_irace" %in% d$config) {
  pair_test("smart_blocks_irace", "std_irace")
  pair_test("smart_blocks_irace", "smart_irace")
  pair_test("smart_blocks_irace", "smart_blocks_fixed")
}
if ("smart_compare_irace" %in% d$config) {
  pair_test("smart_compare_irace", "std_irace")
  pair_test("smart_compare_irace", "smart_irace")
  pair_test("smart_compare_irace", "smart_blocks_irace")
}
