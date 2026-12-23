#include "regression.h"
#include "distributions.h"
#include "nonlinear.h"
#include <cmath>
#include <iomanip>
#include <numeric>
#include <algorithm>
#include <sstream>
#include <limits>

namespace datavance {
namespace core {

using namespace math;

std::string RegressionEngine::format_number(double v, int sig) {
    if (!std::isfinite(v)) return std::isnan(v) ? "NaN" : (v > 0 ? "Inf" : "-Inf");
    if (v == 0.0) return "0";
    double av = std::abs(v);
    std::ostringstream o;
    if (av >= 1e-4 && av < 1e7) {
        int mag = (int)std::floor(std::log10(av));
        int dec = std::max(0, std::min(10, sig - 1 - mag));
        o << std::fixed << std::setprecision(dec) << v;
        std::string t = o.str();
        if (t.find('.') != std::string::npos) {
            while (!t.empty() && t.back() == '0') t.pop_back();
            if (!t.empty() && t.back() == '.') t.pop_back();
        }
        return t;
    }
    o << std::scientific << std::setprecision(std::max(1, sig - 1)) << v;
    return o.str();
}

double RegressionEngine::predict(const RegressionResult& res, double x) {
    if (res.nonlinear) return nl::eval(res.nl_model, res.nl_params, x);
    if (!res.coef_scaled.empty()) {
        double z = (x - res.x_center) / res.x_scale;
        double y = 0.0, zp = 1.0;
        for (double c : res.coef_scaled) { y += c * zp; zp *= z; }
        return y;
    }
    double y = 0.0, xp = 1.0;
    for (const auto& c : res.coefficients) { y += c.estimate * xp; xp *= x; }
    return y;
}

RegressionResult RegressionEngine::fit_polynomial(const std::vector<double>& x,
                                                 const std::vector<double>& y,
                                                 int degree) {
    RegressionResult res;
    res.degree = degree;
    int n = (int)x.size();
    res.n_obs = n;
    if (degree < 1 || degree > 4) {
        res.error_message = "Grau do polinomio deve estar entre 1 e 4.";
        res.formatted_report = "ERRO: " + res.error_message + "\n";
        return res;
    }
    if (n != (int)y.size()) {
        res.error_message = "X e Y possuem quantidades diferentes de observacoes.";
        res.formatted_report = "ERRO: " + res.error_message + "\n";
        return res;
    }
    // distinct X levels
    std::vector<double> xs = x;
    std::sort(xs.begin(), xs.end());
    int distinct = xs.empty() ? 0 : 1;
    for (size_t i = 1; i < xs.size(); ++i) if (xs[i] != xs[i - 1]) distinct++;
    if (n <= degree + 1 || distinct <= degree) {
        std::ostringstream e;
        e << "Dados insuficientes para o modelo de grau " << degree << ": sao necessarios pelo menos "
          << (degree + 2) << " observacoes e " << (degree + 1) << " valores distintos de X (recebidos: "
          << n << " observacoes, " << distinct << " valores distintos de X).";
        res.error_message = e.str();
        res.formatted_report = "ERRO: " + res.error_message + "\n";
        return res;
    }

    if (degree == 1) res.model_name = "Regressao Linear (1o Grau)";
    else if (degree == 2) res.model_name = "Regressao Quadratica (2o Grau)";
    else if (degree == 3) res.model_name = "Regressao Cubica (3o Grau)";
    else res.model_name = "Regressao Polinomial (4o Grau)";

    int p = degree + 1;
    res.x_min = xs.front();
    res.x_max = xs.back();

    // Center and scale X so the design matrix is well conditioned (e.g. X = years)
    double xm = std::accumulate(x.begin(), x.end(), 0.0) / n;
    double xsc = 0.0;
    for (double v : x) xsc = std::max(xsc, std::abs(v - xm));
    if (xsc <= 0.0) xsc = 1.0;
    res.x_center = xm;
    res.x_scale = xsc;

    // Design matrix Z (n x p) and Householder QR
    std::vector<std::vector<double>> A(n, std::vector<double>(p, 1.0));
    for (int i = 0; i < n; ++i) {
        double z = (x[i] - xm) / xsc;
        for (int j = 1; j < p; ++j) A[i][j] = A[i][j - 1] * z;
    }
    std::vector<double> qy = y;
    std::vector<double> rdiag(p, 0.0);
    for (int k = 0; k < p; ++k) {
        double norm = 0.0;
        for (int i = k; i < n; ++i) norm += A[i][k] * A[i][k];
        norm = std::sqrt(norm);
        if (norm == 0.0) {
            res.error_message = "Matriz do modelo singular (colinearidade entre potencias de X).";
            res.formatted_report = "ERRO: " + res.error_message + "\n";
            return res;
        }
        double alpha = (A[k][k] > 0) ? -norm : norm;
        std::vector<double> v(n, 0.0);
        for (int i = k; i < n; ++i) v[i] = A[i][k];
        v[k] -= alpha;
        double vnorm2 = 0.0;
        for (int i = k; i < n; ++i) vnorm2 += v[i] * v[i];
        if (vnorm2 > 0.0) {
            for (int j = k; j < p; ++j) {
                double d = 0.0;
                for (int i = k; i < n; ++i) d += v[i] * A[i][j];
                d = 2.0 * d / vnorm2;
                for (int i = k; i < n; ++i) A[i][j] -= d * v[i];
            }
            double d = 0.0;
            for (int i = k; i < n; ++i) d += v[i] * qy[i];
            d = 2.0 * d / vnorm2;
            for (int i = k; i < n; ++i) qy[i] -= d * v[i];
        }
        rdiag[k] = A[k][k];
    }
    double rmax = 0.0;
    for (double r : rdiag) rmax = std::max(rmax, std::abs(r));
    for (double r : rdiag) {
        if (std::abs(r) < 1e-10 * rmax) {
            res.error_message = "Matriz do modelo numericamente singular: reduza o grau do polinomio ou verifique os valores de X.";
            res.formatted_report = "ERRO: " + res.error_message + "\n";
            return res;
        }
    }
    // Back substitution R g = Q^T y
    std::vector<double> g(p, 0.0);
    for (int i = p - 1; i >= 0; --i) {
        double s = qy[i];
        for (int j = i + 1; j < p; ++j) s -= A[i][j] * g[j];
        g[i] = s / A[i][i];
    }
    // Rinv (upper triangular) -> Cov_g = sigma2 * Rinv Rinv^T
    std::vector<std::vector<double>> Rinv(p, std::vector<double>(p, 0.0));
    for (int j = 0; j < p; ++j) {
        Rinv[j][j] = 1.0 / A[j][j];
        for (int i = j - 1; i >= 0; --i) {
            double s = 0.0;
            for (int k = i + 1; k <= j; ++k) s += A[i][k] * Rinv[k][j];
            Rinv[i][j] = -s / A[i][i];
        }
    }
    std::vector<std::vector<double>> XtXinv_g(p, std::vector<double>(p, 0.0));
    for (int i = 0; i < p; ++i)
        for (int j = 0; j < p; ++j) {
            double s = 0.0;
            for (int k = std::max(i, j); k < p; ++k) s += Rinv[i][k] * Rinv[j][k];
            XtXinv_g[i][j] = s;
        }

    // Map scaled-basis coefficients to the raw X basis: beta = T g
    // ((x - m)/c)^j = c^-j * sum_i C(j,i) x^i (-m)^(j-i)
    auto binom = [](int a, int b) { double r = 1.0; for (int t = 1; t <= b; ++t) r = r * (a - b + t) / t; return r; };
    std::vector<std::vector<double>> T(p, std::vector<double>(p, 0.0));
    for (int j = 0; j < p; ++j)
        for (int i = 0; i <= j; ++i)
            T[i][j] = std::pow(xsc, -j) * binom(j, i) * std::pow(-xm, j - i);
    std::vector<double> beta(p, 0.0);
    for (int i = 0; i < p; ++i)
        for (int j = 0; j < p; ++j) beta[i] += T[i][j] * g[j];

    res.coef_scaled = g;

    double y_mean = std::accumulate(y.begin(), y.end(), 0.0) / n;
    double ss_total = 0.0, ss_residual = 0.0;
    for (int i = 0; i < n; ++i) {
        double e = y[i] - predict(res, x[i]);
        ss_residual += e * e;
        ss_total += (y[i] - y_mean) * (y[i] - y_mean);
    }
    double ss_reg = ss_total - ss_residual;
    if (ss_reg < 0.0) ss_reg = 0.0;

    int df_reg = degree;
    int df_res = n - p;
    int df_tot = n - 1;
    double ms_reg = ss_reg / df_reg;
    double ms_res = df_res > 0 ? (ss_residual / df_res) : 0.0;

    res.ss_regression = ss_reg;
    res.ss_residual = ss_residual;
    res.ss_total = ss_total;
    res.df_regression = df_reg;
    res.df_residual = df_res;
    res.df_total = df_tot;
    res.ms_regression = ms_reg;
    res.ms_residual = ms_res;
    res.standard_error_est = std::sqrt(ms_res);

    res.f_calc = ms_res > 0.0 ? (ms_reg / ms_res) : 0.0;
    res.f_tab_5 = f_inv_cdf(0.95, df_reg, df_res);
    res.f_tab_1 = f_inv_cdf(0.99, df_reg, df_res);
    res.p_value = (ms_res > 0.0) ? f_p_value(res.f_calc, df_reg, df_res) : (ss_reg > 0.0 ? 0.0 : 1.0);
    res.significance = significance_code(res.p_value);

    res.r_squared = ss_total > 0.0 ? (ss_reg / ss_total) : 0.0;
    res.r_squared_adj = (df_res > 0) ? (1.0 - (1.0 - res.r_squared) * (df_tot / (double)df_res)) : res.r_squared;
    res.r_correlation = (degree == 1 && beta[1] < 0.0 ? -1.0 : 1.0) * std::sqrt(res.r_squared);

    res.coefficients.resize(p);
    for (int deg = 0; deg < p; ++deg) {
        auto& c = res.coefficients[deg];
        c.degree = deg;
        if (deg == 0) c.name = "b0 (Constante)";
        else if (deg == 1) c.name = "b1 (Linear)";
        else if (deg == 2) c.name = "b2 (Quadratico)";
        else if (deg == 3) c.name = "b3 (Cubico)";
        else c.name = "b4 (Quartico)";
        c.estimate = beta[deg];
        // var(beta_i) = sigma2 * (T C T^T)_ii
        double v = 0.0;
        for (int a = 0; a < p; ++a)
            for (int b = 0; b < p; ++b) v += T[deg][a] * XtXinv_g[a][b] * T[deg][b];
        double var_b = ms_res * v;
        double se_b = var_b > 0.0 ? std::sqrt(var_b) : 0.0;
        c.std_error = se_b;
        c.t_calc = se_b > 0.0 ? (beta[deg] / se_b) : 0.0;
        c.p_value = se_b > 0.0 ? student_t_p_value(c.t_calc, df_res, true) : 1.0;
        c.significance = significance_code(c.p_value);
    }

    std::ostringstream eq;
    eq << "Y = " << format_number(beta[0]);
    for (int deg = 1; deg < p; ++deg) {
        eq << (beta[deg] >= 0.0 ? " + " : " - ") << format_number(std::abs(beta[deg])) << "*X";
        if (deg > 1) eq << "^" << deg;
    }
    res.equation_str = eq.str();

    if (degree == 2 && std::abs(beta[2]) > 0.0) {
        res.has_critical_point = true;
        res.x_critical = -beta[1] / (2.0 * beta[2]);
        res.y_critical = predict(res, res.x_critical);
        res.critical_point_type = (beta[2] < 0.0) ? "Ponto de Maximo" : "Ponto de Minimo";
        res.critical_point_in_range = (res.x_critical >= res.x_min && res.x_critical <= res.x_max);
    }

    res.formatted_report = format_report(res);
    return res;
}

void RegressionEngine::compute_correlation(const std::vector<double>& x,
                                          const std::vector<double>& y,
                                          double& r, double& t_calc, double& p_val, double& r_crit_5, double& r_crit_1) {
    int n = (int)x.size();
    if (n < 3) { r = t_calc = p_val = r_crit_5 = r_crit_1 = 0.0; return; }

    double x_bar = std::accumulate(x.begin(), x.end(), 0.0) / n;
    double y_bar = std::accumulate(y.begin(), y.end(), 0.0) / n;

    double sxy = 0.0, sxx = 0.0, syy = 0.0;
    for (int i = 0; i < n; ++i) {
        double dx = x[i] - x_bar;
        double dy = y[i] - y_bar;
        sxy += dx * dy;
        sxx += dx * dx;
        syy += dy * dy;
    }

    if (sxx <= 0.0 || syy <= 0.0) {
        r = t_calc = p_val = r_crit_5 = r_crit_1 = 0.0;
        return;
    }

    r = sxy / std::sqrt(sxx * syy);
    if (r > 1.0) r = 1.0;
    if (r < -1.0) r = -1.0;
    int df = n - 2;

    double denom = 1.0 - r * r;
    if (denom < 0.0) denom = 0.0;
    t_calc = (denom > 1e-12) ? (r * std::sqrt((double)df / denom)) : ((r >= 0.0) ? 1e6 : -1e6);
    p_val = student_t_p_value(t_calc, df, true);

    double t_crit_5 = student_t_inv_cdf(0.975, df);
    double t_crit_1 = student_t_inv_cdf(0.995, df);

    r_crit_5 = std::sqrt((t_crit_5 * t_crit_5) / (t_crit_5 * t_crit_5 + df));
    r_crit_1 = std::sqrt((t_crit_1 * t_crit_1) / (t_crit_1 * t_crit_1 + df));
}

std::string RegressionEngine::format_report(const RegressionResult& res) {
    std::ostringstream oss;
    oss << "=========================================================================================\n";
    oss << "                               ANALISE DE REGRESSAO POLINOMIAL                           \n";
    oss << "=========================================================================================\n\n";
    if (!res.error_message.empty()) {
        oss << "ERRO: " << res.error_message << "\n";
        return oss.str();
    }

    oss << "Modelo: " << res.model_name << "   (n = " << res.n_obs << " observacoes)\n";
    oss << "Equacao Ajustada: " << res.equation_str << "\n\n";
    oss << "Coeficiente de Determinacao (R2) = " << std::fixed << std::setprecision(4) << res.r_squared
        << " (" << std::fixed << std::setprecision(2) << (res.r_squared * 100.0) << " %)\n";
    oss << "R2 Ajustado = " << std::fixed << std::setprecision(4) << res.r_squared_adj << "\n";
    oss << "Erro Padrao da Estimativa = " << format_number(res.standard_error_est) << "\n\n";

    if (res.has_critical_point) {
        oss << res.critical_point_type << ": X = " << format_number(res.x_critical)
            << "  |  Y estimado = " << format_number(res.y_critical) << "\n";
        if (!res.critical_point_in_range) {
            oss << "  ATENCAO: o ponto critico esta FORA do intervalo observado de X ["
                << format_number(res.x_min) << " ; " << format_number(res.x_max)
                << "] (extrapolacao - interpretar com cautela).\n";
        }
        oss << "\n";
    }

    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "                           QUADRO DA ANALISE DE VARIANCIA DA REGRESSAO                   \n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << std::left << std::setw(14) << "Fonte"
        << std::right << std::setw(5) << "GL"
        << std::setw(16) << "SQ"
        << std::setw(15) << "QM"
        << std::setw(12) << "F calc"
        << std::setw(12) << "p-valor"
        << "  Signif" << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << std::left << std::setw(14) << "Regressao"
        << std::right << std::setw(5) << res.df_regression
        << std::setw(16) << std::fixed << std::setprecision(4) << res.ss_regression
        << std::setw(15) << std::fixed << std::setprecision(4) << res.ms_regression
        << std::setw(12) << std::fixed << std::setprecision(4) << res.f_calc
        << std::setw(12) << (res.p_value < 0.0001 ? std::string("<0.0001") : format_number(res.p_value, 4))
        << "  " << res.significance << "\n";
    oss << std::left << std::setw(14) << "Residuo"
        << std::right << std::setw(5) << res.df_residual
        << std::setw(16) << std::fixed << std::setprecision(4) << res.ss_residual
        << std::setw(15) << std::fixed << std::setprecision(4) << res.ms_residual << "\n";
    oss << std::left << std::setw(14) << "Total"
        << std::right << std::setw(5) << res.df_total
        << std::setw(16) << std::fixed << std::setprecision(4) << res.ss_total << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "F tabelado (5%) = " << std::fixed << std::setprecision(2) << res.f_tab_5
        << "   F tabelado (1%) = " << res.f_tab_1 << "\n\n";

    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "                             TESTE t DOS COEFICIENTES DA REGRESSAO                       \n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << std::left << std::setw(18) << "Coeficiente"
        << std::right << std::setw(16) << "Estimativa"
        << std::setw(15) << "Erro Padrao"
        << std::setw(12) << "t calc"
        << std::setw(12) << "p-valor"
        << "  Signif" << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    for (const auto& c : res.coefficients) {
        oss << std::left << std::setw(18) << c.name
            << std::right << std::setw(16) << format_number(c.estimate)
            << std::setw(15) << format_number(c.std_error)
            << std::setw(12) << std::fixed << std::setprecision(4) << c.t_calc
            << std::setw(12) << (c.p_value < 0.0001 ? std::string("<0.0001") : format_number(c.p_value, 4))
            << "  " << c.significance << "\n";
    }
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "** p < 0.01   * p < 0.05   ns p >= 0.05\n";
    oss << "Dica: escolha o menor grau cujo coeficiente de maior grau seja significativo e que tenha\n";
    oss << "interpretacao biologica; R2 alto por si so nao justifica um polinomio de grau elevado.\n";
    return oss.str();
}

// =============================================================
// Regression on quantitative treatment levels (within the ANOVA)
// =============================================================

namespace {

// Polynomial in u, coefficients from degree 0 upwards
double poly_eval(const std::vector<double>& c, double u) {
    double v = 0.0;
    for (size_t k = c.size(); k-- > 0;) v = v * u + c[k];
    return v;
}

std::string sig_code(double p, double alpha) {
    if (p < 0.01) return "**";
    if (p < alpha) return "*";
    return "ns";
}

std::string fmt_p(double p) {
    if (!std::isfinite(p)) return "-";
    if (p < 0.0001) return "<0.0001";
    std::ostringstream o;
    o << std::fixed << std::setprecision(4) << p;
    return o.str();
}

std::string equation_text(const std::vector<double>& b) {
    std::ostringstream o;
    o << "Y = " << RegressionEngine::format_number(b[0]);
    for (size_t k = 1; k < b.size(); ++k) {
        o << (b[k] < 0 ? " - " : " + ") << RegressionEngine::format_number(std::abs(b[k])) << "*X";
        if (k > 1) o << "^" << k;
    }
    return o.str();
}

} // namespace

double RegressionEngine::predict_treatment(const TreatmentRegressionResult& res, int degree, double x) {
    if (degree < 1 || degree > (int)res.coef.size()) return std::numeric_limits<double>::quiet_NaN();
    return poly_eval(res.coef[degree - 1], x);
}

TreatmentRegressionResult RegressionEngine::treatment_regression(const std::vector<double>& levels_in,
                                                                 const std::vector<double>& means_in,
                                                                 const std::vector<int>& n_in,
                                                                 double ms_error, int df_error,
                                                                 const std::string& title,
                                                                 double alpha, int max_degree) {
    TreatmentRegressionResult res;
    res.title = title;
    res.ms_error = ms_error;
    res.df_error = df_error;

    size_t k = levels_in.size();
    if (k != means_in.size() || k != n_in.size()) {
        res.error_message = "Dados inconsistentes para a regressao nos tratamentos.";
        return res;
    }
    // Sort by level
    std::vector<size_t> order(k);
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return levels_in[a] < levels_in[b]; });
    for (size_t i : order) {
        res.levels.push_back(levels_in[i]);
        res.means.push_back(means_in[i]);
        res.n.push_back(n_in[i]);
    }
    for (size_t i = 0; i < k; ++i) {
        if (!std::isfinite(res.levels[i]) || !std::isfinite(res.means[i]) || res.n[i] <= 0) {
            res.error_message = "Ha niveis sem valor numerico ou sem observacoes.";
            return res;
        }
        if (i > 0 && res.levels[i] == res.levels[i - 1]) {
            res.error_message = "Ha niveis repetidos: cada tratamento deve ter um valor de X diferente.";
            return res;
        }
    }
    if (k < 3) {
        res.error_message = "A regressao nos tratamentos precisa de pelo menos 3 niveis quantitativos.";
        return res;
    }
    if (df_error <= 0 || !(ms_error > 0.0)) {
        res.error_message = "Quadrado medio do residuo invalido para a regressao nos tratamentos.";
        return res;
    }

