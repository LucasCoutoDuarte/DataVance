#pragma once
// Analysis of covariance (ANCOVA) with one covariate, in DIC or DBC (header-only).
// Least squares with reference-coded dummies; every sum of squares is an extra sum of squares
// (model without the term minus full model), so unbalanced DIC and DBC with missing plots are handled
// (equal to car::Anova(type = 2) / the last term of anova(lm) in R).
//   Full model: y = mu + bloco + trat + b x + e
//   Adjusted means: prediction at the overall mean of x, averaging the blocks (as emmeans).
//   Pairwise comparisons: Tukey (Tukey-Kramer with the exact SE of each difference, as emmeans pairs()).
//   Slope homogeneity: F for trat:x;  covariate vs treatments: ANOVA of x (the treatments should not affect x).
//   Relative efficiency (Steel & Torrie): QMr(ANOVA) / [QMr(ANCOVA) (1 + QMtrat(x) / SQres(x))]

#include "anova.h"
#include "distributions.h"
#include "mean_tests.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace datavance {
namespace core {
namespace ancova {

struct Fit { bool ok = false; std::vector<double> beta; std::vector<std::vector<double>> inv; double sse = 0.0; int p = 0; };

inline bool invert_matrix(std::vector<std::vector<double>> A, std::vector<std::vector<double>>& inv) {
    int n = (int)A.size();
    inv.assign(n, std::vector<double>(n, 0.0));
    for (int i = 0; i < n; ++i) inv[i][i] = 1.0;
    double scale = 0.0;
    for (int i = 0; i < n; ++i) scale = std::max(scale, std::abs(A[i][i]));
    for (int c = 0; c < n; ++c) {
        int piv = c;
        for (int r = c + 1; r < n; ++r) if (std::abs(A[r][c]) > std::abs(A[piv][c])) piv = r;
        if (std::abs(A[piv][c]) <= 1e-11 * std::max(scale, 1e-300)) return false;
        std::swap(A[c], A[piv]); std::swap(inv[c], inv[piv]);
        double d = A[c][c];
        for (int k = 0; k < n; ++k) { A[c][k] /= d; inv[c][k] /= d; }
        for (int r = 0; r < n; ++r) {
            if (r == c || A[r][c] == 0.0) continue;
            double f = A[r][c];
            for (int k = 0; k < n; ++k) { A[r][k] -= f * A[c][k]; inv[r][k] -= f * inv[c][k]; }
        }
    }
    return true;
}

// X: rows of the design matrix
inline Fit ols(const std::vector<std::vector<double>>& X, const std::vector<double>& y) {
    Fit f;
    size_t n = y.size();
    int p = X.empty() ? 0 : (int)X[0].size();
    f.p = p;
    std::vector<std::vector<double>> A(p, std::vector<double>(p, 0.0));
    std::vector<double> b(p, 0.0);
    for (size_t i = 0; i < n; ++i)
        for (int a = 0; a < p; ++a) {
            b[a] += X[i][a] * y[i];
            for (int c = 0; c < p; ++c) A[a][c] += X[i][a] * X[i][c];
        }
    if (!invert_matrix(A, f.inv)) return f;
    f.beta.assign(p, 0.0);
    for (int a = 0; a < p; ++a) for (int c = 0; c < p; ++c) f.beta[a] += f.inv[a][c] * b[c];
    for (size_t i = 0; i < n; ++i) {
        double fit = 0.0;
        for (int a = 0; a < p; ++a) fit += X[i][a] * f.beta[a];
        f.sse += (y[i] - fit) * (y[i] - fit);
    }
    f.ok = true;
    return f;
}

struct Pair { int i = 0, j = 0; double diff = 0.0, se = 0.0, t = 0.0, p = 1.0; };

struct Result {
    bool ok = false;
    std::string error;
    AnovaResult anova;                     // table + adjusted means (treatment_means) for the chart and the report
    std::vector<TreatmentMean> raw_means;  // unadjusted means of y
    std::vector<double> mean_x;            // covariate mean per treatment
    double grand_x = 0.0;
    double slope = 0.0, slope_se = 0.0, slope_t = 0.0, slope_p = 1.0;
    double homog_f = 0.0, homog_p = 1.0; int homog_df1 = 0, homog_df2 = 0; bool homog_ok = false;
    double xtrt_f = 0.0, xtrt_p = 1.0; int xtrt_df1 = 0, xtrt_df2 = 0;
    double ms_anova = 0.0, rel_eff = 0.0;
    std::vector<Pair> pairs;
    std::vector<double> fitted, residuals;  // full model, for the residual plots
    std::string report;
};

inline std::string f4(double v) { std::ostringstream o; o << std::fixed << std::setprecision(4) << v; return o.str(); }
inline std::string pstr(double p) { return p < 0.0001 ? std::string("<0.0001") : f4(p); }

inline AnovaRow row(RowKind kind, const std::string& s, int df, double ss, double ms_den, int df_den, bool has_f) {
    AnovaRow r;
    r.kind = kind; r.source = s; r.df = df; r.ss = ss; r.ms = df > 0 ? ss / df : 0.0; r.has_f = has_f;
    r.f_calc = 0.0; r.f_tab_5 = 0.0; r.f_tab_1 = 0.0; r.p_value = 1.0; r.significance = "";
    if (has_f && ms_den > 0 && df > 0) {
        r.f_calc = r.ms / ms_den;
        r.f_tab_5 = math::f_inv_cdf(0.95, df, df_den);
        r.f_tab_1 = math::f_inv_cdf(0.99, df, df_den);
        r.p_value = math::f_p_value(r.f_calc, df, df_den);
        r.significance = math::significance_code(r.p_value);
    }
    return r;
}

// trt[i] in 0..t-1; blk[i] in 0..b-1 or -1 for DIC (pass an empty vector for DIC)
inline Result run(const std::vector<int>& trt_in, const std::vector<int>& blk_in, const std::vector<double>& x_in, const std::vector<double>& y_in,
                  const std::vector<std::string>& trt_names, const std::vector<std::string>& blk_names, const std::string& x_name,
                  const std::string& y_name, double alpha = 0.05) {
    Result R;
    bool blocks = !blk_in.empty();
    std::vector<int> trt, blk;
    std::vector<double> x, y;
    for (size_t i = 0; i < y_in.size(); ++i) {
        if (!std::isfinite(x_in[i]) || !std::isfinite(y_in[i]) || trt_in[i] < 0 || (blocks && blk_in[i] < 0)) continue;
        trt.push_back(trt_in[i]); x.push_back(x_in[i]); y.push_back(y_in[i]);
        if (blocks) blk.push_back(blk_in[i]);
    }
    int t = (int)trt_names.size(), b = blocks ? (int)blk_names.size() : 0;
    int n = (int)y.size();
    std::vector<int> nt(t, 0);
    for (int v : trt) nt[v]++;
    for (int i = 0; i < t; ++i)
        if (nt[i] < 1) { R.error = "O tratamento '" + trt_names[i] + "' nao tem nenhuma observacao completa (covariavel e resposta)."; return R; }
    if (t < 2) { R.error = "A ANCOVA precisa de pelo menos 2 tratamentos."; return R; }
    int df_e = n - 1 - (blocks ? b - 1 : 0) - (t - 1) - 1;
    if (df_e < 1) { R.error = "Observacoes insuficientes para a ANCOVA: o residuo ficaria sem graus de liberdade."; return R; }

    // design matrices for the nested models
    auto build = [&](bool use_blk, bool use_trt, bool use_x, bool use_int) {
        std::vector<std::vector<double>> X(n);
        for (int i = 0; i < n; ++i) {
            auto& r = X[i];
            r.push_back(1.0);
            if (use_blk && blocks) for (int k = 1; k < b; ++k) r.push_back(blk[i] == k ? 1.0 : 0.0);
            if (use_trt) for (int k = 1; k < t; ++k) r.push_back(trt[i] == k ? 1.0 : 0.0);
            if (use_x) r.push_back(x[i]);
            if (use_int) for (int k = 1; k < t; ++k) r.push_back(trt[i] == k ? x[i] : 0.0);
        }
        return X;
    };
    auto Xfull = build(true, true, true, false);
    Fit full = ols(Xfull, y);
    if (!full.ok) { R.error = "Os dados nao permitem ajustar o modelo (covariavel constante ou combinacoes de tratamentos e blocos ausentes)."; return R; }
    for (int i = 0; i < n; ++i) {
        double fv = 0.0;
        for (int a = 0; a < full.p; ++a) fv += Xfull[i][a] * full.beta[a];
        R.fitted.push_back(fv);
        R.residuals.push_back(y[i] - fv);
    }
    Fit no_trt = ols(build(true, false, true, false), y);
    Fit no_x = ols(build(true, true, false, false), y);
    Fit no_blk = blocks ? ols(build(false, true, true, false), y) : Fit();
    Fit inter = ols(build(true, true, true, true), y);
    double ybar = 0.0, xbar = 0.0;
    for (int i = 0; i < n; ++i) { ybar += y[i]; xbar += x[i]; }
    ybar /= n; xbar /= n;
    double sst = 0.0;
    for (double v : y) sst += (v - ybar) * (v - ybar);
    double mse = full.sse / df_e;

    AnovaResult& A = R.anova;
    A.design = DesignKind::Ancova;
    A.blocks = blocks;
    A.design_name = blocks ? "Analise de Covariancia (ANCOVA) em Blocos ao Acaso" : "Analise de Covariancia (ANCOVA) Inteiramente Casualizada";
    if (blocks) A.table.push_back(row(RowKind::Block, "Blocos", b - 1, no_blk.sse - full.sse, mse, df_e, true));
    A.table.push_back(row(RowKind::Factor, "Covariavel (" + x_name + ")", 1, no_x.sse - full.sse, mse, df_e, true));
    A.table.push_back(row(RowKind::Factor, "Tratamentos (ajustados)", t - 1, no_trt.sse - full.sse, mse, df_e, true));
    A.table.push_back(row(RowKind::Error, "Residuo", df_e, full.sse, 0, 0, false));
    A.table.push_back(row(RowKind::Total, "Total", n - 1, sst, 0, 0, false));
    A.ms_error = mse;
    A.df_error = df_e;
    A.grand_mean = ybar;
    A.total_n = n;
    A.cv_percent = ybar != 0 ? 100.0 * std::sqrt(mse) / std::abs(ybar) : 0.0;

    int ix = 1 + (blocks ? b - 1 : 0) + (t - 1);          // index of the slope in beta
    R.slope = full.beta[ix];
    R.slope_se = std::sqrt(full.inv[ix][ix] * mse);
    R.slope_t = R.slope / R.slope_se;
    R.slope_p = math::student_t_p_value(std::abs(R.slope_t), df_e, true);
    R.grand_x = xbar;

    if (inter.ok) {
        R.homog_df1 = t - 1;
        R.homog_df2 = df_e - (t - 1);
        if (R.homog_df2 > 0) {
            R.homog_ok = true;
            R.homog_f = ((full.sse - inter.sse) / R.homog_df1) / (inter.sse / R.homog_df2);
            R.homog_p = math::f_p_value(R.homog_f, R.homog_df1, R.homog_df2);
        }
    }
    // covariate against treatments (and blocks)
    {
        Fit xf = ols(build(true, true, false, false), x), xr = ols(build(true, false, false, false), x);
        R.xtrt_df1 = t - 1;
        R.xtrt_df2 = n - 1 - (blocks ? b - 1 : 0) - (t - 1);
        if (xf.ok && xr.ok && R.xtrt_df2 > 0 && xf.sse > 0) {
            double ms_t = (xr.sse - xf.sse) / R.xtrt_df1;
            R.xtrt_f = ms_t / (xf.sse / R.xtrt_df2);
            R.xtrt_p = math::f_p_value(R.xtrt_f, R.xtrt_df1, R.xtrt_df2);
            // efficiency relative to the ANOVA without the covariate
            R.ms_anova = no_x.sse / (df_e + 1);
            R.rel_eff = 100.0 * R.ms_anova / (mse * (1.0 + ms_t / xf.sse));
        }
    }

    // means
    std::vector<double> sy(t, 0.0), sx(t, 0.0), syy(t, 0.0);
    for (int i = 0; i < n; ++i) { sy[trt[i]] += y[i]; sx[trt[i]] += x[i]; syy[trt[i]] += y[i] * y[i]; }
    int p = full.p;
    auto L_of = [&](int k) {
        std::vector<double> L(p, 0.0);
        L[0] = 1.0;
        if (blocks) for (int j = 1; j < b; ++j) L[j] = 1.0 / b;
        if (k > 0) L[(blocks ? b - 1 : 0) + k] = 1.0;
        L[ix] = xbar;
        return L;
    };
    auto quad = [&](const std::vector<double>& L) {
        double s = 0.0;
        for (int a = 0; a < p; ++a) for (int c = 0; c < p; ++c) s += L[a] * full.inv[a][c] * L[c];
        return s;
    };
    R.mean_x.assign(t, 0.0);
    std::vector<std::vector<double>> Ls(t);
    for (int k = 0; k < t; ++k) {
        Ls[k] = L_of(k);
        TreatmentMean m;
        m.id = k + 1;
        m.label = trt_names[k];
        m.n = nt[k];
        m.mean = 0.0;
        for (int a = 0; a < p; ++a) m.mean += Ls[k][a] * full.beta[a];
        m.sum = m.mean * nt[k];
        m.std_error = std::sqrt(quad(Ls[k]) * mse);
        A.treatment_means.push_back(m);
        TreatmentMean r = m;
        r.mean = sy[k] / nt[k];
        r.sum = sy[k];
        r.std_dev = nt[k] > 1 ? std::sqrt(std::max(0.0, (syy[k] - sy[k] * sy[k] / nt[k]) / (nt[k] - 1))) : 0.0;
        r.std_error = r.std_dev / std::sqrt((double)nt[k]);
        R.raw_means.push_back(r);
        A.treatment_means.back().std_dev = r.std_dev;           // observed SD of the replications (chart option "desvio padrao")
        R.mean_x[k] = sx[k] / nt[k];
    }
    // pairwise Tukey on adjusted means
    std::vector<std::vector<bool>> diff(t, std::vector<bool>(t, false));
    std::vector<std::vector<double>> pmat(t, std::vector<double>(t, 1.0));
    for (int i = 0; i < t; ++i)
        for (int j = i + 1; j < t; ++j) {
            std::vector<double> L(p);
            for (int a = 0; a < p; ++a) L[a] = Ls[i][a] - Ls[j][a];
            Pair pr;
            pr.i = i; pr.j = j;
            pr.diff = A.treatment_means[i].mean - A.treatment_means[j].mean;
            pr.se = std::sqrt(quad(L) * mse);
            pr.t = pr.diff / pr.se;
            pr.p = t > 2 ? math::studentized_range_p_value(std::abs(pr.t) * std::sqrt(2.0), t, df_e)
                         : math::student_t_p_value(std::abs(pr.t), df_e, true);
            R.pairs.push_back(pr);
            pmat[i][j] = pmat[j][i] = pr.p;
        }
    // letters (means in decreasing order)
    std::vector<int> ord(t);
    for (int i = 0; i < t; ++i) ord[i] = i;
    std::sort(ord.begin(), ord.end(), [&](int a, int c) { return A.treatment_means[a].mean > A.treatment_means[c].mean; });
    auto letters = [&](double a, bool upper) {
        std::vector<TreatmentMean> om;
        for (int k : ord) om.push_back(A.treatment_means[k]);
        std::vector<std::vector<bool>> d(t, std::vector<bool>(t, false));
        for (int u = 0; u < t; ++u) for (int v = 0; v < t; ++v) d[u][v] = u != v && pmat[ord[u]][ord[v]] < a;
        MeanTestEngine::assign_letters(om, d, upper);
        for (int u = 0; u < t; ++u) {
            if (upper) A.treatment_means[ord[u]].group_1 = om[u].group_1.empty() ? om[u].group_5 : om[u].group_1;
            else A.treatment_means[ord[u]].group_5 = om[u].group_5;
        }
    };
    letters(alpha, false);
    letters(0.01, true);
    R.ok = true;

    // ------------------------------------------------------------------ report
    std::ostringstream o;
    std::string bar(89, '-'), dbar(89, '=');
    o << dbar << "\n" << std::string(24, ' ') << "ANALISE DE COVARIANCIA (ANCOVA)\n" << dbar << "\n";
    o << "Delineamento: " << (blocks ? "blocos ao acaso (DBC)" : "inteiramente casualizado (DIC)") << "   Resposta: " << y_name << "   Covariavel: " << x_name
      << "\nObservacoes completas: " << n << "   Tratamentos: " << t << (blocks ? "   Blocos: " + std::to_string(b) : std::string()) << "\n\n";
    o << std::left << std::setw(30) << "Fonte de Variacao" << std::right << std::setw(5) << "GL" << std::setw(15) << "SQ" << std::setw(15) << "QM"
      << std::setw(11) << "F calc" << std::setw(10) << "p-valor" << "  Signif\n" << bar << "\n";
    for (const auto& r : A.table) {
        o << std::left << std::setw(30) << r.source << std::right << std::setw(5) << r.df << std::setw(15) << f4(r.ss);
        if (r.kind == RowKind::Total) { o << "\n"; continue; }
        o << std::setw(15) << f4(r.ms);
        if (r.has_f) o << std::setw(11) << f4(r.f_calc) << std::setw(10) << pstr(r.p_value) << "  " << r.significance;
        o << "\n";
    }
    o << bar << "\n";
    o << "SQ ajustadas (cada termo ajustado para os demais, como car::Anova tipo II). Media geral = " << f4(ybar)
      << "   CV ajustado = " << std::fixed << std::setprecision(2) << A.cv_percent << "%\n\n";
    o << "Coeficiente de regressao comum (b) = " << f4(R.slope) << "   EP = " << f4(R.slope_se) << "   t = " << f4(R.slope_t) << "   p = " << pstr(R.slope_p) << "\n";
    o << (R.slope_p < alpha ? "  A covariavel tem efeito significativo sobre a resposta: o ajuste e justificado.\n"
                            : "  A covariavel nao tem efeito significativo: a ANOVA sem covariavel tambem e adequada.\n");
    if (R.homog_ok)
        o << "Homogeneidade das inclinacoes (Tratamentos x Covariavel): F = " << f4(R.homog_f) << " (" << R.homog_df1 << " e " << R.homog_df2
          << " GL)   p = " << pstr(R.homog_p) << "\n"
          << (R.homog_p < 0.05 ? "  ATENCAO: as retas nao sao paralelas (p < 0,05); a ANCOVA com inclinacao comum nao e adequada.\n"
                                 "  Compare os tratamentos em valores especificos da covariavel ou analise cada tratamento.\n"
                               : "  As inclinacoes podem ser consideradas iguais (pressuposto atendido).\n");
    o << "Covariavel x Tratamentos (ANOVA da covariavel): F = " << f4(R.xtrt_f) << "   p = " << pstr(R.xtrt_p) << "\n"
      << (R.xtrt_p < 0.05 ? "  ATENCAO: os tratamentos afetaram a covariavel; o ajuste pode remover parte do efeito dos tratamentos.\n"
                            "  Use como covariavel algo medido antes dos tratamentos agirem (ex.: estande inicial, peso inicial).\n"
                          : "  A covariavel nao difere entre tratamentos (pressuposto atendido).\n");
    if (R.rel_eff > 0)
        o << "Eficiencia relativa da ANCOVA em relacao a ANOVA sem covariavel = " << std::fixed << std::setprecision(1) << R.rel_eff
          << "%  (" << (R.rel_eff > 100 ? "a covariavel reduziu o erro" : "sem ganho de precisao") << ")\n";
    o << "\n" << bar << "\n" << std::string(22, ' ') << "MEDIAS AJUSTADAS PARA " << x_name << " = " << f4(xbar) << " (teste de Tukey)\n" << bar << "\n";
    o << std::left << std::setw(20) << "Tratamento" << std::right << std::setw(5) << "n" << std::setw(13) << "Media X" << std::setw(15) << "Media obs."
      << std::setw(15) << "Media ajust." << std::setw(10) << "EP" << "  Grupos\n" << bar << "\n";
    for (int k : ord) {
        const auto& m = A.treatment_means[k];
        std::string name = m.label.size() > 19 ? m.label.substr(0, 19) : m.label;
        o << std::left << std::setw(20) << name << std::right << std::setw(5) << m.n << std::setw(13) << f4(R.mean_x[k]) << std::setw(15) << f4(R.raw_means[k].mean)
          << std::setw(15) << f4(m.mean) << std::setw(10) << f4(m.std_error) << "  " << m.group_5 << "\n";
    }
    o << bar << "\n";
    o << "Medias ajustadas seguidas pela mesma letra nao diferem pelo teste de Tukey (alfa = " << std::setprecision(2) << alpha << ").\n"
         "Media ajustada = media prevista para todos os tratamentos com a mesma covariavel (" << x_name << " = " << f4(xbar) << ").\n"
         "Cada comparacao usa o erro padrao exato da diferenca, que depende de quanto as medias de X diferem (Tukey-Kramer).\n";
    o << "\nComparacoes duas a duas (Tukey):\n";
    o << std::left << std::setw(36) << "Contraste" << std::right << std::setw(13) << "Diferenca" << std::setw(11) << "EP" << std::setw(10) << "t"
      << std::setw(11) << "p (Tukey)" << "\n";
    for (const auto& pr : R.pairs) {
        std::string c = trt_names[pr.i] + " - " + trt_names[pr.j];
        if (c.size() > 35) c = c.substr(0, 35);
        o << std::left << std::setw(36) << c << std::right << std::setw(13) << f4(pr.diff) << std::setw(11) << f4(pr.se) << std::setw(10) << f4(pr.t)
          << std::setw(11) << pstr(pr.p) << (pr.p < alpha ? "  *" : "") << "\n";
    }
    R.report = o.str();
    return R;
}

} // namespace ancova
} // namespace core
} // namespace datavance
