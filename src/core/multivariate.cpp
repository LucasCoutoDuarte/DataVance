#include "multivariate.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <numeric>
#include <sstream>

namespace datavance {
namespace core {

// Jacobi eigenvalue algorithm for real symmetric matrices
bool MultivariateEngine::jacobi_eigen(std::vector<std::vector<double>> A,
                                     std::vector<double>& eigenvalues,
                                     std::vector<std::vector<double>>& eigenvectors,
                                     int max_rotations) {
    int n = (int)A.size();
    eigenvalues.resize(n);
    eigenvectors.assign(n, std::vector<double>(n, 0.0));
    for (int i = 0; i < n; ++i) eigenvectors[i][i] = 1.0;

    // Classical Jacobi needs O(n^2) rotations per sweep: scale the budget with n
    max_rotations = std::max(max_rotations, 60 * n * n);
    double scale = 0.0;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) scale = std::max(scale, std::abs(A[i][j]));
    double tol = std::max(1e-300, scale * 1e-15);

    for (int iter = 0; iter < max_rotations; ++iter) {
        // Find largest off-diagonal element
        double max_off = 0.0;
        int p = 0, q = 1;
        for (int i = 0; i < n; ++i) {
            for (int j = i + 1; j < n; ++j) {
                if (std::abs(A[i][j]) > max_off) {
                    max_off = std::abs(A[i][j]);
                    p = i;
                    q = j;
                }
            }
        }

        if (max_off < tol) break; // Converged (relative to matrix scale)

        double app = A[p][p];
        double aqq = A[q][q];
        double apq = A[p][q];

        double theta = 0.5 * (aqq - app) / apq;
        double t = 1.0 / (std::abs(theta) + std::sqrt(theta * theta + 1.0));
        if (theta < 0.0) t = -t;
        double c = 1.0 / std::sqrt(t * t + 1.0);
        double s = t * c;
        double tau = s / (1.0 + c);

        A[p][p] = app - t * apq;
        A[q][q] = aqq + t * apq;
        A[p][q] = 0.0;
        A[q][p] = 0.0;

        for (int i = 0; i < n; ++i) {
            if (i != p && i != q) {
                double aip = A[i][p];
                double aiq = A[i][q];
                A[i][p] = aip - s * (aiq + tau * aip);
                A[p][i] = A[i][p];
                A[i][q] = aiq + s * (aip - tau * aiq);
                A[q][i] = A[i][q];
            }
        }

        for (int i = 0; i < n; ++i) {
            double vip = eigenvectors[i][p];
            double viq = eigenvectors[i][q];
            eigenvectors[i][p] = vip - s * (viq + tau * vip);
            eigenvectors[i][q] = viq + s * (vip - tau * viq);
        }
    }

    for (int i = 0; i < n; ++i) eigenvalues[i] = A[i][i];

    // Sort eigenvalues descending and permute eigenvectors
    std::vector<int> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](int a, int b) {
        return eigenvalues[a] > eigenvalues[b];
    });

    std::vector<double> sorted_evals(n);
    std::vector<std::vector<double>> sorted_evecs(n, std::vector<double>(n));
    for (int j = 0; j < n; ++j) {
        sorted_evals[j] = eigenvalues[order[j]];
        for (int i = 0; i < n; ++i) {
            sorted_evecs[i][j] = eigenvectors[i][order[j]];
        }
    }
    eigenvalues = sorted_evals;
    eigenvectors = sorted_evecs;

    return true;
}

