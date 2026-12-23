#pragma once

#include "i18n.h"
#include <string>
#include <vector>
#include <map>
#include <functional>

namespace datavance {
namespace core {

// What a row of the ANOVA table is (the visible name in `source` depends on the language)
enum class RowKind { Factor, Interaction, Block, Row, Column, Contrast, Error, Total };

enum class DesignKind { None, CRD, RCBD, LatinSquare, Factorial, FactorialTriple, FactorialAdditional, SplitPlot, SplitPlotTime, Joint, Ancova };

struct AnovaRow {
    RowKind kind = RowKind::Factor;
    std::string source;      // Fonte de Variação (FV)
    int df;                  // Graus de Liberdade (GL)
    double ss;               // Soma de Quadrados (SQ)
    double ms;               // Quadrado Médio (QM)
    double f_calc;           // F Calculado
    double f_tab_5;          // F Tabelado 5%
    double f_tab_1;          // F Tabelado 1%
    double p_value;          // p-valor
    std::string significance;// Significância: **, *, ns
    bool has_f;              // Se calcula F (Resíduo e Total não têm F)
};

struct TreatmentMean {
    int id;                  // ID numérico (1, 2, ...)
    std::string label;       // Nome do tratamento (Trat 1, T1, etc.)
    double mean;             // Média
    double sum;              // Soma
    int n;                   // Número de repetições
    double std_dev;          // Desvio padrão
    double std_error;        // Erro padrão
    std::string group_5;     // Letras de agrupamento estatístico 5% (ex: "a", "b", "ab")
    std::string group_1;     // Letras de agrupamento estatístico 1% (ex: "A", "B")
};

struct AnovaResult {
    DesignKind design = DesignKind::None;
    bool blocks = false;                // blocks are part of the design (RCBD and its variants)
    std::string design_name;
    std::vector<AnovaRow> table;
    std::vector<TreatmentMean> treatment_means;
    std::vector<TreatmentMean> block_means;
    
    // For factorial: means of each individual factor
    std::vector<TreatmentMean> factor_a_means;
    std::vector<TreatmentMean> factor_b_means;
    std::vector<TreatmentMean> factor_c_means;
    
    // Interaction table (for 2-factor)
    int levels_a = 0;
    int levels_b = 0;
    std::vector<std::string> names_a;
    std::vector<std::string> names_b;
    bool has_additional = false;       // factorial + additional treatment (control)
    TreatmentMean additional_mean;
    int levels_c = 0;                  // triple factorial
    std::vector<std::string> names_c;
    std::vector<std::vector<double>> interaction_means;

    double grand_mean = 0.0;
    double grand_total = 0.0;
    int total_n = 0;
    double cv_percent = 0.0;
    double cv_percent_b = 0.0; // For split-plot (CV of sub-plot)
    double ms_error = 0.0;
    int df_error = 0;
    double ms_error_a = 0.0;   // For split-plot (Error A)
    int df_error_a = 0;

    // Split plot in time (repeated measures): sphericity of the subplot (time) contrasts
    bool has_sphericity = false;
    bool sphericity_testable = false;  // Mauchly needs at least 3 times and enough plots
    double mauchly_w = 1.0, mauchly_chi2 = 0.0, mauchly_p = 1.0;
    int mauchly_df = 0;
    double gg_eps = 1.0, hf_eps = 1.0;
    double p_gg_b = 1.0, p_hf_b = 1.0, p_gg_ab = 1.0, p_hf_ab = 1.0;   // corrected p of time and A x time

    // Model residuals (observed - fitted), used for assumption diagnostics
    // Missing plots estimated by least squares (0 = complete experiment)
    int n_missing = 0;
    std::vector<std::string> estimated_plots;   // "T2 / B3 = 15.2" (one per missing plot)

    std::vector<double> residuals;
    std::vector<double> fitted;                // fitted value of each residual (same order)
    // Raw observations grouped by treatment (DIC/DBC), used for Bartlett's test
    std::vector<std::vector<double>> treatment_groups;
    std::string error_message;

    std::string formatted_report;
};

class AnovaEngine {
public:
    // 1. DIC - Delineamento Inteiramente Casualizado (CRD)
    // treatments: vector of treatment groups, each containing their replicate observations
    static AnovaResult run_crd(const std::vector<std::vector<double>>& data,
                               const std::vector<std::string>& treat_names = {});

