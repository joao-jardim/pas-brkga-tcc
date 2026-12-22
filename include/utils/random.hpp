#ifndef PAS_UTILS_RANDOM_HPP
#define PAS_UTILS_RANDOM_HPP

#include <random>

namespace pas {

class Random {
public:
    explicit Random(unsigned long long seed) : engine_(seed), uniform_(0.0, 1.0) {}

    // Número real uniforme em [0, 1).
    double next_double() { return uniform_(engine_); }

    // Inteiro uniforme em [0, size).
    int next_index(int size) { return static_cast<int>(next_double() * size); }

private:
    std::mt19937_64 engine_;
    std::uniform_real_distribution<double> uniform_;
};

}  // namespace pas

#endif  // PAS_UTILS_RANDOM_HPP
