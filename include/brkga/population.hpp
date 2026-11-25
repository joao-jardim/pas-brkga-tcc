#ifndef PAS_BRKGA_POPULATION_HPP
#define PAS_BRKGA_POPULATION_HPP

#include <vector>
#include <algorithm>

namespace pas {

using Chromosome = std::vector<double>;

// Um indivíduo no BRKGA contém seu cromossomo de chaves aleatórias e seu fitness
struct Individual {
    Chromosome chromosome;
    double fitness = 1e18;
    std::vector<float> gene_quality; // Qualidade de cada bloco/gene na solução decodificada

    // Para ordenação crescente por fitness (problema de minimização)
    bool operator<(const Individual& other) const {
        return fitness < other.fitness;
    }
};

// População contendo um conjunto de indivíduos
class Population {
public:
    Population() = default;
    explicit Population(int pop_size, int chromosome_size) {
        individuals_.resize(pop_size);
        for (auto& ind : individuals_) {
            ind.chromosome.resize(chromosome_size, 0.0);
            ind.fitness = 1e18;
        }
    }

    int size() const { return static_cast<int>(individuals_.size()); }
    int chromosome_size() const { 
        return individuals_.empty() ? 0 : static_cast<int>(individuals_[0].chromosome.size()); 
    }

    Individual& operator[](int index) { return individuals_[index]; }
    const Individual& operator[](int index) const { return individuals_[index]; }

    auto begin() { return individuals_.begin(); }
    auto end() { return individuals_.end(); }
    auto begin() const { return individuals_.begin(); }
    auto end() const { return individuals_.end(); }

    // Ordena os indivíduos do menor fitness (melhor) para o maior (pior)
    void sort_by_fitness() {
        std::sort(individuals_.begin(), individuals_.end());
    }

    // Retorna o melhor indivíduo da população (após ordenação)
    const Individual& get_best() const {
        return individuals_[0];
    }

    Individual& get_best() {
        return individuals_[0];
    }

    std::vector<Individual>& get_individuals() { return individuals_; }
    const std::vector<Individual>& get_individuals() const { return individuals_; }

private:
    std::vector<Individual> individuals_;
};

} // namespace pas

#endif // PAS_BRKGA_POPULATION_HPP
