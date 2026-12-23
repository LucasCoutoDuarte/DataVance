#pragma once

#include "i18n.h"
#include "anova.h"
#include <string>
#include <vector>

namespace datavance {
namespace core {

enum class MeanTestType {
    Tukey,
    Duncan,
    ScottKnott,
    Dunnett,
    SNK,
    StudentT,
    Bonferroni,        // t with alpha divided by the number of pairs
    Scheffe,           // F-based; protects every contrast, the most conservative
    GamesHowell,       // unequal variances: each pair uses its own variances and Welch GL (DIC)
    WallerDuncan       // Bayesian k-ratio t (K = 100 ~ 5%, K = 500 ~ 1%)
};

struct MeanComparisonResult {
    MeanTestType test_type;
    std::string test_name;
    double alpha;            // 0.05 ou 0.01
    double dms_value;        // DMS (para Tukey, Dunnett, Student t)
    std::vector<double> dms_vector; // DMS por amplitude (para Duncan, SNK)
    std::vector<TreatmentMean> ranked_means;
    std::string formatted_output;
};

class MeanTestEngine {
public:
    // Run selected test on ANOVA result
    static MeanComparisonResult run_test(MeanTestType type,
                                         AnovaResult& anova_res,
                                         double alpha = 0.05,
                                         int control_idx = 0); // For Dunnett (0-based)

    // Assign multiple comparison letters ('a', 'b', 'c', 'ab', etc.)
    static void assign_letters(std::vector<TreatmentMean>& ordered_means,
                               const std::vector<std::vector<bool>>& diff_matrix,
                               bool upper_case = false);

private:
    static MeanComparisonResult run_tukey(const AnovaResult& anova_res, double alpha);
    static MeanComparisonResult run_duncan(const AnovaResult& anova_res, double alpha);
    static MeanComparisonResult run_scott_knott(const AnovaResult& anova_res, double alpha);
    static MeanComparisonResult run_dunnett(const AnovaResult& anova_res, double alpha, int control_idx);
    static MeanComparisonResult run_snk(const AnovaResult& anova_res, double alpha);
    static MeanComparisonResult run_student_t(const AnovaResult& anova_res, double alpha);
    static MeanComparisonResult run_bonferroni(const AnovaResult& anova_res, double alpha);
    static MeanComparisonResult run_scheffe(const AnovaResult& anova_res, double alpha);
    static MeanComparisonResult run_games_howell(const AnovaResult& anova_res, double alpha);
    static MeanComparisonResult run_waller_duncan(const AnovaResult& anova_res, double alpha);
public:
    // Waller-Duncan critical t for k-ratio K, q = GL de tratamentos, f = GL do residuo, F = F de tratamentos
    static double waller_critical_t(double K, double q, double f, double F);
};

} // namespace core
} // namespace datavance
