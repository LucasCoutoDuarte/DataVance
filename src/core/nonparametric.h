#pragma once

#include <string>
#include <vector>

namespace datavance {
namespace core {

struct PairwiseComparison {
    std::string group1;
    std::string group2;
    double diff;
    double z_calc;
    double p_value;
    std::string significance;
};

struct NonParametricResult {
    bool ok = true;           // false: the data do not allow this test
    std::string test_name;
    double statistic = 0.0;
    std::string statistic_name;
    double p_value = 0.0;
    int df = 0;
    std::string significance;

    // Descriptive ranks / sums
    std::vector<std::string> group_names;
    std::vector<int> sample_sizes;
    std::vector<double> rank_sums;
    std::vector<double> mean_ranks;

    // Pairwise multiple comparisons (Dunn's test)
    std::vector<PairwiseComparison> pairwise;

    std::string formatted_report;
};

class NonParametricEngine {
public:
    // 1. Teste de Mann-Whitney (Teste U) para 2 amostras independentes
    static NonParametricResult run_mann_whitney(const std::vector<double>& sample1,
                                                const std::vector<double>& sample2,
                                                const std::string& name1 = "Amostra 1",
                                                const std::string& name2 = "Amostra 2");

    // 2. Teste de Kruskal-Wallis para k amostras independentes
    static NonParametricResult run_kruskal_wallis(const std::vector<std::vector<double>>& groups,
                                                  const std::vector<std::string>& group_names = {},
                                                  double alpha = 0.05);

    // 3. Teste de Friedman para blocos casualizados
    // data[treat][block]: matriz tratamentos x blocos
    static NonParametricResult run_friedman(const std::vector<std::vector<double>>& data,
                                           const std::vector<std::string>& treat_names = {},
                                           double alpha = 0.05);

    // 4. Teste de Cochran (Q) para respostas dicotomicas (0 ou 1)
    static NonParametricResult run_cochran(const std::vector<std::vector<int>>& data,
                                          const std::vector<std::string>& treat_names = {});

    // 5. Teste de Bartlett (Homogeneidade de Variancias)
    static NonParametricResult run_bartlett(const std::vector<std::vector<double>>& groups,
                                           const std::vector<std::string>& group_names = {});
};

} // namespace core
} // namespace datavance
