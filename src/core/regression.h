#pragma once

#include <string>
#include <vector>

namespace datavance {
namespace core {

struct RegressionCoefficient {
    int degree;              // 0 for constant, 1 for x, 2 for x^2, ...
    std::string name;        // "b0 (Constante)", "b1 (Linear)", etc.
    double estimate;         // Estimativa do coeficiente
    double std_error;        // Erro padrão
    double t_calc;           // t calculado
    double p_value;          // p-valor
    std::string significance;// **, *, ns
};

struct RegressionResult {
    int degree = 0;          // 1 = Linear, 2 = Quadrático, 3 = Cúbico
    std::string model_name;
    std::string equation_str;
    
    std::vector<RegressionCoefficient> coefficients;

    // ANOVA of regression
    double ss_regression = 0.0;
    double ss_residual = 0.0;
    double ss_total = 0.0;
    int df_regression = 0;
    int df_residual = 0;
    int df_total = 0;
    double ms_regression = 0.0;
    double ms_residual = 0.0;
    double f_calc = 0.0;
    double f_tab_5 = 0.0;
    double f_tab_1 = 0.0;
    double p_value = 0.0;
    std::string significance;

    double r_squared = 0.0;
    double r_squared_adj = 0.0;
    double r_correlation = 0.0;
    double standard_error_est = 0.0;

    // Critical point (ponto de máximo ou mínimo)
    bool has_critical_point = false;
    double x_critical = 0.0;
    double y_critical = 0.0;
    std::string critical_point_type; // "Maximo" ou "Minimo"
    bool critical_point_in_range = true;

    // Numerically stable representation used for prediction:
    // y = sum_j coef_scaled[j] * ((x - x_center) / x_scale)^j
    double x_center = 0.0;
    double x_scale = 1.0;
    std::vector<double> coef_scaled;
    double x_min = 0.0;
    double x_max = 0.0;
    int n_obs = 0;

    std::string error_message; // non-empty when the model could not be fitted

    // Nonlinear models (core/nonlinear.h): predict() uses nl_model and nl_params when nonlinear is true
    bool nonlinear = false;
    int nl_model = 0;
    std::vector<double> nl_params;
    double aic = 0.0, bic = 0.0;

    std::string formatted_report;
};

// Regression on quantitative treatment levels inside an ANOVA (doses, times...):
// the treatment sum of squares is split into linear, quadratic and cubic effects
// plus the deviations from regression, each tested against the ANOVA residual.
struct TreatmentRegressionResult {
    bool ok = false;
    std::string error_message;
    std::string title;
    std::vector<double> levels;          // distinct X values, in increasing order
    std::vector<double> means;           // treatment means at each level
    std::vector<int> n;                  // observations behind each mean
    double ss_treatments = 0.0;          // sum of squares between levels
    int df_treatments = 0;
    double ms_error = 0.0;
    int df_error = 0;
    int max_degree = 0;
    // Index d-1 holds degree d (1 = linear, 2 = quadratic, 3 = cubic)
    std::vector<double> ss_effect, f_effect, p_effect;   // effect of degree d (1 df)
    std::vector<double> ss_dev, f_dev, p_dev;            // deviations after degree d
    std::vector<int> df_dev;
    std::vector<double> r2;                              // SS(regression up to d) / SS(treatments)
    std::vector<std::vector<double>> coef;               // b0..bd of the degree-d model (raw X)
    int suggested_degree = 0;                            // 0 = no significant model
    std::string formatted_report;
};

class RegressionEngine {
public:
    // Fits polynomial regression of given degree (1 to 4)
    static RegressionResult fit_polynomial(const std::vector<double>& x,
                                          const std::vector<double>& y,
                                          int degree = 1);

    // Simple Linear Correlation (Pearson r)
    static void compute_correlation(const std::vector<double>& x,
                                   const std::vector<double>& y,
                                   double& r, double& t_calc, double& p_val, double& r_crit_5, double& r_crit_1);

    // Fitted value at x (uses the centered/scaled basis, stable for large X such as years)
    static double predict(const RegressionResult& res, double x);

    // Formatter
    static std::string format_report(const RegressionResult& res);

    // Number formatting with ~6 significant digits (avoids showing tiny coefficients as 0.0000)
    static std::string format_number(double v, int sig = 6);

    // levels: numeric value of each treatment; means and n per treatment (same order).
    // Levels may be given in any order and need not be equally spaced; n may differ.
    static TreatmentRegressionResult treatment_regression(const std::vector<double>& levels,
                                                          const std::vector<double>& means,
                                                          const std::vector<int>& n,
                                                          double ms_error, int df_error,
                                                          const std::string& title,
                                                          double alpha = 0.05,
                                                          int max_degree = 3);
    static double predict_treatment(const TreatmentRegressionResult& res, int degree, double x);
};

} // namespace core
} // namespace datavance
