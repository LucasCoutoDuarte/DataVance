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
    if (f < 0.10) return "desprezivel";
    if (f < 0.25) return "pequeno";
    if (f < 0.40) return "medio";
    return "grande";
}

inline std::vector<EffectRow> effects(const AnovaResult& res, double alpha = 0.05) {
    std::vector<EffectRow> out;
    double ss_total = 0.0;
    int n_total = res.total_n;
    for (const auto& r : res.table)
        if (r.source == "Total") { ss_total = r.ss; if (n_total <= 0) n_total = r.df + 1; }
    for (const auto& r : res.table) {
        if (!r.has_f || !(r.f_calc > 0.0) || r.df <= 0) continue;
        if (r.source.rfind("Blocos", 0) == 0 || r.source == "Linhas" || r.source == "Colunas") continue;   // design controls
        double ms_den = r.ms / r.f_calc;
        int df_den = res.df_error;
        double best = 1e300;
        for (const auto& e : res.table) {         // the error row whose QM is the denominator of this F
            if (e.has_f || e.source == "Total" || e.df <= 0 || e.ms <= 0) continue;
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
    const std::string& d = res.design_name;
    if (res.cv_percent_b > 0.0 || res.df_error_a > 0 || d.find("Subdividid") != std::string::npos) return 0;   // split plots
    if (d.find("Covariancia") != std::string::npos) return 0;                  // ANCOVA: the variance depends on the covariate
    if (d.find("Quadrado") != std::string::npos || d.find("Conjunta") != std::string::npos ||
        d.find("conjunta") != std::string::npos || d.find("Latice") != std::string::npos) return 0;
    if (d.find("Inteiramente") != std::string::npos || d.find("DIC") != std::string::npos) return 1;
    if (d.find("Blocos") != std::string::npos || d.find("DBC") != std::string::npos) return 2;
    return 0;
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
    std::ostringstream o;
    o << std::fixed << std::setprecision(dec) << v;
    std::string s = o.str();
    for (auto& c : s) if (c == '.') c = ',';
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
        p.error = "O planejamento de repeticoes cobre DIC e DBC (simples ou fatorial). Para parcelas subdivididas, quadrado latino "
                  "e analise conjunta o numero de graus de liberdade nao depende so das repeticoes.";
        return p;
    }
    if (p.t < 2 || !(p.mse > 0.0) || p.mean == 0.0 || !(delta_pct > 0.0)) {
        p.error = "Planejamento: rode uma ANOVA com pelo menos 2 tratamentos e informe uma diferenca maior que zero.";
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

    std::ostringstream o;
    std::string bar(89, '-');
    o << bar << "\n" << std::string(22, ' ') << "PLANEJAMENTO: NUMERO DE REPETICOES E PODER\n" << bar << "\n";
    o << "Delineamento: " << (p.kind == 1 ? "DIC" : "DBC") << " com " << p.t << " tratamentos   QM Residuo (variancia) = " << num(p.mse)
      << "   Media geral = " << num(p.mean) << "\n";
    o << "Diferenca a detectar: " << num(delta_pct, 1) << "% da media = " << num(p.delta) << "   alfa = " << num(alpha, 2)
      << "   poder desejado = " << num(100 * target, 0) << "%\n\n";
    o << std::right << std::setw(6) << "Rep." << std::setw(10) << "GL res." << std::setw(13) << "Poder (F)" << std::setw(14) << "DMS Tukey"
      << std::setw(14) << "DMS (% med)" << std::setw(26) << ("Dif. detectavel " + num(100 * target, 0) + "%") << "\n" << bar << "\n";
    for (const auto& x : p.rows) {
        std::string mark = x.r == p.r_now ? "  <- atual" : (x.r == p.r_needed ? "  <- minimo" : "");
        if (x.r == p.r_now && x.r == p.r_needed) mark = "  <- atual (= minimo)";
        o << std::setw(6) << x.r << std::setw(10) << x.df_e << std::setw(12) << num(100 * x.power, 1) << "%" << std::setw(14) << num(x.dms)
          << std::setw(13) << num(x.dms_pct, 1) << "%" << std::setw(17) << num(x.detectable) << " (" << num(100 * x.detectable / std::abs(p.mean), 1)
          << "%)" << mark << "\n";
    }
    o << bar << "\n";
    if (p.r_needed > 0)
        o << "Para detectar " << num(delta_pct, 1) << "% de diferenca entre dois tratamentos com " << num(100 * target, 0) << "% de poder sao necessarias "
          << p.r_needed << " repeticoes por tratamento.\n";
    else
        o << "Com ate " << r_max << " repeticoes o poder nao chega a " << num(100 * target, 0) << "%"
          << (r_far > 0 ? " (seriam necessarias " + std::to_string(r_far) + " repeticoes)" : std::string(" (nem com 1000 repeticoes)"))
          << ".\nA variabilidade (CV = " << num(res.cv_percent, 1)
          << "%) e alta para a diferenca pedida: reduza o erro (blocagem, parcelas maiores) ou aceite uma diferenca maior.\n";
    o << "Poder (F): chance de o teste F de tratamentos dar significativo se os dois tratamentos extremos diferirem nesse valor e os\n"
         "demais ficarem na media (situacao menos favoravel). DMS Tukey: diferenca minima significativa entre duas medias.\n"
         "A variancia usada e o QM Residuo desta ANOVA; o planejamento vale para um novo experimento em condicoes parecidas.\n";
    p.report = o.str();
    return p;
}

inline std::string effects_report(const AnovaResult& res, double alpha = 0.05) {
    auto ef = effects(res, alpha);
    if (ef.empty()) return "";
    std::ostringstream o;
    std::string bar(89, '-');
    o << bar << "\n" << std::string(30, ' ') << "TAMANHO DE EFEITO E PODER\n" << bar << "\n";
    o << std::left << std::setw(24) << "FV" << std::right << std::setw(5) << "GL" << std::setw(8) << "eta2" << std::setw(12) << "eta2 parc."
      << std::setw(14) << "omega2 parc." << std::setw(9) << "f Cohen" << std::setw(13) << "Magnitude" << std::setw(7) << "Poder" << "\n" << bar << "\n";
    for (const auto& x : ef) {
        std::string name = x.source.size() > 23 ? x.source.substr(0, 23) : x.source;
        o << std::left << std::setw(24) << name << std::right << std::setw(5) << x.df << std::setw(8) << num(x.eta2, 3) << std::setw(12) << num(x.eta2p, 3)
          << std::setw(14) << num(x.omega2p, 3) << std::setw(9) << num(x.cohen_f, 3) << std::setw(13) << x.magnitude << std::setw(6)
          << num(100 * x.power, 0) << "%\n";
    }
    o << bar << "\n";
    o << "eta2 = fracao da variacao total explicada; eta2 e omega2 parciais = em relacao ao residuo que testa o efeito\n"
         "(omega2 corrige o vies do eta2 e e o mais indicado para publicar). f de Cohen: 0,10 pequeno; 0,25 medio; 0,40 grande.\n"
         "Poder = poder observado (alfa = " << num(alpha, 2) << "), calculado com o proprio efeito estimado: acompanha o p-valor e nao\n"
         "prova ausencia de efeito quando o F e ns. Para planejar experimentos use a secao Testes de Medias -> 'Planejar repeticoes'.\n";
    Plan pl = plan_replications(res, 10.0, 0.8, alpha, 20);
    if (pl.ok && pl.r_now >= 2) {
        for (const auto& x : pl.rows)
            if (x.r == pl.r_now)
                o << "Com as " << pl.r_now << " repeticoes deste ensaio, a menor diferenca entre dois tratamentos detectada com 80% de poder\n"
                     "e " << num(x.detectable) << " (" << num(100 * x.detectable / std::abs(pl.mean), 1) << "% da media); a DMS de Tukey e "
                  << num(x.dms) << " (" << num(x.dms_pct, 1) << "%).\n";
    }
    return o.str();
}

} // namespace es
} // namespace core
} // namespace datavance
