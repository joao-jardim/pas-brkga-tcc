#ifndef PAS_BRKGA_POPULATION_HPP
#define PAS_BRKGA_POPULATION_HPP

#include <algorithm>
#include <limits>
#include <vector>

namespace pas {

// Vetor de chaves aleatórias em [0, 1), uma por aula.
using Chromosome = std::vector<double>;

struct Individual {
    Chromosome chromosome;
    double fitness = std::numeric_limits<double>::infinity();
    std::vector<float> gene_values;  // custo ou nota de cada gene, conforme o cruzamento

    bool operator<(const Individual& other) const { return fitness < other.fitness; }
};

// Depois de sort_by_fitness, o indivíduo 0 é o melhor (menor custo).
class Population {
public:
    Population(int size, int chromosome_size) : individuals_(size) {
        for (auto& individual : individuals_) individual.chromosome.resize(chromosome_size);
    }

    int size() const { return static_cast<int>(individuals_.size()); }
    Individual& operator[](int index) { return individuals_[index]; }
    const Individual& operator[](int index) const { return individuals_[index]; }

    void sort_by_fitness() { std::sort(individuals_.begin(), individuals_.end()); }

    double mean_fitness() const {
        double sum = 0.0;
        for (const auto& individual : individuals_) sum += individual.fitness;
        return sum / size();
    }

private:
    std::vector<Individual> individuals_;
};

}  // namespace pas

#endif  // PAS_BRKGA_POPULATION_HPP
