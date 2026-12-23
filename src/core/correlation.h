#pragma once
// Correlation matrix (header-only): Pearson or Spearman, pairwise complete observations,
// p-values (t with n - 2 GL, as cor.test for Pearson; for Spearman the same t approximation used by
// Hmisc::rcorr and psych::corr.test), 95% confidence interval (Fisher z, as cor.test) and adjustment of the
// p-values for multiple tests (Holm, Bonferroni, Benjamini-Hochberg, as p.adjust).

#include "i18n.h"
#include "distributions.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace datavance {
namespace core {
namespace corr {

enum Method { Pearson = 0, Spearman = 1 };
enum Adjust { None = 0, Holm = 1, Bonferroni = 2, BH = 3 };

inline std::vector<double> ranks(const std::vector<double>& v) {     // average ranks for ties
    size_t n = v.size();
    std::vector<size_t> idx(n);
    for (size_t i = 0; i < n; ++i) idx[i] = i;
    std::sort(idx.begin(), idx.end(), [&](size_t a, size_t b) { return v[a] < v[b]; });
    std::vector<double> r(n);
    for (size_t i = 0; i < n;) {
        size_t j = i;
        while (j + 1 < n && v[idx[j + 1]] == v[idx[i]]) ++j;
        double avg = (i + j) / 2.0 + 1.0;
        for (size_t k = i; k <= j; ++k) r[idx[k]] = avg;
        i = j + 1;
    }
    return r;
}

inline double pearson(const std::vector<double>& x, const std::vector<double>& y) {
    size_t n = x.size();
    double mx = 0, my = 0;
    for (size_t i = 0; i < n; ++i) { mx += x[i]; my += y[i]; }
    mx /= n; my /= n;
    double sxy = 0, sxx = 0, syy = 0;
    for (size_t i = 0; i < n; ++i) { sxy += (x[i] - mx) * (y[i] - my); sxx += (x[i] - mx) * (x[i] - mx); syy += (y[i] - my) * (y[i] - my); }
    if (sxx <= 0 || syy <= 0) return std::nan("");
    return std::max(-1.0, std::min(1.0, sxy / std::sqrt(sxx * syy)));
}

// p.adjust for a vector of p-values
inline std::vector<double> p_adjust(const std::vector<double>& p, int method) {
    size_t m = p.size();
    std::vector<double> out(p);
    if (method == None || m == 0) return out;
    std::vector<size_t> o(m);
    for (size_t i = 0; i < m; ++i) o[i] = i;
    if (method == Bonferroni) { for (auto& v : out) v = std::min(1.0, v * m); return out; }
    if (method == Holm) {
        std::sort(o.begin(), o.end(), [&](size_t a, size_t b) { return p[a] < p[b]; });
        double run = 0.0;
        for (size_t k = 0; k < m; ++k) { run = std::max(run, std::min(1.0, (m - k) * p[o[k]])); out[o[k]] = run; }
        return out;
    }
    // Benjamini-Hochberg
    std::sort(o.begin(), o.end(), [&](size_t a, size_t b) { return p[a] > p[b]; });
    double run = 1.0;
    for (size_t k = 0; k < m; ++k) {
        double rank = (double)(m - k);
        run = std::min(run, std::min(1.0, p[o[k]] * m / rank));
        out[o[k]] = run;
    }
    return out;
}

struct Pair { int i = 0, j = 0, n = 0; double r = 0, t = 0, p = 1, p_adj = 1, lo = 0, hi = 0; };

struct Result {
    bool ok = false;
    std::string error;
    int method = Pearson, adjust = None;
    std::vector<std::string> names;
    std::vector<std::vector<double>> r, p, p_adj;   // k x k (diagonal r = 1, p = 0)
    std::vector<std::vector<int>> n;
    std::vector<Pair> pairs;
    std::string report;
};

inline std::string f3(double v) { i18n::Out o; o << std::fixed << std::setprecision(3) << v; return o.str(); }
inline std::string f4(double v) { i18n::Out o; o << std::fixed << std::setprecision(4) << v; return o.str(); }
inline std::string ps(double p) { return p < 0.0001 ? std::string("<0.0001") : f4(p); }
inline std::string stars(double p) { return p < 0.01 ? "**" : (p < 0.05 ? "*" : ""); }

inline std::string method_name(int m) { return m == Spearman ? tr("rep.spearman_postos") : "Pearson"; }
inline std::string adjust_name(int a) {
    switch (a) { case Holm: return "Holm"; case Bonferroni: return "Bonferroni"; case BH: return "Benjamini-Hochberg (FDR)"; default: return tr("rep.nenhum"); }
}

// cols[c][row]: one vector per variable (NaN = missing)
inline Result run(const std::vector<std::vector<double>>& cols, const std::vector<std::string>& names, int method, int adjust) {
    Result R;
    R.method = method; R.adjust = adjust; R.names = names;
    int k = (int)cols.size();
    if (k < 2) { R.error = tr("rep.a_matriz_de_correlacao_precisa_de_pelo"); return R; }
    R.r.assign(k, std::vector<double>(k, 1.0));
    R.p.assign(k, std::vector<double>(k, 0.0));
    R.p_adj = R.p;
    R.n.assign(k, std::vector<int>(k, 0));
    for (int i = 0; i < k; ++i)
        for (int j = i; j < k; ++j) {
            std::vector<double> x, y;
            for (size_t row = 0; row < cols[i].size() && row < cols[j].size(); ++row)
                if (std::isfinite(cols[i][row]) && std::isfinite(cols[j][row])) { x.push_back(cols[i][row]); y.push_back(cols[j][row]); }
            int n = (int)x.size();
            R.n[i][j] = R.n[j][i] = n;
            if (i == j) continue;
            Pair pr;
            pr.i = i; pr.j = j; pr.n = n;
            if (n >= 3) {
                if (method == Spearman) { x = ranks(x); y = ranks(y); }
                pr.r = pearson(x, y);
            } else pr.r = std::nan("");
            if (std::isfinite(pr.r)) {
                double df = n - 2.0;
                if (std::abs(pr.r) >= 1.0) { pr.t = pr.r > 0 ? 1e300 : -1e300; pr.p = 0.0; }
                else { pr.t = pr.r * std::sqrt(df / (1.0 - pr.r * pr.r)); pr.p = math::student_t_p_value(std::abs(pr.t), df, true); }
                if (n > 3 && std::abs(pr.r) < 1.0) {
                    double z = std::atanh(pr.r), se = 1.0 / std::sqrt(n - 3.0), q = math::normal_inv_cdf(0.975);
                    pr.lo = std::tanh(z - q * se); pr.hi = std::tanh(z + q * se);
                } else { pr.lo = pr.hi = pr.r; }
            } else pr.p = std::nan("");
            R.pairs.push_back(pr);
        }
    std::vector<double> pv;
    std::vector<size_t> valid;
    for (size_t q = 0; q < R.pairs.size(); ++q) if (std::isfinite(R.pairs[q].p)) { pv.push_back(R.pairs[q].p); valid.push_back(q); }
    auto adj = p_adjust(pv, adjust);
    for (size_t q = 0; q < R.pairs.size(); ++q) R.pairs[q].p_adj = R.pairs[q].p;
    for (size_t u = 0; u < valid.size(); ++u) R.pairs[valid[u]].p_adj = adj[u];
    for (const auto& pr : R.pairs) {
        R.r[pr.i][pr.j] = R.r[pr.j][pr.i] = pr.r;
        R.p[pr.i][pr.j] = R.p[pr.j][pr.i] = pr.p;
        R.p_adj[pr.i][pr.j] = R.p_adj[pr.j][pr.i] = pr.p_adj;
    }
    R.ok = true;

    // ------------------------------------------------------------- report
    i18n::Out o;
    std::string bar(89, '-');
    o << bar << "\n" << std::string(22, ' ') << tr("rep.matriz_de_correlacao_2") << method_name(method) << ")\n" << bar << "\n";
    bool same_n = true;
    int n0 = R.pairs.empty() ? 0 : R.pairs[0].n;
    for (const auto& pr : R.pairs) if (pr.n != n0) same_n = false;
    o << tr("rep.variaveis") << k << "   " << (same_n ? tr("rep.observacoes_por_par") + std::to_string(n0)
                                              : std::string(tr("rep.observacoes_por_par_variam_pares")))
      << tr("rep.ajuste_dos_p_valores") << adjust_name(adjust) << "\n\n";
    // short labels for the columns
    std::vector<std::string> lab(k);
    for (int i = 0; i < k; ++i) lab[i] = std::to_string(i + 1) + "." + i18n::clip(names[i], 6);
    int w = 10;
    o << std::left << std::setw(22) << "" << std::right;
    for (int j = 0; j < k; ++j) o << std::setw(w - 2) << i18n::clip(lab[j], w - 3) << "  ";
    o << "\n";
    for (int i = 0; i < k; ++i) {
        std::string nm = std::to_string(i + 1) + ". " + names[i];
        nm = i18n::clip(nm, 21);
        o << std::left << std::setw(22) << nm << std::right;
        for (int j = 0; j < k; ++j) {
            std::string cell;
            if (j == i) cell = "1";
            else if (j > i) cell = "";
            else cell = std::isfinite(R.r[i][j]) ? f3(R.r[i][j]) : "-";
            std::string st = (j < i && std::isfinite(R.r[i][j])) ? stars(R.p_adj[i][j]) : "";
            o << std::setw(w - 2) << cell << std::left << std::setw(2) << st << std::right;   // stars do not shift the column
        }
        o << "\n";
    }
    o << bar << "\n";
    o << "** p < 0,01;  * p < 0,05" << (adjust != None ? std::string(tr("rep.p_ajustado_por")) + adjust_name(adjust) + ")" : std::string("")) << ".\n";
    if (method == Spearman)
        o << tr("rep.spearman_correlacao_entre_os_postos");
    o << tr("rep.pares_em_ordem_de_r_ic_95_de_fisher");
    o << std::left << std::setw(36) << tr("rep.par") << std::right << std::setw(6) << "n" << std::setw(9) << "r" << std::setw(20) << tr("rep.ic_95")
      << std::setw(11) << "p" << std::setw(11) << tr("rep.p_ajust") << "\n";
    std::vector<Pair> sorted = R.pairs;
    std::sort(sorted.begin(), sorted.end(), [](const Pair& a, const Pair& b) {
        double ra = std::isfinite(a.r) ? std::abs(a.r) : -1, rb = std::isfinite(b.r) ? std::abs(b.r) : -1;
        return ra > rb;
    });
    for (const auto& pr : sorted) {
        std::string nm = names[pr.i] + " x " + names[pr.j];
        nm = i18n::clip(nm, 35);
        o << std::left << std::setw(36) << nm << std::right << std::setw(6) << pr.n;
        if (!std::isfinite(pr.r)) { o << tr("rep.sem_variacao_ou_n_3"); continue; }
        o << std::setw(9) << f3(pr.r) << std::setw(20) << ("[" + f3(pr.lo) + "; " + f3(pr.hi) + "]") << std::setw(11) << ps(pr.p)
          << std::setw(11) << ps(pr.p_adj) << " " << stars(pr.p_adj) << "\n";
    }
    o << bar << "\n";
    o << tr("rep.leitura_de_r_0_30_fraca_0_30_a_0_70");
    if (adjust == None && R.pairs.size() > 3)
        o << tr("rep.com_3") << R.pairs.size() << tr("rep.pares_testados_alguns_serao");
    o << tr("rep.o_grafico_mapa_de_calor_das_correlacoes");
    R.report = o.str();
    return R;
}

} // namespace corr
} // namespace core
} // namespace datavance
