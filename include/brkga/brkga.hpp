#ifndef PAS_BRKGA_BRKGA_HPP
#define PAS_BRKGA_BRKGA_HPP

#include "brkga/population.hpp"
#include "utils/random.hpp"
#include <iostream>
#include <iomanip>
#include <chrono>
#include <functional>
#include <cmath>

namespace pas {

// Parâmetros canônicos de configuração do algoritmo BRKGA (Resende et al.)
struct BRKGAParams {
    int population_size = 100;           // Tamanho total da população (p)
    double elite_percentage = 0.20;      // Fração da elite (pe): 20% melhores indivíduos
    double mutant_percentage = 0.15;     // Fração de mutantes (pm): 15% novos aleatórios
    double elite_crossover_prob = 0.70;  // Probabilidade de herdar o alelo da elite (rho_e): 70%
    int num_generations = 100;           // Critério de parada: número máximo de gerações
    int max_generations_without_improvement = 25; // Critério de parada: estagnação de melhora
    unsigned long long seed = 42;        // Semente do gerador aleatório para reprodutibilidade
    bool adaptive_crossover = true;      // Se verdadeiro, usa crossover adaptativo inteligente

    // Mutação guiada pela qualidade dos genes (só funciona com adaptive_crossover = true):
    // após o crossover, cada gene do filho cuja nota no pai de origem seja menor que
    // 'guided_mutation_threshold' tem chance 'guided_mutation_rate' de receber uma nova
    // prioridade (chave) aleatória. Os mutantes clássicos do BRKGA continuam existindo.
    bool guided_mutation = false;
    double guided_mutation_rate = 0.10;       // Chance de resortear a chave de um gene ruim
    double guided_mutation_threshold = 0.30;  // Nota abaixo da qual o gene é considerado ruim

    // Faixa do crossover adaptativo: prob = rho_min + (rho_max - rho_min) * nota_do_bloco
    double rho_min = 0.45;               // Chance de herdar do elite um bloco com nota 0
    double rho_max = 0.95;               // Chance de herdar do elite um bloco com nota 1
    int max_block_size = 3;              // Tamanho máximo de um bloco indivisível de aulas consecutivas

    // Crossover por comparação de pais (só com adaptive_crossover = true): em vez da nota
    // heurística, compara o CUSTO REAL do bloco (fatia do fitness) nos dois pais:
    //   bloco melhor no elite -> herda do elite com chance rho_max
    //   empate               -> herda do elite com chance elite_crossover_prob (rho_e)
    //   bloco pior no elite  -> herda do elite com chance rho_min
    bool compare_parents = false;
};

// Motor Genérico do BRKGA desacoplado do problema
// Opera exclusivamente sobre vetores de chaves aleatórias [0, 1)^N
template <typename Decoder>
class BRKGA {
public:
    BRKGA(const Decoder& decoder, const BRKGAParams& params = BRKGAParams{})
        : decoder_(&decoder), params_(params), rng_(params.seed) {
        
        // Define o tamanho do cromossomo com base no decodificador do problema
        chromosome_size_ = decoder_->chromosome_size();

        // Calcula a quantidade exata de indivíduos em cada partição da população
        num_elite_ = std::max(1, static_cast<int>(std::round(params_.population_size * params_.elite_percentage)));
        num_mutants_ = std::max(1, static_cast<int>(std::round(params_.population_size * params_.mutant_percentage)));
        num_crossovers_ = params_.population_size - num_elite_ - num_mutants_;

        // Aloca espaço para a população atual e para a próxima geração
        current_population_ = Population(params_.population_size, chromosome_size_);
        next_population_ = Population(params_.population_size, chromosome_size_);
    }

    // Avalia um indivíduo preenchendo o vetor por gene adequado ao modo do crossover
    double evaluate_individual(Individual& ind) {
        if (!params_.adaptive_crossover) return decoder_->decode(ind.chromosome);
        if (params_.compare_parents) return decoder_->decode_gene_cost(ind.chromosome, ind.gene_quality);
        return decoder_->decode(ind.chromosome, ind.gene_quality);
    }