    // 2. DBC - Delineamento em Blocos ao Acaso (RCBD)
    // data[treat][block]: matrix of values (treatments x blocks)
    static AnovaResult run_rcbd(const std::vector<std::vector<double>>& data,
                                const std::vector<std::string>& treat_names = {},
                                const std::vector<std::string>& block_names = {});

    // 3. DQL - Quadrado Latino (Latin Square)
    // data[row][col]: matrix (t x t), latin_treats[row][col]: treatment ID (0 to t-1)
    static AnovaResult run_latin_square(const std::vector<std::vector<double>>& data,
                                        const std::vector<std::vector<int>>& latin_treats,
                                        const std::vector<std::string>& treat_names = {});

    // 4. Fatorial A x B (em DIC ou DBC)
    // data[a][b][rep]: observation for level a of Factor A, level b of Factor B, replicate rep
    static AnovaResult run_factorial_2(const std::vector<std::vector<std::vector<double>>>& data,
                                       bool is_blocks = false,
                                       const std::string& factor_a_name = tr("rep.fator_a"),
                                       const std::string& factor_b_name = tr("rep.fator_b"),
                                       const std::vector<std::string>& levels_a_names = {},
                                       const std::vector<std::string>& levels_b_names = {});

    // 5. Parcelas Subdivididas (Split-Plot Design)
    // data[plot_a][subplot_b][block]
    // Split plot in time: data[a][t][r] (a treatments in the plots, t times, r replicates or blocks).
    // DIC: Erro A = replicates within A, a(r-1) GL; DBC: Blocos + Erro A, as in run_split_plot.
    // Adds Mauchly's sphericity test and the Greenhouse-Geisser and Huynh-Feldt corrections
    // (as stats::mauchly.test and anova.mlm(..., X = ~1, test = "Spherical") in R).
    static AnovaResult run_split_plot_time(const std::vector<std::vector<std::vector<double>>>& data, bool is_blocks,
                                           const std::string& plot_name = tr("rep.tratamento_2"), const std::string& time_name = tr("rep.tempo"),
                                           const std::vector<std::string>& plot_names = {},
                                           const std::vector<std::string>& time_names = {});

    // Contrasts among treatment means (1 GL each), tested with the residual of the ANOVA.
    // Each contrast: name + one coefficient per treatment (sum must be zero).
    struct ContrastLine {
        std::string name;
        std::vector<double> coef;
        double estimate = 0.0, std_error = 0.0, ss = 0.0, f = 0.0, p = 1.0, p_scheffe = 1.0;
        std::string error;                 // invalid contrast (wrong length, sum != 0)
    };
    struct ContrastSet {
        std::vector<ContrastLine> lines;
        bool all_orthogonal = true;
        std::vector<std::pair<int, int>> non_orthogonal;   // pairs (i, j) of non-orthogonal contrasts
        bool complete = false;             // t - 1 orthogonal contrasts: SS add up to SS Tratamentos
        double ss_sum = 0.0, ss_treatments = 0.0;
        std::string report;
    };
    static ContrastSet run_contrasts(const AnovaResult& res, const std::vector<std::pair<std::string, std::vector<double>>>& contrasts,
                                     double alpha = 0.05);

    // Joint analysis of experiments (several locations / years / seasons, same treatments):
    // data[l][t][r] with r blocks (DBC) or replicates (DIC) in each location.
    struct JointAnalysis {
        std::string error;
        std::vector<AnovaResult> individual;   // one ANOVA per location
        std::vector<std::string> local_names;
        double mse_ratio = 0.0;                // largest / smallest residual mean square
        double bartlett_chi2 = 0.0, bartlett_p = 1.0;
        int bartlett_df = 0;
        AnovaResult joint;                     // A = Locais, B = Tratamentos (cells (l * t + j))
        double f_trt_random = 0.0, p_trt_random = 1.0;   // Tratamentos tested against T x L (random locations)
        std::string header_report;             // individual analyses + homogeneity
    };
    static JointAnalysis run_joint(const std::vector<std::vector<std::vector<double>>>& data, bool is_blocks,
                                   const std::vector<std::string>& local_names = {},
                                   const std::vector<std::string>& trt_names = {},
                                   const std::string& local_name = "", const std::string& trt_name = "");   // empty: default names

    static AnovaResult run_split_plot(const std::vector<std::vector<std::vector<double>>>& data,
                                      const std::string& plot_name = tr("rep.parcela_a"),
                                      const std::string& subplot_name = tr("rep.subparcela_b"),
                                      const std::vector<std::string>& plot_names = {},
                                      const std::vector<std::string>& subplot_names = {});