PcaResult MultivariateEngine::run_pca(const std::vector<std::vector<double>>& data,
                                     const std::vector<std::string>& var_names,
                                     bool use_correlation) {
    PcaResult res;
    int n_obs = (int)data.size();
    if (n_obs < 2) return res;
    int n_vars = (int)data[0].size();
    if (n_vars < 2) return res;
    for (const auto& row : data) {
        if ((int)row.size() != n_vars) {
            res.formatted_report = "ERRO: todas as observacoes devem ter o mesmo numero de variaveis.\n";
            return res;
        }
        for (double v : row) {
            if (!std::isfinite(v)) {
                res.formatted_report = "ERRO: ha valores ausentes (NA) na matriz; remova ou impute essas observacoes antes do PCA.\n";
                return res;
            }
        }
    }

    res.n_obs = n_obs;
    res.n_vars = n_vars;
    res.var_names.resize(n_vars);
    for (int j = 0; j < n_vars; ++j) {
        res.var_names[j] = (j < (int)var_names.size() && !var_names[j].empty())
                           ? var_names[j]
                           : ("VAR" + std::to_string(j + 1));
    }

    // Means and standard deviations
    std::vector<double> means(n_vars, 0.0);
    std::vector<double> stds(n_vars, 0.0);
    for (int j = 0; j < n_vars; ++j) {
        for (int i = 0; i < n_obs; ++i) means[j] += data[i][j];
        means[j] /= n_obs;

        double sq_diff = 0.0;
        for (int i = 0; i < n_obs; ++i) {
            double d = data[i][j] - means[j];
            sq_diff += d * d;
        }
        stds[j] = std::sqrt(sq_diff / (n_obs - 1));
    }

    // Standardized Z matrix
    std::vector<std::vector<double>> Z(n_obs, std::vector<double>(n_vars, 0.0));
    for (int i = 0; i < n_obs; ++i) {
        for (int j = 0; j < n_vars; ++j) {
            if (use_correlation && stds[j] > 1e-12) {
                Z[i][j] = (data[i][j] - means[j]) / stds[j];
            } else {
                Z[i][j] = data[i][j] - means[j];
            }
        }
    }

    // Correlation or Covariance matrix
    std::vector<std::vector<double>> mat(n_vars, std::vector<double>(n_vars, 0.0));
    double denom = use_correlation ? (n_obs - 1.0) : (n_obs - 1.0);
    for (int j1 = 0; j1 < n_vars; ++j1) {
        for (int j2 = 0; j2 < n_vars; ++j2) {
            double sum_prod = 0.0;
            for (int i = 0; i < n_obs; ++i) {
                sum_prod += Z[i][j1] * Z[i][j2];
            }
            mat[j1][j2] = sum_prod / denom;
        }
    }
    res.correlation_matrix = mat;

    // Eigenvalues and eigenvectors
    jacobi_eigen(mat, res.eigenvalues, res.eigenvectors);

    double total_var = 0.0;
    for (double ev : res.eigenvalues) {
        if (ev < 0.0) ev = 0.0;
        total_var += ev;
    }

    res.variance_explained_percent.resize(n_vars);
    res.cumulative_variance_percent.resize(n_vars);
    double cum = 0.0;
    for (int j = 0; j < n_vars; ++j) {
        double v = (total_var > 0.0) ? (std::max(0.0, res.eigenvalues[j]) / total_var * 100.0) : 0.0;
        res.variance_explained_percent[j] = v;
        cum += v;
        res.cumulative_variance_percent[j] = cum;
    }

    // Loadings: l_ij = v_ij * sqrt(lambda_j)
    res.loadings.assign(n_vars, std::vector<double>(n_vars, 0.0));
    for (int i = 0; i < n_vars; ++i) {
        for (int j = 0; j < n_vars; ++j) {
            double scale = (res.eigenvalues[j] > 0.0) ? std::sqrt(res.eigenvalues[j]) : 0.0;
            res.loadings[i][j] = res.eigenvectors[i][j] * scale;
        }
    }

    // Observation scores: Y = Z * V
    res.scores.assign(n_obs, std::vector<double>(n_vars, 0.0));
    for (int i = 0; i < n_obs; ++i) {
        for (int j = 0; j < n_vars; ++j) {
            double sc = 0.0;
            for (int k = 0; k < n_vars; ++k) {
                sc += Z[i][k] * res.eigenvectors[k][j];
            }
            res.scores[i][j] = sc;
        }
    }

    std::ostringstream oss;
    oss << "=========================================================================================\n";
    oss << "                     ANALISE DE COMPONENTES PRINCIPAIS (ACP / PCA)                       \n";
    oss << "=========================================================================================\n\n";
    oss << "Baseada na: " << (use_correlation ? "Matriz de Correlacao" : "Matriz de Covariancia") << "\n";
    oss << "Numero de variaveis = " << n_vars << ", Numero de observacoes = " << n_obs << "\n";
    if (n_obs <= n_vars) {
        oss << "ATENCAO: ha menos observacoes do que variaveis; os ultimos componentes sao indeterminados.\n";
    }
    oss << "\n";

    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "                                 AUTOVALORES E VARIANCIAS                                \n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << std::left << std::setw(8) << "Comp."
        << std::right << std::setw(16) << "Autovalor"
        << std::setw(18) << "Variancia (%)"
        << std::setw(18) << "Acumulada (%)" << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    for (int j = 0; j < n_vars; ++j) {
        oss << std::left << std::setw(8) << ("CP" + std::to_string(j + 1))
            << std::right << std::setw(16) << std::fixed << std::setprecision(4) << res.eigenvalues[j]
            << std::setw(18) << std::fixed << std::setprecision(2) << res.variance_explained_percent[j]
            << std::setw(18) << std::fixed << std::setprecision(2) << res.cumulative_variance_percent[j] << "\n";
    }
    oss << "-----------------------------------------------------------------------------------------\n\n";

    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "                    AUTOVETORES (COEFICIENTES DOS COMPONENTES)                           \n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << std::left << std::setw(16) << "Variavel";
    for (int j = 0; j < std::min(n_vars, 6); ++j) {
        oss << std::right << std::setw(12) << ("CP" + std::to_string(j + 1));
    }
    oss << "\n-----------------------------------------------------------------------------------------\n";
    for (int i = 0; i < n_vars; ++i) {
        oss << std::left << std::setw(16) << res.var_names[i];
        for (int j = 0; j < std::min(n_vars, 6); ++j) {
            oss << std::right << std::setw(12) << std::fixed << std::setprecision(4) << res.eigenvectors[i][j];
        }
        oss << "\n";
    }
    oss << "-----------------------------------------------------------------------------------------\n\n";

    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "               CARGAS FATORIAIS (CORRELACOES VARIAVEL x COMPONENTE)                      \n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << std::left << std::setw(16) << "Variavel";
    for (int j = 0; j < std::min(n_vars, 6); ++j) {
        oss << std::right << std::setw(12) << ("CP" + std::to_string(j + 1));
    }
    oss << "\n-----------------------------------------------------------------------------------------\n";
    for (int i = 0; i < n_vars; ++i) {
        oss << std::left << std::setw(16) << res.var_names[i];
        for (int j = 0; j < std::min(n_vars, 6); ++j) {
            oss << std::right << std::setw(12) << std::fixed << std::setprecision(4) << res.loadings[i][j];
        }
        oss << "\n";
    }
    oss << "-----------------------------------------------------------------------------------------\n";

    res.formatted_report = oss.str();
    return res;
}

