#pragma once
// Effect size and power for the ANOVA (header-only).
//   eta2          = SQ efeito / SQ total
//   eta2 parcial  = SQ efeito / (SQ efeito + SQ do residuo que testa o efeito)
//   omega2 parcial= GL (QM - QMr) / (GL QM + (N - GL) QMr)        (Olejnik & Algina, 2003), truncado em 0
//   f de Cohen    = raiz(eta2p / (1 - eta2p))   (0,10 pequeno; 0,25 medio; 0,40 grande - Cohen, 1988)
//   poder observado: 1 - Fnc(Fcrit; GL, GLr, lambda = F GL)
// Planning: power of the treatment F test to detect a difference D between the two extreme treatments
// (the others at the general mean: the least favourable configuration), lambda = r D^2 / (2 s^2), as in
// R's power.anova.test; and the Tukey DMS = q(1-alpha, t, GLr) raiz(QMr / r).

#include "i18n.h"
#include "anova.h"
#include "distributions.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace datavance {
namespace core {
namespace es {

// Noncentral F distribution: Poisson mixture of incomplete betas, summed outward from the mode
inline double ncf_cdf(double x, double d1, double d2, double lambda) {
    if (x <= 0.0) return 0.0;
    if (lambda <= 0.0) return math::f_cdf(x, d1, d2);
    double y = d1 * x / (d1 * x + d2);
    double h = lambda / 2.0;
    long j0 = (long)std::floor(h);
    auto logw = [&](long j) { return -h + j * std::log(h) - math::log_gamma(j + 1.0); };
    double sum = 0.0;
    for (long j = j0; j >= 0; --j) {
        double w = std::exp(logw(j));
        sum += w * math::beta_inc(d1 / 2.0 + j, d2 / 2.0, y);
        if (w < 1e-17 && j < j0 - 5) break;
    }
    for (long j = j0 + 1; j < j0 + 100000; ++j) {
        double w = std::exp(logw(j));
        double b = math::beta_inc(d1 / 2.0 + j, d2 / 2.0, y);
        sum += w * b;
        if ((w < 1e-17 || b < 1e-17) && j > j0 + 5) break;
    }
    return std::min(1.0, std::max(0.0, sum));
}

inline double power_f(double df1, double df2, double lambda, double alpha) {
    double fc = math::f_inv_cdf(1.0 - alpha, df1, df2);
    return 1.0 - ncf_cdf(fc, df1, df2, lambda);
}

// lambda that gives the requested power (bisection: the power grows with lambda)
inline double lambda_for_power(double df1, double df2, double power, double alpha) {
    double lo = 0.0, hi = 1.0;
    while (power_f(df1, df2, hi, alpha) < power && hi < 1e6) hi *= 2.0;
    for (int it = 0; it < 200 && hi - lo > 1e-10 * hi; ++it) {
        double mid = 0.5 * (lo + hi);
        if (power_f(df1, df2, mid, alpha) < power) lo = mid; else hi = mid;
    }
    return 0.5 * (lo + hi);
}

struct EffectRow {
    std::string source;
    int df = 0, df_den = 0;
    double f = 0.0, eta2 = 0.0, eta2p = 0.0, omega2p = 0.0, cohen_f = 0.0, power = 0.0;
    std::string magnitude;
};

inline std::string magnitude_of(double f) {
    if (f < 0.10) return tr("rep.desprezivel");
    if (f < 0.25) return tr("rep.pequeno");
    if (f < 0.40) return tr("rep.medio");
    return tr("rep.grande");
}

inline std::vector<EffectRow> effects(const AnovaResult& res, double alpha = 0.05) {
    std::vector<EffectRow> out;
    double ss_total = 0.0;
    int n_total = res.total_n;
    for (const auto& r : res.table)
        if (r.kind == RowKind::Total) { ss_total = r.ss; if (n_total <= 0) n_total = r.df + 1; }
    for (const auto& r : res.table) {
        if (!r.has_f || !(r.f_calc > 0.0) || r.df <= 0) continue;
        if (r.kind == RowKind::Block || r.kind == RowKind::Row || r.kind == RowKind::Column) continue;   // design controls
        double ms_den = r.ms / r.f_calc;
        int df_den = res.df_error;
        double best = 1e300;
        for (const auto& e : res.table) {         // the error row whose QM is the denominator of this F
            if (e.has_f || e.kind == RowKind::Total || e.df <= 0 || e.ms <= 0) continue;
            double rel = std::abs(e.ms - ms_den) / e.ms;
            if (rel < best) { best = rel; if (rel < 1e-6) df_den = e.df; }
        }
        if (df_den <= 0) continue;
        EffectRow x;
        x.source = r.source;
        x.df = r.df;
        x.df_den = df_den;
        x.f = r.f_calc;
        double ss_den = ms_den * df_den;
        x.eta2 = ss_total > 0 ? r.ss / ss_total : 0.0;
        x.eta2p = r.ss / (r.ss + ss_den);
        double om = r.df * (r.ms - ms_den) / (r.df * r.ms + (n_total - r.df) * ms_den);
        x.omega2p = std::max(0.0, om);
        x.cohen_f = x.eta2p < 1.0 ? std::sqrt(x.eta2p / (1.0 - x.eta2p)) : 1e9;
        x.magnitude = magnitude_of(x.cohen_f);
        x.power = power_f(r.df, df_den, r.f_calc * r.df, alpha);
        out.push_back(x);
    }
    return out;
}

// ---------------------------------------------------------------------- planning
// Error degrees of freedom of the design for r replications (0 = design not supported)
inline int design_kind(const AnovaResult& res) {
    if (res.cv_percent_b > 0.0 || res.df_error_a > 0) return 0;      // split plots and joint analyses: two residuals
    switch (res.design) {
        case DesignKind::CRD: case DesignKind::RCBD: case DesignKind::Factorial: case DesignKind::FactorialTriple: case DesignKind::FactorialAdditional:
            return res.blocks ? 2 : 1;
        default: return 0;                                             // includes ANCOVA: the variance depends on the covariate
    }
}

inline int df_error_for(int kind, int t, int r) { return kind == 1 ? t * (r - 1) : (t - 1) * (r - 1); }

struct PlanRow { int r = 0, df_e = 0; double power = 0.0, dms = 0.0, dms_pct = 0.0, detectable = 0.0; };

struct Plan {
    bool ok = false;
    std::string error;
    int t = 0, r_now = 0, r_needed = 0, kind = 0;
    double mse = 0.0, mean = 0.0, delta = 0.0, delta_pct = 0.0, target = 0.8, alpha = 0.05;
    std::vector<PlanRow> rows;
    std::string report;
};

inline std::string num(double v, int dec = 4) {
    i18n::Out o;
    o << std::fixed << std::setprecision(dec) << v;
    std::string s = o.str();
    if (i18n::decimal_comma()) for (auto& c : s) if (c == '.') c = ',';
    return s;
}

inline Plan plan_replications(const AnovaResult& res, double delta_pct, double target, double alpha, int r_max = 20) {
    Plan p;
    p.kind = design_kind(res);
    p.t = (int)res.treatment_means.size();
    p.mse = res.ms_error;
    p.mean = res.grand_mean;
    p.delta_pct = delta_pct;
    p.target = target;
    p.alpha = alpha;
    if (p.kind == 0) {
        p.error = tr("rep.o_planejamento_de_repeticoes_cobre_dic_e");
        return p;
    }
    if (p.t < 2 || !(p.mse > 0.0) || p.mean == 0.0 || !(delta_pct > 0.0)) {
        p.error = tr("rep.planejamento_rode_uma_anova_com_pelo");
        return p;
    }
    double nsum = 0.0;
    for (const auto& m : res.treatment_means) nsum += m.n;
    p.r_now = (int)std::lround(nsum / p.t);
    p.delta = std::abs(p.mean) * delta_pct / 100.0;
    for (int r = 2; r <= r_max; ++r) {
        PlanRow x;
        x.r = r;
        x.df_e = df_error_for(p.kind, p.t, r);
        if (x.df_e < 1) continue;
        x.power = power_f(p.t - 1, x.df_e, r * p.delta * p.delta / (2.0 * p.mse), alpha);
        x.dms = math::studentized_range_inv_cdf(1.0 - alpha, p.t, x.df_e) * std::sqrt(p.mse / r);
        x.dms_pct = 100.0 * x.dms / std::abs(p.mean);
        double lam = lambda_for_power(p.t - 1, x.df_e, target, alpha);
        x.detectable = std::sqrt(2.0 * p.mse * lam / r);
        p.rows.push_back(x);
        if (p.r_needed == 0 && x.power >= target) p.r_needed = r;
    }
    p.ok = true;
    int r_far = 0;                                  // beyond the table: how many would be needed
    for (int r = r_max + 1; p.r_needed == 0 && r <= 1000; ++r)
        if (power_f(p.t - 1, df_error_for(p.kind, p.t, r), r * p.delta * p.delta / (2.0 * p.mse), alpha) >= target) { r_far = r; break; }

    i18n::Out o;
    std::string bar(89, '-');
    o << bar << "\n" << std::string(22, ' ') << tr("rep.planejamento_numero_de_repeticoes_e_poder") << bar << "\n";
    o << tr("rep.delineamento_2") << tr(p.kind == 1 ? "rep.dic" : "rep.dbc") << tr("rep.com") << p.t << tr("rep.tratamentos_qm_residuo_variancia") << num(p.mse)
      << tr("rep.media_geral_2") << num(p.mean) << "\n";
    o << tr("rep.diferenca_a_detectar") << num(delta_pct, 1) << tr("rep.da_media") << num(p.delta) << tr("rep.alfa") << num(alpha, 2)
      << tr("rep.poder_desejado") << num(100 * target, 0) << "%\n\n";
    o << std::right << std::setw(6) << tr("rep.rep_2") << std::setw(10) << tr("rep.gl_res") << std::setw(13) << tr("rep.poder_f") << std::setw(14) << tr("rep.dms_tukey")
      << std::setw(14) << tr("rep.dms_med") << std::setw(26) << (tr("rep.dif_detectavel") + num(100 * target, 0) + "%") << "\n" << bar << "\n";
    for (const auto& x : p.rows) {
        std::string mark = x.r == p.r_now ? tr("rep.atual") : (x.r == p.r_needed ? tr("rep.minimo_2") : "");
        if (x.r == p.r_now && x.r == p.r_needed) mark = tr("rep.atual_minimo");
        o << std::setw(6) << x.r << std::setw(10) << x.df_e << std::setw(12) << num(100 * x.power, 1) << "%" << std::setw(14) << num(x.dms)
          << std::setw(13) << num(x.dms_pct, 1) << "%" << std::setw(17) << num(x.detectable) << " (" << num(100 * x.detectable / std::abs(p.mean), 1)
          << "%)" << mark << "\n";
    }
    o << bar << "\n";
    if (p.r_needed > 0)
        o << tr("rep.para_detectar") << num(delta_pct, 1) << tr("rep.de_diferenca_entre_dois_tratamentos_com") << num(100 * target, 0) << tr("rep.de_poder_sao_necessarias")
          << p.r_needed << tr("rep.repeticoes_por_tratamento");
    else
        o << tr("rep.com_ate") << r_max << tr("rep.repeticoes_o_poder_nao_chega_a") << num(100 * target, 0) << "%"
          << (r_far > 0 ? tr("rep.seriam_necessarias") + std::to_string(r_far) + tr("rep.repeticoes_2") : std::string(tr("rep.nem_com_1000_repeticoes")))
          << tr("rep.a_variabilidade_cv") << num(res.cv_percent, 1)
          << tr("rep.e_alta_para_a_diferenca_pedida_reduza_o");
    o << tr("rep.poder_f_chance_de_o_teste_f_de");
    p.report = o.str();
    return p;
}

inline std::string effects_report(const AnovaResult& res, double alpha = 0.05) {
    auto ef = effects(res, alpha);
    if (ef.empty()) return "";
    i18n::Out o;
    std::string bar(89, '-');
    o << bar << "\n" << std::string(30, ' ') << tr("rep.tamanho_de_efeito_e_poder") << bar << "\n";
    o << std::left << std::setw(24) << tr("rep.fv") << std::right << std::setw(5) << tr("rep.gl_2") << std::setw(8) << tr("rep.eta2") << std::setw(12) << tr("rep.eta2_parc")
      << std::setw(14) << tr("rep.omega2_parc") << std::setw(9) << tr("rep.f_cohen") << std::setw(13) << tr("rep.magnitude") << std::setw(7) << tr("rep.poder") << "\n" << bar << "\n";
    for (const auto& x : ef) {
        std::string name = i18n::clip(x.source, 23);
        o << std::left << std::setw(24) << name << std::right << std::setw(5) << x.df << std::setw(8) << num(x.eta2, 3) << std::setw(12) << num(x.eta2p, 3)
          << std::setw(14) << num(x.omega2p, 3) << std::setw(9) << num(x.cohen_f, 3) << std::setw(13) << x.magnitude << std::setw(6)
          << num(100 * x.power, 0) << "%\n";
    }
    o << bar << "\n";
    o << tr("rep.eta2_fracao_da_variacao_total_explicada") << num(alpha, 2) << tr("rep.calculado_com_o_proprio_efeito_estimado");
    Plan pl = plan_replications(res, 10.0, 0.8, alpha, 20);
    if (pl.ok && pl.r_now >= 2) {
        for (const auto& x : pl.rows)
            if (x.r == pl.r_now)
                o << tr("rep.com_as") << pl.r_now << tr("rep.repeticoes_deste_ensaio_a_menor_diferenca") << num(x.detectable) << " (" << num(100 * x.detectable / std::abs(pl.mean), 1) << tr("rep.da_media_a_dms_de_tukey_e")
                  << num(x.dms) << " (" << num(x.dms_pct, 1) << "%).\n";
    }
    return o.str();
}

} // namespace es
} // namespace core
} // namespace datavance
