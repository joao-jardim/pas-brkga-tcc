#!/bin/bash
# Calibra uma ou mais variantes do BRKGA, uma após a outra. Com --check, só testa a configuração.
# Uso: irace/run_irace.sh [--check] std|smart|blocks|compare [...]
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"

CHECK=false
if [ "${1:-}" = "--check" ]; then
  CHECK=true
  shift
fi
if [ $# -eq 0 ]; then
  echo "Uso: $0 [--check] std|smart|blocks|compare [...]" >&2
  exit 1
fi
for variant in "$@"; do
  if [ ! -f "parameters-$variant.txt" ]; then
    echo "Variante desconhecida: $variant" >&2
    exit 1
  fi
  if ! $CHECK && [ -e "exec-$variant/irace.Rdata" ]; then
    echo "irace/exec-$variant já tem uma calibração. Mova ou apague a pasta para calibrar de novo." >&2
    exit 1
  fi
done

make -C .. > /dev/null
IRACE="$(Rscript -e 'cat(system.file("bin/irace", package="irace"))')"

for variant in "$@"; do
  export PAS_VARIANTE="$variant"
  OPTIONS=(--scenario scenario.txt --parameter-file "parameters-$variant.txt" --exec-dir "exec-$variant")
  mkdir -p "exec-$variant"
  if $CHECK; then
    "$IRACE" "${OPTIONS[@]}" --check
  else
    "$IRACE" "${OPTIONS[@]}" 2>&1 | tee "exec-$variant/irace.log"
  fi
done