    int D = std::min<int>(max_degree, (int)k - 1);
    res.max_degree = D;
    res.df_treatments = (int)k - 1;

    // Scaled X keeps the orthogonal polynomials well conditioned (doses 0..1000, years...)
    double wsum = 0.0, xc = 0.0;
    for (size_t i = 0; i < k; ++i) { wsum += res.n[i]; xc += res.n[i] * res.levels[i]; }
    xc /= wsum;
    double sc = (res.levels.back() - res.levels.front()) / 2.0;
    if (!(sc > 0.0)) sc = 1.0;
    std::vector<double> u(k);
    for (size_t i = 0; i < k; ++i) u[i] = (res.levels[i] - xc) / sc;

    auto inner = [&](const std::vector<double>& a, const std::vector<double>& b) {
        double t = 0.0;
        for (size_t i = 0; i < k; ++i) t += res.n[i] * poly_eval(a, u[i]) * poly_eval(b, u[i]);
        return t;
    };
    auto inner_y = [&](const std::vector<double>& a) {
        double t = 0.0;
        for (size_t i = 0; i < k; ++i) t += res.n[i] * poly_eval(a, u[i]) * res.means[i];
        return t;
    };

    // Orthogonal polynomials under the weights n_i (Gram-Schmidt, applied twice)
    std::vector<std::vector<double>> P;
    std::vector<double> norm2;
    P.push_back({ 1.0 });
    norm2.push_back(inner(P[0], P[0]));
    for (int d = 1; d <= D; ++d) {
        std::vector<double> q(d + 1, 0.0);
        for (size_t j = 0; j < P[d - 1].size(); ++j) q[j + 1] = P[d - 1][j];
        for (int pass = 0; pass < 2; ++pass) {
            for (int j = 0; j < d; ++j) {
                double proj = inner(q, P[j]) / norm2[j];
                for (size_t t = 0; t < P[j].size(); ++t) q[t] -= proj * P[j][t];
            }
        }
        P.push_back(q);
        norm2.push_back(inner(q, q));
    }

