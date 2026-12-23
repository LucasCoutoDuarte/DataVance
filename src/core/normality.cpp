#include "normality.h"
#include "distributions.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <numeric>
#include <sstream>

namespace datavance {
namespace core {

using namespace math;

// Shapiro-Wilk test implementation based on Royston (1982, 1995) Algorithm AS 181
NormalityResult NormalityEngine::run_shapiro_wilk(const std::vector<double>& input_data) {
    NormalityResult res;
    res.test_name = "Teste de Shapiro-Wilk (W)";
    res.stat_name = "W";

    int n = (int)input_data.size();
    if (n < 3 || n > 2000) {
        res.formatted_report = "Tamanho de amostra inadequado para Shapiro-Wilk (requer entre 3 e 2000 dados).\n";
        return res;
    }

    std::vector<double> x = input_data;
    std::sort(x.begin(), x.end());

    double x_bar = std::accumulate(x.begin(), x.end(), 0.0) / n;
    double ss_total = 0.0;
    for (double v : x) {
        double d = v - x_bar;
        ss_total += d * d;
    }

    if (ss_total <= 1e-15) {
        res.statistic = 1.0;
        res.p_value = 1.0;
        res.conclusion = "Dados constantes (sem variacao).";
        res.ok = false;
        res.formatted_report = "Teste de Shapiro-Wilk nao aplicavel: todos os valores sao iguais (variancia nula).\n";
        return res;
    }

    static auto poly_horner = [](const double *cc, int nord, double val) -> double {
        double ret_val = cc[0];
        if (nord > 1) {
            double p = val * cc[nord - 1];
            for (int j = nord - 2; j > 0; j--) {
                p = (p + cc[j]) * val;
            }
            ret_val += p;
        }
        return ret_val;
    };

    static const double g_poly[2]  = { -2.273, 0.459 };
    static const double c1_poly[6] = { 0.0, 0.221157, -0.147981, -2.07119, 4.434685, -2.706056 };
    static const double c2_poly[6] = { 0.0, 0.042981, -0.293762, -1.752461, 5.682633, -3.582633 };
    static const double c3_poly[4] = { 0.544, -0.39978, 0.025054, -6.714e-4 };
    static const double c4_poly[4] = { 1.3822, -0.77857, 0.062767, -0.0020322 };
    static const double c5_poly[4] = { -1.5861, -0.31082, -0.083751, 0.0038915 };
    static const double c6_poly[3] = { -0.4803, -0.082676, 0.0030302 };

    int nn2 = n / 2;
    std::vector<double> a(nn2 + 1, 0.0);
    double an = (double)n;

    if (n == 3) {
        a[1] = 0.7071067811865475244; // sqrt(0.5)
    } else {
        double an25 = an + 0.25;
        double summ2 = 0.0;
        for (int i = 1; i <= nn2; i++) {
            a[i] = normal_inv_cdf(((double)i - 0.375) / an25);
            summ2 += a[i] * a[i];
        }
        summ2 *= 2.0;
        double ssumm2 = std::sqrt(summ2);
        double rsn = 1.0 / std::sqrt(an);
        double a1 = poly_horner(c1_poly, 6, rsn) - a[1] / ssumm2;

        int i1;
        double fac;
        if (n > 5) {
            i1 = 3;
            double a2 = -a[2] / ssumm2 + poly_horner(c2_poly, 6, rsn);
            double fac_denom = 1.0 - 2.0 * a1 * a1 - 2.0 * a2 * a2;
            double fac_num = summ2 - 2.0 * a[1] * a[1] - 2.0 * a[2] * a[2];
            fac = std::sqrt(std::max(0.0, fac_num / (fac_denom > 1e-15 ? fac_denom : 1e-15)));
            a[2] = a2;
        } else {
            i1 = 2;
            double fac_denom = 1.0 - 2.0 * a1 * a1;
            double fac_num = summ2 - 2.0 * a[1] * a[1];
            fac = std::sqrt(std::max(0.0, fac_num / (fac_denom > 1e-15 ? fac_denom : 1e-15)));
        }
        a[1] = a1;
        for (int i = i1; i <= nn2; i++) {
            a[i] /= -fac;
        }
    }

    double range = x[n - 1] - x[0];
    if (range < 1e-19) {
        res.statistic = 1.0;
        res.p_value = 1.0;
        res.conclusion = "Dados constantes (sem variacao).";
        res.ok = false;
        res.formatted_report = "Teste de Shapiro-Wilk nao aplicavel: todos os valores sao iguais (variancia nula).\n";
        return res;
    }

    double sx = 0.0;
    for (int i = 0; i < n; i++) sx += x[i] / range;
    sx /= n;

    double sa = 0.0;
    for (int i = 0; i < n; i++) {
        int j = n - 1 - i;
        if (i < j) sa += -a[i + 1];
        else if (i > j) sa += a[j + 1];
    }
    sa /= n;

    double ssa = 0.0, ssx = 0.0, sax = 0.0;
    for (int i = 0; i < n; i++) {
        int j = n - 1 - i;
        double asa = 0.0;
        if (i < j) asa = -a[i + 1] - sa;
        else if (i > j) asa = a[j + 1] - sa;
        else asa = -sa;

        double xsx = x[i] / range - sx;
        ssa += asa * asa;
        ssx += xsx * xsx;
        sax += asa * xsx;
    }

    double ssassx = std::sqrt(ssa * ssx);
    double w1 = (ssassx - sax) * (ssassx + sax) / (ssa * ssx);
    double w = 1.0 - w1;
    if (w < 0.0) w = 0.0;
    if (w > 1.0) w = 1.0;
    if (w1 < 1e-19) w1 = 1e-19;
    res.statistic = w;

    double z = 0.0;
    if (n == 3) {
        // Exact p-value for n = 3 (Royston AS R94)
        double pi6 = 1.90985931710274; // 6 / pi
        double stqr = 1.04719755119660; // asin(sqrt(0.75))
        double pw = pi6 * (std::asin(std::sqrt(w)) - stqr);
        if (pw < 0.0) pw = 0.0;
        if (pw > 1.0) pw = 1.0;
        res.p_value = pw;
        z = normal_inv_cdf(1.0 - pw);
    } else {
        double y = std::log(w1);
        double xx = std::log(an);
        double m = 0.0, s = 1.0;

        if (n <= 11) {
            double gamma = poly_horner(g_poly, 2, an);
            if (y >= gamma) {
                res.p_value = 1e-99;
                z = 99.0;
            } else {
                y = -std::log(gamma - y);
                m = poly_horner(c3_poly, 4, an);
                s = std::exp(poly_horner(c4_poly, 4, an));
                z = (y - m) / s;
                res.p_value = 1.0 - normal_cdf(z);
            }
        } else {
            m = poly_horner(c5_poly, 4, xx);
            s = std::exp(poly_horner(c6_poly, 3, xx));
            z = (y - m) / s;
            res.p_value = 1.0 - normal_cdf(z);
        }
    }

    if (res.p_value > 1.0) res.p_value = 1.0;
    if (res.p_value < 0.0) res.p_value = 0.0;

    if (res.p_value >= 0.05) {
        res.conclusion = "Nao se rejeita a normalidade (p >= 0.05): nao ha evidencia de desvio da distribuicao Normal.";
    } else {
        res.conclusion = "Rejeita-se a normalidade (p < 0.05): os dados desviam da distribuicao Normal.";
    }

    std::ostringstream oss;
    oss << "=========================================================================================\n";
    oss << "                             TESTE DE NORMALIDADE DE SHAPIRO-WILK                        \n";
    oss << "=========================================================================================\n\n";
    oss << "Numero de observacoes (n) = " << n << "\n";
    oss << "Estatistica W = " << std::fixed << std::setprecision(5) << w << "\n";
    oss << "Estatistica Z = " << std::fixed << std::setprecision(4) << z << "\n";
    oss << "p-valor = " << std::fixed << std::setprecision(5) << res.p_value
        << " (" << significance_code(res.p_value) << ")\n\n";
    oss << "Conclusao ao nivel de 5% de probabilidade:\n";
    oss << "  " << res.conclusion << "\n";
    oss << "Obs.: na ANOVA, a normalidade deve ser avaliada nos RESIDUOS do modelo, nao nos dados brutos.\n";
    res.formatted_report = oss.str();

    return res;
}

NormalityResult NormalityEngine::run_kolmogorov_smirnov(const std::vector<double>& input_data) {
    NormalityResult res;
    res.test_name = "Teste de Kolmogorov-Smirnov";
    res.stat_name = "D";

    int n = (int)input_data.size();
    if (n < 4) {
        res.formatted_report = "Tamanho amostral insuficiente para teste KS.\n";
        return res;
    }

    std::vector<double> x = input_data;
    std::sort(x.begin(), x.end());

    double sum = std::accumulate(x.begin(), x.end(), 0.0);
    double mean = sum / n;
    double sq_diff = 0.0;
    for (double v : x) sq_diff += (v - mean) * (v - mean);
    double sd = std::sqrt(sq_diff / (n - 1));

    if (sd <= 1e-12) {
        res.statistic = 0.0;
        res.p_value = 1.0;
        res.conclusion = "Dados constantes.";
        res.ok = false;
        res.formatted_report = "Teste de Kolmogorov-Smirnov (Lilliefors) nao aplicavel: todos os valores sao iguais.\n";
        return res;
    }

    double max_d = 0.0;
    for (int i = 0; i < n; ++i) {
        double z = (x[i] - mean) / sd;
        double f_theo = normal_cdf(z);
        double f_emp1 = (double)i / n;
        double f_emp2 = (double)(i + 1) / n;
        max_d = std::max(max_d, std::abs(f_emp1 - f_theo));
        max_d = std::max(max_d, std::abs(f_emp2 - f_theo));
    }

    res.statistic = max_d;
    // Lilliefors correction (mean and sd estimated from the sample):
    // p-value by Dallal & Wilkinson (1986) with Stephens' (1974) modification,
    // the same approximation used by R nortest::lillie.test.
    double Kd = max_d, nd = n;
    if (n > 100) { Kd = max_d * std::pow(n / 100.0, 0.49); nd = 100; }
    double pv = std::exp(-7.01256 * Kd * Kd * (nd + 2.78019) + 2.99587 * Kd * std::sqrt(nd + 2.78019)
                         - 0.122119 + 0.974598 / std::sqrt(nd) + 1.67997 / nd);
    if (pv > 0.1) {
        double KK = (std::sqrt((double)n) - 0.01 + 0.85 / std::sqrt((double)n)) * max_d;
        if (KK <= 0.302) pv = 1.0;
        else if (KK <= 0.5) pv = 2.76773 - 19.828315 * KK + 80.709644 * KK * KK - 138.55152 * KK * KK * KK + 81.218052 * KK * KK * KK * KK;
        else if (KK <= 0.9) pv = -4.901232 + 40.662806 * KK - 97.490286 * KK * KK + 94.029866 * KK * KK * KK - 32.355711 * KK * KK * KK * KK;
        else if (KK <= 1.31) pv = 6.198765 - 19.558097 * KK + 23.186922 * KK * KK - 12.234627 * KK * KK * KK + 2.423045 * KK * KK * KK * KK;
        else pv = 0.0;
    }
    res.p_value = std::min(1.0, std::max(0.0, pv));
    double d_crit_5 = 0.886 / std::sqrt((double)n); // asymptotic Lilliefors critical value (5%)

    if (res.p_value >= 0.05) {
        res.conclusion = "Nao se rejeita a normalidade (p >= 0.05): nao ha evidencia de desvio da distribuicao Normal.";
    } else {
        res.conclusion = "Rejeita-se a normalidade (p < 0.05): os dados desviam da distribuicao Normal.";
    }

    std::ostringstream oss;
    oss << "=========================================================================================\n";
    oss << "            TESTE DE NORMALIDADE DE KOLMOGOROV-SMIRNOV (CORRECAO DE LILLIEFORS)          \n";
    oss << "=========================================================================================\n\n";
    oss << "Numero de observacoes (n) = " << n << "\n";
    oss << "Media Amostral = " << std::fixed << std::setprecision(4) << mean << "\n";
    oss << "Desvio Padrao = " << std::fixed << std::setprecision(4) << sd << "\n";
    oss << "Estatistica D (Dmax) = " << std::fixed << std::setprecision(5) << max_d << "\n";
    oss << "Valor Critico D aproximado (alpha = 0.05) = " << std::fixed << std::setprecision(5) << d_crit_5 << "\n";
    oss << "p-valor (Lilliefors, Dallal-Wilkinson) = " << std::fixed << std::setprecision(5) << res.p_value << "\n\n";
    oss << "Conclusao ao nivel de 5% de probabilidade:\n";
    oss << "  " << res.conclusion << "\n";
    res.formatted_report = oss.str();

    return res;
}

} // namespace core
} // namespace datavance
