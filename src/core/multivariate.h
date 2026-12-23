#pragma once

#include <string>
#include <vector>

namespace datavance {
namespace core {

struct PcaResult {
    int n_obs = 0;
    int n_vars = 0;
    std::vector<std::string> var_names;

    std::vector<std::vector<double>> correlation_matrix;
    std::vector<double> eigenvalues;
    std::vector<double> variance_explained_percent;
    std::vector<double> cumulative_variance_percent;
    std::vector<std::vector<double>> eigenvectors; // columns are eigenvectors
    std::vector<std::vector<double>> loadings;     // correlation with original variables
    std::vector<std::vector<double>> scores;       // observation scores (n_obs x n_vars)

    std::string formatted_report;
};

struct AhpResult {
    int n_criteria = 0;
    std::vector<std::string> criteria_names;
    std::vector<std::vector<double>> comparison_matrix;
    std::vector<double> priority_vector;
    double lambda_max = 0.0;
    double consistency_index_ci = 0.0;
    double random_index_ri = 0.0;
    double consistency_ratio_cr = 0.0;
    bool is_consistent = false;
    std::string formatted_report;
};

class MultivariateEngine {
public:
    // PCA (Principal Component Analysis / ACP)
    static PcaResult run_pca(const std::vector<std::vector<double>>& data,
                             const std::vector<std::string>& var_names = {},
                             bool use_correlation = true);

    // AHP (Analytic Hierarchy Process)
    static AhpResult run_ahp(const std::vector<std::vector<double>>& matrix,
                             const std::vector<std::string>& criteria_names = {});

    // Jacobi Eigenvalue Solver for symmetric matrices
    static bool jacobi_eigen(std::vector<std::vector<double>> A,
                             std::vector<double>& eigenvalues,
                             std::vector<std::vector<double>>& eigenvectors,
                             int max_rotations = 200);
};

} // namespace core
} // namespace datavance