    double c0 = inner_y(P[0]) / norm2[0];   // weighted grand mean
    res.ss_treatments = 0.0;
    for (size_t i = 0; i < k; ++i) res.ss_treatments += res.n[i] * (res.means[i] - c0) * (res.means[i] - c0);

    std::vector<double> c(D + 1, 0.0);
    c[0] = c0;
    double ss_cum = 0.0;
    for (int d = 1; d <= D; ++d) {
        c[d] = inner_y(P[d]) / norm2[d];
        double ss = c[d] * c[d] * norm2[d];
        ss_cum += ss;
        res.ss_effect.push_back(ss);
        double f = ss / ms_error;
        res.f_effect.push_back(f);
        res.p_effect.push_back(f_p_value(f, 1.0, (double)df_error));

        double ss_dev = std::max(0.0, res.ss_treatments - ss_cum);
        int df_dev = (int)k - 1 - d;
        res.ss_dev.push_back(ss_dev);
        res.df_dev.push_back(df_dev);
        if (df_dev > 0) {
            double fd = (ss_dev / df_dev) / ms_error;
            res.f_dev.push_back(fd);
            res.p_dev.push_back(f_p_value(fd, (double)df_dev, (double)df_error));
        } else {
            res.f_dev.push_back(std::numeric_limits<double>::quiet_NaN());
            res.p_dev.push_back(std::numeric_limits<double>::quiet_NaN());
        }
        res.r2.push_back(res.ss_treatments > 0.0 ? ss_cum / res.ss_treatments : 0.0);

        // Coefficients of the degree-d model in u, then in the original X
        std::vector<double> a(d + 1, 0.0);
        for (int j = 0; j <= d; ++j)
            for (size_t t = 0; t < P[j].size(); ++t) a[t] += c[j] * P[j][t];
        std::vector<double> b(d + 1, 0.0);
        for (int m = 0; m <= d; ++m) {
            double am = a[m] / std::pow(sc, m);
            double binom = 1.0;
            for (int j = 0; j <= m; ++j) {
                // C(m, j) * x^j * (-xc)^(m-j)
                if (j > 0) binom = binom * (m - j + 1) / j;
                b[j] += am * binom * std::pow(-xc, m - j);
            }
        }
        res.coef.push_back(b);
    }

