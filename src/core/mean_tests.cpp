#include "mean_tests.h"
#include "distributions.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <numeric>
#include <limits>
#include <sstream>

namespace datavance {
namespace core {

using namespace math;

constexpr double PI = 3.14159265358979323846;

// a..z, then a1..z1, a2.. (avoids non-letter characters when there are more than 26 groups)
static std::string group_letter(int idx, bool upper_case) {
    char base = upper_case ? 'A' : 'a';
    std::string s(1, (char)(base + idx % 26));
    if (idx >= 26) s += std::to_string(idx / 26);
    return s;
}

// Maximal cliques letter assignment for pairwise multiple comparisons
void MeanTestEngine::assign_letters(std::vector<TreatmentMean>& ordered_means,
                                    const std::vector<std::vector<bool>>& diff_matrix,
                                    bool upper_case) {
    int k = (int)ordered_means.size();
    if (k == 0) return;
    for (auto& tm : ordered_means) {
        if (upper_case) tm.group_1.clear();
        else tm.group_5.clear();
    }
    if (k == 1) {
        if (upper_case) ordered_means[0].group_1 = "A";
        else ordered_means[0].group_5 = "a";
        return;
    }

    // Find all maximal non-significant subsets (cliques in non-difference graph)
    std::vector<std::vector<int>> cliques;
    for (int i = 0; i < k; ++i) {
        for (int j = i; j < k; ++j) {
            // Check if subset {i..j} has no significant differences
            bool homogeneous = true;
            for (int u = i; u <= j && homogeneous; ++u) {
                for (int v = u + 1; v <= j && homogeneous; ++v) {
                    if (diff_matrix[u][v]) homogeneous = false;
                }
            }
            if (homogeneous) {
                // Check if it's maximal (cannot be extended to left or right)
                bool can_extend_left = (i > 0);
                if (can_extend_left) {
                    for (int u = i; u <= j; ++u) {
                        if (diff_matrix[i - 1][u]) { can_extend_left = false; break; }
                    }
                }
                bool can_extend_right = (j < k - 1);
                if (can_extend_right) {
                    for (int u = i; u <= j; ++u) {
                        if (diff_matrix[u][j + 1]) { can_extend_right = false; break; }
                    }
                }
                if (!can_extend_left && !can_extend_right) {
                    std::vector<int> clique;
                    for (int u = i; u <= j; ++u) clique.push_back(u);
                    // Avoid duplicates
                    if (std::find(cliques.begin(), cliques.end(), clique) == cliques.end()) {
                        cliques.push_back(clique);
                    }
                }
            }
        }
    }

    // Sort cliques by the mean of their first element (descending)
    std::sort(cliques.begin(), cliques.end(), [&](const std::vector<int>& c1, const std::vector<int>& c2) {
        return c1[0] < c2[0];
    });

    // Assign letters ('a', 'b', 'c', ...) to each clique
    for (int idx = 0; idx < (int)cliques.size(); ++idx) {
        std::string letter = group_letter(idx, upper_case);
        for (int member : cliques[idx]) {
            if (upper_case) {
                ordered_means[member].group_1 += letter;
            } else {
                ordered_means[member].group_5 += letter;
            }
        }
    }
}

MeanComparisonResult MeanTestEngine::run_tukey(const AnovaResult& anova_res, double alpha) {
    MeanComparisonResult res;
    res.test_type = MeanTestType::Tukey;
    res.test_name = "Teste de Tukey";
    res.alpha = alpha;

    int k = (int)anova_res.treatment_means.size();
    if (k < 2 || anova_res.df_error <= 0 || anova_res.ms_error <= 0.0) return res;

    // Harmonic mean of replications
    double sum_inv_r = 0.0;
    for (int i = 0; i < k; ++i) {
        sum_inv_r += (anova_res.treatment_means[i].n > 0) ? (1.0 / anova_res.treatment_means[i].n) : 1.0;
    }
    double r_bar = k / sum_inv_r;

    double q_crit = studentized_range_inv_cdf(1.0 - alpha, k, anova_res.df_error);
    double dms = q_crit * std::sqrt(anova_res.ms_error / r_bar);
    res.dms_value = dms;

    res.ranked_means = anova_res.treatment_means;
    std::sort(res.ranked_means.begin(), res.ranked_means.end(), [](const TreatmentMean& a, const TreatmentMean& b) {
        return a.mean > b.mean;
    });

    std::vector<std::vector<bool>> diff_matrix(k, std::vector<bool>(k, false));
    for (int i = 0; i < k; ++i) {
        for (int j = i + 1; j < k; ++j) {
            double diff = std::abs(res.ranked_means[i].mean - res.ranked_means[j].mean);
            // Tukey-Kramer adjustment if unequal n
            double pair_dms = dms;
            if (res.ranked_means[i].n != res.ranked_means[j].n) {
                double se_pair = std::sqrt(0.5 * anova_res.ms_error * (1.0 / res.ranked_means[i].n + 1.0 / res.ranked_means[j].n));
                pair_dms = q_crit * se_pair;
            }
            if (diff >= pair_dms) {
                diff_matrix[i][j] = true;
                diff_matrix[j][i] = true;
            }
        }
    }

    assign_letters(res.ranked_means, diff_matrix, alpha < 0.03);

    std::ostringstream oss;
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "                          TESTE DE TUKEY (" << (alpha * 100.0) << "% DE PROBABILIDADE)                         \n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "Diferenca Minima Significativa (DMS) = " << std::fixed << std::setprecision(4) << dms << "\n";
    oss << "q critico = " << std::fixed << std::setprecision(4) << q_crit << " (GL Residuo = " << anova_res.df_error << ")\n\n";
    oss << std::left << std::setw(6) << "Ordem"
        << std::setw(28) << "Tratamento"
        << std::right << std::setw(12) << "Media"
        << std::setw(10) << "Classif." << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    for (int i = 0; i < k; ++i) {
        oss << std::left << std::setw(6) << (i + 1)
            << std::setw(28) << res.ranked_means[i].label
            << std::right << std::setw(12) << std::fixed << std::setprecision(4) << res.ranked_means[i].mean
            << "   " << std::left << std::setw(6) << (alpha < 0.03 ? res.ranked_means[i].group_1 : res.ranked_means[i].group_5) << "\n";
    }
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "Medias seguidas pela mesma letra nao diferem estatisticamente entre si pelo teste de Tukey.\n";
    res.formatted_output = oss.str();

    return res;
}

MeanComparisonResult MeanTestEngine::run_duncan(const AnovaResult& anova_res, double alpha) {
    MeanComparisonResult res;
    res.test_type = MeanTestType::Duncan;
    res.test_name = "Teste de Duncan";
    res.alpha = alpha;

    int k = (int)anova_res.treatment_means.size();
    if (k < 2 || anova_res.df_error <= 0 || anova_res.ms_error <= 0.0) return res;

    double sum_inv_r = 0.0;
    for (int i = 0; i < k; ++i) {
        sum_inv_r += (anova_res.treatment_means[i].n > 0) ? (1.0 / anova_res.treatment_means[i].n) : 1.0;
    }
    double r_bar = k / sum_inv_r;
    double se = std::sqrt(anova_res.ms_error / r_bar);

    res.ranked_means = anova_res.treatment_means;
    std::sort(res.ranked_means.begin(), res.ranked_means.end(), [](const TreatmentMean& a, const TreatmentMean& b) {
        return a.mean > b.mean;
    });

    res.dms_vector.resize(k + 1, 0.0);
    for (int p = 2; p <= k; ++p) {
        double duncan_crit = duncan_critical_value(alpha, p, anova_res.df_error);
        res.dms_vector[p] = duncan_crit * se;
    }
    res.dms_value = res.dms_vector[2];

    std::vector<std::vector<bool>> diff_matrix(k, std::vector<bool>(k, false));
    std::vector<std::vector<bool>> protected_range(k, std::vector<bool>(k, false));

    for (int span = k; span >= 2; --span) {
        for (int i = 0; i <= k - span; ++i) {
            int j = i + span - 1;
            if (protected_range[i][j]) {
                continue;
            }
            double diff = std::abs(res.ranked_means[i].mean - res.ranked_means[j].mean);
            if (diff >= res.dms_vector[span]) {
                diff_matrix[i][j] = true;
                diff_matrix[j][i] = true;
            } else {
                for (int u = i; u <= j; ++u) {
                    for (int v = u + 1; v <= j; ++v) {
                        protected_range[u][v] = true;
                    }
                }
            }
        }
    }

    assign_letters(res.ranked_means, diff_matrix, alpha < 0.03);

    std::ostringstream oss;
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "                          TESTE DE DUNCAN (" << (alpha * 100.0) << "% DE PROBABILIDADE)                        \n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "Valores de DMS por amplitude de medias:\n";
    for (int p = 2; p <= k; ++p) {
        oss << "  p = " << p << " -> DMS = " << std::fixed << std::setprecision(4) << res.dms_vector[p] << "\n";
    }
    oss << "\n";
    oss << std::left << std::setw(6) << "Ordem"
        << std::setw(28) << "Tratamento"
        << std::right << std::setw(12) << "Media"
        << std::setw(10) << "Classif." << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    for (int i = 0; i < k; ++i) {
        oss << std::left << std::setw(6) << (i + 1)
            << std::setw(28) << res.ranked_means[i].label
            << std::right << std::setw(12) << std::fixed << std::setprecision(4) << res.ranked_means[i].mean
            << "   " << std::left << std::setw(6) << (alpha < 0.03 ? res.ranked_means[i].group_1 : res.ranked_means[i].group_5) << "\n";
    }
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "Medias seguidas pela mesma letra nao diferem estatisticamente entre si pelo teste de Duncan.\n";
    res.formatted_output = oss.str();

    return res;
}

// Scott-Knott clustering recursive partition
static void partition_scott_knott(std::vector<TreatmentMean>& cluster,
                                  double s2_mean,
                                  double df_error,
                                  double alpha,
                                  std::vector<std::vector<TreatmentMean>>& final_clusters) {
    int m = (int)cluster.size();
    if (m <= 1) {
        final_clusters.push_back(cluster);
        return;
    }

    // Sort ascending for partition search
    std::sort(cluster.begin(), cluster.end(), [](const TreatmentMean& a, const TreatmentMean& b) {
        return a.mean < b.mean;
    });

    int best_j = -1;
    double max_b0 = -1.0;

    for (int j = 1; j < m; ++j) {
        // G1: 0 .. j-1 (size j), G2: j .. m-1 (size m-j)
        double sum1 = 0.0, sum2 = 0.0;
        for (int i = 0; i < j; ++i) sum1 += cluster[i].mean;
        for (int i = j; i < m; ++i) sum2 += cluster[i].mean;
        double mean1 = sum1 / j;
        double mean2 = sum2 / (m - j);

        double b0 = ((double)j * (m - j) / m) * (mean1 - mean2) * (mean1 - mean2);
        if (b0 > max_b0) {
            max_b0 = b0;
            best_j = j;
        }
    }

    // Maximum-likelihood estimate of sigma0^2 (Scott & Knott, 1974):
    // [sum (y_i - y_bar)^2 + v * s2_mean] / (m + v), where s2_mean = QMRes / r
    double cl_mean = 0.0;
    for (const auto& tm : cluster) cl_mean += tm.mean;
    cl_mean /= m;
    double ss_means = 0.0;
    for (const auto& tm : cluster) ss_means += (tm.mean - cl_mean) * (tm.mean - cl_mean);
    double s0_sq = (ss_means + df_error * s2_mean) / (m + df_error);
    if (s0_sq <= 0.0) {
        final_clusters.push_back(cluster);
        return;
    }

    // Test statistic lambda_0
    double lambda_0 = (PI / (2.0 * (PI - 2.0))) * (max_b0 / s0_sq);
    double df_sk = (double)m / (PI - 2.0); // df ~ m / 1.1416
    double chi_crit = chi_square_inv_cdf(1.0 - alpha, df_sk);

    if (lambda_0 > chi_crit && best_j > 0) {
        // Significant partition -> split and recurse
        std::vector<TreatmentMean> g1(cluster.begin(), cluster.begin() + best_j);
        std::vector<TreatmentMean> g2(cluster.begin() + best_j, cluster.end());
        partition_scott_knott(g1, s2_mean, df_error, alpha, final_clusters);
        partition_scott_knott(g2, s2_mean, df_error, alpha, final_clusters);
    } else {
        // Homogeneous cluster
        final_clusters.push_back(cluster);
    }
}

MeanComparisonResult MeanTestEngine::run_scott_knott(const AnovaResult& anova_res, double alpha) {
    MeanComparisonResult res;
    res.test_type = MeanTestType::ScottKnott;
    res.test_name = "Teste de Scott-Knott";
    res.alpha = alpha;

    int k = (int)anova_res.treatment_means.size();
    if (k < 2 || anova_res.df_error <= 0 || anova_res.ms_error <= 0.0) return res;

    double sum_inv_r = 0.0;
    for (int i = 0; i < k; ++i) {
        sum_inv_r += (anova_res.treatment_means[i].n > 0) ? (1.0 / anova_res.treatment_means[i].n) : 1.0;
    }
    double r_bar = k / sum_inv_r;
    double s2_mean = anova_res.ms_error / r_bar;

    std::vector<TreatmentMean> all_trats = anova_res.treatment_means;
    std::vector<std::vector<TreatmentMean>> clusters;
    partition_scott_knott(all_trats, s2_mean, (double)anova_res.df_error, alpha, clusters);

    // Sort clusters by average mean descending
    std::sort(clusters.begin(), clusters.end(), [](const std::vector<TreatmentMean>& c1, const std::vector<TreatmentMean>& c2) {
        double m1 = 0.0, m2 = 0.0;
        for (const auto& tm : c1) m1 += tm.mean;
        for (const auto& tm : c2) m2 += tm.mean;
        return (m1 / c1.size()) > (m2 / c2.size());
    });

    res.ranked_means.clear();
    for (int c_idx = 0; c_idx < (int)clusters.size(); ++c_idx) {
        std::string letter = group_letter(c_idx, alpha < 0.03);
        // Sort treatments within cluster descending
        std::sort(clusters[c_idx].begin(), clusters[c_idx].end(), [](const TreatmentMean& a, const TreatmentMean& b) {
            return a.mean > b.mean;
        });
        for (auto& tm : clusters[c_idx]) {
            if (alpha < 0.03) tm.group_1 = letter;
            else tm.group_5 = letter;
            res.ranked_means.push_back(tm);
        }
    }

    std::ostringstream oss;
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "                       TESTE DE SCOTT-KNOTT (" << (alpha * 100.0) << "% DE PROBABILIDADE)                      \n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "Total de grupos homogeneos identificados = " << clusters.size() << "\n\n";
    oss << std::left << std::setw(6) << "Ordem"
        << std::setw(28) << "Tratamento"
        << std::right << std::setw(12) << "Media"
        << std::setw(10) << "Grupo" << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    for (int i = 0; i < (int)res.ranked_means.size(); ++i) {
        oss << std::left << std::setw(6) << (i + 1)
            << std::setw(28) << res.ranked_means[i].label
            << std::right << std::setw(12) << std::fixed << std::setprecision(4) << res.ranked_means[i].mean
            << "   " << std::left << std::setw(6) << (alpha < 0.03 ? res.ranked_means[i].group_1 : res.ranked_means[i].group_5) << "\n";
    }
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "O teste de Scott-Knott agrupa as medias em conjuntos homogeneos disjuntos (sem sobreposicao).\n";
    oss << "Medias pertencentes ao mesmo grupo (mesma letra) nao diferem entre si.\n";
    res.formatted_output = oss.str();

    return res;
}

MeanComparisonResult MeanTestEngine::run_dunnett(const AnovaResult& anova_res, double alpha, int control_idx) {
    MeanComparisonResult res;
    res.test_type = MeanTestType::Dunnett;
    res.test_name = "Teste de Dunnett";
    res.alpha = alpha;

    int k = (int)anova_res.treatment_means.size();
    if (k < 2 || control_idx < 0 || control_idx >= k || anova_res.df_error <= 0 || anova_res.ms_error <= 0.0) return res;

    double sum_inv_r = 0.0;
    for (int i = 0; i < k; ++i) {
        sum_inv_r += (anova_res.treatment_means[i].n > 0) ? (1.0 / anova_res.treatment_means[i].n) : 1.0;
    }
    double r_bar = k / sum_inv_r;

    double d_crit = dunnett_critical_value(alpha, k - 1, anova_res.df_error);
    double dms = d_crit * std::sqrt(2.0 * anova_res.ms_error / r_bar);
    res.dms_value = dms;
    int control_n = anova_res.treatment_means[control_idx].n > 0 ? anova_res.treatment_means[control_idx].n : 1;

    res.ranked_means = anova_res.treatment_means;
    double control_mean = anova_res.treatment_means[control_idx].mean;
    std::string control_name = anova_res.treatment_means[control_idx].label;

    for (auto& tm : res.ranked_means) {
        if (tm.id == anova_res.treatment_means[control_idx].id) {
            tm.group_5 = "[Testemunha]";
            tm.group_1 = "[Testemunha]";
        } else {
            double diff = tm.mean - control_mean;
            int ni = tm.n > 0 ? tm.n : 1;
            double pair_dms = d_crit * std::sqrt(anova_res.ms_error * (1.0 / ni + 1.0 / control_n));
            if (ni == control_n) pair_dms = dms;
            if (diff >= pair_dms) {
                tm.group_5 = "+ (Superior)";
                tm.group_1 = "+ (Superior)";
            } else if (-diff >= pair_dms) {
                tm.group_5 = "- (Inferior)";
                tm.group_1 = "- (Inferior)";
            } else {
                tm.group_5 = "ns (Igual)";
                tm.group_1 = "ns (Igual)";
            }
        }
    }

    std::ostringstream oss;
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "                         TESTE DE DUNNETT (" << (alpha * 100.0) << "% DE PROBABILIDADE)                        \n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "Tratamento Testemunha (Controle): " << control_name << " (Media = " << std::fixed << std::setprecision(4) << control_mean << ")\n";
    oss << "Valor critico de Dunnett (bilateral, " << (k - 1) << " comparacoes, GL = " << anova_res.df_error
        << ") = " << std::fixed << std::setprecision(4) << d_crit << "\n";
    oss << "Diferenca Minima Significativa (DMS de Dunnett) = " << std::fixed << std::setprecision(4) << dms << "\n\n";
    oss << std::left << std::setw(6) << "ID"
        << std::setw(28) << "Tratamento"
        << std::right << std::setw(12) << "Media"
        << std::setw(12) << "Diferenca"
        << std::setw(11) << "p ajust."
        << "   " << std::left << "Comparacao" << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    for (const auto& tm : res.ranked_means) {
        double diff = tm.mean - control_mean;
        oss << std::left << std::setw(6) << tm.id
            << std::setw(28) << tm.label
            << std::right << std::setw(12) << std::fixed << std::setprecision(4) << tm.mean
            << std::setw(12) << std::fixed << std::setprecision(4) << diff;
        if (tm.id == anova_res.treatment_means[control_idx].id) {
            oss << std::setw(11) << "-";
        } else {
            int ni = tm.n > 0 ? tm.n : 1;
            double se = std::sqrt(anova_res.ms_error * (1.0 / ni + 1.0 / control_n));
            double tval = se > 0.0 ? std::abs(diff) / se : 0.0;
            double p_adj = 1.0 - dunnett_cdf(tval, k - 1, anova_res.df_error, true);
            if (p_adj < 0.0) p_adj = 0.0;
            if (p_adj < 0.0001) oss << std::setw(11) << "<0.0001";
            else oss << std::setw(11) << std::fixed << std::setprecision(4) << p_adj;
        }
        oss << "   " << std::left << tm.group_5 << "\n";
    }
    oss << "-----------------------------------------------------------------------------------------\n";
    std::string a_txt = (alpha < 0.03) ? "0.01" : "0.05";
    oss << "+ : Media significativamente SUPERIOR a testemunha (p < " << a_txt << ")\n";
    oss << "- : Media significativamente INFERIOR a testemunha (p < " << a_txt << ")\n";
    oss << "ns: Media NAO DIFERE estatisticamente da testemunha (p >= " << a_txt << ")\n";
    oss << "p ajust. = p-valor ajustado pela distribuicao de Dunnett (multivariada t, rho = 0.5).\n";
    res.formatted_output = oss.str();

    return res;
}

MeanComparisonResult MeanTestEngine::run_snk(const AnovaResult& anova_res, double alpha) {
    MeanComparisonResult res;
    res.test_type = MeanTestType::SNK;
    res.test_name = "Teste SNK (Student-Newman-Keuls)";
    res.alpha = alpha;

    int k = (int)anova_res.treatment_means.size();
    if (k < 2 || anova_res.df_error <= 0 || anova_res.ms_error <= 0.0) return res;

    double sum_inv_r = 0.0;
    for (int i = 0; i < k; ++i) {
        sum_inv_r += (anova_res.treatment_means[i].n > 0) ? (1.0 / anova_res.treatment_means[i].n) : 1.0;
    }
    double r_bar = k / sum_inv_r;
    double se = std::sqrt(anova_res.ms_error / r_bar);

    res.ranked_means = anova_res.treatment_means;
    std::sort(res.ranked_means.begin(), res.ranked_means.end(), [](const TreatmentMean& a, const TreatmentMean& b) {
        return a.mean > b.mean;
    });

    res.dms_vector.resize(k + 1, 0.0);
    for (int p = 2; p <= k; ++p) {
        double q_crit = studentized_range_inv_cdf(1.0 - alpha, p, anova_res.df_error);
        res.dms_vector[p] = q_crit * se;
    }
    res.dms_value = res.dms_vector[k];

    std::vector<std::vector<bool>> diff_matrix(k, std::vector<bool>(k, false));
    std::vector<std::vector<bool>> protected_range(k, std::vector<bool>(k, false));

    for (int span = k; span >= 2; --span) {
        for (int i = 0; i <= k - span; ++i) {
            int j = i + span - 1;
            if (protected_range[i][j]) {
                continue;
            }
            double diff = std::abs(res.ranked_means[i].mean - res.ranked_means[j].mean);
            if (diff >= res.dms_vector[span]) {
                diff_matrix[i][j] = true;
                diff_matrix[j][i] = true;
            } else {
                for (int u = i; u <= j; ++u) {
                    for (int v = u + 1; v <= j; ++v) {
                        protected_range[u][v] = true;
                    }
                }
            }
        }
    }

    assign_letters(res.ranked_means, diff_matrix, alpha < 0.03);

    std::ostringstream oss;
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "                          TESTE SNK (" << (alpha * 100.0) << "% DE PROBABILIDADE)                              \n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "Valores de DMS (q x erro padrao) por amplitude:\n";
    for (int p = 2; p <= k; ++p) {
        oss << "  p = " << p << " -> DMS = " << std::fixed << std::setprecision(4) << res.dms_vector[p] << "\n";
    }
    oss << "\n";
    oss << std::left << std::setw(6) << "Ordem"
        << std::setw(28) << "Tratamento"
        << std::right << std::setw(12) << "Media"
        << std::setw(10) << "Classif." << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    for (int i = 0; i < k; ++i) {
        oss << std::left << std::setw(6) << (i + 1)
            << std::setw(28) << res.ranked_means[i].label
            << std::right << std::setw(12) << std::fixed << std::setprecision(4) << res.ranked_means[i].mean
            << "   " << std::left << std::setw(6) << (alpha < 0.03 ? res.ranked_means[i].group_1 : res.ranked_means[i].group_5) << "\n";
    }
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "Medias seguidas pela mesma letra nao diferem estatisticamente entre si pelo teste SNK.\n";
    res.formatted_output = oss.str();

    return res;
}

MeanComparisonResult MeanTestEngine::run_student_t(const AnovaResult& anova_res, double alpha) {
    MeanComparisonResult res;
    res.test_type = MeanTestType::StudentT;
    res.test_name = "Teste t de Student (DMS - Fisher LSD)";
    res.alpha = alpha;

    int k = (int)anova_res.treatment_means.size();
    if (k < 2 || anova_res.df_error <= 0 || anova_res.ms_error <= 0.0) return res;

    double sum_inv_r = 0.0;
    for (int i = 0; i < k; ++i) {
        sum_inv_r += (anova_res.treatment_means[i].n > 0) ? (1.0 / anova_res.treatment_means[i].n) : 1.0;
    }
    double r_bar = k / sum_inv_r;

    double t_crit = student_t_inv_cdf(1.0 - alpha * 0.5, anova_res.df_error);
    double dms = t_crit * std::sqrt(2.0 * anova_res.ms_error / r_bar);
    res.dms_value = dms;

    res.ranked_means = anova_res.treatment_means;
    std::sort(res.ranked_means.begin(), res.ranked_means.end(), [](const TreatmentMean& a, const TreatmentMean& b) {
        return a.mean > b.mean;
    });

    std::vector<std::vector<bool>> diff_matrix(k, std::vector<bool>(k, false));
    for (int i = 0; i < k; ++i) {
        for (int j = i + 1; j < k; ++j) {
            double diff = std::abs(res.ranked_means[i].mean - res.ranked_means[j].mean);
            double pair_dms = dms;
            if (res.ranked_means[i].n != res.ranked_means[j].n) {
                pair_dms = t_crit * std::sqrt(anova_res.ms_error * (1.0 / res.ranked_means[i].n + 1.0 / res.ranked_means[j].n));
            }
            if (diff >= pair_dms) {
                diff_matrix[i][j] = true;
                diff_matrix[j][i] = true;
            }
        }
    }

    assign_letters(res.ranked_means, diff_matrix, alpha < 0.03);

    std::ostringstream oss;
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "                      TESTE t DE STUDENT (" << (alpha * 100.0) << "% DE PROBABILIDADE)                         \n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "Diferenca Minima Significativa (DMS t) = " << std::fixed << std::setprecision(4) << dms << "\n";
    oss << "t critico = " << std::fixed << std::setprecision(4) << t_crit << " (GL Residuo = " << anova_res.df_error << ")\n\n";
    oss << std::left << std::setw(6) << "Ordem"
        << std::setw(28) << "Tratamento"
        << std::right << std::setw(12) << "Media"
        << std::setw(10) << "Classif." << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    for (int i = 0; i < k; ++i) {
        oss << std::left << std::setw(6) << (i + 1)
            << std::setw(28) << res.ranked_means[i].label
            << std::right << std::setw(12) << std::fixed << std::setprecision(4) << res.ranked_means[i].mean
            << "   " << std::left << std::setw(6) << (alpha < 0.03 ? res.ranked_means[i].group_1 : res.ranked_means[i].group_5) << "\n";
    }
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "Medias seguidas pela mesma letra nao diferem estatisticamente entre si pelo teste t.\n";
    res.formatted_output = oss.str();

    return res;
}

// =============================================================
// Pairwise tests sharing one layout: Bonferroni, Scheffe, Games-Howell, Waller-Duncan
// =============================================================
namespace {
struct PairwiseSpec {
    std::string title;                     // e.g. "TESTE DE BONFERRONI (5% DE PROBABILIDADE)"
    std::string header;                    // lines printed before the table
    std::string footer;                    // test name in "pelo teste de ..."
};

std::string rank_table(const std::vector<TreatmentMean>& ranked, bool upper) {
    std::ostringstream oss;
    oss << std::left << std::setw(6) << "Ordem" << std::setw(28) << "Tratamento" << std::right << std::setw(12) << "Media"
        << std::setw(10) << "Classif." << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    for (size_t i = 0; i < ranked.size(); ++i)
        oss << std::left << std::setw(6) << (i + 1) << std::setw(28) << ranked[i].label << std::right << std::setw(12) << std::fixed
            << std::setprecision(4) << ranked[i].mean << "   " << std::left << std::setw(6) << (upper ? ranked[i].group_1 : ranked[i].group_5) << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    return oss.str();
}

std::vector<TreatmentMean> ranked_copy(const AnovaResult& a) {
    std::vector<TreatmentMean> r = a.treatment_means;
    std::stable_sort(r.begin(), r.end(), [](const TreatmentMean& x, const TreatmentMean& y) { return x.mean > y.mean; });
    return r;
}

double harmonic_reps(const std::vector<TreatmentMean>& tm) {
    double s = 0.0;
    for (const auto& m : tm) s += m.n > 0 ? 1.0 / m.n : 1.0;
    return tm.size() / s;
}

std::string centered(const std::string& s) {
    int pad = std::max(0, (89 - (int)s.size()) / 2);
    return std::string(pad, ' ') + s;
}
} // namespace

MeanComparisonResult MeanTestEngine::run_bonferroni(const AnovaResult& a, double alpha) {
    MeanComparisonResult res;
    res.test_type = MeanTestType::Bonferroni; res.test_name = "Teste de Bonferroni"; res.alpha = alpha;
    int k = (int)a.treatment_means.size();
    if (k < 2 || a.df_error <= 0 || a.ms_error <= 0.0) return res;
    int m = k * (k - 1) / 2;
    double t_crit = student_t_inv_cdf(1.0 - alpha / (2.0 * m), a.df_error);
    double rb = harmonic_reps(a.treatment_means);
    res.dms_value = t_crit * std::sqrt(2.0 * a.ms_error / rb);
    res.ranked_means = ranked_copy(a);
    std::vector<std::vector<bool>> d(k, std::vector<bool>(k, false));
    for (int i = 0; i < k; ++i)
        for (int j = i + 1; j < k; ++j) {
            const auto& x = res.ranked_means[i]; const auto& y = res.ranked_means[j];
            double se = std::sqrt(a.ms_error * (1.0 / x.n + 1.0 / y.n));
            double p = std::min(1.0, m * student_t_p_value(std::abs(x.mean - y.mean) / se, a.df_error, true));
            d[i][j] = d[j][i] = p < alpha;
        }
    bool up = alpha < 0.03;
    assign_letters(res.ranked_means, d, up);
    std::ostringstream o;
    o << std::string(89, '-') << "\n" << centered("TESTE DE BONFERRONI (" + std::to_string((int)std::round(alpha * 100)) + "% DE PROBABILIDADE)") << "\n"
      << std::string(89, '-') << "\n" << std::fixed << std::setprecision(4)
      << "Comparacoes entre pares: " << m << " (alpha de cada comparacao = " << std::setprecision(6) << alpha / m << ")\n" << std::setprecision(4)
      << "Diferenca Minima Significativa (DMS) = " << res.dms_value << "\n"
      << "t critico = " << t_crit << " (GL Residuo = " << a.df_error << ")\n\n"
      << rank_table(res.ranked_means, up)
      << "Medias seguidas pela mesma letra nao diferem estatisticamente entre si pelo teste de Bonferroni.\n";
    res.formatted_output = o.str();
    return res;
}

MeanComparisonResult MeanTestEngine::run_scheffe(const AnovaResult& a, double alpha) {
    MeanComparisonResult res;
    res.test_type = MeanTestType::Scheffe; res.test_name = "Teste de Scheffe"; res.alpha = alpha;
    int k = (int)a.treatment_means.size();
    if (k < 2 || a.df_error <= 0 || a.ms_error <= 0.0) return res;
    double f_crit = f_inv_cdf(1.0 - alpha, k - 1, a.df_error);
    double s_crit = std::sqrt((k - 1) * f_crit);
    double rb = harmonic_reps(a.treatment_means);
    res.dms_value = s_crit * std::sqrt(2.0 * a.ms_error / rb);
    res.ranked_means = ranked_copy(a);
    std::vector<std::vector<bool>> d(k, std::vector<bool>(k, false));
    for (int i = 0; i < k; ++i)
        for (int j = i + 1; j < k; ++j) {
            const auto& x = res.ranked_means[i]; const auto& y = res.ranked_means[j];
            double diff = x.mean - y.mean;
            double fv = diff * diff / ((k - 1) * a.ms_error * (1.0 / x.n + 1.0 / y.n));
            d[i][j] = d[j][i] = f_p_value(fv, k - 1, a.df_error) < alpha;
        }
    bool up = alpha < 0.03;
    assign_letters(res.ranked_means, d, up);
    std::ostringstream o;
    o << std::string(89, '-') << "\n" << centered("TESTE DE SCHEFFE (" + std::to_string((int)std::round(alpha * 100)) + "% DE PROBABILIDADE)") << "\n"
      << std::string(89, '-') << "\n" << std::fixed << std::setprecision(4)
      << "Diferenca Minima Significativa (DMS) = " << res.dms_value << "\n"
      << "F critico = " << f_crit << " (GL " << k - 1 << " e " << a.df_error << ");  S = raiz((t-1) F) = " << s_crit << "\n\n"
      << rank_table(res.ranked_means, up)
      << "Medias seguidas pela mesma letra nao diferem estatisticamente entre si pelo teste de Scheffe.\n"
      << "O Scheffe protege qualquer contraste, por isso e o mais conservador para comparar pares.\n";
    res.formatted_output = o.str();
    return res;
}

MeanComparisonResult MeanTestEngine::run_games_howell(const AnovaResult& a, double alpha) {
    MeanComparisonResult res;
    res.test_type = MeanTestType::GamesHowell; res.test_name = "Teste de Games-Howell"; res.alpha = alpha;
    int k = (int)a.treatment_means.size();
    if (k < 2) return res;
    for (const auto& m : a.treatment_means)
        if (m.n < 2 || !(m.std_dev > 0.0)) {
            res.formatted_output = "Games-Howell: cada tratamento precisa de pelo menos 2 repeticoes e variancia maior que zero.\n"
                                   "Ele usa a variancia de cada tratamento; serve para o DIC (sem blocos).\n";
            return res;
        }
    res.ranked_means = ranked_copy(a);
    std::vector<std::vector<bool>> d(k, std::vector<bool>(k, false));
    std::ostringstream pairs;
    pairs << std::left << std::setw(30) << "Comparacao" << std::right << std::setw(12) << "Diferenca" << std::setw(10) << "GL"
          << std::setw(10) << "q" << std::setw(11) << "p-valor" << "\n" << std::string(89, '-') << "\n";
    for (int i = 0; i < k; ++i)
        for (int j = i + 1; j < k; ++j) {
            const auto& x = res.ranked_means[i]; const auto& y = res.ranked_means[j];
            double vx = x.std_dev * x.std_dev / x.n, vy = y.std_dev * y.std_dev / y.n;
            double df = (vx + vy) * (vx + vy) / (vx * vx / (x.n - 1) + vy * vy / (y.n - 1));
            double diff = x.mean - y.mean;
            double q = std::abs(diff) / std::sqrt((vx + vy) / 2.0);
            double p = studentized_range_p_value(q, k, df);
            d[i][j] = d[j][i] = p < alpha;
            std::ostringstream pv;
            if (p < 0.0001) pv << "<0.0001"; else pv << std::fixed << std::setprecision(4) << p;
            pairs << std::left << std::setw(30) << (x.label + " - " + y.label).substr(0, 29) << std::right << std::fixed << std::setprecision(4)
                  << std::setw(12) << diff << std::setw(10) << std::setprecision(2) << df << std::setw(10) << std::setprecision(4) << q
                  << std::setw(11) << pv.str() << "\n";
        }
    pairs << std::string(89, '-') << "\n";
    bool up = alpha < 0.03;
    assign_letters(res.ranked_means, d, up);
    std::ostringstream o;
    o << std::string(89, '-') << "\n" << centered("TESTE DE GAMES-HOWELL (" + std::to_string((int)std::round(alpha * 100)) + "% DE PROBABILIDADE)") << "\n"
      << std::string(89, '-') << "\n"
      << "Nao supoe variancias iguais: cada par usa as variancias dos dois tratamentos e GL de Welch.\n"
      << "Indicado quando o teste de homogeneidade (Levene/Bartlett) rejeita a igualdade das variancias, no DIC.\n\n"
      << pairs.str() << "\n" << rank_table(res.ranked_means, up)
      << "Medias seguidas pela mesma letra nao diferem estatisticamente entre si pelo teste de Games-Howell.\n";
    res.formatted_output = o.str();
    return res;
}

// Waller-Duncan: solves K = I(t) / I(-t) (agricolae::waller), integrals over x in (1, inf) mapped to s in (0, 1) with x = 1/s^2
double MeanTestEngine::waller_critical_t(double K, double q, double f, double Fc) {
    if (!(Fc > 0.0) || q < 1 || f < 1) return std::numeric_limits<double>::quiet_NaN();
    double nu = q + f;
    auto tpdf = [&](double z) { return std::exp(log_gamma((nu + 1) / 2) - log_gamma(nu / 2) - 0.5 * std::log(nu * PI) - (nu + 1) / 2 * std::log1p(z * z / nu)); };
    auto h = [&](double z) { return ((f + q + z * z) / (f + q - 1)) * tpdf(z) + z * student_t_cdf(z, nu); };
    // log of g(x) scaled to avoid underflow: x^(-(q+3)/2) (f + q Fc / x)^(-(f+q-1)/2)
    auto integrand = [&](double s, double t) {
        if (s <= 0.0) return 0.0;
        double x = 1.0 / (s * s);
        double lg = -(q + 3) / 2 * std::log(x) - (f + q - 1) / 2 * (std::log(f + q * Fc / x) - std::log(f + q * Fc));
        double b = std::sqrt((f + q) * (x - 1) / (f * x + q * Fc));
        return std::sqrt(x - 1) * std::exp(lg) * h(t * b) * 2.0 / (s * s * s);
    };
    auto integral = [&](double t) {
        // composite Gauss-Legendre, 400 panels x 8 points on (0, 1)
        static const double xg[8] = { -0.9602898564975363, -0.7966664774136267, -0.5255324099163290, -0.1834346424956498,
                                       0.1834346424956498, 0.5255324099163290, 0.7966664774136267, 0.9602898564975363 };
        static const double wg[8] = { 0.1012285362903763, 0.2223810344533745, 0.3137066458778873, 0.3626837833783620,
                                       0.3626837833783620, 0.3137066458778873, 0.2223810344533745, 0.1012285362903763 };
        const int P = 400;
        double sum = 0.0;
        for (int p = 0; p < P; ++p) {
            double a0 = (double)p / P, a1 = (double)(p + 1) / P, c = 0.5 * (a0 + a1), r = 0.5 * (a1 - a0);
            for (int g = 0; g < 8; ++g) sum += wg[g] * r * integrand(c + r * xg[g], t);
        }
        return sum;
    };
    auto ratio = [&](double t) { return integral(t) / integral(-t); };
    double lo = 1.0, hi = 20.0;
    if ((ratio(lo) - K) * (ratio(hi) - K) > 0) return ratio(hi) < K ? hi : lo;
    for (int it = 0; it < 60 && hi - lo > 1e-9; ++it) {
        double mid = 0.5 * (lo + hi);
        if ((ratio(lo) - K) * (ratio(mid) - K) <= 0) hi = mid; else lo = mid;
    }
    return 0.5 * (lo + hi);
}

MeanComparisonResult MeanTestEngine::run_waller_duncan(const AnovaResult& a, double alpha) {
    MeanComparisonResult res;
    res.test_type = MeanTestType::WallerDuncan; res.test_name = "Teste de Waller-Duncan"; res.alpha = alpha;
    int k = (int)a.treatment_means.size();
    if (k < 2 || a.df_error <= 0 || a.ms_error <= 0.0) return res;
    double K = alpha < 0.03 ? 500.0 : 100.0;
    double nt = 0.0, sm = 0.0;
    for (const auto& m : a.treatment_means) { nt += m.n; sm += m.n * m.mean; }
    double gm = sm / nt, ss = 0.0;
    for (const auto& m : a.treatment_means) ss += m.n * (m.mean - gm) * (m.mean - gm);
    double Fc = ss / (k - 1) / a.ms_error;
    double t_crit = waller_critical_t(K, k - 1, a.df_error, Fc);
    double rb = harmonic_reps(a.treatment_means);
    res.dms_value = t_crit * std::sqrt(2.0 * a.ms_error / rb);
    res.ranked_means = ranked_copy(a);
    std::vector<std::vector<bool>> d(k, std::vector<bool>(k, false));
    for (int i = 0; i < k; ++i)
        for (int j = i + 1; j < k; ++j) {
            const auto& x = res.ranked_means[i]; const auto& y = res.ranked_means[j];
            d[i][j] = d[j][i] = std::abs(x.mean - y.mean) > t_crit * std::sqrt(a.ms_error * (1.0 / x.n + 1.0 / y.n));
        }
    bool up = alpha < 0.03;
    assign_letters(res.ranked_means, d, up);
    std::ostringstream o;
    o << std::string(89, '-') << "\n" << centered("TESTE DE WALLER-DUNCAN (RAZAO K = " + std::to_string((int)K) + ")") << "\n"
      << std::string(89, '-') << "\n" << std::fixed << std::setprecision(4)
      << "Teste bayesiano: a razao K = " << (int)K << " corresponde a cerca de " << (alpha < 0.03 ? "1" : "5") << "% de probabilidade.\n"
      << "F de tratamentos = " << Fc << " (GL " << k - 1 << " e " << a.df_error << "); com F alto o teste fica mais liberal, com F baixo mais rigoroso.\n"
      << "t de Waller = " << t_crit << ";  Diferenca Minima Significativa (DMS) = " << res.dms_value << "\n\n"
      << rank_table(res.ranked_means, up)
      << "Medias seguidas pela mesma letra nao diferem estatisticamente entre si pelo teste de Waller-Duncan.\n";
    res.formatted_output = o.str();
    return res;
}

MeanComparisonResult MeanTestEngine::run_test(MeanTestType type, AnovaResult& anova_res, double alpha, int control_idx) {
    MeanComparisonResult res;
    switch (type) {
        case MeanTestType::Tukey: res = run_tukey(anova_res, alpha); break;
        case MeanTestType::Duncan: res = run_duncan(anova_res, alpha); break;
        case MeanTestType::ScottKnott: res = run_scott_knott(anova_res, alpha); break;
        case MeanTestType::Dunnett: res = run_dunnett(anova_res, alpha, control_idx); break;
        case MeanTestType::SNK: res = run_snk(anova_res, alpha); break;
        case MeanTestType::StudentT: res = run_student_t(anova_res, alpha); break;
        case MeanTestType::Bonferroni: res = run_bonferroni(anova_res, alpha); break;
        case MeanTestType::Scheffe: res = run_scheffe(anova_res, alpha); break;
        case MeanTestType::GamesHowell: res = run_games_howell(anova_res, alpha); break;
        case MeanTestType::WallerDuncan: res = run_waller_duncan(anova_res, alpha); break;
    }

    // Write back assigned letters to anova_res treatment_means
    for (const auto& ranked : res.ranked_means) {
        for (auto& orig : anova_res.treatment_means) {
            if (orig.id == ranked.id) {
                if (alpha < 0.03) orig.group_1 = ranked.group_1;
                else orig.group_5 = ranked.group_5;
                break;
            }
        }
    }

    return res;
}

} // namespace core
} // namespace datavance