    // Inicializa a população inicial:
    // Gera 'p' cromossomos uniformes no intervalo [0, 1) e avalia cada um através do Decoder
    void initialize() {
        generation_ = 0;
        generations_without_improvement_ = 0;

        if (params_.adaptive_crossover) {
            precompute_building_blocks();
        }

        for (int i = 0; i < params_.population_size; ++i) {
            // Sorteia chaves aleatórias para o indivíduo
            current_population_[i].chromosome = rng_.generate_chromosome(chromosome_size_);
            // Avalia o indivíduo chamando o decodificador do problema
            current_population_[i].fitness = evaluate_individual(current_population_[i]);
        }

        // Ordena a população inicial pelo fitness (menor custo = melhor)
        current_population_.sort_by_fitness();
        best_individual_ = current_population_.get_best();
    }

    // Executa a transição de uma geração para a seguinte segundo os 3 pilares do BRKGA:
    void evolve_generation() {
        generation_++;

        // -------------------------------------------------------------
        // PILAR 1: ELITISMO ESTRITO
        // Copia os 'pe' melhores indivíduos intactos para a próxima geração.
        // Isso garante que a melhor solução encontrada nunca seja perdida.
        // -------------------------------------------------------------
        for (int i = 0; i < num_elite_; ++i) {
            next_population_[i] = current_population_[i];
        }

        // -------------------------------------------------------------
        // PILAR 2: INJEÇÃO DE MUTANTES
        // Insere 'pm' indivíduos totalmente novos com chaves aleatórias uniformes.
        // Substitui a mutação pontual clássica e garante diversidade contínua,
        // evitando que a população convirja prematuramente para ótimos locais.
        // -------------------------------------------------------------
        int mutant_start = num_elite_;
        int mutant_end = num_elite_ + num_mutants_;
        for (int i = mutant_start; i < mutant_end; ++i) {
            next_population_[i].chromosome = rng_.generate_chromosome(chromosome_size_);
            next_population_[i].fitness = evaluate_individual(next_population_[i]);
        }

        // -------------------------------------------------------------
        // PILAR 3: CRUZAMENTO ENVIESADO (Biased Crossover)
        // Para cada filho restante:
        // - Seleciona aleatoriamente um pai da partição Elite [0, num_elite_ - 1]
        // - Seleciona aleatoriamente um pai da partição Não-Elite [num_elite_, pop_size - 1]
        // - Cada gene do filho tem probabilidade rho_e (ex: 70%) de vir do pai elite.
        // -------------------------------------------------------------
        int crossover_start = mutant_end;
        int crossover_end = params_.population_size;

        for (int i = crossover_start; i < crossover_end; ++i) {
            int elite_parent_idx = static_cast<int>(rng_.next_double() * num_elite_);
            int non_elite_range = params_.population_size - num_elite_;
            int non_elite_parent_idx = num_elite_ + static_cast<int>(rng_.next_double() * non_elite_range);

            const auto& p_elite = current_population_[elite_parent_idx].chromosome;
            const auto& q_elite = current_population_[elite_parent_idx].gene_quality;
            const auto& p_non_elite = current_population_[non_elite_parent_idx].chromosome;
            const auto& q_non_elite = current_population_[non_elite_parent_idx].gene_quality;
            auto& child = next_population_[i].chromosome;

            const bool apply_guided_mutation = !params_.compare_parents &&
                                               params_.guided_mutation &&
                                               params_.guided_mutation_rate > 0.0 &&
                                               !q_non_elite.empty();

            if (params_.adaptive_crossover && !q_elite.empty()) {
                // BRKGA INTELIGENTE:
                // Crossover por Blocos Indivisíveis (Linkage Preservation):
                // Se A e B são consecutivos, pertencem ao mesmo bloco e são herdados juntos do mesmo pai.
                for (const auto& block : building_blocks_) {
                    double prob;
                    if (params_.compare_parents) {
                        // Comparação direta: custo real do bloco no elite vs no não-elite
                        double cost_elite = 0.0, cost_non_elite = 0.0;
                        for (int m : block) {
                            cost_elite += q_elite[m];
                            cost_non_elite += q_non_elite[m];
                        }
                        if (cost_elite < cost_non_elite - 1e-6) prob = params_.rho_max;
                        else if (cost_elite > cost_non_elite + 1e-6) prob = params_.rho_min;
                        else prob = params_.elite_crossover_prob;
                    } else {
                        // Calcula a nota de qualidade média do bloco indivisível no pai elite
                        double block_quality = 0.0;
                        for (int m : block) {
                            block_quality += q_elite[m];
                        }
                        block_quality /= block.size();

                        // Faixa adaptativa [rho_min a rho_max] (padrão 0.45 a 0.95):
                        // Bloco falho (q=0): 45% de herdar da elite (55% recombinação e reparo)
                        // Bloco ótimo (q=1): 95% de herdar da elite intacto
                        prob = params_.rho_min + (params_.rho_max - params_.rho_min) * block_quality;
                    }

                    bool inherit_from_elite = (rng_.next_double() < prob);
                    const auto& q_source = inherit_from_elite ? q_elite : q_non_elite;
                    for (int m : block) {
                        if (inherit_from_elite) {
                            child[m] = p_elite[m];
                        } else {
                            child[m] = p_non_elite[m];
                        }

                        // MUTAÇÃO GUIADA: gene que estava ruim no pai de origem
                        // ganha uma nova prioridade aleatória com chance 'guided_mutation_rate'
                        if (apply_guided_mutation &&
                            q_source[m] < params_.guided_mutation_threshold &&
                            rng_.next_double() < params_.guided_mutation_rate) {
                            child[m] = rng_.next_double();
                        }
                    }
                }
            } else {
                // BRKGA PADRÃO: Cruzamento uniforme clássico gene a gene com probabilidade fixa (ex: 70%)
                for (int j = 0; j < chromosome_size_; ++j) {
                    if (rng_.next_double() < params_.elite_crossover_prob) {
                        child[j] = p_elite[j];
                    } else {
                        child[j] = p_non_elite[j];
                    }
                }
            }

            // Avalia o filho gerado pelo crossover
            next_population_[i].fitness = evaluate_individual(next_population_[i]);
        }

        // Troca os ponteiros de população para evitar realocações de memória em cada geração
        std::swap(current_population_, next_population_);
        // Ordena a nova população por fitness
        current_population_.sort_by_fitness();

        // Atualiza a melhor solução global encontrada até o momento
        double current_best_fitness = current_population_.get_best().fitness;
        if (current_best_fitness < best_individual_.fitness) {
            best_individual_ = current_population_.get_best();
            generations_without_improvement_ = 0; // Reinicia contador de estagnação
        } else {
            generations_without_improvement_++;
        }
    }

