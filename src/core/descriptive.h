#pragma once

#include <string>
#include <vector>

namespace datavance {
namespace core {

struct DescriptiveStats {
    int n = 0;
    double sum = 0.0;
    double mean = 0.0;
    double median = 0.0;
    double mode = 0.0;
    bool has_mode = false;
    double min_val = 0.0;
    double max_val = 0.0;
    double range = 0.0;
    double q1 = 0.0;
    double q3 = 0.0;
    double iqr = 0.0;
    double variance = 0.0;
    double std_dev = 0.0;
    double std_error = 0.0;
    double cv_percent = 0.0;
    double skewness = 0.0; // Assimetria Cs
    double kurtosis = 0.0; // Curtose Kk (0 para normal)
    std::string formatted_report;
};

class DescriptiveEngine {
public:
    static DescriptiveStats compute(const std::vector<double>& data, const std::string& variable_name = "Variavel");
};

} // namespace core
} // namespace datavance