    // Assumption checks on the residuals (Shapiro-Wilk) and variances (Bartlett, when available)
    // Triple factorial A x B x C, balanced: data[a][b][c][rep or block]
    static AnovaResult run_factorial_3(const std::vector<std::vector<std::vector<std::vector<double>>>>& data,
                                       bool is_blocks,
                                       const std::string& factor_a_name,
                                       const std::string& factor_b_name,
                                       const std::string& factor_c_name,
                                       const std::vector<std::string>& levels_a_names,
                                       const std::vector<std::string>& levels_b_names,
                                       const std::vector<std::string>& levels_c_names);

    // Factorial A x B plus one additional treatment (control), balanced: data[a][b][r], additional[r].
    // The ANOVA splits the treatments into A, B, A x B and "Fatorial vs Adicional" (1 GL),
    // all tested with the residual of the ab + 1 treatments.
    static AnovaResult run_factorial_2_additional(const std::vector<std::vector<std::vector<double>>>& data,
                                                  const std::vector<double>& additional,
                                                  bool is_blocks,
                                                  const std::string& factor_a_name,
                                                  const std::string& factor_b_name,
                                                  const std::vector<std::string>& levels_a_names,
                                                  const std::vector<std::string>& levels_b_names,
                                                  const std::string& additional_name = tr("rep.adicional"));

    // Same designs with missing plots (NaN). The missing values are estimated by least
    // squares (iterative Yates/EM method), the residual and total lose one degree of
    // freedom per estimated plot, and every effect is tested with its exact (adjusted,
    // type II) sum of squares: SSE(model without the effect) - SSE(full model).
    // In the factorial in DIC a NaN is simply an absent replicate (unequal replication).
    static AnovaResult run_rcbd_missing(const std::vector<std::vector<double>>& data,
                                        const std::vector<std::string>& treat_names = {},
                                        const std::vector<std::string>& block_names = {});
    static AnovaResult run_latin_square_missing(const std::vector<std::vector<double>>& data,
                                                const std::vector<std::vector<int>>& latin_treats,
                                                const std::vector<std::string>& treat_names = {});
    static AnovaResult run_factorial_2_missing(const std::vector<std::vector<std::vector<double>>>& data,
                                               bool is_blocks = false,
                                               const std::string& factor_a_name = tr("rep.fator_a"),
                                               const std::string& factor_b_name = tr("rep.fator_b"),
                                               const std::vector<std::string>& levels_a_names = {},
                                               const std::vector<std::string>& levels_b_names = {});

    static std::string format_assumptions(const AnovaResult& res);

    // Box-Cox transformation for the ANOVA model (as MASS::boxcox in R).
    // y: all observed values (must be > 0). sse_of_power(l) must return the residual sum of squares of the
    // same ANOVA run on y^l (and on ln(y) when l == 0).
    struct BoxCoxResult {
        bool ok = false;
        std::string error;
        double lambda = 1.0;              // maximum likelihood estimate
        double ci_low = 0.0, ci_high = 0.0;
        bool ci_low_open = false, ci_high_open = false;   // CI reaches the search limit
        double loglik_max = 0.0, loglik_at_1 = 0.0;
        double suggested = 1.0;           // rounded lambda (-1, -0.5, 0, 0.5, 1 or 2)
        bool transform_needed = false;    // lambda = 1 outside the 95% CI
        bool suggested_in_ci = true;
        std::string suggested_name;
        std::vector<double> grid, loglik;
    };
    static BoxCoxResult box_cox(const std::vector<double>& y, const std::function<double(double)>& sse_of_power,
                                double lambda_min = -3.0, double lambda_max = 3.0);
    static std::string box_cox_name(double lambda);

    // Levene test centred on the median (Brown-Forsythe): one-way ANOVA of |y - median|
    struct LeveneResult { bool ok = false; double f = 0.0; int df1 = 0; int df2 = 0; double p = 1.0; };
    static LeveneResult levene_test(const std::vector<std::vector<double>>& groups);

    // Standardized residuals e / sqrt(QM Residuo); empty when the residual mean square is not positive
    static std::vector<double> standardized_residuals(const AnovaResult& res);

    // Formatter: produces formatted ASCII report
    static std::string format_datavance_report(const AnovaResult& res, const std::string& before_assumptions = "");
};

} // namespace core
} // namespace datavance
