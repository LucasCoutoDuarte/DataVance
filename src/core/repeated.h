#pragma once
// Repeated measures (split plot in time): what the univariate analysis with Mauchly / GG / HF does not give.
//   1. Multivariate tests (Pillai, Wilks, Hotelling-Lawley, Roy) for Tempo and Tratamento x Tempo: no sphericity needed.
//      Profiles projected on orthonormal polynomial contrasts of time; model lm(Z ~ [bloco +] trat), as
//      car::Anova(lm(cbind(t1, ..., tk) ~ [bloco +] trat), idata, idesign = ~tempo) in R (balanced data).
//   2. Polynomial contrasts of time (linear, quadratic, ...), for Tempo and for the interaction, each one tested
//      with its own error (column of the error SSCP): "within-subjects contrasts". The SS add up to the univariate SS.
//   3. Means and standard errors per treatment and time for the profile chart.
// data[a][t][r]: a treatments, t times, r replicates (DIC: plots within the treatment) or blocks (DBC).

#include "distributions.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace datavance {
namespace core {
namespace rm {

using Mat = std::vector<std::vector<double>>;

// Orthonormal polynomial contrasts for the given scores (as contr.poly(scores = s)): t x (t - 1)
inline Mat poly_contrasts(const std::vector<double>& s) {
    int t = (int)s.size();
    double mean = 0.0;
    for (double v : s) mean += v;
    mean /= t;
    double sc = 0.0;
    for (double v : s) sc = std::max(sc, std::abs(v - mean));
    if (sc <= 0) sc = 1.0;
    std::vector<std::vector<double>> cols;     // Gram-Schmidt on 1, x, x^2, ...
    cols.push_back(std::vector<double>(t, 1.0 / std::sqrt((double)t)));
    for (int d = 1; d < t; ++d) {
        std::vector<double> v(t);
        for (int j = 0; j < t; ++j) v[j] = std::pow((s[j] - mean) / sc, d);
        for (int pass = 0; pass < 2; ++pass)
            for (const auto& c : cols) {
                double dot = 0.0;
                for (int j = 0; j < t; ++j) dot += v[j] * c[j];
                for (int j = 0; j < t; ++j) v[j] -= dot * c[j];
            }
        double nrm = 0.0;
        for (double x : v) nrm += x * x;
        nrm = std::sqrt(nrm);
        for (double& x : v) x /= nrm;
        if (v[t - 1] < 0) for (double& x : v) x = -x;   // as contr.poly: increasing at the end
        cols.push_back(v);
    }
    Mat M(t, std::vector<double>(t - 1));
    for (int j = 0; j < t; ++j) for (int d = 1; d < t; ++d) M[j][d - 1] = cols[d][j];
    return M;
}

// Eigenvalues of a symmetric matrix (Jacobi)
inline std::vector<double> sym_eigenvalues(Mat A) {
    int n = (int)A.size();
    for (int sweep = 0; sweep < 100; ++sweep) {
        double off = 0.0;
        for (int i = 0; i < n; ++i) for (int j = i + 1; j < n; ++j) off += A[i][j] * A[i][j];
        if (off < 1e-30) break;
        for (int p = 0; p < n; ++p)
            for (int q = p + 1; q < n; ++q) {
                if (std::abs(A[p][q]) < 1e-300) continue;
                double theta = (A[q][q] - A[p][p]) / (2.0 * A[p][q]);
                double tt = (theta >= 0 ? 1.0 : -1.0) / (std::abs(theta) + std::sqrt(theta * theta + 1.0));
                double c = 1.0 / std::sqrt(tt * tt + 1.0), s = tt * c;
                for (int k = 0; k < n; ++k) {
                    double akp = A[k][p], akq = A[k][q];
                    A[k][p] = c * akp - s * akq;
                    A[k][q] = s * akp + c * akq;
                }
                for (int k = 0; k < n; ++k) {
                    double apk = A[p][k], aqk = A[q][k];
                    A[p][k] = c * apk - s * aqk;
                    A[q][k] = s * apk + c * aqk;
                }
            }
    }
    std::vector<double> ev(n);
    for (int i = 0; i < n; ++i) ev[i] = A[i][i];
    std::sort(ev.rbegin(), ev.rend());
    return ev;
}

// Eigenvalues of E^-1 H through the Cholesky factor of E (E = L L')
inline bool eig_EinvH(const Mat& E, const Mat& H, std::vector<double>& ev) {
    int p = (int)E.size();
    Mat L(p, std::vector<double>(p, 0.0));
    for (int i = 0; i < p; ++i)
        for (int j = 0; j <= i; ++j) {
            double s = E[i][j];
            for (int k = 0; k < j; ++k) s -= L[i][k] * L[j][k];
            if (i == j) { if (s <= 1e-14 * std::max(1.0, std::abs(E[i][i]))) return false; L[i][i] = std::sqrt(s); }
            else L[i][j] = s / L[j][j];
        }
    Mat Li(p, std::vector<double>(p, 0.0));     // L^-1 (lower triangular)
    for (int c = 0; c < p; ++c) {
        Li[c][c] = 1.0 / L[c][c];
        for (int i = c + 1; i < p; ++i) {
            double s = 0.0;
            for (int k = c; k < i; ++k) s += L[i][k] * Li[k][c];
            Li[i][c] = -s / L[i][i];
        }
    }
    Mat A(p, std::vector<double>(p, 0.0));
    for (int i = 0; i < p; ++i)
        for (int j = 0; j < p; ++j) {
            double s = 0.0;
            for (int u = 0; u < p; ++u) for (int v = 0; v < p; ++v) s += Li[i][u] * H[u][v] * Li[j][v];
            A[i][j] = s;
        }
    ev = sym_eigenvalues(A);
    for (double& v : ev) if (v < 0 && v > -1e-12) v = 0.0;
    return true;
}

struct MultiTest { std::string name; double stat = 0.0, f = 0.0, df1 = 0.0, df2 = 0.0, p = 1.0; };

// Approximate F of the four statistics, exactly as R (stats:::Pillai, Wilks, HL, Roy)
inline std::vector<MultiTest> multivariate_tests(const std::vector<double>& eig, int q, int df_res) {
    std::vector<MultiTest> out;
    double p = (double)eig.size();
    double s = std::min(p, (double)q);
    double n = 0.5 * (df_res - p - 1.0), m = 0.5 * (std::abs(p - q) - 1.0);
    {
        MultiTest t; t.name = "Pillai";
        for (double e : eig) t.stat += e / (1.0 + e);
        double a = 2 * m + s + 1, b = 2 * n + s + 1;
        t.f = (b / a * t.stat) / (s - t.stat); t.df1 = s * a; t.df2 = s * b;
        out.push_back(t);
    }
    {
        MultiTest t; t.name = "Wilks";
        t.stat = 1.0;
        for (double e : eig) t.stat *= 1.0 / (1.0 + e);
        double t1 = df_res - 0.5 * (p - q + 1.0), t2 = (p * q - 2.0) / 4.0, t3 = p * p + q * q - 5.0;
        t3 = t3 > 0 ? std::sqrt(((p * q) * (p * q) - 4.0) / t3) : 1.0;
        t.f = ((std::pow(t.stat, -1.0 / t3) - 1.0) * (t1 * t3 - 2.0 * t2)) / p / q;
        t.df1 = p * q; t.df2 = t1 * t3 - 2.0 * t2;
        out.push_back(t);
    }
    {
        MultiTest t; t.name = "Hotelling-Lawley";
        for (double e : eig) t.stat += e;
        double a = 2 * m + s + 1, b = 2 * (s * n + 1);
        t.f = (b * t.stat) / s / s / a; t.df1 = s * a; t.df2 = b;
        out.push_back(t);
    }
    {
        MultiTest t; t.name = "Roy";
        t.stat = eig.empty() ? 0.0 : eig[0];
        double a = std::max(p, (double)q), b = df_res - a + q;
        t.f = (b * t.stat) / a; t.df1 = a; t.df2 = b;
        out.push_back(t);
    }
    for (auto& t : out) t.p = (t.df1 > 0 && t.df2 > 0 && t.f >= 0) ? math::f_p_value(t.f, t.df1, t.df2) : 1.0;
    return out;
}

struct ContrastRow { std::string name; double ss_time = 0.0, f_time = 0.0, p_time = 1.0, ss_int = 0.0, f_int = 0.0, p_int = 1.0, ms_err = 0.0; };

struct Result {
    bool ok = false;
    std::string error;
    int a = 0, t = 0, r = 0, df_err = 0;
    bool numeric_times = false;
    std::vector<double> scores;
    std::vector<MultiTest> time_tests, inter_tests;
    std::vector<ContrastRow> contrasts;
    Mat cell_mean, cell_se;           // [treatment][time]
    std::string report;
};

inline std::string f4(double v) { std::ostringstream o; o << std::fixed << std::setprecision(4) << v; return o.str(); }
inline std::string ps(double p) { return p < 0.0001 ? std::string("<0.0001") : f4(p); }

inline bool parse_number(const std::string& s, double& v) {
    std::string c = s;
    for (auto& ch : c) if (ch == ',') ch = '.';
    char* end = nullptr;
    v = std::strtod(c.c_str(), &end);
    return end && end != c.c_str() && *end == '\0';
}

inline Result analyze(const std::vector<std::vector<std::vector<double>>>& data, bool blocks, const std::vector<std::string>& trt_names,
                      const std::vector<std::string>& time_names, const std::string& trt_label = "Tratamento",
                      const std::string& time_label = "Tempo", double alpha = 0.05) {
    Result R;
    int a = (int)data.size(), t = a ? (int)data[0].size() : 0, r = t ? (int)data[0][0].size() : 0;
    R.a = a; R.t = t; R.r = r;
    if (a < 2 || t < 2 || r < 2) { R.error = "Sao necessarios 2 tratamentos, 2 tempos e 2 repeticoes."; return R; }
    // time scores: numeric names when every name is a number
    R.numeric_times = (int)time_names.size() == t;
    std::vector<double> sc(t);
    for (int j = 0; j < t && R.numeric_times; ++j) if (!parse_number(time_names[j], sc[j])) R.numeric_times = false;
    if (R.numeric_times) {
        std::vector<double> sorted = sc;
        std::sort(sorted.begin(), sorted.end());
        for (int j = 1; j < t; ++j) if (sorted[j] == sorted[j - 1]) R.numeric_times = false;
    }
    if (!R.numeric_times) for (int j = 0; j < t; ++j) sc[j] = j + 1.0;
    R.scores = sc;
    int p = t - 1;
    Mat M = poly_contrasts(sc);
    // contrast scores of each subject: Z[i][k][d]
    std::vector<std::vector<std::vector<double>>> Z(a, std::vector<std::vector<double>>(r, std::vector<double>(p, 0.0)));
    for (int i = 0; i < a; ++i)
        for (int k = 0; k < r; ++k)
            for (int d = 0; d < p; ++d) {
                double s = 0.0;
                for (int j = 0; j < t; ++j) s += data[i][j][k] * M[j][d];
                Z[i][k][d] = s;
            }
    std::vector<double> zg(p, 0.0);
    Mat zt(a, std::vector<double>(p, 0.0)), zb(r, std::vector<double>(p, 0.0));
    for (int i = 0; i < a; ++i)
        for (int k = 0; k < r; ++k)
            for (int d = 0; d < p; ++d) { zg[d] += Z[i][k][d]; zt[i][d] += Z[i][k][d]; zb[k][d] += Z[i][k][d]; }
    for (int d = 0; d < p; ++d) {
        zg[d] /= a * r;
        for (int i = 0; i < a; ++i) zt[i][d] /= r;
        for (int k = 0; k < r; ++k) zb[k][d] /= a;
    }
    Mat Ht(p, std::vector<double>(p, 0.0)), Hi(p, std::vector<double>(p, 0.0)), E(p, std::vector<double>(p, 0.0));
    for (int u = 0; u < p; ++u)
        for (int v = 0; v < p; ++v) {
            Ht[u][v] = a * r * zg[u] * zg[v];
            for (int i = 0; i < a; ++i) Hi[u][v] += r * (zt[i][u] - zg[u]) * (zt[i][v] - zg[v]);
            for (int i = 0; i < a; ++i)
                for (int k = 0; k < r; ++k) {
                    double eu = Z[i][k][u] - zt[i][u] - (blocks ? zb[k][u] - zg[u] : 0.0);
                    double ev = Z[i][k][v] - zt[i][v] - (blocks ? zb[k][v] - zg[v] : 0.0);
                    E[u][v] += eu * ev;
                }
        }
    R.df_err = blocks ? (a - 1) * (r - 1) : a * (r - 1);
    // polynomial contrasts (univariate, each with its own error)
    const char* deg_names[] = { "Linear", "Quadratico", "Cubico", "4o grau", "5o grau", "6o grau", "7o grau", "8o grau", "9o grau" };
    for (int d = 0; d < p; ++d) {
        ContrastRow c;
        c.name = d < 9 ? deg_names[d] : std::to_string(d + 1) + "o grau";
        c.ms_err = E[d][d] / R.df_err;
        c.ss_time = Ht[d][d];
        c.ss_int = Hi[d][d];
        if (c.ms_err > 0) {
            c.f_time = c.ss_time / c.ms_err;
            c.p_time = math::f_p_value(c.f_time, 1, R.df_err);
            c.f_int = c.ss_int / (a - 1) / c.ms_err;
            c.p_int = math::f_p_value(c.f_int, a - 1, R.df_err);
        }
        R.contrasts.push_back(c);
    }
    bool multi = R.df_err >= p;
    std::vector<double> ev;
    if (multi && eig_EinvH(E, Ht, ev)) R.time_tests = multivariate_tests(ev, 1, R.df_err);
    if (multi && eig_EinvH(E, Hi, ev)) R.inter_tests = multivariate_tests(ev, a - 1, R.df_err);
    // cell means and standard errors (sd of the replicates / sqrt(r))
    R.cell_mean.assign(a, std::vector<double>(t, 0.0));
    R.cell_se.assign(a, std::vector<double>(t, 0.0));
    for (int i = 0; i < a; ++i)
        for (int j = 0; j < t; ++j) {
            double s = 0.0, ss = 0.0;
            for (int k = 0; k < r; ++k) s += data[i][j][k];
            double m = s / r;
            for (int k = 0; k < r; ++k) ss += (data[i][j][k] - m) * (data[i][j][k] - m);
            R.cell_mean[i][j] = m;
            R.cell_se[i][j] = std::sqrt(ss / (r - 1) / r);
        }
    R.ok = true;

    // ---------------------------------------------------------------- report
    std::ostringstream o;
    std::string bar(89, '-');
    o << bar << "\n" << std::string(18, ' ') << "MEDIDAS REPETIDAS: ANALISE MULTIVARIADA E CONTRASTES NO TEMPO\n" << bar << "\n";
    if (!multi || R.time_tests.empty()) {
        o << "Testes multivariados nao calculados: sao necessarios pelo menos " << p << " GL no residuo dos perfis (ha " << R.df_err
          << "). Com poucas parcelas e muitos tempos, use os p-valores corrigidos (Greenhouse-Geisser / Huynh-Feldt).\n";
    } else {
        o << "Testes multivariados (nao exigem esfericidade; perfis de " << (blocks ? "cada parcela, modelo com blocos" : "cada parcela")
          << ", residuo com " << R.df_err << " GL):\n\n";
        o << std::left << std::setw(26) << "Efeito / estatistica" << std::right << std::setw(12) << "Valor" << std::setw(12) << "F aprox."
          << std::setw(9) << "GL num" << std::setw(10) << "GL den" << std::setw(11) << "p-valor" << "\n" << bar << "\n";
        auto block = [&](const std::string& title, const std::vector<MultiTest>& v) {
            o << title << "\n";
            for (const auto& x : v) {
                std::ostringstream d1, d2;
                d1 << std::setprecision(6) << x.df1;
                d2 << std::setprecision(6) << x.df2;
                o << std::left << std::setw(26) << ("  " + x.name) << std::right << std::setw(12) << f4(x.stat) << std::setw(12) << f4(x.f)
                  << std::setw(9) << d1.str() << std::setw(10) << d2.str() << std::setw(11) << ps(x.p) << (x.p < alpha ? "  *" : "") << "\n";
            }
        };
        block(time_label, R.time_tests);
        block(trt_label + " x " + time_label, R.inter_tests);
        o << bar << "\n";
        o << "Use estes testes quando o teste de Mauchly rejeitar a esfericidade; o de Pillai e o mais robusto.\n"
             "O F de Roy e um limite superior (tende a dar p menor que o real); prefira Pillai ou Wilks.\n"
          << (a == 2 ? std::string("Com 2 tratamentos (1 GL de hipotese) as quatro estatisticas dao o mesmo F.\n")
                     : "Em " + time_label + " (1 GL de hipotese) as quatro estatisticas dao o mesmo F.\n");
    }
    o << "\nContrastes polinomiais no tempo (cada um com o seu proprio erro; nao exigem esfericidade):\n";
    o << (R.numeric_times ? "  Tempos numericos: os polinomios usam os valores reais (" : "  Tempos nao numericos: supostos igualmente espacados, na ordem (");
    for (int j = 0; j < t; ++j) o << (j ? ", " : "") << (j < (int)time_names.size() ? time_names[j] : std::to_string(j + 1));
    o << ").\n\n";
    o << std::left << std::setw(14) << "Componente" << std::right << std::setw(15) << "SQ Tempo" << std::setw(11) << "F" << std::setw(10) << "p"
      << std::setw(15) << "SQ Trat x T" << std::setw(11) << "F" << std::setw(10) << "p" << std::setw(15) << "QM erro" << "\n" << bar << "\n";
    for (const auto& c : R.contrasts)
        o << std::left << std::setw(14) << c.name << std::right << std::setw(15) << f4(c.ss_time) << std::setw(11) << f4(c.f_time) << std::setw(10)
          << ps(c.p_time) << std::setw(15) << f4(c.ss_int) << std::setw(11) << f4(c.f_int) << std::setw(10) << ps(c.p_int) << std::setw(15)
          << f4(c.ms_err) << "\n";
    o << bar << "\n";
    o << "GL: 1 para o Tempo, " << (a - 1) << " para a interacao, " << R.df_err << " para cada erro. As SQ de cada coluna somam as SQ do Tempo"
      << " e da interacao\nno quadro univariado. Componente linear significativo = tendencia de subir ou descer ao longo do tempo;\n"
         "quadratico = curvatura (pico ou estabilizacao). Interacao num componente = os tratamentos diferem nessa forma.\n";
    o << "O grafico 'Perfis no tempo' (secao Graficos) mostra as medias de cada tratamento em cada tempo.\n";
    R.report = o.str();
    return R;
}

} // namespace rm
} // namespace core
} // namespace datavance