    // Suggested model: lowest degree whose effect is significant and leaves
    // non-significant deviations; otherwise the highest significant degree.
    for (int d = 1; d <= D; ++d) {
        bool eff = res.p_effect[d - 1] < alpha;
        bool dev_ok = res.df_dev[d - 1] == 0 || res.p_dev[d - 1] >= alpha;
        if (eff && dev_ok) { res.suggested_degree = d; break; }
    }
    if (res.suggested_degree == 0) {
        for (int d = D; d >= 1; --d) if (res.p_effect[d - 1] < alpha) { res.suggested_degree = d; break; }
    }
    res.ok = true;

    // ---------------- Report ----------------
    const char* names[] = { "", "linear", "quadratico", "cubico" };
    const char* model_names[] = { "", "Linear", "Quadratico", "Cubico" };
    std::ostringstream o;
    std::string bar(84, '-');
    o << bar << "\n";
    o << "REGRESSAO NOS NIVEIS QUANTITATIVOS: " << title << "\n";
    o << bar << "\n";
    o << "Nivel (X)        Media          n\n";
    for (size_t i = 0; i < k; ++i) {
        o << std::left << std::setw(17) << format_number(res.levels[i]) << std::setw(15) << format_number(res.means[i])
          << res.n[i] << "\n";
    }
    o << std::right << "\n";
    o << std::left << std::setw(32) << "Fonte de variacao" << std::right << std::setw(5) << "GL" << std::setw(14) << "SQ"
      << std::setw(14) << "QM" << std::setw(10) << "F" << std::setw(10) << "p-valor" << "  Signif\n";
    o << bar << "\n";
    auto row = [&](const std::string& name, int df, double ss, double f, double p) {
        o << std::left << std::setw(32) << name << std::right << std::setw(5) << df
          << std::setw(14) << std::fixed << std::setprecision(4) << ss
          << std::setw(14) << (df > 0 ? ss / df : 0.0);
        if (df > 0 && std::isfinite(f)) o << std::setw(10) << std::setprecision(3) << f << std::setw(10) << fmt_p(p) << "  " << sig_code(p, alpha);
        o << "\n";
    };
    for (int d = 1; d <= D; ++d) row(std::string("Efeito ") + names[d], 1, res.ss_effect[d - 1], res.f_effect[d - 1], res.p_effect[d - 1]);
    if (res.df_dev[D - 1] > 0) row("Desvios da regressao", res.df_dev[D - 1], res.ss_dev[D - 1], res.f_dev[D - 1], res.p_dev[D - 1]);
    row("(Tratamentos)", res.df_treatments, res.ss_treatments, (res.ss_treatments / res.df_treatments) / ms_error,
        f_p_value((res.ss_treatments / res.df_treatments) / ms_error, (double)res.df_treatments, (double)df_error));
    o << std::left << std::setw(32) << "Residuo" << std::right << std::setw(5) << df_error << std::setw(14) << ""
      << std::setw(14) << std::fixed << std::setprecision(4) << ms_error << "\n";
    o << bar << "\n";
    o << "Cada efeito (1 GL) e os desvios sao testados contra o quadrado medio do residuo da ANOVA.\n\n";

