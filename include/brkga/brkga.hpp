#ifndef PAS_BRKGA_BRKGA_HPP
#define PAS_BRKGA_BRKGA_HPP

#include "brkga/blocks.hpp"
#include "brkga/population.hpp"
#include "utils/random.hpp"
#include "utils/timer.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>
#include <vector>

namespace pas {

enum class Crossover {
    Uniform,           // BRKGA padrão: cada gene vem do pai elite com chance rho_e
    ParentComparison,  // BRKGA inteligente: compara o custo de cada bloco nos dois pais
    HeuristicScore     // primeira versão do inteligente: usa a nota do bloco no pai elite
};

struct BRKGAParams {
    Crossover crossover = Crossover::Uniform;
    int population_size = 0;
    double elite_fraction = 0.0;
    double mutant_fraction = 0.0;
    int max_generations = 100;
    int max_stagnation = 0;  // gerações seguidas sem melhora até parar
    unsigned long long seed = 42;

    // Chance de herdar do pai elite. No cruzamento uniforme só rho_e é usado. Na comparação de
    // pais, rho_max, rho_e e rho_min valem para o bloco melhor, igual ou pior no pai elite. Na
    // nota heurística, a chance varia linearmente de rho_min (nota 0) a rho_max (nota 1).
    double rho_e = 0.0;
    double rho_min = 0.0;
    double rho_max = 0.0;
    int max_block_size = 1;

    // Mutação guiada, só com a nota heurística: sorteia uma nova chave, com a chance indicada,
    // para os genes herdados com nota abaixo do limiar.
    bool guided_mutation = false;
    double guided_mutation_rate = 0.10;
    double guided_mutation_threshold = 0.30;
};

struct GenerationStats {
    int generation = 0;
    double best = 0.0;         // melhor custo encontrado até a geração
    double worst_elite = 0.0;
    double mean = 0.0;         // custo médio da população
    double elapsed = 0.0;      // segundos desde o início da execução
};

// BRKGA com cromossomos de chaves aleatórias. O problema é acessado apenas pelo Decoder, que deve
// oferecer chromosome_size, get_consecutive_pairs, decode, decode_with_gene_cost e
// decode_with_gene_score.
template <typename Decoder>
class BRKGA {
public:
    using Observer = std::function<void(const GenerationStats&)>;

    BRKGA(const Decoder& decoder, const BRKGAParams& params)
        : decoder_(&decoder),
          params_(params),
          random_(params.seed),
          num_elite_(partition_size(params.elite_fraction)),
          num_mutants_(partition_size(params.mutant_fraction)),
          current_(params.population_size, decoder.chromosome_size()),
          next_(params.population_size, decoder.chromosome_size()) {
        if (params_.crossover != Crossover::Uniform) {
            blocks_ = build_blocks(decoder.get_consecutive_pairs(), decoder.chromosome_size(),
                                   params_.max_block_size);
        }
    }

    // Evolui a população até um dos critérios de parada e devolve o melhor indivíduo. O observer,
    // se houver, é chamado após a população inicial e após cada geração.
    Individual run(const Observer& observer = {}) {
        const Timer timer;
        for (int i = 0; i < current_.size(); ++i) randomize(current_[i]);
        current_.sort_by_fitness();
        Individual best = current_[0];

        int stagnation = 0;
        for (int generation = 0;; ++generation) {
            if (observer) {
                observer({generation, best.fitness, current_[num_elite_ - 1].fitness,
                          current_.mean_fitness(), timer.seconds()});
            }
            if (generation >= params_.max_generations || stagnation >= params_.max_stagnation) break;

            evolve();
            if (current_[0].fitness < best.fitness) {
                best = current_[0];
                stagnation = 0;
            } else {
                ++stagnation;
            }
        }
        return best;
    }

private:
    const Decoder* decoder_;
    BRKGAParams params_;
    Random random_;
    int num_elite_;
    int num_mutants_;
    Population current_;
    Population next_;
    std::vector<std::vector<int>> blocks_;  // aulas herdadas juntas no cruzamento por blocos

    int partition_size(double fraction) const {
        return std::max(1, static_cast<int>(std::round(params_.population_size * fraction)));
    }

    void randomize(Individual& individual) {
        for (double& key : individual.chromosome) key = random_.next_double();
        evaluate(individual);
    }

    void evaluate(Individual& individual) {
        switch (params_.crossover) {
            case Crossover::Uniform:
                individual.fitness = decoder_->decode(individual.chromosome);
                break;
            case Crossover::ParentComparison:
                individual.fitness =
                    decoder_->decode_with_gene_cost(individual.chromosome, individual.gene_values);
                break;
            case Crossover::HeuristicScore:
                individual.fitness =
                    decoder_->decode_with_gene_score(individual.chromosome, individual.gene_values);
                break;
        }
    }

    // Forma a próxima geração com a elite, os mutantes e os filhos do cruzamento, nessa ordem.
    void evolve() {
        const int size = params_.population_size;
        const int first_child = num_elite_ + num_mutants_;

        for (int i = 0; i < num_elite_; ++i) next_[i] = current_[i];
        for (int i = num_elite_; i < first_child; ++i) randomize(next_[i]);
        for (int i = first_child; i < size; ++i) {
            const Individual& elite = current_[random_.next_index(num_elite_)];
            const Individual& other = current_[num_elite_ + random_.next_index(size - num_elite_)];
            if (params_.crossover == Crossover::Uniform) {
                uniform_crossover(elite, other, next_[i].chromosome);
            } else {
                block_crossover(elite, other, next_[i].chromosome);
            }
            evaluate(next_[i]);
        }

        std::swap(current_, next_);
        current_.sort_by_fitness();
    }

    void uniform_crossover(const Individual& elite, const Individual& other, Chromosome& child) {
        for (size_t j = 0; j < child.size(); ++j) {
            const bool from_elite = random_.next_double() < params_.rho_e;
            child[j] = (from_elite ? elite : other).chromosome[j];
        }
    }

    // Cada bloco é herdado inteiro de um dos pais.
    void block_crossover(const Individual& elite, const Individual& other, Chromosome& child) {
        for (const auto& block : blocks_) {
            const double elite_value = sum_block(elite, block);
            const double probability =
                params_.crossover == Crossover::ParentComparison
                    ? comparison_probability(elite_value, sum_block(other, block))
                    : params_.rho_min + (params_.rho_max - params_.rho_min) * (elite_value / block.size());

            const Individual& source = random_.next_double() < probability ? elite : other;
            for (int gene : block) {
                child[gene] = source.chromosome[gene];
                if (should_mutate(source.gene_values[gene])) child[gene] = random_.next_double();
            }
        }
    }

    double comparison_probability(double elite_cost, double other_cost) const {
        constexpr double tolerance = 1e-6;
        if (elite_cost < other_cost - tolerance) return params_.rho_max;
        if (elite_cost > other_cost + tolerance) return params_.rho_min;
        return params_.rho_e;
    }

    static double sum_block(const Individual& individual, const std::vector<int>& block) {
        double sum = 0.0;
        for (int gene : block) sum += individual.gene_values[gene];
        return sum;
    }

    bool should_mutate(float score) {
        return params_.crossover == Crossover::HeuristicScore && params_.guided_mutation &&
               params_.guided_mutation_rate > 0.0 && score < params_.guided_mutation_threshold &&
               random_.next_double() < params_.guided_mutation_rate;
    }
};

}  // namespace pas

#endif  // PAS_BRKGA_BRKGA_HPP
