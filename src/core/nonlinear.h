#pragma once
// Nonlinear regression models used in agronomy (header-only).
//   Mitscherlich      y = A [1 - exp(-c (x + b))]
//   Logistico         y = A / [1 + exp(-k (x - x0))]
//   Gompertz          y = A exp(-exp(-k (x - x0)))
//   Linear-plato      y = a + b min(x, x0)
//   Quadratico-plato  y = a + b m + c m^2,  m = min(x, x0),  x0 = -b / (2c)
// Least squares by Levenberg-Marquardt. Starting values come from profiles: for each value of the
// nonlinear parameter(s) the linear ones are solved exactly, and the best point of a grid starts the fit
// (no starting values are asked from the user). Standard errors from s^2 (J'J)^-1, as in R's nls.

#include "regression.h"
#include "distributions.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace datavance {
namespace core {
namespace nl {

enum Model { Mitscherlich = 1, Logistic = 2, Gompertz = 3, LinearPlateau = 4, QuadraticPlateau = 5 };

inline const char* model_name(int m) {
    switch (m) {
        case Mitscherlich: return "Mitscherlich";
        case Logistic: return "Logistico";
        case Gompertz: return "Gompertz";
        case LinearPlateau: return "Linear-plato";
        case QuadraticPlateau: return "Quadratico-plato";
        default: return "?";
    }
}

inline double eval(int m, const std::vector<double>& p, double x) {
    switch (m) {
        case Mitscherlich: return p[0] * (1.0 - std::exp(-p[2] * (x + p[1])));
        case Logistic: return p[0] / (1.0 + std::exp(-p[1] * (x - p[2])));
        case Gompertz: return p[0] * std::exp(-std::exp(-p[1] * (x - p[2])));
        case LinearPlateau: return p[0] + p[1] * std::min(x, p[2]);
        case QuadraticPlateau: {
            double x0 = p[2] != 0.0 ? -p[1] / (2.0 * p[2]) : std::numeric_limits<double>::infinity();
            double mm = std::min(x, x0);
            return p[0] + p[1] * mm + p[2] * mm * mm;
        }
        default: return std::numeric_limits<double>::quiet_NaN();
    }
}

inline double sse_of(int m, const std::vector<double>& p, const std::vector<double>& x, const std::vector<double>& y) {
    double s = 0.0;
    for (size_t i = 0; i < x.size(); ++i) {
        double r = y[i] - eval(m, p, x[i]);
        if (!std::isfinite(r)) return std::numeric_limits<double>::infinity();
        s += r * r;
    }
    return s;
}

// Least squares with a few columns (normal equations, Gauss-Jordan). Returns false if singular.
inline bool solve_sym(std::vector<std::vector<double>> A, std::vector<double> b, std::vector<double>& out) {
    int n = (int)b.size();
    for (int c = 0; c < n; ++c) {
        int piv = c;
        for (int r = c + 1; r < n; ++r) if (std::abs(A[r][c]) > std::abs(A[piv][c])) piv = r;
        if (std::abs(A[piv][c]) < 1e-300) return false;
        std::swap(A[c], A[piv]); std::swap(b[c], b[piv]);
        for (int r = 0; r < n; ++r) {
            if (r == c) continue;
            double f = A[r][c] / A[c][c];
            for (int k = c; k < n; ++k) A[r][k] -= f * A[c][k];
            b[r] -= f * b[c];
        }
    }
    out.resize(n);
    for (int i = 0; i < n; ++i) out[i] = b[i] / A[i][i];
    return true;
}

inline bool invert(std::vector<std::vector<double>> A, std::vector<std::vector<double>>& inv) {
    int n = (int)A.size();
    inv.assign(n, std::vector<double>(n, 0.0));
    for (int i = 0; i < n; ++i) inv[i][i] = 1.0;
    for (int c = 0; c < n; ++c) {
        int piv = c;
        for (int r = c + 1; r < n; ++r) if (std::abs(A[r][c]) > std::abs(A[piv][c])) piv = r;
        if (std::abs(A[piv][c]) < 1e-300) return false;
        std::swap(A[c], A[piv]); std::swap(inv[c], inv[piv]);
        double d = A[c][c];
        for (int k = 0; k < n; ++k) { A[c][k] /= d; inv[c][k] /= d; }
        for (int r = 0; r < n; ++r) {
            if (r == c) continue;
            double f = A[r][c];
            for (int k = 0; k < n; ++k) { A[r][k] -= f * A[c][k]; inv[r][k] -= f * inv[c][k]; }
        }
    }
    return true;
}

// y ~ basis columns (no weights): coefficients and SSE
inline double ls_fit(const std::vector<std::vector<double>>& cols, const std::vector<double>& y, std::vector<double>& coef) {
    int k = (int)cols.size(), n = (int)y.size();
    std::vector<std::vector<double>> A(k, std::vector<double>(k, 0.0));
    std::vector<double> b(k, 0.0);
    for (int i = 0; i < k; ++i) {
        for (int j = 0; j < k; ++j) for (int t = 0; t < n; ++t) A[i][j] += cols[i][t] * cols[j][t];
        for (int t = 0; t < n; ++t) b[i] += cols[i][t] * y[t];
    }
    if (!solve_sym(A, b, coef)) return std::numeric_limits<double>::infinity();
    double s = 0.0;
    for (int t = 0; t < n; ++t) {
        double f = 0.0;
        for (int i = 0; i < k; ++i) f += coef[i] * cols[i][t];
        s += (y[t] - f) * (y[t] - f);
    }
    return s;
}

// Central-difference Jacobian of f(x_i, p) with respect to p
inline std::vector<std::vector<double>> jacobian(int m, const std::vector<double>& p, const std::vector<double>& x, const std::vector<double>& scale) {
    size_t n = x.size(), k = p.size();
    std::vector<std::vector<double>> J(n, std::vector<double>(k));
    for (size_t j = 0; j < k; ++j) {
        double h = 1e-6 * std::max(std::abs(p[j]), scale[j]);
        std::vector<double> pp = p, pm = p;
        pp[j] += h; pm[j] -= h;
        for (size_t i = 0; i < n; ++i) J[i][j] = (eval(m, pp, x[i]) - eval(m, pm, x[i])) / (2 * h);
    }
    return J;
}

inline bool levenberg_marquardt(int m, std::vector<double>& p, const std::vector<double>& x, const std::vector<double>& y,
                                const std::vector<double>& scale, int max_iter = 500) {
    double sse = sse_of(m, p, x, y);
    if (!std::isfinite(sse)) return false;
    double lambda = 1e-3;
    size_t k = p.size(), n = x.size();
    for (int it = 0; it < max_iter; ++it) {
        auto J = jacobian(m, p, x, scale);
        std::vector<std::vector<double>> A(k, std::vector<double>(k, 0.0));
        std::vector<double> g(k, 0.0);
        for (size_t i = 0; i < n; ++i) {
            double r = y[i] - eval(m, p, x[i]);
            for (size_t a = 0; a < k; ++a) {
                g[a] += J[i][a] * r;
                for (size_t b = 0; b < k; ++b) A[a][b] += J[i][a] * J[i][b];
            }
        }
        bool improved = false;
        for (int tries = 0; tries < 30; ++tries) {
            auto B = A;
            for (size_t a = 0; a < k; ++a) B[a][a] += lambda * std::max(A[a][a], 1e-12);
            std::vector<double> d;
            if (!solve_sym(B, g, d)) { lambda *= 10; continue; }
            std::vector<double> q = p;
            for (size_t a = 0; a < k; ++a) q[a] += d[a];
            double s2 = sse_of(m, q, x, y);
            if (s2 < sse) {
                double rel = (sse - s2) / std::max(sse, 1e-300);
                double step = 0.0;
                for (size_t a = 0; a < k; ++a) step = std::max(step, std::abs(d[a]) / std::max(std::abs(q[a]), scale[a]));
                p = q; sse = s2; lambda = std::max(lambda / 10, 1e-12); improved = true;
                if (rel < 1e-15 && step < 1e-10) return true;
                break;
            }
            lambda *= 10;
        }
        if (!improved) return true;     // no step reduces the SSE: at the minimum (to machine precision)
    }
    return true;
}

// ----------------------------------------------------------------------------- starting values
inline std::vector<double> start_values(int m, const std::vector<double>& x, const std::vector<double>& y) {
    double xmin = *std::min_element(x.begin(), x.end()), xmax = *std::max_element(x.begin(), x.end());
    double range = std::max(xmax - xmin, 1e-9);
    size_t n = x.size();
    std::vector<double> best;
    double best_sse = std::numeric_limits<double>::infinity();
    std::vector<double> ones(n, 1.0), coef;
    if (m == Mitscherlich) {
        // y = alpha + beta exp(-c x): profile over c
        for (int i = 0; i <= 400; ++i) {
            double c = std::exp(std::log(0.01 / range) + i * (std::log(50.0 / range) - std::log(0.01 / range)) / 400);
            std::vector<double> e(n);
            for (size_t t = 0; t < n; ++t) e[t] = std::exp(-c * x[t]);
            double s = ls_fit({ ones, e }, y, coef);
            if (s < best_sse && coef[0] != 0.0 && -coef[1] / coef[0] > 0) {
                best_sse = s;
                best = { coef[0], -std::log(-coef[1] / coef[0]) / c, c };
            }
        }
    } else if (m == Logistic || m == Gompertz) {
        for (int i = 0; i < 80; ++i) {
            double mag = std::exp(std::log(0.2 / range) + i * (std::log(60.0 / range) - std::log(0.2 / range)) / 79);
            for (int sgn = -1; sgn <= 1; sgn += 2) {
                double k = sgn * mag;
                for (int j = 0; j <= 80; ++j) {
                    double x0 = xmin - 0.5 * range + j * 2.0 * range / 80;
                    std::vector<double> g(n);
                    for (size_t t = 0; t < n; ++t) g[t] = eval(m, { 1.0, k, x0 }, x[t]);
                    double s = ls_fit({ g }, y, coef);
                    if (s < best_sse) { best_sse = s; best = { coef[0], k, x0 }; }
                }
            }
        }
    } else if (m == LinearPlateau || m == QuadraticPlateau) {
        auto prof = [&](double x0, std::vector<double>& c) {
            std::vector<double> mm(n), q(n);
            for (size_t t = 0; t < n; ++t) {
                mm[t] = std::min(x[t], x0);
                q[t] = mm[t] * mm[t] - 2.0 * x0 * mm[t];        // quadratic-plateau: b = -2 c x0
            }
            return ls_fit({ ones, m == LinearPlateau ? mm : q }, y, c);
        };
        double bx = xmin;
        const int G = 4000;
        for (int i = 0; i <= G; ++i) {
            double x0 = xmin + range * i / G;
            double s = prof(x0, coef);
            if (s < best_sse) { best_sse = s; bx = x0; }
        }
        // golden section around the best grid point
        double lo = std::max(xmin, bx - range / G), hi = std::min(xmax, bx + range / G);
        const double gr = 0.6180339887498949;
        double c1 = hi - gr * (hi - lo), c2 = lo + gr * (hi - lo);
        double f1 = prof(c1, coef), f2 = prof(c2, coef);
        for (int it = 0; it < 200 && hi - lo > 1e-13 * std::max(1.0, std::abs(bx)); ++it) {
            if (f1 < f2) { hi = c2; c2 = c1; f2 = f1; c1 = hi - gr * (hi - lo); f1 = prof(c1, coef); }
            else { lo = c1; c1 = c2; f1 = f2; c2 = lo + gr * (hi - lo); f2 = prof(c2, coef); }
        }
        double x0 = 0.5 * (lo + hi);
        prof(x0, coef);
        if (m == LinearPlateau) best = { coef[0], coef[1], x0 };
        else best = { coef[0], -2.0 * coef[1] * x0, coef[1] };
    }
    return best;
}

// ----------------------------------------------------------------------------- fit + report
inline std::string fmt(double v) { return RegressionEngine::format_number(v, 6); }

inline RegressionResult fit(const std::vector<double>& x, const std::vector<double>& y, int m, double alpha = 0.05) {
    RegressionResult res;
    res.nonlinear = true;
    res.nl_model = m;
    res.model_name = model_name(m);
    size_t n = x.size();
    const int k = 3;
    res.n_obs = (int)n;
    if (n < (size_t)k + 2) { res.error_message = std::string("O modelo ") + model_name(m) + " precisa de pelo menos 5 pares (X, Y)."; return res; }
    res.x_min = *std::min_element(x.begin(), x.end());
    res.x_max = *std::max_element(x.begin(), x.end());
    double range = std::max(res.x_max - res.x_min, 1e-9);
    std::vector<double> p = start_values(m, x, y);
    if (p.size() != (size_t)k) {
        res.error_message = std::string("Nao foi possivel achar valores iniciais para o modelo ") + model_name(m) +
                            ": os dados nao tem a forma esperada (ex.: Mitscherlich precisa de resposta que cresce e estabiliza).";
        return res;
    }
    double ymax = 0.0;
    for (double v : y) ymax = std::max(ymax, std::abs(v));
    std::vector<double> scale(k, std::max(ymax, 1e-9));
    if (m == Mitscherlich) { scale[1] = range; scale[2] = 1.0 / range; }
    if (m == Logistic || m == Gompertz) { scale[1] = 1.0 / range; scale[2] = range; }
    if (m == LinearPlateau) { scale[1] = ymax / range; scale[2] = range; }
    if (m == QuadraticPlateau) { scale[1] = ymax / range; scale[2] = ymax / (range * range); }
    if (m != LinearPlateau) levenberg_marquardt(m, p, x, y, scale);   // linear-plateau: the profile is already exact
    if (m == QuadraticPlateau && !(p[2] < 0.0)) {
        res.error_message = "Quadratico-plato: a curva ajustada nao tem maximo (c >= 0); os dados nao mostram plato.";
        return res;
    }
    if (m == LinearPlateau || m == QuadraticPlateau) {
        double x0 = m == LinearPlateau ? p[2] : -p[1] / (2 * p[2]);
        int beyond = 0;
        for (double v : x) if (v > x0 + 1e-9 * range) ++beyond;
        if (!(x0 > res.x_min + 1e-9 * range) || beyond < 1) {
            res.error_message = std::string(model_name(m)) + ": o plato nao comeca dentro da faixa de X estudada (" + fmt(res.x_min) + " a " +
                                fmt(res.x_max) + "); os dados nao mostram estabilizacao. Use um modelo polinomial ou o Mitscherlich.";
            return res;
        }
    }
    double sse = sse_of(m, p, x, y);
    double ybar = 0.0;
    for (double v : y) ybar += v;
    ybar /= n;
    double sst = 0.0;
    for (double v : y) sst += (v - ybar) * (v - ybar);
    int df = (int)n - k;
    double s2 = sse / df;
    auto J = jacobian(m, p, x, scale);
    std::vector<std::vector<double>> A(k, std::vector<double>(k, 0.0)), inv;
    for (size_t i = 0; i < n; ++i) for (int a = 0; a < k; ++a) for (int b = 0; b < k; ++b) A[a][b] += J[i][a] * J[i][b];
    bool cov_ok = invert(A, inv);

    res.nl_params = p;
    res.ss_residual = sse; res.ss_total = sst; res.ss_regression = sst - sse;
    res.df_residual = df; res.df_total = (int)n - 1; res.df_regression = k - 1;
    res.ms_residual = s2;
    res.r_squared = sst > 0 ? 1.0 - sse / sst : 0.0;
    res.r_squared_adj = 1.0 - (1.0 - res.r_squared) * (n - 1.0) / df;
    res.standard_error_est = std::sqrt(s2);
    res.aic = n * (std::log(2 * 3.14159265358979323846) + 1.0 + std::log(sse / n)) + 2.0 * (k + 1);
    res.bic = n * (std::log(2 * 3.14159265358979323846) + 1.0 + std::log(sse / n)) + std::log((double)n) * (k + 1);

    const char* names[6][3] = { {}, { "A (assintota)", "b (deslocamento)", "c (taxa)" }, { "A (assintota)", "k (taxa)", "x0 (ponto de inflexao)" },
                                { "A (assintota)", "k (taxa)", "x0 (ponto de inflexao)" }, { "a (intercepto)", "b (inclinacao)", "x0 (inicio do plato)" },
                                { "a (intercepto)", "b (linear)", "c (quadratico)" } };
    for (int j = 0; j < k; ++j) {
        RegressionCoefficient c;
        c.degree = j;
        c.name = names[m][j];
        c.estimate = p[j];
        c.std_error = cov_ok ? std::sqrt(std::max(0.0, inv[j][j] * s2)) : std::numeric_limits<double>::quiet_NaN();
        c.t_calc = c.std_error > 0 ? p[j] / c.std_error : 0.0;
        c.p_value = c.std_error > 0 ? math::student_t_p_value(std::abs(c.t_calc), df, true) : 1.0;
        c.significance = c.p_value < 0.01 ? "**" : (c.p_value < 0.05 ? "*" : "ns");
        res.coefficients.push_back(c);
    }

    std::ostringstream eq;
    switch (m) {
        case Mitscherlich: eq << "Y = " << fmt(p[0]) << " * [1 - exp(-" << fmt(p[2]) << " * (X + " << fmt(p[1]) << "))]"; break;
        case Logistic: eq << "Y = " << fmt(p[0]) << " / [1 + exp(-" << fmt(p[1]) << " * (X - " << fmt(p[2]) << "))]"; break;
        case Gompertz: eq << "Y = " << fmt(p[0]) << " * exp(-exp(-" << fmt(p[1]) << " * (X - " << fmt(p[2]) << ")))"; break;
        case LinearPlateau: eq << "Y = " << fmt(p[0]) << " + " << fmt(p[1]) << " * X  (X < " << fmt(p[2]) << ");  Y = " << fmt(p[0] + p[1] * p[2]) << "  (X >= " << fmt(p[2]) << ")"; break;
        case QuadraticPlateau: {
            double x0 = -p[1] / (2 * p[2]);
            eq << "Y = " << fmt(p[0]) << " + " << fmt(p[1]) << " * X + " << fmt(p[2]) << " * X^2  (X < " << fmt(x0) << ");  Y = " << fmt(eval(m, p, x0)) << "  (X >= " << fmt(x0) << ")";
            break;
        }
    }
    std::string e = eq.str();
    for (size_t pos; (pos = e.find("+ -")) != std::string::npos; ) e.replace(pos, 3, "- ");
    for (size_t pos; (pos = e.find("- -")) != std::string::npos; ) e.replace(pos, 3, "+ ");
    res.equation_str = e;

    std::ostringstream o;
    std::string bar(89, '-');
    o << bar << "\n" << std::string(26, ' ') << "REGRESSAO NAO LINEAR: MODELO " << model_name(m) << "\n" << bar << "\n";
    o << "Observacoes: " << n << "   X de " << fmt(res.x_min) << " a " << fmt(res.x_max) << "\n";
    o << "Equacao: " << res.equation_str << "\n\n";
    o << std::left << std::setw(28) << "Parametro" << std::right << std::setw(14) << "Estimativa" << std::setw(14) << "Erro padrao"
      << std::setw(10) << "t" << std::setw(11) << "p-valor" << "  Signif\n" << bar << "\n";
    for (const auto& c : res.coefficients) {
        std::ostringstream pv;
        if (c.p_value < 0.0001) pv << "<0.0001"; else pv << std::fixed << std::setprecision(4) << c.p_value;
        o << std::left << std::setw(28) << c.name << std::right << std::setw(14) << fmt(c.estimate) << std::setw(14) << fmt(c.std_error)
          << std::setw(10) << std::fixed << std::setprecision(3) << c.t_calc << std::setw(11) << pv.str() << "  " << c.significance << "\n";
    }
    o << bar << "\n";
    o << "SQ do residuo = " << fmt(sse) << "   GL = " << df << "   QM do residuo = " << fmt(s2) << "   Erro padrao da estimativa = " << fmt(std::sqrt(s2)) << "\n";
    o << "R2 = " << std::fixed << std::setprecision(4) << res.r_squared << "   R2 ajustado = " << res.r_squared_adj
      << "   AIC = " << std::setprecision(2) << res.aic << "   BIC = " << res.bic << "\n";
    o << "(Em modelos nao lineares o R2 e so descritivo; para escolher entre modelos use o AIC: menor e melhor.)\n\n";
    o << "Interpretacao:\n";
    switch (m) {
        case Mitscherlich: {
            double x95 = -p[1] + std::log(20.0) / p[2];
            o << "  Producao maxima (assintota) = " << fmt(p[0]) << "\n";
            o << "  X para 95% da producao maxima = " << fmt(x95) << (x95 > res.x_max ? "  (fora da faixa estudada: extrapolacao)" : "") << "\n";
            break;
        }
        case Logistic:
            o << "  Assintota = " << fmt(p[0]) << ";  ponto de inflexao em X = " << fmt(p[2]) << " (Y = " << fmt(p[0] / 2) << ")\n";
            o << "  Taxa maxima de crescimento = A k / 4 = " << fmt(p[0] * p[1] / 4) << " por unidade de X\n";
            break;
        case Gompertz:
            o << "  Assintota = " << fmt(p[0]) << ";  ponto de inflexao em X = " << fmt(p[2]) << " (Y = A/e = " << fmt(p[0] / std::exp(1.0)) << ")\n";
            o << "  Taxa maxima de crescimento = A k / e = " << fmt(p[0] * p[1] / std::exp(1.0)) << " por unidade de X\n";
            break;
        case LinearPlateau:
            o << "  Plato a partir de X = " << fmt(p[2]) << " com Y = " << fmt(p[0] + p[1] * p[2]) << "\n";
            o << "  (dose de maxima eficiencia tecnica pelo modelo linear-plato)\n";
            break;
        case QuadraticPlateau: {
            double x0 = -p[1] / (2 * p[2]);
            o << "  Plato a partir de X = " << fmt(x0) << " com Y = " << fmt(eval(m, p, x0)) << "\n";
            o << "  (a parabola encontra o plato no seu ponto de maximo: x0 = -b / (2c))\n";
            break;
        }
    }
    res.formatted_report = o.str();
    return res;
}

// Fits every model (and the linear and quadratic polynomials) and ranks them by AIC
struct Comparison { std::vector<RegressionResult> fits; int best = -1; std::string report; };

inline Comparison compare_all(const std::vector<double>& x, const std::vector<double>& y) {
    Comparison c;
    for (int deg = 1; deg <= 2; ++deg) {
        RegressionResult r = RegressionEngine::fit_polynomial(x, y, deg);
        if (r.error_message.empty()) {
            size_t n = x.size();
            int k = deg + 1;
            r.aic = n * (std::log(2 * 3.14159265358979323846) + 1.0 + std::log(r.ss_residual / n)) + 2.0 * (k + 1);
            r.bic = n * (std::log(2 * 3.14159265358979323846) + 1.0 + std::log(r.ss_residual / n)) + std::log((double)n) * (k + 1);
        }
        c.fits.push_back(r);
    }
    for (int m = Mitscherlich; m <= QuadraticPlateau; ++m) c.fits.push_back(fit(x, y, m));
    double best_aic = std::numeric_limits<double>::infinity();
    for (size_t i = 0; i < c.fits.size(); ++i)
        if (c.fits[i].error_message.empty() && c.fits[i].aic < best_aic) { best_aic = c.fits[i].aic; c.best = (int)i; }
    std::ostringstream o;
    std::string bar(89, '-');
    o << bar << "\n" << std::string(22, ' ') << "COMPARACAO DE MODELOS DE REGRESSAO (AIC)\n" << bar << "\n";
    o << std::left << std::setw(22) << "Modelo" << std::right << std::setw(8) << "Param." << std::setw(16) << "SQ residuo" << std::setw(10) << "R2"
      << std::setw(12) << "AIC" << std::setw(12) << "BIC" << std::setw(10) << "dAIC" << "\n" << bar << "\n";
    for (size_t i = 0; i < c.fits.size(); ++i) {
        const auto& r = c.fits[i];
        std::string name = i == 0 ? "Linear" : i == 1 ? "Quadratico" : r.model_name;
        int k = i == 0 ? 2 : i == 1 ? 3 : 3;
        if (!r.error_message.empty()) {
            o << std::left << std::setw(22) << name << std::right << std::setw(8) << k << "   nao ajustado\n";
            continue;
        }
        o << std::left << std::setw(22) << (name + ((int)i == c.best ? " *" : "")) << std::right << std::setw(8) << k << std::setw(16) << fmt(r.ss_residual)
          << std::setw(10) << std::fixed << std::setprecision(4) << r.r_squared << std::setw(12) << std::setprecision(2) << r.aic
          << std::setw(12) << r.bic << std::setw(10) << r.aic - best_aic << "\n";
    }
    o << bar << "\n";
    o << "* menor AIC. Diferencas de AIC menores que 2 indicam modelos praticamente equivalentes;\n"
         "  nesse caso prefira o mais simples ou o que tem interpretacao biologica para o seu experimento.\n";
    for (size_t i = 2; i < c.fits.size(); ++i)
        if (!c.fits[i].error_message.empty()) o << c.fits[i].model_name << ": " << c.fits[i].error_message << "\n";
    c.report = o.str();
    return c;
}

} // namespace nl
} // namespace core
} // namespace datavance