    o << "MODELOS AJUSTADOS AS MEDIAS\n";
    for (int d = 1; d <= D; ++d) {
        o << "  " << std::left << std::setw(11) << model_names[d] << std::right << equation_text(res.coef[d - 1])
          << "\n             R2 = " << std::fixed << std::setprecision(4) << res.r2[d - 1]
          << "   efeito de grau " << d << ": p = " << fmt_p(res.p_effect[d - 1]) << " (" << sig_code(res.p_effect[d - 1], alpha) << ")";
        if (res.df_dev[d - 1] > 0) o << "   desvios: p = " << fmt_p(res.p_dev[d - 1]) << " (" << sig_code(res.p_dev[d - 1], alpha) << ")";
        o << "\n";
        if (d == 2 && res.coef[1][2] != 0.0) {
            const auto& b = res.coef[1];
            double xs = -b[1] / (2.0 * b[2]);
            double ys = poly_eval(b, xs);
            o << "             Ponto de " << (b[2] < 0 ? "maximo" : "minimo") << ": X = " << format_number(xs) << ", Y = " << format_number(ys);
            if (xs < res.levels.front() || xs > res.levels.back()) o << "  (fora da faixa estudada: nao extrapole)";
            o << "\n";
        }
    }
    o << "\n";
    if (res.suggested_degree > 0) {
        int d = res.suggested_degree;
        bool dev_ok = res.df_dev[d - 1] == 0 || res.p_dev[d - 1] >= alpha;
        o << "Modelo indicado: " << model_names[d] << " (" << equation_text(res.coef[d - 1]) << ", R2 = "
          << std::fixed << std::setprecision(4) << res.r2[d - 1] << ").\n";
        if (dev_ok) o << "Criterio: menor grau com efeito significativo e desvios da regressao nao significativos.\n";
        else o << "Atencao: os desvios continuam significativos; nenhum polinomio ate o grau " << D
               << " descreve bem as medias (considere outro modelo ou comparar as medias por teste).\n";
    } else {
        o << "Nenhum efeito de regressao foi significativo: a resposta nao varia de forma polinomial com X neste intervalo.\n";
    }
    o << "Escolha o modelo final tambem pelo sentido biologico; evite o grau 3 quando so ha 4 niveis.\n";
    res.formatted_report = o.str();
    return res;
}

} // namespace core
} // namespace datavance
