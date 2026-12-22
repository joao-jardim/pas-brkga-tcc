#include "brkga/blocks.hpp"

namespace pas {

std::vector<std::vector<int>> build_blocks(const std::vector<ConsecutivePair>& pairs, int num_meetings,
                                           int max_size) {
    std::vector<std::vector<int>> blocks;
    std::vector<int> block_of(num_meetings, -1);

    for (const auto& pair : pairs) {
        if (!pair.is_student) continue;
        const int block_a = block_of[pair.meeting_a];
        const int block_b = block_of[pair.meeting_b];
        if (block_a != -1 && block_b != -1) continue;

        if (block_a == -1 && block_b == -1) {
            block_of[pair.meeting_a] = block_of[pair.meeting_b] = static_cast<int>(blocks.size());
            blocks.push_back({pair.meeting_a, pair.meeting_b});
            continue;
        }
        const int block = block_a != -1 ? block_a : block_b;
        const int newcomer = block_a != -1 ? pair.meeting_b : pair.meeting_a;
        if (static_cast<int>(blocks[block].size()) < max_size) {
            blocks[block].push_back(newcomer);
            block_of[newcomer] = block;
        }
    }

    for (int m = 0; m < num_meetings; ++m) {
        if (block_of[m] == -1) blocks.push_back({m});
    }
    return blocks;
}

}  // namespace pas