    // Executa o laço geracional completo até atingir um critério de parada
    Individual run(bool verbose = true) {
        auto start_time = std::chrono::high_resolution_clock::now();

        if (verbose) {
            std::cout << "\n========================================================================\n";
            if (params_.adaptive_crossover) {
                std::cout << "        INICIANDO BRKGA INTELIGENTE (CROSSOVER ADAPTATIVO POR BLOCOS)   \n";
            } else {
                std::cout << "        INICIANDO BRKGA PADRÃO (CROSSOVER CLÁSSICO UNIFORME 70%)        \n";
            }
            std::cout << "========================================================================\n";
            std::cout << "População (p):     " << params_.population_size << "\n";
            std::cout << "Elite (pe):        " << num_elite_ << " (" << (params_.elite_percentage * 100) << "%)\n";
            std::cout << "Mutantes (pm):     " << num_mutants_ << " (" << (params_.mutant_percentage * 100) << "%)\n";
            if (params_.adaptive_crossover) {
                if (params_.compare_parents) {
                    std::cout << "Crossover:         Comparação de pais por bloco (elite melhor "
                              << (params_.rho_max * 100) << "%, empate " << (params_.elite_crossover_prob * 100)
                              << "%, elite pior " << (params_.rho_min * 100) << "%, blocos de até "
                              << params_.max_block_size << " aulas)\n";
                } else {
                    std::cout << "Crossover:         Adaptativo por Blocos Indivisíveis ("
                              << (params_.rho_min * 100) << "% a " << (params_.rho_max * 100)
                              << "%, blocos de até " << params_.max_block_size << " aulas)\n";
                }
                if (params_.guided_mutation && !params_.compare_parents) {
                    std::cout << "Mutação guiada:    taxa " << (params_.guided_mutation_rate * 100)
                              << "% em genes com nota < " << params_.guided_mutation_threshold << "\n";
                }
            } else {
                std::cout << "Crossover (rho_e): " << (params_.elite_crossover_prob * 100) << "% (Fixo / Uniforme)\n";
            }
            std::cout << "Gerações Máx:      " << params_.num_generations << "\n";
            std::cout << "Parada s/ melhora: " << params_.max_generations_without_improvement << " gerações\n";
            std::cout << "------------------------------------------------------------------------\n";
            std::cout << std::left << std::setw(10) << "Geração" 
                      << " | " << std::setw(15) << "Melhor Fitness" 
                      << " | " << std::setw(15) << "Pior da Elite" 
                      << " | " << std::setw(15) << "Média Pop." 
                      << " | " << std::setw(10) << "Tempo (s)" << " |\n";
            std::cout << "------------------------------------------------------------------------\n";
        }

        initialize();

        if (verbose) {
            print_generation_status(start_time);
        }

        // Loop evolutivo principal
        while (generation_ < params_.num_generations &&
               generations_without_improvement_ < params_.max_generations_without_improvement) {
            
            evolve_generation();

            // Exibe status a cada 5 gerações, ou sempre que houver novo recorde
            if (verbose && (generation_ % 5 == 0 || generations_without_improvement_ == 0 || generation_ == params_.num_generations)) {
                print_generation_status(start_time);
            }
        }

        auto end_time = std::chrono::high_resolution_clock::now();
        double elapsed_sec = std::chrono::duration<double>(end_time - start_time).count();

        if (verbose) {
            std::cout << "========================================================================\n";
            std::cout << "Evolução concluída em " << std::fixed << std::setprecision(2) << elapsed_sec << " segundos.\n";
            std::cout << "Gerações executadas: " << generation_ << " / " << params_.num_generations << "\n";
            std::cout << "Melhor fitness final alcançado: " << best_individual_.fitness << "\n";
            std::cout << "========================================================================\n\n";
        }

        return best_individual_;
    }

