#pragma once

#include <string>
#include <vector>

namespace datavance {
namespace core {

struct NormalityResult {
    bool ok = true;           // false: test not applicable to these data
    std::string test_name;
    double statistic = 0.0;
    std::string stat_name;
    double p_value = 0.0;
    std::string conclusion;
    std::string formatted_report;
};

class NormalityEngine {
public:
    // Teste de Shapiro-Wilk (W) - Algoritmo Royston AS 181
    static NormalityResult run_shapiro_wilk(const std::vector<double>& data);

    // Teste de Kolmogorov-Smirnov (D)
    static NormalityResult run_kolmogorov_smirnov(const std::vector<double>& data);
};

} // namespace core
} // namespace datavance
