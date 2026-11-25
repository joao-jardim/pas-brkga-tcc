#ifndef PAS_UTILS_RANDOM_HPP
#define PAS_UTILS_RANDOM_HPP

#include <random>
#include <vector>

namespace pas {

class Random {
public:
    explicit Random(unsigned long long seed = 42) : rng_(seed), dist_(0.0, 1.0) {}

    void set_seed(unsigned long long seed) {
        rng_.seed(seed);
    }

    // Gera um número real uniforme no intervalo [0.0, 1.0)
    double next_double() {
        return dist_(rng_);
    }

    // Gera um cromossomo com n chaves aleatórias em [0.0, 1.0)
    std::vector<double> generate_chromosome(int size) {
        std::vector<double> chrom(size);
        for (int i = 0; i < size; ++i) {
            chrom[i] = dist_(rng_);
        }
        return chrom;
    }

private:
    std::mt19937_64 rng_;
    std::uniform_real_distribution<double> dist_;
};

} // namespace pas

#endif // PAS_UTILS_RANDOM_HPP