    const Individual& get_best_individual() const { return best_individual_; }
    int get_generation() const { return generation_; }

private:
    const Decoder* decoder_;
    BRKGAParams params_;
    Random rng_;

    int chromosome_size_ = 0;
    int num_elite_ = 0;
    int num_mutants_ = 0;
    int num_crossovers_ = 0;

    int generation_ = 0;
    int generations_without_improvement_ = 0;

    Population current_population_;
    Population next_population_;
    Individual best_individual_;
    std::vector<std::vector<int>> building_blocks_;

    // Pré-computa os blocos indivisíveis (componentes conexas) a partir das transições consecutivas
    void precompute_building_blocks() {
        building_blocks_.clear();
        std::vector<int> block_id(chromosome_size_, -1);

        const auto& transitions = decoder_->get_consecutive_transitions();
        for (const auto& t : transitions) {
            if (!t.is_student) continue;

            int u = t.meeting_a;
            int v = t.meeting_b;
            if (u < 0 || u >= chromosome_size_ || v < 0 || v >= chromosome_size_) continue;

            int bu = block_id[u];
            int bv = block_id[v];

            if (bu == -1 && bv == -1) {
                int bid = static_cast<int>(building_blocks_.size());
                building_blocks_.push_back({u, v});
                block_id[u] = bid;
                block_id[v] = bid;
            } else if (bu != -1 && bv == -1) {
                if (building_blocks_[bu].size() < static_cast<size_t>(params_.max_block_size)) {
                    building_blocks_[bu].push_back(v);
                    block_id[v] = bu;
                }
            } else if (bu == -1 && bv != -1) {
                if (building_blocks_[bv].size() < static_cast<size_t>(params_.max_block_size)) {
                    building_blocks_[bv].push_back(u);
                    block_id[u] = bv;
                }
            }
        }

        for (int i = 0; i < chromosome_size_; ++i) {
            if (block_id[i] == -1) {
                building_blocks_.push_back({i});
                block_id[i] = static_cast<int>(building_blocks_.size() - 1);
            }
        }
    }

    void print_generation_status(const std::chrono::high_resolution_clock::time_point& start_time) {
        auto now = std::chrono::high_resolution_clock::now();
        double elapsed = std::chrono::duration<double>(now - start_time).count();

        double sum_fitness = 0.0;
        for (const auto& ind : current_population_.get_individuals()) {
            sum_fitness += ind.fitness;
        }
        double mean_fitness = sum_fitness / params_.population_size;
        double elite_worst = current_population_[num_elite_ - 1].fitness;

        std::cout << std::left << std::setw(10) << ("#" + std::to_string(generation_))
                  << " | " << std::setw(15) << std::fixed << std::setprecision(2) << best_individual_.fitness
                  << " | " << std::setw(15) << elite_worst
                  << " | " << std::setw(15) << mean_fitness
                  << " | " << std::setw(10) << std::setprecision(1) << elapsed << " |\n";
    }
};

} // namespace pas

#endif // PAS_BRKGA_BRKGA_HPP
