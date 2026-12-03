#include <chrono>
//

#include "brkga/brkga.hpp"
#include "decoder/pas_decoder.hpp"
#include "localsearch/local_search.hpp"
#include "problem/evaluator.hpp"
#include "problem/instance.hpp"
#include "problem/solution.hpp"
#include <iostream>
#include <string>
#include <fstream>
#include <sstream>
#include "nlohmann/json.hpp" 

int main(int argc, char *argv[]) {

  // -------------------------------------------------------------
  // 1. Configuração padrão dos argumentos de execução
  // -------------------------------------------------------------
  std::string instance_file =
      "Instancias/input-seed-9-size-1000.json"; // Arquivo padrão (888 aulas)
  int max_generations = 100;                    // Gerações máximas (mesmo limite usado no irace)
  unsigned long long seed = 42; // Semente padrão para reprodutibilidade
  bool quiet = false;
  std::string json_out_file = "";
  bool guided_mutation = false;       // Mutação guiada no BRKGA Inteligente
  double gm_rate = 0.10;              // Chance de resortear a chave de um gene ruim
  double gm_threshold = 0.30;         // Nota abaixo da qual o gene é considerado ruim

  // Parâmetros padrão calibrados pelo irace (treino: instâncias seed 8, 9 e 10;
  // 1000 execuções por algoritmo; limite de 100 gerações). Cada BRKGA tem os seus.
  // Configuração original (antes do irace): pop 80, elite 0.20, mutantes 0.15,
  // estagnação 20, rho_e 0.70, rho_min 0.45, rho_max 0.95, bloco máximo 3, 50 gerações.
  // As opções de linha de comando (--pop, --elite, --mutant, --stagnation) alteram os dois.

  // BRKGA Padrão (irace: configuração 116)
  int std_pop = 194;                  // Tamanho da população
  double std_elite = 0.1573;          // Fração da elite (pe)
  double std_mutant = 0.0601;         // Fração de mutantes (pm)
  int std_stagnation = 36;            // Gerações sem melhora até parar
  double rho_e = 0.6703;              // Herança do elite por gene

  // BRKGA Inteligente por comparação de pais (irace: configuração 132).
  // Para cada bloco, compara o custo real do bloco no pai elite e no não-elite.
  // (Versão anterior, guiada pela nota heurística, calibrada na configuração 121:
  //  --no-compare-parents --pop 190 --elite 0.2189 --mutant 0.0615 --stagnation 16
  //  --rho-min 0.49 --rho-max 0.8369 --max-block 4)
  int smart_pop = 198;                // Tamanho da população
  double smart_elite = 0.2096;        // Fração da elite (pe)
  double smart_mutant = 0.0808;       // Fração de mutantes (pm)
  int smart_stagnation = 15;          // Gerações sem melhora até parar
  double rho_min = 0.518;             // Herança do elite quando o bloco é PIOR no elite
  double smart_rho_e = 0.6028;        // Herança do elite em caso de empate
  double rho_max = 0.7306;            // Herança do elite quando o bloco é MELHOR no elite
  int max_block = 4;                  // Tamanho máximo dos blocos indivisíveis
  bool compare_parents = true;        // false = usa a nota heurística (versão anterior)

  // Busca local de pós-otimização aplicada só à melhor solução do BRKGA Inteligente,
  // depois que ele termina (não altera o BRKGA). Ligada por padrão na execução normal;
  // no modo --irace fica desligada, a menos que --busca-local seja passado, para que a
  // calibração e os testes do irace continuem medindo só o BRKGA.
  bool use_local_search = true;
  bool local_search_flag = false;     // true se --busca-local/--sem-busca-local foi passado

  // Modo irace: roda só um algoritmo, não grava arquivos e imprime apenas o custo final
  bool irace_mode = false;
  std::string algo = "smart";         // "std" ou "smart" (usado no modo --irace)

  // Leitura flexível dos parâmetros passados via linha de comando
  // Exemplo: ./bin/pas_solver Instancias/instance.json --pop 100 --gen 100
  // --seed 999 --guided-mut --gm-rate 0.10 --gm-threshold 0.30
  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (arg == "--pop" && i + 1 < argc) {
      std_pop = smart_pop = std::stoi(argv[++i]);
    } else if (arg == "--gen" && i + 1 < argc) {
      max_generations = std::stoi(argv[++i]);
    } else if (arg == "--seed" && i + 1 < argc) {
      seed = std::stoull(argv[++i]);
    } else if (arg == "--quiet") {
      quiet = true;
    } else if (arg == "--json-out" && i + 1 < argc) {
      json_out_file = argv[++i];
    } else if (arg == "--guided-mut") {
      guided_mutation = true;
    } else if (arg == "--no-guided-mut") {
      guided_mutation = false; // Forma explícita de desligar (usada pelo irace)
    } else if (arg == "--gm-rate" && i + 1 < argc) {
      gm_rate = std::stod(argv[++i]);
    } else if (arg == "--gm-threshold" && i + 1 < argc) {
      gm_threshold = std::stod(argv[++i]);
    } else if (arg == "--elite" && i + 1 < argc) {
      std_elite = smart_elite = std::stod(argv[++i]);
    } else if (arg == "--mutant" && i + 1 < argc) {
      std_mutant = smart_mutant = std::stod(argv[++i]);
    } else if (arg == "--stagnation" && i + 1 < argc) {
      std_stagnation = smart_stagnation = std::stoi(argv[++i]);
    } else if (arg == "--rho-e" && i + 1 < argc) {
      rho_e = std::stod(argv[++i]);
      smart_rho_e = rho_e; // Também é a chance de empate no modo --compare-parents
    } else if (arg == "--rho-min" && i + 1 < argc) {
      rho_min = std::stod(argv[++i]);
    } else if (arg == "--rho-max" && i + 1 < argc) {
      rho_max = std::stod(argv[++i]);
    } else if (arg == "--max-block" && i + 1 < argc) {
      max_block = std::stoi(argv[++i]);
    } else if (arg == "--compare-parents") {
      compare_parents = true;
    } else if (arg == "--no-compare-parents") {
      compare_parents = false; // Volta ao crossover guiado pela nota heurística
    } else if (arg == "--busca-local") {
      use_local_search = true;
      local_search_flag = true;
    } else if (arg == "--sem-busca-local") {
      use_local_search = false;
      local_search_flag = true;
    } else if (arg == "--algo" && i + 1 < argc) {
      algo = argv[++i];
    } else if (arg == "--irace") {
      irace_mode = true;
      quiet = true;
    } else if (arg[0] != '-') {
      instance_file = arg;
    }
  }

  if (!irace_mode) {
    std::cout << "========================================================\n";
    std::cout << "  PAS-BRKGA: Problema de Alocacao de Salas (ICEB/UFOP)  \n";
    std::cout << "========================================================\n\n";
  }

  if (algo != "std" && algo != "smart") {
    std::cerr << "Valor invalido para --algo (use std ou smart): " << algo << "\n";
    return 1;
  }

  if (!quiet) {
    std::cout << "Carregando instancia: " << instance_file << " ...\n";
  }

  // -------------------------------------------------------------
  // 2. Carrega a instância do JSON
  // -------------------------------------------------------------
  pas::Instance instance;
  if (!instance.load_from_json(instance_file)) {
    std::cerr << "Falha ao carregar a instancia.\n";
    return 1;
  }

  // printa informações como qtd de salas, professores, preferencias etc
  if (!quiet) {
    instance.print_summary();
  }

  // -------------------------------------------------------------
  // 3. Inicializa os componentes do problema
  // -------------------------------------------------------------

  // aqui só criei objetos de avaliação e do decoder
  pas::Evaluator evaluator(instance); // Avaliador de penalidades / fitness
  pas::PASDecoder decoder(instance,
                          evaluator); // Decodificador (cromossomo -> grade)

  // Parâmetros do BRKGA Padrão (crossover uniforme com rho_e fixo)
  pas::BRKGAParams params_std;
  params_std.adaptive_crossover = false;
  params_std.population_size = std_pop;
  params_std.elite_percentage = std_elite;
  params_std.mutant_percentage = std_mutant;
  params_std.elite_crossover_prob = rho_e;
  params_std.num_generations = max_generations;
  params_std.max_generations_without_improvement = std_stagnation;
  params_std.seed = seed;
  params_std.guided_mutation = false; // Mutação guiada só se aplica ao inteligente

  // Parâmetros do BRKGA Inteligente (crossover adaptativo por blocos)
  pas::BRKGAParams params_smart;
  params_smart.adaptive_crossover = true;
  params_smart.population_size = smart_pop;
  params_smart.elite_percentage = smart_elite;
  params_smart.mutant_percentage = smart_mutant;
  params_smart.num_generations = max_generations;
  params_smart.max_generations_without_improvement = smart_stagnation;
  params_smart.seed = seed;
  params_smart.rho_min = rho_min;
  params_smart.rho_max = rho_max;
  params_smart.max_block_size = max_block;
  params_smart.compare_parents = compare_parents;
  params_smart.elite_crossover_prob = smart_rho_e; // Usado pelo modo --compare-parents em caso de empate
  params_smart.guided_mutation = guided_mutation;
  params_smart.guided_mutation_rate = gm_rate;
  params_smart.guided_mutation_threshold = gm_threshold;

  // -------------------------------------------------------------
  // Modo irace: executa apenas o algoritmo escolhido e imprime o custo
  // (última linha da saída padrão), sem baselines nem arquivos.
  // -------------------------------------------------------------
  if (irace_mode) {
    if (!local_search_flag) use_local_search = false;
    const pas::BRKGAParams& params = (algo == "smart") ? params_smart : params_std;
    pas::BRKGA<pas::PASDecoder> brkga(decoder, params);
    auto start_run = std::chrono::high_resolution_clock::now();
    pas::Individual best = brkga.run(false);
    double run_time = std::chrono::duration<double>(std::chrono::high_resolution_clock::now() - start_run).count();
    double final_cost = best.fitness;
    if (use_local_search && algo == "smart") {
      pas::Solution sol(instance);
      decoder.decode(best.chromosome, sol);
      pas::LocalSearchStats ls = pas::local_search(sol, instance, evaluator);
      final_cost = ls.cost_after;
      // Diagnóstico em stderr (o irace lê só a última linha da saída padrão)
      std::cerr << std::setprecision(10) << "busca_local antes=" << ls.cost_before
                << " depois=" << ls.cost_after << " tempo_brkga=" << run_time
                << " tempo_busca=" << ls.time_sec << " movimentos=" << ls.moves
                << " saidas_virtual=" << ls.moves_from_virtual << " trocas=" << ls.swaps
                << " passadas=" << ls.passes << " delta_ok=" << (ls.delta_ok ? 1 : 0) << "\n";
    }
    std::cout << std::setprecision(10) << final_cost << "\n";
    return 0;
  }

  // -------------------------------------------------------------
  // 4. Heurísticas Construtivas de Linha de Base (Baselines)
  // -------------------------------------------------------------

  // 4.1. First-Fit Sequencial (Ingênua: primeira sala viável que encontrar)
  auto start_ff = std::chrono::high_resolution_clock::now();
  pas::Solution firstfit_sol(instance);
  for (int m = 0; m < instance.num_meetings(); ++m) {
    for (int r = 0; r < instance.num_classrooms(); ++r) {
      if (firstfit_sol.is_room_available(m, r) &&
          !evaluator.violates_hard_restrictions(m, r)) {
        firstfit_sol.assign(m, r);
        break;
      }
    }
  }
  auto end_ff = std::chrono::high_resolution_clock::now();
  double ff_time = std::chrono::duration<double>(end_ff - start_ff).count();

  // 4.2. Best-Fit Sequencial (Gulosa: escolhe a melhor sala por capacidade e preferências)
  auto start_bf = std::chrono::high_resolution_clock::now();
  // Percorre as aulas exatamente na ordem da instância (0 a M-1). Antes, o best-fit era obtido
  // decodificando um cromossomo com todas as chaves iguais, mas o std::sort não preserva a ordem
  // de chaves iguais e trocava duas aulas de lugar.
  pas::Solution bestfit_sol = decoder.generate_best_fit_baseline();
  auto end_bf = std::chrono::high_resolution_clock::now();
  double bf_time = std::chrono::duration<double>(end_bf - start_bf).count();

  // -------------------------------------------------------------
  // 5. Configuração e Execução do BRKGA Padrão vs BRKGA Inteligente
  // -------------------------------------------------------------
  // (params_std e params_smart são configurados logo após a criação do decodificador)

  // 5.1. Execução do BRKGA Padrão (Crossover Uniforme Clássico Fixo)
  pas::BRKGA<pas::PASDecoder> brkga_std(decoder, params_std);
  auto start_brkga_std = std::chrono::high_resolution_clock::now();
  pas::Individual std_ind = brkga_std.run(false);
  auto end_brkga_std = std::chrono::high_resolution_clock::now();
  double std_time = std::chrono::duration<double>(end_brkga_std - start_brkga_std).count();
  pas::Solution std_solution(instance);
  decoder.decode(std_ind.chromosome, std_solution);

  // 5.2. Execução do BRKGA Inteligente (Crossover Adaptativo por Blocos)
  pas::BRKGA<pas::PASDecoder> brkga_smart(decoder, params_smart);
  auto start_brkga_smart = std::chrono::high_resolution_clock::now();
  pas::Individual smart_ind = brkga_smart.run(!quiet);
  auto end_brkga_smart = std::chrono::high_resolution_clock::now();
  double smart_time = std::chrono::duration<double>(end_brkga_smart - start_brkga_smart).count();

  // Decodificação da melhor solução final (BRKGA Inteligente)
  pas::Solution best_solution(instance);
  decoder.decode(smart_ind.chromosome, best_solution);

  // 5.3. Busca local de pós-otimização sobre a melhor solução do Inteligente (opcional)
  pas::Solution ls_solution = best_solution;
  pas::LocalSearchStats ls_stats;
  if (use_local_search) {
    ls_stats = pas::local_search(ls_solution, instance, evaluator);
  }
  // Solução final exibida e exportada: a do Inteligente, com a busca local se ligada
  const pas::Solution& final_solution = use_local_search ? ls_solution : best_solution;

  // -------------------------------------------------------------
  // 7. Avaliação e Comparativo Quádruplo
  // -------------------------------------------------------------
  auto ff_bd = evaluator.evaluate(firstfit_sol);
  auto bf_bd = evaluator.evaluate(bestfit_sol);
  auto std_bd = evaluator.evaluate(std_solution);
  auto smart_bd = evaluator.evaluate(best_solution);
  auto ls_bd = evaluator.evaluate(ls_solution);

  // Coluna extra "BRKGA Intel. + busca local" (só quando a opção está ligada)
  auto ls_col = [&](const std::string& value) {
    if (!use_local_search) return std::string();
    std::ostringstream os;
    os << " | " << std::left << std::setw(27) << value;
    return os.str();
  };
  auto ls_num = [&](double value, int precision) {
    std::ostringstream os;
    os << std::fixed << std::setprecision(precision) << value;
    return ls_col(os.str());
  };

  if (!quiet) {
    std::cout << "\n" << std::string(use_local_search ? 148 : 118, '=') << "\n";
    std::cout << "             COMPARATIVO GERAL: FIRST-FIT vs BEST-FIT vs BRKGA PADRÃO vs BRKGA INTELIGENTE             \n";
    std::cout << std::string(use_local_search ? 148 : 118, '=') << "\n";
    std::cout << std::left << std::setw(29) << "Métrica"
              << " | " << std::setw(20) << "First-Fit (Ingênua)"
              << " | " << std::setw(19) << "Best-Fit (Gulosa)"
              << " | " << std::setw(20) << "BRKGA (Padrão)"
              << " | " << std::setw(20) << "BRKGA (Inteligente)"
              << ls_col("BRKGA Intel. + busca local") << " |\n";
    std::cout << std::string(use_local_search ? 148 : 118, '-') << "\n";

  std::cout << std::left << std::setw(28) << "Aulas na Sala Virtual"
            << " | " << std::setw(19) << ff_bd.unallocated_count
            << " | " << std::setw(19) << bf_bd.unallocated_count
            << " | " << std::setw(19) << std_bd.unallocated_count
            << " | " << std::setw(20) << smart_bd.unallocated_count
            << ls_num(ls_bd.unallocated_count, 0) << " |\n";

  std::cout << std::left << std::setw(28) << "Aulas Alocadas em Salas"
            << " | " << std::setw(19) << (instance.num_meetings() - ff_bd.unallocated_count)
            << " | " << std::setw(19) << (instance.num_meetings() - bf_bd.unallocated_count)
            << " | " << std::setw(19) << (instance.num_meetings() - std_bd.unallocated_count)
            << " | " << std::setw(20) << (instance.num_meetings() - smart_bd.unallocated_count)
            << ls_num(instance.num_meetings() - ls_bd.unallocated_count, 0) << " |\n";

  std::cout << std::left << std::setw(29) << "Alunos Excedentes (Em pé)"
            << " | " << std::setw(19) << ff_bd.capacity_violations
            << " | " << std::setw(19) << bf_bd.capacity_violations
            << " | " << std::setw(19) << std_bd.capacity_violations
            << " | " << std::setw(20) << smart_bd.capacity_violations
            << ls_num(ls_bd.capacity_violations, 0) << " |\n";

  std::cout << std::left << std::setw(28) << "Ociosidade < 60% cap"
            << " | " << std::setw(19) << ff_bd.high_waste_count
            << " | " << std::setw(19) << bf_bd.high_waste_count
            << " | " << std::setw(19) << std_bd.high_waste_count
            << " | " << std::setw(20) << smart_bd.high_waste_count
            << ls_num(ls_bd.high_waste_count, 0) << " |\n";

  std::cout << std::left << std::setw(29) << "Preferências Violadas"
            << " | " << std::setw(19) << ff_bd.preference_violations
            << " | " << std::setw(19) << bf_bd.preference_violations
            << " | " << std::setw(19) << std_bd.preference_violations
            << " | " << std::setw(20) << smart_bd.preference_violations
            << ls_num(ls_bd.preference_violations, 0) << " |\n";

  std::cout << std::left << std::setw(29) << "Trocas Prédio (Alunos)"
            << " | " << std::setw(19) << ff_bd.student_displacement_count
            << " | " << std::setw(19) << bf_bd.student_displacement_count
            << " | " << std::setw(19) << std_bd.student_displacement_count
            << " | " << std::setw(20) << smart_bd.student_displacement_count
            << ls_num(ls_bd.student_displacement_count, 0) << " |\n";

  std::cout << std::left << std::setw(29) << "Trocas Prédio (Profs)"
            << " | " << std::setw(19) << ff_bd.professor_displacement_count
            << " | " << std::setw(19) << bf_bd.professor_displacement_count
            << " | " << std::setw(19) << std_bd.professor_displacement_count
            << " | " << std::setw(20) << smart_bd.professor_displacement_count
            << ls_num(ls_bd.professor_displacement_count, 0) << " |\n";

  std::cout << std::left << std::setw(28) << "Mesma Sala Mantida"
            << " | " << std::setw(19) << ff_bd.same_room_count
            << " | " << std::setw(19) << bf_bd.same_room_count
            << " | " << std::setw(19) << std_bd.same_room_count
            << " | " << std::setw(20) << smart_bd.same_room_count
            << ls_num(ls_bd.same_room_count, 0) << " |\n";

  std::cout << std::left << std::setw(28) << "CUSTO TOTAL (FITNESS)"
            << " | " << std::setw(19) << std::fixed << std::setprecision(2) << ff_bd.total_cost
            << " | " << std::setw(19) << bf_bd.total_cost
            << " | " << std::setw(19) << std_bd.total_cost
            << " | " << std::setw(20) << smart_bd.total_cost
            << ls_num(ls_bd.total_cost, 2) << " |\n";

  std::cout << std::left << std::setw(30) << "Tempo de Execução"
            << " | " << std::setw(19) << (std::to_string(ff_time * 1000.0).substr(0, 5) + " ms")
            << " | " << std::setw(19) << (std::to_string(bf_time * 1000.0).substr(0, 5) + " ms")
            << " | " << std::setw(19) << (std::to_string(std_time).substr(0, 4) + " s")
            << " | " << std::setw(20) << (std::to_string(smart_time).substr(0, 4) + " s")
            << ls_col(std::to_string(smart_time + ls_stats.time_sec).substr(0, 4) + " s (busca: " +
                      std::to_string(ls_stats.time_sec * 1000.0).substr(0, 5) + " ms)")
            << " |\n";
  std::cout << std::string(use_local_search ? 148 : 118, '=') << "\n";
  if (use_local_search) {
    std::cout << "Busca local: " << ls_stats.moves << " movimentos (" << ls_stats.moves_from_virtual
              << " saindo da sala virtual), " << ls_stats.swaps << " trocas, " << ls_stats.passes
              << " passadas; delta conferido com o custo completo: "
              << (ls_stats.delta_ok ? "sim" : "NAO") << "\n";
  }
    // -------------------------------------------------------------
    // 8. Visualização da Matriz de Ocupação da Grade
    // -------------------------------------------------------------
    final_solution.print_occupancy_matrix();

    // -------------------------------------------------------------
    // 9. Exportação da grade final otimizada para CSV
    // -------------------------------------------------------------
    std::string csv_file = "grade_horarios.csv";
    if (final_solution.export_to_csv(csv_file)) {
      std::cout << "\n[OK] Grade otimizada salva com sucesso em: " << csv_file
                << "\n";
    }
  }

  if (!json_out_file.empty()) {
    nlohmann::json root;
    root["instance"] = instance_file;
    root["seed"] = seed;
    
    auto export_bd = [](const pas::CostBreakdown& bd, double time_sec) {
      nlohmann::json j;
      j["fitness"] = bd.total_cost;
      j["time_sec"] = time_sec;
      j["unallocated"] = bd.unallocated_count;
      j["capacity_violations"] = bd.capacity_violations;
      j["high_waste"] = bd.high_waste_count;
      j["preference_violations"] = bd.preference_violations;
      j["student_displacements"] = bd.student_displacement_count;
      j["professor_displacements"] = bd.professor_displacement_count;
      j["same_room"] = bd.same_room_count;
      j["same_building"] = bd.same_building_count;
      return j;
    };

    root["first_fit"] = export_bd(ff_bd, ff_time);
    root["best_fit"] = export_bd(bf_bd, bf_time);
    root["brkga_std"] = export_bd(std_bd, std_time);
    root["brkga_smart"] = export_bd(smart_bd, smart_time);
    if (use_local_search) {
      root["brkga_smart_ls"] = export_bd(ls_bd, smart_time + ls_stats.time_sec);
    }

    // Course-period breakdown for smart solution
    struct CPStats {
      int total_meetings = 0;
      int unallocated = 0;
      int capacity_violations = 0;
      int transitions_count = 0;
      int same_room_count = 0;
      int same_building_count = 0;
      int different_building_count = 0;
    };
    std::map<std::pair<std::string, int>, CPStats> cp_stats;
    const auto& cur_map = instance.get_curriculum_map();
    const auto& meetings = instance.get_meetings();
    const auto& classrooms = instance.get_classrooms();

    for (int m = 0; m < instance.num_meetings(); ++m) {
      int r = best_solution.get_room(m);
      auto it = cur_map.find(meetings[m].subject_code);
      if (it != cur_map.end()) {
        for (const auto& cpi : it->second) {
          auto& s = cp_stats[{cpi.course, cpi.period}];
          s.total_meetings++;
          if (r == -1) {
            s.unallocated++;
          } else {
            if (meetings[m].demand > classrooms[r].capacity) {
              s.capacity_violations += (meetings[m].demand - classrooms[r].capacity);
            }
          }
        }
      }
    }

    for (const auto& t : instance.get_consecutive_transitions()) {
      if (!t.is_student) continue;
      int ra = best_solution.get_room(t.meeting_a);
      int rb = best_solution.get_room(t.meeting_b);
      if (ra == -1 || rb == -1) continue;

      auto it_a = cur_map.find(meetings[t.meeting_a].subject_code);
      auto it_b = cur_map.find(meetings[t.meeting_b].subject_code);
      if (it_a != cur_map.end() && it_b != cur_map.end()) {
        for (const auto& ca : it_a->second) {
          for (const auto& cb : it_b->second) {
            if (ca.course == cb.course && ca.period == cb.period && ca.period > 0) {
              auto& s = cp_stats[{ca.course, ca.period}];
              s.transitions_count++;
              if (ra == rb) {
                s.same_room_count++;
              } else if (classrooms[ra].building_id == classrooms[rb].building_id) {
                s.same_building_count++;
              } else {
                s.different_building_count++;
              }
            }
          }
        }
      }
    }

    nlohmann::json cp_json;
    for (const auto& item : cp_stats) {
      std::string c = item.first.first;
      std::string p = std::to_string(item.first.second);
      const auto& s = item.second;
      cp_json[c][p]["total_meetings"] = s.total_meetings;
      cp_json[c][p]["unallocated"] = s.unallocated;
      cp_json[c][p]["capacity_violations"] = s.capacity_violations;
      cp_json[c][p]["transitions_count"] = s.transitions_count;
      cp_json[c][p]["same_room_count"] = s.same_room_count;
      cp_json[c][p]["same_building_count"] = s.same_building_count;
      cp_json[c][p]["different_building_count"] = s.different_building_count;
    }

    root["course_period_breakdown"] = cp_json;

    std::ofstream f_out(json_out_file);
    if (f_out.is_open()) {
      f_out << root.dump(2) << "\n";
    }
  }

  return 0;
}
