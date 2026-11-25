#!/bin/bash
# Calibra o BRKGA padrão e o BRKGA inteligente com o irace, um após o outro.
# Uso (a partir de qualquer pasta):  bash irace/run_irace.sh [std|smart|blocks|compare|both]
set -e
cd "$(dirname "${BASH_SOURCE[0]}")"

IRACE="$(Rscript -e 'cat(system.file("bin/irace", package="irace"))')"
WHICH="${1:-both}"

make -C .. > /dev/null

for algo in std smart blocks compare; do
  if { [ "$WHICH" = "both" ] && [ "$algo" = "std" -o "$algo" = "smart" ]; } || [ "$WHICH" = "$algo" ]; then
    mkdir -p "exec-$algo"
    echo "=== irace: BRKGA $algo (log em exec-$algo/irace.log) ==="
    "$IRACE" --scenario "scenario-$algo.txt" 2>&1 | tee "exec-$algo/irace.log"
  fi
done
