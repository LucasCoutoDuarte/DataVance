#include "nonparametric.h"
#include "distributions.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <numeric>
#include <sstream>

namespace datavance {
namespace core {

using namespace math;

struct RankItem {
    double value;
    int group;
    int original_idx;
    double rank;
};

// Helper: assign ranks with fractional ties
static double compute_ranks(std::vector<RankItem>& items) {
    std::sort(items.begin(), items.end(), [](const RankItem& a, const RankItem& b) {
        return a.value < b.value;
    });

    int n = (int)items.size();
    double tie_sum = 0.0;
    int i = 0;
    while (i < n) {
        int j = i;
        while (j < n && std::abs(items[j].value - items[i].value) < 1e-12) {
            j++;
        }
        int tie_count = j - i;
        double avg_rank = i + 1 + (tie_count - 1) * 0.5;
        for (int k = i; k < j; ++k) {
            items[k].rank = avg_rank;
        }
        if (tie_count > 1) {
            tie_sum += (double)tie_count * tie_count * tie_count - tie_count;
        }
        i = j;
    }
    return tie_sum;
}

NonParametricResult NonParametricEngine::run_mann_whitney(const std::vector<double>& sample1,
                                                         const std::vector<double>& sample2,
                                                         const std::string& name1,
                                                         const std::string& name2) {
    NonParametricResult res;
    res.test_name = "Teste de Mann-Whitney (Teste U)";
    res.statistic_name = "U";

    int n1 = (int)sample1.size();
    int n2 = (int)sample2.size();
    if (n1 == 0 || n2 == 0) return res;

    int N = n1 + n2;
    std::vector<RankItem> items;
    items.reserve(N);
    for (int i = 0; i < n1; ++i) items.push_back({sample1[i], 0, i, 0.0});
    for (int i = 0; i < n2; ++i) items.push_back({sample2[i], 1, i, 0.0});

    double tie_sum = compute_ranks(items);

    double r1 = 0.0, r2 = 0.0;
    for (const auto& item : items) {
        if (item.group == 0) r1 += item.rank;
        else r2 += item.rank;
    }

    double u1 = r1 - ((double)n1 * (n1 + 1)) * 0.5;
    double u2 = r2 - ((double)n2 * (n2 + 1)) * 0.5;
    double u = std::min(u1, u2);
    res.statistic = u;

    double mean_u = (double)n1 * n2 * 0.5;
    double var_u = 0.0;
    if (N > 1) {
        var_u = ((double)n1 * n2 / (12.0 * N * (N - 1))) * ((double)N * N * N - N - tie_sum);
    }
    double sigma_u = var_u > 0.0 ? std::sqrt(var_u) : 1.0;

    // Continuity correction
    double dev = u - mean_u;
    if (dev > 0.5) dev -= 0.5;
    else if (dev < -0.5) dev += 0.5;
    else dev = 0.0;
    double z = dev / sigma_u;
    res.p_value = 2.0 * (1.0 - normal_cdf(std::abs(z)));
    res.significance = significance_code(res.p_value);

    res.group_names = {name1, name2};
    res.sample_sizes = {n1, n2};
    res.rank_sums = {r1, r2};
    res.mean_ranks = {r1 / n1, r2 / n2};

    std::ostringstream oss;
    oss << "=========================================================================================\n";
    oss << "                              TESTE DE MANN-WHITNEY (TESTE U)                            \n";
    oss << "=========================================================================================\n\n";
    oss << "Amostra 1 (" << name1 << "): n = " << n1 << ", Soma de Postos = " << r1 << ", Posto Medio = " << std::fixed << std::setprecision(2) << (r1/n1) << "\n";
    oss << "Amostra 2 (" << name2 << "): n = " << n2 << ", Soma de Postos = " << r2 << ", Posto Medio = " << std::fixed << std::setprecision(2) << (r2/n2) << "\n\n";
    oss << "Estatistica U1 = " << std::fixed << std::setprecision(2) << u1 << "\n";
    oss << "Estatistica U2 = " << std::fixed << std::setprecision(2) << u2 << "\n";
    oss << "Estatistica U = min(U1, U2) = " << std::fixed << std::setprecision(2) << u << "\n";
    oss << "Media esperada de U = " << std::fixed << std::setprecision(2) << mean_u << "\n";
    oss << "Desvio padrao de U = " << std::fixed << std::setprecision(4) << sigma_u << "\n";
    oss << "Estatistica Z (aproximacao normal) = " << std::fixed << std::setprecision(4) << z << "\n";
    oss << "p-valor (bicaudal) = " << std::fixed << std::setprecision(5) << res.p_value
        << " (" << res.significance << ")\n\n";

    if (res.p_value < 0.05) {
        oss << "Conclusao: Existe diferenca estatisticamente significativa entre as duas amostras (p < 0.05).\n";
    } else {
        oss << "Conclusao: Nao existe diferenca estatisticamente significativa entre as duas amostras (p >= 0.05).\n";
    }
    res.formatted_report = oss.str();

    return res;
}

NonParametricResult NonParametricEngine::run_kruskal_wallis(const std::vector<std::vector<double>>& groups,
                                                           const std::vector<std::string>& group_names,
                                                           double alpha) {
    NonParametricResult res;
    res.test_name = "Teste de Kruskal-Wallis";
    res.statistic_name = "H";

    int k = (int)groups.size();
    if (k < 2) return res;

    int N = 0;
    std::vector<RankItem> items;
    for (int g = 0; g < k; ++g) {
        for (double v : groups[g]) {
            items.push_back({v, g, 0, 0.0});
            N++;
        }
    }
    if (N <= k) return res;
    for (int g = 0; g < k; ++g) {
        if (groups[g].empty()) {
            res.formatted_report = "ERRO: o grupo " + std::to_string(g + 1) + " nao possui observacoes.\n";
            return res;
        }
    }

    double tie_sum = compute_ranks(items);

    res.group_names.resize(k);
    res.sample_sizes.resize(k, 0);
    res.rank_sums.resize(k, 0.0);
    res.mean_ranks.resize(k, 0.0);

    for (int g = 0; g < k; ++g) {
        res.group_names[g] = (g < (int)group_names.size() && !group_names[g].empty())
                             ? group_names[g]
                             : ("Tratamento " + std::to_string(g + 1));
        res.sample_sizes[g] = (int)groups[g].size();
    }

    for (const auto& item : items) {
        res.rank_sums[item.group] += item.rank;
    }

    double sum_r2_over_n = 0.0;
    for (int g = 0; g < k; ++g) {
        if (res.sample_sizes[g] > 0) {
            res.mean_ranks[g] = res.rank_sums[g] / res.sample_sizes[g];
            sum_r2_over_n += (res.rank_sums[g] * res.rank_sums[g]) / res.sample_sizes[g];
        }
    }

    double h = (12.0 / ((double)N * (N + 1))) * sum_r2_over_n - 3.0 * (N + 1);
    double tie_corr = 1.0;
    if (N > 1 && ((double)N * N * N - N) > 0.0) {
        tie_corr = 1.0 - tie_sum / ((double)N * N * N - N);
    }
    double h_adj = (tie_corr > 1e-12) ? (h / tie_corr) : h;

    res.statistic = h_adj;
    res.df = k - 1;
    res.p_value = chi_square_p_value(h_adj, res.df);
    res.significance = significance_code(res.p_value);

    // Dunn's pairwise multiple comparisons
    // Dunn (1964) with tie correction; p-values adjusted by Bonferroni
    int num_comparisons = k * (k - 1) / 2;
    double var_base = (double)N * (N + 1) / 12.0 - tie_sum / (12.0 * (N - 1));

    for (int i = 0; i < k; ++i) {
        for (int j = i + 1; j < k; ++j) {
            double diff = std::abs(res.mean_ranks[i] - res.mean_ranks[j]);
            double se_dunn = std::sqrt(std::max(0.0, var_base) * (1.0 / res.sample_sizes[i] + 1.0 / res.sample_sizes[j]));
            double z_calc = se_dunn > 0.0 ? (diff / se_dunn) : 0.0;
            double p_raw = 2.0 * normal_cdf(-z_calc);
            double p_adj = std::min(1.0, p_raw * num_comparisons);

            PairwiseComparison pc;
            pc.group1 = res.group_names[i];
            pc.group2 = res.group_names[j];
            pc.diff = diff;
            pc.z_calc = z_calc;
            pc.p_value = p_adj;
            pc.significance = (p_adj < alpha) ? (p_adj < 0.01 ? "**" : "*") : "ns";
            res.pairwise.push_back(pc);
        }
    }

    std::ostringstream oss;
    oss << "=========================================================================================\n";
    oss << "                              TESTE DE KRUSKAL-WALLIS (H)                                \n";
    oss << "=========================================================================================\n\n";
    oss << "Numero total de observacoes (N) = " << N << "\n";
    oss << "Estatistica H (sem correcao) = " << std::fixed << std::setprecision(4) << h << "\n";
    oss << "Fator de correcao de empates = " << std::fixed << std::setprecision(6) << tie_corr << "\n";
    oss << "Estatistica H (ajustada para empates) = " << std::fixed << std::setprecision(4) << h_adj << "\n";
    oss << "Graus de liberdade = " << res.df << "\n";
    oss << "p-valor (Qui-quadrado) = " << std::fixed << std::setprecision(5) << res.p_value
        << " (" << res.significance << ")\n\n";

    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "                         TABELA DE POSTOS POR TRATAMENTO                                 \n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << std::left << std::setw(28) << "Tratamento"
        << std::right << std::setw(8) << "n"
        << std::setw(18) << "Soma de Postos"
        << std::setw(16) << "Posto Medio" << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    for (int g = 0; g < k; ++g) {
        oss << std::left << std::setw(28) << res.group_names[g]
            << std::right << std::setw(8) << res.sample_sizes[g]
            << std::setw(18) << std::fixed << std::setprecision(2) << res.rank_sums[g]
            << std::setw(16) << std::fixed << std::setprecision(2) << res.mean_ranks[g] << "\n";
    }
    oss << "-----------------------------------------------------------------------------------------\n\n";

    if (!res.pairwise.empty()) {
        oss << "-----------------------------------------------------------------------------------------\n";
        oss << "          COMPARACOES MULTIPLAS PAREADAS (METODO DE DUNN - SIEGEL & CASTELLAN)          \n";
        oss << "-----------------------------------------------------------------------------------------\n";
        oss << std::left << std::setw(24) << "Comparacao"
            << std::right << std::setw(16) << "Dif. Postos"
            << std::setw(14) << "Z calc"
            << std::setw(14) << "p ajust."
            << std::setw(10) << "Signif." << "\n";
        oss << "-----------------------------------------------------------------------------------------\n";
        for (const auto& pw : res.pairwise) {
            std::string comp_label = pw.group1 + " vs " + pw.group2;
            oss << std::left << std::setw(24) << comp_label
                << std::right << std::setw(16) << std::fixed << std::setprecision(2) << pw.diff
                << std::setw(14) << std::fixed << std::setprecision(4) << pw.z_calc
                << std::setw(14) << std::fixed << std::setprecision(5) << pw.p_value
                << "   " << std::left << std::setw(6) << pw.significance << "\n";
        }
        oss << "-----------------------------------------------------------------------------------------\n";
        oss << "p ajust. = p-valor corrigido por Bonferroni para " << res.pairwise.size() << " comparacoes.\n";
    }
    res.formatted_report = oss.str();

    return res;
}

NonParametricResult NonParametricEngine::run_friedman(const std::vector<std::vector<double>>& data,
                                                     const std::vector<std::string>& treat_names,
                                                     double alpha) {
    NonParametricResult res;
    res.test_name = "Teste de Friedman";
    res.statistic_name = "Qui-Quadrado (Fr)";

    int k = (int)data.size();
    if (k < 2) return res;
    int b = (int)data[0].size();
    if (b < 2) return res;
    for (int i = 0; i < k; ++i) {
        if ((int)data[i].size() != b) {
            res.formatted_report = "ERRO: todos os tratamentos devem ter o mesmo numero de blocos no teste de Friedman.\n";
            return res;
        }
    }

    res.group_names.resize(k);
    res.sample_sizes.resize(k, b);
    res.rank_sums.resize(k, 0.0);
    res.mean_ranks.resize(k, 0.0);

    for (int i = 0; i < k; ++i) {
        res.group_names[i] = (i < (int)treat_names.size() && !treat_names[i].empty())
                             ? treat_names[i]
                             : ("Tratamento " + std::to_string(i + 1));
    }

    // Rank treatments within each block
    double tie_sum_total = 0.0;
    for (int j = 0; j < b; ++j) {
        std::vector<RankItem> block_items;
        for (int i = 0; i < k; ++i) {
            block_items.push_back({data[i][j], i, 0, 0.0});
        }
        tie_sum_total += compute_ranks(block_items);
        for (const auto& it : block_items) {
            res.rank_sums[it.group] += it.rank;
        }
    }

    double sum_r2 = 0.0;
    for (int i = 0; i < k; ++i) {
        res.mean_ranks[i] = res.rank_sums[i] / b;
        sum_r2 += res.rank_sums[i] * res.rank_sums[i];
    }

    double fr = (12.0 / ((double)b * k * (k + 1))) * sum_r2 - 3.0 * b * (k + 1);
    // Correction for ties within blocks (as in R friedman.test)
    double tie_corr = 1.0 - tie_sum_total / ((double)b * k * ((double)k * k - 1.0));
    if (tie_corr > 1e-12) fr /= tie_corr;
    res.statistic = fr;
    res.df = k - 1;
    res.p_value = chi_square_p_value(fr, res.df);
    res.significance = significance_code(res.p_value);

    // Dunn pairwise for Friedman
    int num_comp = k * (k - 1) / 2;
    double se_friedman = std::sqrt((double)b * k * (k + 1) / 6.0);

    for (int i = 0; i < k; ++i) {
        for (int j = i + 1; j < k; ++j) {
            double diff = std::abs(res.rank_sums[i] - res.rank_sums[j]);
            double z_calc = se_friedman > 0.0 ? (diff / se_friedman) : 0.0;
            PairwiseComparison pc;
            pc.group1 = res.group_names[i];
            pc.group2 = res.group_names[j];
            pc.diff = diff;
            pc.z_calc = z_calc;
            double p_adj = std::min(1.0, 2.0 * normal_cdf(-z_calc) * num_comp);
            pc.p_value = p_adj;
            pc.significance = (p_adj < alpha) ? (p_adj < 0.01 ? "**" : "*") : "ns";
            res.pairwise.push_back(pc);
        }
    }

    std::ostringstream oss;
    oss << "=========================================================================================\n";
    oss << "                                  TESTE DE FRIEDMAN                                      \n";
    oss << "=========================================================================================\n\n";
    oss << "Numero de Tratamentos (k) = " << k << ", Numero de Blocos (b) = " << b << "\n";
    oss << "Estatistica de Friedman (Fr, corrigida para empates) = " << std::fixed << std::setprecision(4) << fr << "\n";
    oss << "Graus de liberdade = " << res.df << "\n";
    oss << "p-valor = " << std::fixed << std::setprecision(5) << res.p_value
        << " (" << res.significance << ")\n\n";

    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "                            TABELA DE POSTOS DE FRIEDMAN                                 \n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << std::left << std::setw(28) << "Tratamento"
        << std::right << std::setw(8) << "Blocos"
        << std::setw(18) << "Soma de Postos"
        << std::setw(16) << "Posto Medio" << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    for (int i = 0; i < k; ++i) {
        oss << std::left << std::setw(28) << res.group_names[i]
            << std::right << std::setw(8) << b
            << std::setw(18) << std::fixed << std::setprecision(2) << res.rank_sums[i]
            << std::setw(16) << std::fixed << std::setprecision(2) << res.mean_ranks[i] << "\n";
    }
    oss << "-----------------------------------------------------------------------------------------\n";

    if (!res.pairwise.empty()) {
        oss << "\n";
        oss << "-----------------------------------------------------------------------------------------\n";
        oss << "          COMPARACOES MULTIPLAS PAREADAS (METODO DE DUNN - SIEGEL & CASTELLAN)          \n";
        oss << "-----------------------------------------------------------------------------------------\n";
        oss << std::left << std::setw(24) << "Comparacao"
            << std::right << std::setw(16) << "Dif. Postos"
            << std::setw(14) << "Z calc"
            << std::setw(14) << "p ajust."
            << std::setw(10) << "Signif." << "\n";
        oss << "-----------------------------------------------------------------------------------------\n";
        for (const auto& pw : res.pairwise) {
            std::string comp_label = pw.group1 + " vs " + pw.group2;
            oss << std::left << std::setw(24) << comp_label
                << std::right << std::setw(16) << std::fixed << std::setprecision(2) << pw.diff
                << std::setw(14) << std::fixed << std::setprecision(4) << pw.z_calc
                << std::setw(14) << std::fixed << std::setprecision(5) << pw.p_value
                << "   " << std::left << std::setw(6) << pw.significance << "\n";
        }
        oss << "-----------------------------------------------------------------------------------------\n";
        oss << "p ajust. = p-valor corrigido por Bonferroni para " << res.pairwise.size() << " comparacoes.\n";
    }

    res.formatted_report = oss.str();

    return res;
}

NonParametricResult NonParametricEngine::run_cochran(const std::vector<std::vector<int>>& data,
                                                    const std::vector<std::string>& treat_names) {
    NonParametricResult res;
    res.test_name = "Teste Q de Cochran";
    res.statistic_name = "Q";

    int k = (int)data.size();
    if (k < 2) return res;
    int b = (int)data[0].size();
    if (b < 2) return res;

    for (int i = 0; i < k; ++i) {
        if ((int)data[i].size() != b) {
            res.formatted_report = "ERRO: todos os tratamentos devem ter o mesmo numero de blocos no teste Q de Cochran.\n";
            return res;
        }
    }

    std::vector<int> col_sums(k, 0); // Treatments
    std::vector<int> row_sums(b, 0); // Blocks

    for (int i = 0; i < k; ++i) {
        for (int j = 0; j < b; ++j) {
            int v = data[i][j];
            col_sums[i] += v;
            row_sums[j] += v;
        }
    }

    double sum_t = 0.0, sum_t2 = 0.0;
    for (int t : col_sums) {
        sum_t += t;
        sum_t2 += (double)t * t;
    }

    double sum_l = 0.0, sum_l2 = 0.0;
    for (int l : row_sums) {
        sum_l += l;
        sum_l2 += (double)l * l;
    }

    double numerator = (k - 1) * (k * sum_t2 - sum_t * sum_t);
    double denominator = k * sum_l - sum_l2;

    double q = (denominator > 0.0) ? (numerator / denominator) : 0.0;
    res.statistic = q;
    res.df = k - 1;
    res.p_value = chi_square_p_value(q, res.df);
    res.significance = significance_code(res.p_value);

    std::ostringstream oss;
    oss << "=========================================================================================\n";
    oss << "                                 TESTE Q DE COCHRAN                                      \n";
    oss << "=========================================================================================\n\n";
    oss << "Estatistica Q = " << std::fixed << std::setprecision(4) << q << "\n";
    oss << "Graus de liberdade = " << res.df << "\n";
    oss << "p-valor = " << std::fixed << std::setprecision(5) << res.p_value
        << " (" << res.significance << ")\n\n";
    res.formatted_report = oss.str();

    return res;
}

NonParametricResult NonParametricEngine::run_bartlett(const std::vector<std::vector<double>>& groups,
                                                     const std::vector<std::string>& group_names) {
    NonParametricResult res;
    res.test_name = "Teste de Bartlett (Homogeneidade de Variancias)";
    res.statistic_name = "Qui-Quadrado";

    int k = (int)groups.size();
    if (k < 2) return res;

    for (int i = 0; i < k; ++i) {
        if (groups[i].size() < 2) {
            res.df = k - 1;
            res.p_value = 1.0;
            res.significance = "";
            res.ok = false;
            res.formatted_report = "ERRO: o teste de Bartlett exige pelo menos 2 observacoes em cada grupo (grupo "
                                   + std::to_string(i + 1) + " possui " + std::to_string(groups[i].size()) + ").\n";
            return res;
        }
    }

    int total_n = 0;
    std::vector<double> variances(k, 0.0);
    std::vector<int> df_i(k, 0);
    double ss_pooled = 0.0;
    int df_pooled = 0;

    for (int i = 0; i < k; ++i) {
        int n_i = (int)groups[i].size();
        total_n += n_i;
        df_i[i] = n_i - 1;
        df_pooled += df_i[i];

        if (n_i > 1) {
            double mean_i = std::accumulate(groups[i].begin(), groups[i].end(), 0.0) / n_i;
            double sq_diff = 0.0;
            for (double v : groups[i]) {
                double d = v - mean_i;
                sq_diff += d * d;
            }
            variances[i] = sq_diff / df_i[i];
            ss_pooled += sq_diff;
        }
    }

    bool all_zero = true;
    bool any_zero = false;
    for (int i = 0; i < k; ++i) {
        if (variances[i] > 1e-15) {
            all_zero = false;
        } else {
            any_zero = true;
        }
    }

    if (all_zero || df_pooled <= 0) {
        res.statistic = 0.0;
        res.df = k - 1;
        res.p_value = 1.0;
        res.significance = "ns";
        std::ostringstream oss;
        oss << "=========================================================================================\n";
        oss << "                   TESTE DE BARTLETT (HOMOGENEIDADE DE VARIANCIAS)                       \n";
        oss << "=========================================================================================\n\n";
        oss << "Aviso: Todas as amostras possuem variancia nula (dados constantes).\n";
        oss << "Teste de Bartlett nao aplicavel.\n";
        res.formatted_report = oss.str();
        return res;
    }

    if (any_zero) {
        // One or more groups have zero variance while others have positive variance
        res.statistic = 1e99;
        res.df = k - 1;
        res.p_value = 0.0;
        res.significance = "**";
        std::ostringstream oss;
        oss << "=========================================================================================\n";
        oss << "                   TESTE DE BARTLETT (HOMOGENEIDADE DE VARIANCIAS)                       \n";
        oss << "=========================================================================================\n\n";
        oss << "Aviso: Pelo menos um dos tratamentos possui variancia nula (dados identicos),\n";
        oss << "enquanto outros possuem variancia positiva. A estatistica de Bartlett diverge (M -> Inf).\n\n";
        oss << "Qui-Quadrado Calculado = Infinito\n";
        oss << "Graus de liberdade = " << res.df << "\n";
        oss << "p-valor < 0.00001 (**)\n\n";
        oss << "Conclusao: As variancias sao HETEROGENEAS (heterocedasticidade extrema, p < 0.01).\n";
        res.formatted_report = oss.str();
        return res;
    }

    double s2_pooled = ss_pooled / df_pooled;
    double log_s2_pooled = std::log(s2_pooled);

    double sum_df_log_s2 = 0.0;
    double sum_inv_df = 0.0;

    for (int i = 0; i < k; ++i) {
        sum_df_log_s2 += df_i[i] * std::log(variances[i]);
        sum_inv_df += 1.0 / df_i[i];
    }

    double M = df_pooled * log_s2_pooled - sum_df_log_s2;
    double C = 1.0 + (1.0 / (3.0 * (k - 1))) * (sum_inv_df - (1.0 / df_pooled));
    double chi_sq = (C > 0.0) ? (M / C) : M;

    res.statistic = chi_sq;
    res.df = k - 1;
    res.p_value = chi_square_p_value(chi_sq, res.df);
    res.significance = significance_code(res.p_value);

    std::ostringstream oss;
    oss << "=========================================================================================\n";
    oss << "                   TESTE DE BARTLETT (HOMOGENEIDADE DE VARIANCIAS)                       \n";
    oss << "=========================================================================================\n\n";
    oss << "Variancia Combinada (Pooled) = " << std::fixed << std::setprecision(4) << s2_pooled << "\n";
    oss << "Estatistica M = " << std::fixed << std::setprecision(4) << M << "\n";
    oss << "Fator de Correcao C = " << std::fixed << std::setprecision(5) << C << "\n";
    oss << "Qui-Quadrado Calculado = " << std::fixed << std::setprecision(4) << chi_sq << "\n";
    oss << "Graus de liberdade = " << res.df << "\n";
    oss << "p-valor = " << std::fixed << std::setprecision(5) << res.p_value
        << " (" << res.significance << ")\n\n";

    if (res.p_value >= 0.05) {
        oss << "Conclusao: Nao ha evidencia de heterogeneidade de variancias (p >= 0.05);\n";
        oss << "           a pressuposicao de homocedasticidade da ANOVA pode ser mantida.\n";
    } else {
        oss << "Conclusao: As variancias sao HETEROGENEAS (heterocedasticidade detectada, p < 0.05).\n";
    }
    res.formatted_report = oss.str();

    return res;
}

} // namespace core
} // namespace datavance