AhpResult MultivariateEngine::run_ahp(const std::vector<std::vector<double>>& matrix,
                                      const std::vector<std::string>& criteria_names) {
    AhpResult res;
    int n = (int)matrix.size();
    if (n < 2) return res;

    res.n_criteria = n;
    res.comparison_matrix = matrix;
    res.criteria_names.resize(n);
    for (int i = 0; i < n; ++i) {
        res.criteria_names[i] = (i < (int)criteria_names.size() && !criteria_names[i].empty())
                                ? criteria_names[i]
                                : ("Criterio " + std::to_string(i + 1));
    }

    // Saaty Random Index table (for n = 1 to 15)
    static const double RI_TABLE[] = {
        0.0, 0.0, 0.58, 0.90, 1.12, 1.24, 1.32, 1.41, 1.45, 1.49, 1.51, 1.54, 1.56, 1.57, 1.59
    };
    res.random_index_ri = (n <= 15) ? RI_TABLE[n - 1] : 1.59;

    // Geometric mean method for priority vector
    std::vector<double> geom_means(n, 0.0);
    double sum_geom = 0.0;
    for (int i = 0; i < n; ++i) {
        double prod = 1.0;
        for (int j = 0; j < n; ++j) {
            prod *= (matrix[i][j] > 0.0) ? matrix[i][j] : 1.0;
        }
        geom_means[i] = std::pow(prod, 1.0 / n);
        sum_geom += geom_means[i];
    }

    res.priority_vector.resize(n);
    for (int i = 0; i < n; ++i) {
        res.priority_vector[i] = geom_means[i] / sum_geom;
    }

    // Maximum eigenvalue lambda_max = (A * w) / w
    double lambda_sum = 0.0;
    for (int i = 0; i < n; ++i) {
        double row_prod = 0.0;
        for (int j = 0; j < n; ++j) {
            row_prod += matrix[i][j] * res.priority_vector[j];
        }
        lambda_sum += row_prod / res.priority_vector[i];
    }
    res.lambda_max = lambda_sum / n;

    res.consistency_index_ci = (res.lambda_max - n) / (n - 1.0);
    if (res.random_index_ri > 0.0) {
        res.consistency_ratio_cr = res.consistency_index_ci / res.random_index_ri;
    } else {
        res.consistency_ratio_cr = 0.0;
    }

    res.is_consistent = (res.consistency_ratio_cr <= 0.10);

    std::ostringstream oss;
    oss << "=========================================================================================\n";
    oss << "                     PROCESSO ANALITICO HIERARQUICO (AHP - SAATY)                        \n";
    oss << "=========================================================================================\n\n";
    oss << "Numero de Criterios (n) = " << n << "\n\n";

    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "                            VETOR DE PRIORIDADES (PESOS)                                 \n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << std::left << std::setw(28) << "Criterio"
        << std::right << std::setw(14) << "Prioridade"
        << std::setw(12) << "Percentual" << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    for (int i = 0; i < n; ++i) {
        oss << std::left << std::setw(28) << res.criteria_names[i]
            << std::right << std::setw(14) << std::fixed << std::setprecision(4) << res.priority_vector[i]
            << std::setw(12) << std::fixed << std::setprecision(2) << (res.priority_vector[i] * 100.0) << " %\n";
    }
    oss << "-----------------------------------------------------------------------------------------\n\n";

    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "                                TESTE DE CONSISTENCIA                                    \n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "Autovalor Maximo (lambda max) = " << std::fixed << std::setprecision(4) << res.lambda_max << "\n";
    oss << "Indice de Consistencia (CI)   = " << std::fixed << std::setprecision(4) << res.consistency_index_ci << "\n";
    oss << "Indice Aleatorio (RI)         = " << std::fixed << std::setprecision(4) << res.random_index_ri << "\n";
    oss << "Razao de Consistencia (CR)    = " << std::fixed << std::setprecision(4) << res.consistency_ratio_cr
        << " (" << std::fixed << std::setprecision(2) << (res.consistency_ratio_cr * 100.0) << " %)\n\n";

    if (res.is_consistent) {
        oss << "Julgamento: CONSISTENTE (CR <= 0.10). A matriz de comparacoes e valida e confiavel.\n";
    } else {
        oss << "Julgamento: INCONSISTENTE (CR > 0.10). Recomenda-se revisar as comparacoes par a par.\n";
    }
    oss << "-----------------------------------------------------------------------------------------\n";

    res.formatted_report = oss.str();
    return res;
}

} // namespace core
} // namespace datavance
