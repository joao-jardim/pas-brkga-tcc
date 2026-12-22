#ifndef PAS_BRKGA_BLOCKS_HPP
#define PAS_BRKGA_BLOCKS_HPP

#include "problem/instance.hpp"

#include <vector>

namespace pas {

// Agrupa as aulas ligadas por pares consecutivos com alunos em comum, para que sejam herdadas
// juntas no cruzamento. Os pares são percorridos na ordem dada: um par de aulas sem bloco cria um
// bloco; se só uma das aulas tem bloco, a outra entra nele enquanto houver espaço. As aulas
// restantes formam blocos unitários, no final.
std::vector<std::vector<int>> build_blocks(const std::vector<ConsecutivePair>& pairs, int num_meetings,
                                           int max_size);

}  // namespace pas

#endif  // PAS_BRKGA_BLOCKS_HPP
