#include "i18n.h"
#include "anova.h"
#include <limits>
#include "distributions.h"
#include "normality.h"
#include "nonparametric.h"
#include <cmath>
#include <sstream>
#include <iomanip>
#include <numeric>
#include <algorithm>

namespace datavance {
namespace core {

using namespace math;

static AnovaRow make_row(RowKind kind, const std::string& name, int df, double ss, double ms, double f_calc, double f5, double f1, double p, bool has_f) {
    AnovaRow r;
    r.kind = kind;
    r.source = name;
    r.df = df;
    r.ss = ss;
    r.ms = ms;
    r.f_calc = f_calc;
    r.f_tab_5 = f5;
    r.f_tab_1 = f1;
    r.p_value = p;
    r.significance = has_f ? significance_code(p) : "";
    r.has_f = has_f;
    return r;
}

AnovaResult AnovaEngine::run_crd(const std::vector<std::vector<double>>& data,
                                 const std::vector<std::string>& treat_names) {
    AnovaResult res;
    res.design = DesignKind::CRD;
    res.blocks = false;
    res.design_name = tr("rep.experimento_inteiramente_casualizado_dic");

    int k = (int)data.size();
    if (k < 2) return res;

    double grand_sum = 0.0;
    double ss_total_raw = 0.0;
    int total_n = 0;

    res.treatment_means.resize(k);
    for (int i = 0; i < k; ++i) {
        int r_i = (int)data[i].size();
        total_n += r_i;
        double sum_i = 0.0;
        for (double v : data[i]) {
            sum_i += v;
            ss_total_raw += v * v;
        }
        grand_sum += sum_i;

        res.treatment_means[i].id = i + 1;
        res.treatment_means[i].label = (i < (int)treat_names.size() && !treat_names[i].empty())
                                      ? treat_names[i]
                                      : (tr("rep.tratamento") + std::to_string(i + 1));
        res.treatment_means[i].sum = sum_i;
        res.treatment_means[i].n = r_i;
        res.treatment_means[i].mean = r_i > 0 ? (sum_i / r_i) : 0.0;
    }

    if (total_n <= k) return res;

    res.grand_total = grand_sum;
    res.total_n = total_n;
    res.grand_mean = grand_sum / total_n;

    double c = (grand_sum * grand_sum) / total_n;
    double ss_total = ss_total_raw - c;

    double ss_treat = 0.0;
    for (int i = 0; i < k; ++i) {
        if (res.treatment_means[i].n > 0) {
            ss_treat += (res.treatment_means[i].sum * res.treatment_means[i].sum) / res.treatment_means[i].n;
        }
    }
    ss_treat -= c;
    if (ss_treat < 0.0) ss_treat = 0.0;

    double ss_error = ss_total - ss_treat;
    if (ss_error < 0.0) ss_error = 0.0;

    int df_treat = k - 1;
    int df_error = total_n - k;
    int df_total = total_n - 1;

    double ms_treat = df_treat > 0 ? (ss_treat / df_treat) : 0.0;
    double ms_error = df_error > 0 ? (ss_error / df_error) : 0.0;

    res.ms_error = ms_error;
    res.df_error = df_error;
    res.cv_percent = res.grand_mean != 0.0 ? (std::sqrt(ms_error) / res.grand_mean) * 100.0 : 0.0;

    // Treatment std error
    for (int i = 0; i < k; ++i) {
        int r_i = res.treatment_means[i].n;
        res.treatment_means[i].std_error = r_i > 0 ? std::sqrt(ms_error / r_i) : 0.0;
        
        // Internal sample std dev
        if (r_i > 1) {
            double sq_diff = 0.0;
            for (double v : data[i]) {
                double diff = v - res.treatment_means[i].mean;
                sq_diff += diff * diff;
            }
            res.treatment_means[i].std_dev = std::sqrt(sq_diff / (r_i - 1));
        }
    }

    double f_calc = ms_error > 0.0 ? (ms_treat / ms_error) : 0.0;
    double f5 = f_inv_cdf(0.95, df_treat, df_error);
    double f1 = f_inv_cdf(0.99, df_treat, df_error);
    double p_val = f_p_value(f_calc, df_treat, df_error);

    for (int i = 0; i < k; ++i) {
        for (double v : data[i]) { res.residuals.push_back(v - res.treatment_means[i].mean); res.fitted.push_back(res.treatment_means[i].mean); }
    }
    res.treatment_groups = data;

    res.table.push_back(make_row(RowKind::Factor, tr("rep.tratamentos"), df_treat, ss_treat, ms_treat, f_calc, f5, f1, p_val, true));
    res.table.push_back(make_row(RowKind::Error, tr("rep.residuo"), df_error, ss_error, ms_error, 0.0, 0.0, 0.0, 1.0, false));
    res.table.push_back(make_row(RowKind::Total, "Total", df_total, ss_total, ss_total / df_total, 0.0, 0.0, 0.0, 1.0, false));

    return res;
}

AnovaResult AnovaEngine::run_rcbd(const std::vector<std::vector<double>>& data,
                                 const std::vector<std::string>& treat_names,
                                 const std::vector<std::string>& block_names) {
    AnovaResult res;
    res.design = DesignKind::RCBD;
    res.blocks = true;
    res.design_name = tr("rep.experimento_em_blocos_ao_acaso_dbc");

    int k = (int)data.size();
    if (k < 2) return res;
    int b = (int)data[0].size();
    if (b < 2) return res;
    for (int i = 0; i < k; ++i) {
        if ((int)data[i].size() < b) return res;
    }

    int total_n = k * b;
    res.total_n = total_n;

    std::vector<double> block_sums(b, 0.0);
    double grand_sum = 0.0;
    double ss_total_raw = 0.0;

    res.treatment_means.resize(k);
    for (int i = 0; i < k; ++i) {
        double sum_i = 0.0;
        for (int j = 0; j < b; ++j) {
            double v = data[i][j];
            sum_i += v;
            block_sums[j] += v;
            ss_total_raw += v * v;
        }
        grand_sum += sum_i;

        res.treatment_means[i].id = i + 1;
        res.treatment_means[i].label = (i < (int)treat_names.size() && !treat_names[i].empty())
                                      ? treat_names[i]
                                      : (tr("rep.tratamento") + std::to_string(i + 1));
        res.treatment_means[i].sum = sum_i;
        res.treatment_means[i].n = b;
        res.treatment_means[i].mean = sum_i / b;
    }

    res.block_means.resize(b);
    for (int j = 0; j < b; ++j) {
        res.block_means[j].id = j + 1;
        res.block_means[j].label = (j < (int)block_names.size() && !block_names[j].empty())
                                   ? block_names[j]
                                   : (tr("rep.bloco") + std::to_string(j + 1));
        res.block_means[j].sum = block_sums[j];
        res.block_means[j].n = k;
        res.block_means[j].mean = block_sums[j] / k;
    }

    res.grand_total = grand_sum;
    res.grand_mean = grand_sum / total_n;

    double c = (grand_sum * grand_sum) / total_n;
    double ss_total = ss_total_raw - c;

    double ss_treat = 0.0;
    for (int i = 0; i < k; ++i) {
        ss_treat += (res.treatment_means[i].sum * res.treatment_means[i].sum) / b;
    }
    ss_treat -= c;
    if (ss_treat < 0.0) ss_treat = 0.0;

    double ss_block = 0.0;
    for (int j = 0; j < b; ++j) {
        ss_block += (block_sums[j] * block_sums[j]) / k;
    }
    ss_block -= c;
    if (ss_block < 0.0) ss_block = 0.0;

    double ss_error = ss_total - ss_treat - ss_block;
    if (ss_error < 0.0) ss_error = 0.0;

    int df_treat = k - 1;
    int df_block = b - 1;
    int df_error = df_treat * df_block;
    int df_total = total_n - 1;

    double ms_treat = df_treat > 0 ? (ss_treat / df_treat) : 0.0;
    double ms_block = df_block > 0 ? (ss_block / df_block) : 0.0;
    double ms_error = df_error > 0 ? (ss_error / df_error) : 0.0;

    res.ms_error = ms_error;
    res.df_error = df_error;
    res.cv_percent = res.grand_mean != 0.0 ? (std::sqrt(ms_error) / res.grand_mean) * 100.0 : 0.0;

    for (int i = 0; i < k; ++i) {
        res.treatment_means[i].std_error = std::sqrt(ms_error / b);
    }
    for (int j = 0; j < b; ++j) {
        res.block_means[j].std_error = std::sqrt(ms_error / k);
    }

    // Treat F
    double f_treat = ms_error > 0.0 ? (ms_treat / ms_error) : 0.0;
    double f5_t = f_inv_cdf(0.95, df_treat, df_error);
    double f1_t = f_inv_cdf(0.99, df_treat, df_error);
    double p_treat = f_p_value(f_treat, df_treat, df_error);

    // Block F
    double f_block = ms_error > 0.0 ? (ms_block / ms_error) : 0.0;
    double f5_b = f_inv_cdf(0.95, df_block, df_error);
    double f1_b = f_inv_cdf(0.99, df_block, df_error);
    double p_block = f_p_value(f_block, df_block, df_error);

    for (int i = 0; i < k; ++i) {
        std::vector<double> g;
        for (int j = 0; j < b; ++j) {
            res.residuals.push_back(data[i][j] - res.treatment_means[i].mean - res.block_means[j].mean + res.grand_mean);
            res.fitted.push_back(data[i][j] - res.residuals.back());
            g.push_back(data[i][j]);
        }
        res.treatment_groups.push_back(g);
    }

    res.table.push_back(make_row(RowKind::Factor, tr("rep.tratamentos"), df_treat, ss_treat, ms_treat, f_treat, f5_t, f1_t, p_treat, true));
    res.table.push_back(make_row(RowKind::Block, tr("rep.blocos"), df_block, ss_block, ms_block, f_block, f5_b, f1_b, p_block, true));
    res.table.push_back(make_row(RowKind::Error, tr("rep.residuo"), df_error, ss_error, ms_error, 0.0, 0.0, 0.0, 1.0, false));
    res.table.push_back(make_row(RowKind::Total, "Total", df_total, ss_total, ss_total / df_total, 0.0, 0.0, 0.0, 1.0, false));

    return res;
}

AnovaResult AnovaEngine::run_latin_square(const std::vector<std::vector<double>>& data,
                                         const std::vector<std::vector<int>>& latin_treats,
                                         const std::vector<std::string>& treat_names) {
    AnovaResult res;
    res.design = DesignKind::LatinSquare;
    res.blocks = false;
    res.design_name = tr("rep.experimento_em_quadrado_latino_dql");

    int t = (int)data.size();
    if (t < 3) return res;
    if ((int)latin_treats.size() < t) return res;
    for (int r = 0; r < t; ++r) {
        if ((int)data[r].size() < t || (int)latin_treats[r].size() < t) {
            return res;
        }
    }
    // Every treatment must appear exactly once in each row and each column
    for (int r = 0; r < t; ++r) {
        std::vector<int> seen_row(t, 0), seen_col(t, 0);
        for (int c = 0; c < t; ++c) {
            int trt = latin_treats[r][c];
            int tc = latin_treats[c][r];
            if (trt < 0 || trt >= t || tc < 0 || tc >= t || seen_row[trt]++ || seen_col[tc]++) {
                res.error_message = tr("rep.croqui_invalido_para_quadrado_latino_cada") + std::to_string(r + 1) + ").";
                return res;
            }
        }
    }
    int total_n = t * t;
    res.total_n = total_n;

    std::vector<double> row_sums(t, 0.0);
    std::vector<double> col_sums(t, 0.0);
    std::vector<double> treat_sums(t, 0.0);
    double grand_sum = 0.0;
    double ss_total_raw = 0.0;

    for (int r = 0; r < t; ++r) {
        for (int c = 0; c < t; ++c) {
            double v = data[r][c];
            int trt = latin_treats[r][c];
            if (trt >= 0 && trt < t) {
                treat_sums[trt] += v;
            }
            row_sums[r] += v;
            col_sums[c] += v;
            grand_sum += v;
            ss_total_raw += v * v;
        }
    }

    res.treatment_means.resize(t);
    for (int i = 0; i < t; ++i) {
        res.treatment_means[i].id = i + 1;
        res.treatment_means[i].label = (i < (int)treat_names.size() && !treat_names[i].empty())
                                      ? treat_names[i]
                                      : (tr("rep.tratamento") + std::to_string(i + 1));
        res.treatment_means[i].sum = treat_sums[i];
        res.treatment_means[i].n = t;
        res.treatment_means[i].mean = treat_sums[i] / t;
    }

    res.grand_total = grand_sum;
    res.grand_mean = grand_sum / total_n;

    double c = (grand_sum * grand_sum) / total_n;
    double ss_total = ss_total_raw - c;

    double ss_row = 0.0, ss_col = 0.0, ss_treat = 0.0;
    for (int i = 0; i < t; ++i) {
        ss_row += (row_sums[i] * row_sums[i]) / t;
        ss_col += (col_sums[i] * col_sums[i]) / t;
        ss_treat += (treat_sums[i] * treat_sums[i]) / t;
    }
    ss_row -= c;
    ss_col -= c;
    ss_treat -= c;

    double ss_error = ss_total - ss_row - ss_col - ss_treat;
    if (ss_error < 0.0) ss_error = 0.0;

    int df_row = t - 1;
    int df_col = t - 1;
    int df_treat = t - 1;
    int df_error = (t - 1) * (t - 2);
    int df_total = total_n - 1;

    double ms_row = ss_row / df_row;
    double ms_col = ss_col / df_col;
    double ms_treat = ss_treat / df_treat;
    double ms_error = df_error > 0 ? (ss_error / df_error) : 0.0;

    res.ms_error = ms_error;
    res.df_error = df_error;
    res.cv_percent = res.grand_mean != 0.0 ? (std::sqrt(ms_error) / res.grand_mean) * 100.0 : 0.0;

    for (int i = 0; i < t; ++i) {
        res.treatment_means[i].std_error = std::sqrt(ms_error / t);
    }

    double f_treat = ms_error > 0.0 ? (ms_treat / ms_error) : 0.0;
    double f_row = ms_error > 0.0 ? (ms_row / ms_error) : 0.0;
    double f_col = ms_error > 0.0 ? (ms_col / ms_error) : 0.0;

    double f5 = f_inv_cdf(0.95, df_treat, df_error);
    double f1 = f_inv_cdf(0.99, df_treat, df_error);

    for (int r = 0; r < t; ++r) {
        for (int c = 0; c < t; ++c) {
            double fit = row_sums[r] / t + col_sums[c] / t + treat_sums[latin_treats[r][c]] / t - 2.0 * res.grand_mean;
            res.residuals.push_back(data[r][c] - fit);
            res.fitted.push_back(fit);
        }
    }

    res.treatment_groups.assign(t, {});
    for (int r = 0; r < t; ++r)
        for (int c = 0; c < t; ++c)
            if (latin_treats[r][c] >= 0 && latin_treats[r][c] < t) res.treatment_groups[latin_treats[r][c]].push_back(data[r][c]);

    res.table.push_back(make_row(RowKind::Factor, tr("rep.tratamentos"), df_treat, ss_treat, ms_treat, f_treat, f5, f1, f_p_value(f_treat, df_treat, df_error), true));
    res.table.push_back(make_row(RowKind::Row, tr("rep.linhas"), df_row, ss_row, ms_row, f_row, f5, f1, f_p_value(f_row, df_row, df_error), true));
    res.table.push_back(make_row(RowKind::Column, tr("rep.colunas"), df_col, ss_col, ms_col, f_col, f5, f1, f_p_value(f_col, df_col, df_error), true));
    res.table.push_back(make_row(RowKind::Error, tr("rep.residuo"), df_error, ss_error, ms_error, 0.0, 0.0, 0.0, 1.0, false));
    res.table.push_back(make_row(RowKind::Total, "Total", df_total, ss_total, ss_total / df_total, 0.0, 0.0, 0.0, 1.0, false));

    return res;
}

AnovaResult AnovaEngine::run_factorial_2(const std::vector<std::vector<std::vector<double>>>& data,
                                        bool is_blocks,
                                        const std::string& factor_a_name,
                                        const std::string& factor_b_name,
                                        const std::vector<std::string>& levels_a_names,
                                        const std::vector<std::string>& levels_b_names) {
    AnovaResult res;
    res.design = DesignKind::Factorial;
    res.blocks = is_blocks;
    res.design_name = is_blocks ? tr("rep.experimento_fatorial_em_blocos_ao_acaso") : tr("rep.experimento_fatorial_inteiramente");

    int a = (int)data.size();
    if (a < 2) return res;
    int b = (int)data[0].size();
    if (b < 2) return res;
    int r = (int)data[0][0].size();
    if (r < 2) return res;
    for (int i = 0; i < a; ++i) {
        if ((int)data[i].size() < b) return res;
        for (int j = 0; j < b; ++j) {
            if ((int)data[i][j].size() < r) return res;
        }
    }

    int total_n = a * b * r;
    res.total_n = total_n;
    res.levels_a = a;
    res.levels_b = b;

    res.names_a.resize(a);
    for (int i = 0; i < a; ++i) {
        res.names_a[i] = (i < (int)levels_a_names.size() && !levels_a_names[i].empty())
                         ? levels_a_names[i]
                         : (tr("rep.nivel") + std::to_string(i + 1));
    }
    res.names_b.resize(b);
    for (int j = 0; j < b; ++j) {
        res.names_b[j] = (j < (int)levels_b_names.size() && !levels_b_names[j].empty())
                         ? levels_b_names[j]
                         : (tr("rep.nivel") + std::to_string(j + 1));
    }

    std::vector<double> sum_a(a, 0.0);
    std::vector<double> sum_b(b, 0.0);
    std::vector<double> sum_blocks(r, 0.0);
    std::vector<std::vector<double>> sum_ab(a, std::vector<double>(b, 0.0));
    double grand_sum = 0.0;
    double ss_total_raw = 0.0;

    for (int i = 0; i < a; ++i) {
        for (int j = 0; j < b; ++j) {
            for (int rep = 0; rep < r; ++rep) {
                double v = data[i][j][rep];
                sum_a[i] += v;
                sum_b[j] += v;
                sum_ab[i][j] += v;
                sum_blocks[rep] += v;
                grand_sum += v;
                ss_total_raw += v * v;
            }
        }
    }

    res.grand_total = grand_sum;
    res.grand_mean = grand_sum / total_n;

    double c = (grand_sum * grand_sum) / total_n;
    double ss_total = ss_total_raw - c;

    // SS Factor A
    double ss_a = 0.0;
    for (int i = 0; i < a; ++i) ss_a += (sum_a[i] * sum_a[i]) / (b * r);
    ss_a -= c;
    if (ss_a < 0.0) ss_a = 0.0;

    // SS Factor B
    double ss_b = 0.0;
    for (int j = 0; j < b; ++j) ss_b += (sum_b[j] * sum_b[j]) / (a * r);
    ss_b -= c;
    if (ss_b < 0.0) ss_b = 0.0;

    // SS Interaction A x B
    double ss_cells = 0.0;
    for (int i = 0; i < a; ++i) {
        for (int j = 0; j < b; ++j) {
            ss_cells += (sum_ab[i][j] * sum_ab[i][j]) / r;
        }
    }
    double ss_ab = ss_cells - c - ss_a - ss_b;
    if (ss_ab < 0.0) ss_ab = 0.0;

    // Blocks (if any)
    double ss_block = 0.0;
    if (is_blocks) {
        for (int rep = 0; rep < r; ++rep) {
            ss_block += (sum_blocks[rep] * sum_blocks[rep]) / (a * b);
        }
        ss_block -= c;
        if (ss_block < 0.0) ss_block = 0.0;
    }

    double ss_error = ss_total - ss_a - ss_b - ss_ab - ss_block;
    if (ss_error < 0.0) ss_error = 0.0;

    int df_a = a - 1;
    int df_b = b - 1;
    int df_ab = df_a * df_b;
    int df_block = is_blocks ? (r - 1) : 0;
    int df_error = is_blocks ? ((a * b - 1) * (r - 1)) : (a * b * (r - 1));
    int df_total = total_n - 1;

    double ms_a = ss_a / df_a;
    double ms_b = ss_b / df_b;
    double ms_ab = ss_ab / df_ab;
    double ms_block = is_blocks && df_block > 0 ? (ss_block / df_block) : 0.0;
    double ms_error = df_error > 0 ? (ss_error / df_error) : 0.0;

    res.ms_error = ms_error;
    res.df_error = df_error;
    res.cv_percent = res.grand_mean != 0.0 ? (std::sqrt(ms_error) / res.grand_mean) * 100.0 : 0.0;

    // Table rows
    if (is_blocks) {
        double f_bl = ms_error > 0.0 ? (ms_block / ms_error) : 0.0;
        res.table.push_back(make_row(RowKind::Block, tr("rep.blocos"), df_block, ss_block, ms_block, f_bl,
                                     f_inv_cdf(0.95, df_block, df_error), f_inv_cdf(0.99, df_block, df_error),
                                     f_p_value(f_bl, df_block, df_error), true));
    }

    double f_a = ms_error > 0.0 ? (ms_a / ms_error) : 0.0;
    double f_b = ms_error > 0.0 ? (ms_b / ms_error) : 0.0;
    double f_ab = ms_error > 0.0 ? (ms_ab / ms_error) : 0.0;

    res.table.push_back(make_row(RowKind::Factor, factor_a_name, df_a, ss_a, ms_a, f_a,
                                 f_inv_cdf(0.95, df_a, df_error), f_inv_cdf(0.99, df_a, df_error),
                                 f_p_value(f_a, df_a, df_error), true));
    res.table.push_back(make_row(RowKind::Factor, factor_b_name, df_b, ss_b, ms_b, f_b,
                                 f_inv_cdf(0.95, df_b, df_error), f_inv_cdf(0.99, df_b, df_error),
                                 f_p_value(f_b, df_b, df_error), true));
    res.table.push_back(make_row(RowKind::Interaction, factor_a_name + " x " + factor_b_name, df_ab, ss_ab, ms_ab, f_ab,
                                 f_inv_cdf(0.95, df_ab, df_error), f_inv_cdf(0.99, df_ab, df_error),
                                 f_p_value(f_ab, df_ab, df_error), true));
    res.table.push_back(make_row(RowKind::Error, tr("rep.residuo"), df_error, ss_error, ms_error, 0.0, 0.0, 0.0, 1.0, false));
    res.table.push_back(make_row(RowKind::Total, "Total", df_total, ss_total, ss_total / df_total, 0.0, 0.0, 0.0, 1.0, false));

    // Means of Factor A
    res.factor_a_means.resize(a);
    for (int i = 0; i < a; ++i) {
        res.factor_a_means[i].id = i + 1;
        res.factor_a_means[i].label = res.names_a[i];
        res.factor_a_means[i].sum = sum_a[i];
        res.factor_a_means[i].n = b * r;
        res.factor_a_means[i].mean = sum_a[i] / (b * r);
        res.factor_a_means[i].std_error = std::sqrt(ms_error / (b * r));
    }

    // Means of Factor B
    res.factor_b_means.resize(b);
    for (int j = 0; j < b; ++j) {
        res.factor_b_means[j].id = j + 1;
        res.factor_b_means[j].label = res.names_b[j];
        res.factor_b_means[j].sum = sum_b[j];
        res.factor_b_means[j].n = a * r;
        res.factor_b_means[j].mean = sum_b[j] / (a * r);
        res.factor_b_means[j].std_error = std::sqrt(ms_error / (a * r));
    }

    for (int i = 0; i < a; ++i)
        for (int j = 0; j < b; ++j)
            for (int rep = 0; rep < r; ++rep) {
                double fit = sum_ab[i][j] / r;
                if (is_blocks) fit += sum_blocks[rep] / (a * b) - res.grand_mean;
                res.residuals.push_back(data[i][j][rep] - fit);
                res.fitted.push_back(fit);
            }

    // Interaction means
    res.interaction_means.resize(a, std::vector<double>(b, 0.0));
    int trat_id = 1;
    for (int i = 0; i < a; ++i) {
        for (int j = 0; j < b; ++j) {
            double cell_mean = sum_ab[i][j] / r;
            res.interaction_means[i][j] = cell_mean;

            TreatmentMean tm;
            tm.id = trat_id++;
            tm.label = res.names_a[i] + " - " + res.names_b[j];
            tm.sum = sum_ab[i][j];
            tm.n = r;
            tm.mean = cell_mean;
            tm.std_error = std::sqrt(ms_error / r);
            res.treatment_means.push_back(tm);
        }
    }

    return res;
}

AnovaResult AnovaEngine::run_split_plot(const std::vector<std::vector<std::vector<double>>>& data,
                                       const std::string& plot_name,
                                       const std::string& subplot_name,
                                       const std::vector<std::string>& plot_names,
                                       const std::vector<std::string>& subplot_names) {
    AnovaResult res;
    res.design = DesignKind::SplitPlot;
    res.blocks = true;
    res.design_name = tr("rep.experimento_em_parcelas_subdivididas");

    int a = (int)data.size();
    if (a < 2) return res;
    int b = (int)data[0].size();
    if (b < 2) return res;
    int r = (int)data[0][0].size();
    if (r < 2) return res;
    for (int i = 0; i < a; ++i) {
        if ((int)data[i].size() < b) return res;
        for (int j = 0; j < b; ++j) {
            if ((int)data[i][j].size() < r) return res;
        }
    }

    int total_n = a * b * r;
    res.total_n = total_n;
    res.levels_a = a;
    res.levels_b = b;
    res.names_a.resize(a);
    for (int i = 0; i < a; ++i)
        res.names_a[i] = (i < (int)plot_names.size() && !plot_names[i].empty()) ? plot_names[i] : ("A" + std::to_string(i + 1));
    res.names_b.resize(b);
    for (int j = 0; j < b; ++j)
        res.names_b[j] = (j < (int)subplot_names.size() && !subplot_names[j].empty()) ? subplot_names[j] : ("B" + std::to_string(j + 1));

    std::vector<double> sum_a(a, 0.0);
    std::vector<double> sum_b(b, 0.0);
    std::vector<double> sum_blocks(r, 0.0);
    std::vector<std::vector<double>> sum_ab(a, std::vector<double>(b, 0.0));
    std::vector<std::vector<double>> sum_ar(a, std::vector<double>(r, 0.0)); // Plot x Block
    double grand_sum = 0.0;
    double ss_total_raw = 0.0;

    for (int i = 0; i < a; ++i) {
        for (int j = 0; j < b; ++j) {
            for (int rep = 0; rep < r; ++rep) {
                double v = data[i][j][rep];
                sum_a[i] += v;
                sum_b[j] += v;
                sum_ab[i][j] += v;
                sum_blocks[rep] += v;
                sum_ar[i][rep] += v;
                grand_sum += v;
                ss_total_raw += v * v;
            }
        }
    }

    res.grand_total = grand_sum;
    res.grand_mean = grand_sum / total_n;

    double c = (grand_sum * grand_sum) / total_n;
    double ss_total = ss_total_raw - c;

    // Whole plot calculations
    double ss_block = 0.0;
    for (int rep = 0; rep < r; ++rep) ss_block += (sum_blocks[rep] * sum_blocks[rep]) / (a * b);
    ss_block -= c;
    if (ss_block < 0.0) ss_block = 0.0;

    double ss_a = 0.0;
    for (int i = 0; i < a; ++i) ss_a += (sum_a[i] * sum_a[i]) / (b * r);
    ss_a -= c;
    if (ss_a < 0.0) ss_a = 0.0;

    double ss_plot_block = 0.0;
    for (int i = 0; i < a; ++i) {
        for (int rep = 0; rep < r; ++rep) {
            ss_plot_block += (sum_ar[i][rep] * sum_ar[i][rep]) / b;
        }
    }
    double ss_error_a = ss_plot_block - c - ss_block - ss_a;
    if (ss_error_a < 0.0) ss_error_a = 0.0;

    // Subplot calculations
    double ss_b = 0.0;
    for (int j = 0; j < b; ++j) ss_b += (sum_b[j] * sum_b[j]) / (a * r);
    ss_b -= c;
    if (ss_b < 0.0) ss_b = 0.0;

    double ss_cells = 0.0;
    for (int i = 0; i < a; ++i) {
        for (int j = 0; j < b; ++j) {
            ss_cells += (sum_ab[i][j] * sum_ab[i][j]) / r;
        }
    }
    double ss_ab = ss_cells - c - ss_a - ss_b;
    if (ss_ab < 0.0) ss_ab = 0.0;

    double ss_error_b = ss_total - ss_block - ss_a - ss_error_a - ss_b - ss_ab;
    if (ss_error_b < 0.0) ss_error_b = 0.0;

    int df_block = r - 1;
    int df_a = a - 1;
    int df_error_a = (a - 1) * (r - 1);
    int df_b = b - 1;
    int df_ab = (a - 1) * (b - 1);
    int df_error_b = a * (b - 1) * (r - 1);
    int df_total = total_n - 1;

    double ms_block = df_block > 0 ? (ss_block / df_block) : 0.0;
    double ms_a = df_a > 0 ? (ss_a / df_a) : 0.0;
    double ms_error_a = df_error_a > 0 ? (ss_error_a / df_error_a) : 0.0;

    double ms_b = df_b > 0 ? (ss_b / df_b) : 0.0;
    double ms_ab = df_ab > 0 ? (ss_ab / df_ab) : 0.0;
    double ms_error_b = df_error_b > 0 ? (ss_error_b / df_error_b) : 0.0;

    res.ms_error_a = ms_error_a;
    res.df_error_a = df_error_a;
    res.ms_error = ms_error_b; // Subplot error is the main residual
    res.df_error = df_error_b;

    res.cv_percent = res.grand_mean != 0.0 ? (std::sqrt(ms_error_a) / res.grand_mean) * 100.0 : 0.0; // CV(a)
    res.cv_percent_b = res.grand_mean != 0.0 ? (std::sqrt(ms_error_b) / res.grand_mean) * 100.0 : 0.0; // CV(b)

    // F tests for Whole Plot (tested against Error A)
    double f_bl = ms_error_a > 0.0 ? (ms_block / ms_error_a) : 0.0;
    double f_a = ms_error_a > 0.0 ? (ms_a / ms_error_a) : 0.0;

    res.table.push_back(make_row(RowKind::Block, tr("rep.blocos"), df_block, ss_block, ms_block, f_bl,
                                 f_inv_cdf(0.95, df_block, df_error_a), f_inv_cdf(0.99, df_block, df_error_a),
                                 f_p_value(f_bl, df_block, df_error_a), true));
    res.table.push_back(make_row(RowKind::Factor, plot_name, df_a, ss_a, ms_a, f_a,
                                 f_inv_cdf(0.95, df_a, df_error_a), f_inv_cdf(0.99, df_a, df_error_a),
                                 f_p_value(f_a, df_a, df_error_a), true));
    res.table.push_back(make_row(RowKind::Error, tr("rep.erro_a_parcela"), df_error_a, ss_error_a, ms_error_a, 0.0, 0.0, 0.0, 1.0, false));

    // F tests for Subplot (tested against Error B)
    double f_b = ms_error_b > 0.0 ? (ms_b / ms_error_b) : 0.0;
    double f_ab = ms_error_b > 0.0 ? (ms_ab / ms_error_b) : 0.0;

    res.table.push_back(make_row(RowKind::Factor, subplot_name, df_b, ss_b, ms_b, f_b,
                                 f_inv_cdf(0.95, df_b, df_error_b), f_inv_cdf(0.99, df_b, df_error_b),
                                 f_p_value(f_b, df_b, df_error_b), true));
    res.table.push_back(make_row(RowKind::Interaction, plot_name + " x " + subplot_name, df_ab, ss_ab, ms_ab, f_ab,
                                 f_inv_cdf(0.95, df_ab, df_error_b), f_inv_cdf(0.99, df_ab, df_error_b),
                                 f_p_value(f_ab, df_ab, df_error_b), true));
    res.table.push_back(make_row(RowKind::Error, tr("rep.erro_b_subparcela"), df_error_b, ss_error_b, ms_error_b, 0.0, 0.0, 0.0, 1.0, false));
    res.table.push_back(make_row(RowKind::Total, "Total", df_total, ss_total, ss_total / df_total, 0.0, 0.0, 0.0, 1.0, false));

    // Means: plots (A) are compared with Error A, subplots (B) with Error B
    res.factor_a_means.resize(a);
    for (int i = 0; i < a; ++i) {
        auto& tm = res.factor_a_means[i];
        tm.id = i + 1; tm.label = res.names_a[i]; tm.sum = sum_a[i]; tm.n = b * r;
        tm.mean = sum_a[i] / (b * r); tm.std_error = std::sqrt(ms_error_a / (b * r));
    }
    res.factor_b_means.resize(b);
    for (int j = 0; j < b; ++j) {
        auto& tm = res.factor_b_means[j];
        tm.id = j + 1; tm.label = res.names_b[j]; tm.sum = sum_b[j]; tm.n = a * r;
        tm.mean = sum_b[j] / (a * r); tm.std_error = std::sqrt(ms_error_b / (a * r));
    }
    res.interaction_means.assign(a, std::vector<double>(b, 0.0));
    int trat_id = 1;
    for (int i = 0; i < a; ++i) {
        for (int j = 0; j < b; ++j) {
            res.interaction_means[i][j] = sum_ab[i][j] / r;
            TreatmentMean tm;
            tm.id = trat_id++;
            tm.label = res.names_a[i] + " - " + res.names_b[j];
            tm.sum = sum_ab[i][j]; tm.n = r; tm.mean = sum_ab[i][j] / r;
            tm.std_error = std::sqrt(ms_error_b / r);
            res.treatment_means.push_back(tm);
        }
    }
    // Sub-plot residuals: y_ijk - ybar_i.k - ybar_ij. + ybar_i..
    for (int i = 0; i < a; ++i)
        for (int j = 0; j < b; ++j)
            for (int rep = 0; rep < r; ++rep) {
                res.residuals.push_back(data[i][j][rep] - sum_ar[i][rep] / b - sum_ab[i][j] / r + sum_a[i] / (b * r));
                res.fitted.push_back(data[i][j][rep] - res.residuals.back());
            }

    return res;
}

// =============================================================
// Split plot in time (repeated measures) with sphericity corrections
// =============================================================
namespace {
double det_small(std::vector<std::vector<double>> m) {
    int n = (int)m.size();
    double d = 1.0;
    for (int c = 0; c < n; ++c) {
        int piv = c;
        for (int r = c + 1; r < n; ++r) if (std::abs(m[r][c]) > std::abs(m[piv][c])) piv = r;
        if (std::abs(m[piv][c]) < 1e-300) return 0.0;
        if (piv != c) { std::swap(m[piv], m[c]); d = -d; }
        d *= m[c][c];
        for (int r = c + 1; r < n; ++r) {
            double f = m[r][c] / m[c][c];
            for (int k = c; k < n; ++k) m[r][k] -= f * m[c][k];
        }
    }
    return d;
}
}

AnovaResult AnovaEngine::run_split_plot_time(const std::vector<std::vector<std::vector<double>>>& data, bool is_blocks,
                                             const std::string& plot_name, const std::string& time_name,
                                             const std::vector<std::string>& plot_names,
                                             const std::vector<std::string>& time_names) {
    AnovaResult res = run_split_plot(data, plot_name, time_name, plot_names, time_names);
    if (res.table.size() < 7) {
        res.error_message = tr("rep.parcelas_subdivididas_no_tempo_precisam");
        return res;
    }
    int a = res.levels_a, t = res.levels_b, r = (int)data[0][0].size();
    res.design = DesignKind::SplitPlotTime;
    res.blocks = is_blocks;
    res.design_name = is_blocks ? tr("rep.parcelas_subdivididas_no_tempo_em_blocos")
                                : tr("rep.parcelas_subdivididas_no_tempo");
    if (!is_blocks) {
        // Blocks are not a source of variation: pool them with Erro A (replicates within treatments)
        AnovaRow blk = res.table[0];
        res.table.erase(res.table.begin());
        AnovaRow& ea = res.table[1];
        ea.ss += blk.ss;
        ea.df += blk.df;
        ea.ms = ea.df > 0 ? ea.ss / ea.df : 0.0;
        ea.source = tr("rep.erro_a_parcela");
        res.ms_error_a = ea.ms;
        res.df_error_a = ea.df;
        AnovaRow& ra = res.table[0];
        ra.f_calc = ea.ms > 0.0 ? ra.ms / ea.ms : 0.0;
        ra.f_tab_5 = f_inv_cdf(0.95, ra.df, ea.df);
        ra.f_tab_1 = f_inv_cdf(0.99, ra.df, ea.df);
        ra.p_value = f_p_value(ra.f_calc, ra.df, ea.df);
        res.cv_percent = res.grand_mean != 0.0 ? std::sqrt(ea.ms) / res.grand_mean * 100.0 : 0.0;
        for (auto& tm : res.factor_a_means) tm.std_error = std::sqrt(ea.ms / tm.n);
    }
    // Treatment groups (plot treatments) for Levene / Bartlett on the subplot model
    res.treatment_groups.assign(a * t, {});
    for (int i = 0; i < a; ++i)
        for (int j = 0; j < t; ++j) res.treatment_groups[i * t + j] = data[i][j];

    // Sphericity: covariance of the time profiles within treatments (df = a(r - 1)),
    // projected on orthonormal (Helmert) contrasts among the times
    res.has_sphericity = true;
    int p = t - 1;
    int rdf = a * (r - 1);
    std::vector<std::vector<double>> S(t, std::vector<double>(t, 0.0));
    for (int i = 0; i < a; ++i) {
        std::vector<double> cm(t, 0.0);
        for (int j = 0; j < t; ++j) { for (int k = 0; k < r; ++k) cm[j] += data[i][j][k]; cm[j] /= r; }
        for (int k = 0; k < r; ++k)
            for (int j = 0; j < t; ++j)
                for (int l = 0; l < t; ++l) S[j][l] += (data[i][j][k] - cm[j]) * (data[i][l][k] - cm[l]);
    }
    std::vector<std::vector<double>> C(p, std::vector<double>(t, 0.0));
    for (int q = 0; q < p; ++q) {
        double nrm = std::sqrt((double)(q + 1) * (q + 2));
        for (int j = 0; j <= q; ++j) C[q][j] = 1.0 / nrm;
        C[q][q + 1] = -(double)(q + 1) / nrm;
    }
    std::vector<std::vector<double>> M(p, std::vector<double>(p, 0.0));
    for (int u = 0; u < p; ++u)
        for (int v = 0; v < p; ++v) {
            double s = 0.0;
            for (int j = 0; j < t; ++j)
                for (int l = 0; l < t; ++l) s += C[u][j] * S[j][l] * C[v][l];
            M[u][v] = s / rdf;
        }
    double tr = 0.0, tr2 = 0.0;
    for (int u = 0; u < p; ++u) { tr += M[u][u]; for (int v = 0; v < p; ++v) tr2 += M[u][v] * M[v][u]; }
    if (tr <= 0.0 || tr2 <= 0.0) return res;
    res.gg_eps = tr * tr / (p * tr2);
    res.hf_eps = ((rdf + 1.0) * p * res.gg_eps - 2.0) / (p * (rdf - p * res.gg_eps));
    double hf = std::min(1.0, res.hf_eps);
    const AnovaRow* rb = nullptr;
    const AnovaRow* rab = nullptr;
    for (const auto& row : res.table) {
        if (row.kind == RowKind::Factor && row.source == time_name) rb = &row;
        else if (row.kind == RowKind::Interaction) rab = &row;
    }
    double dfe = res.df_error;
    if (rb) { res.p_gg_b = f_p_value(rb->f_calc, rb->df * res.gg_eps, dfe * res.gg_eps); res.p_hf_b = f_p_value(rb->f_calc, rb->df * hf, dfe * hf); }
    if (rab) { res.p_gg_ab = f_p_value(rab->f_calc, rab->df * res.gg_eps, dfe * res.gg_eps); res.p_hf_ab = f_p_value(rab->f_calc, rab->df * hf, dfe * hf); }
    // Mauchly's test (as stats::mauchly.test)
    if (p >= 2 && rdf > p) {
        double det = det_small(M);
        if (det > 0.0) {
            double logW = std::log(det) - p * std::log(tr / p);
            double rho = 1.0 - (2.0 * p * p + p + 2.0) / (6.0 * p * rdf);
            double w2 = (p + 2.0) * (p - 1.0) * (p - 2.0) * (2.0 * p * p * p + 6.0 * p * p + 3.0 * t + 2.0) / (288.0 * std::pow(rdf * p * rho, 2));
            // (3 * t, not 3 * p, exactly as stats:::mauchly.test.SSD in R)
            double z = -rdf * rho * logW;
            int f = p * (p + 1) / 2 - 1;
            double pr1 = chi_square_p_value(z, f), pr2 = chi_square_p_value(z, f + 4);
            res.mauchly_w = std::exp(logW);
            res.mauchly_chi2 = z;
            res.mauchly_df = f;
            res.mauchly_p = pr1 + w2 * (pr2 - pr1);
            res.sphericity_testable = true;
        }
    }
    return res;
}

static std::string fmt_p(double p) {
    i18n::Out o;
    if (p < 0.0001) o << "<0.0001";
    else o << std::fixed << std::setprecision(4) << p;
    return o.str();
}

// =============================================================
// Contrasts among treatment means
// =============================================================
AnovaEngine::ContrastSet AnovaEngine::run_contrasts(const AnovaResult& res,
                                                    const std::vector<std::pair<std::string, std::vector<double>>>& contrasts,
                                                    double alpha) {
    ContrastSet cs;
    const auto& tm = res.treatment_means;
    int t = (int)tm.size();
    double mse = res.ms_error;
    int dfe = res.df_error;
    // Treatment SS from the means (sum n_i (m_i - m)^2) for the completeness check
    double nt = 0.0, sm = 0.0;
    for (const auto& m : tm) { nt += m.n; sm += m.n * m.mean; }
    double gm = nt > 0 ? sm / nt : 0.0;
    for (const auto& m : tm) cs.ss_treatments += m.n * (m.mean - gm) * (m.mean - gm);

    std::vector<int> valid;
    for (const auto& c : contrasts) {
        ContrastLine L;
        L.name = c.first;
        L.coef = c.second;
        if ((int)L.coef.size() != t) {
            L.error = tr("rep.tem") + std::to_string(L.coef.size()) + tr("rep.coeficientes_sao_necessarios") + std::to_string(t) + tr("rep.um_por_tratamento");
        } else {
            double sum = 0.0, scale = 0.0, est = 0.0, q = 0.0;
            for (int i = 0; i < t; ++i) {
                sum += L.coef[i]; scale += std::abs(L.coef[i]);
                est += L.coef[i] * tm[i].mean;
                q += L.coef[i] * L.coef[i] / std::max(1, tm[i].n);
            }
            if (scale == 0.0) L.error = tr("rep.todos_os_coeficientes_sao_zero");
            else if (std::abs(sum) > 1e-9 * scale) L.error = tr("rep.a_soma_dos_coeficientes_nao_e_zero");
            else if (mse <= 0.0 || dfe <= 0) L.error = tr("rep.a_anova_nao_tem_residuo");
            else {
                L.estimate = est;
                L.std_error = std::sqrt(mse * q);
                L.ss = est * est / q;
                L.f = L.ss / mse;
                L.p = f_p_value(L.f, 1, dfe);
                L.p_scheffe = t > 1 ? f_p_value(L.f / (t - 1), t - 1, dfe) : 1.0;
                valid.push_back((int)cs.lines.size());
                cs.ss_sum += L.ss;
            }
        }
        cs.lines.push_back(L);
    }
    // Orthogonality: sum c_i d_i / n_i = 0 for every pair
    for (size_t a = 0; a < valid.size(); ++a)
        for (size_t b = a + 1; b < valid.size(); ++b) {
            const auto& ca = cs.lines[valid[a]].coef;
            const auto& cb = cs.lines[valid[b]].coef;
            double s = 0.0, na = 0.0, nb = 0.0;
            for (int i = 0; i < t; ++i) {
                double n = std::max(1, tm[i].n);
                s += ca[i] * cb[i] / n; na += ca[i] * ca[i] / n; nb += cb[i] * cb[i] / n;
            }
            if (std::abs(s) > 1e-9 * std::sqrt(na * nb)) { cs.all_orthogonal = false; cs.non_orthogonal.push_back({ valid[a], valid[b] }); }
        }
    cs.complete = cs.all_orthogonal && (int)valid.size() == t - 1 && valid.size() == cs.lines.size();

    i18n::Out o;
    std::string bar(89, '-');
    o << bar << tr("rep.contrastes_entre_medias_de_tratamentos") << bar << "\n";
    o << tr("rep.tratamentos_na_ordem_dos_coeficientes");
    for (int i = 0; i < t; ++i) o << (i ? ", " : "") << i + 1 << "=" << tm[i].label;
    o << tr("rep.residuo_usado_qm") << std::fixed << std::setprecision(4) << mse << tr("rep.com") << dfe << tr("rep.gl");
    for (size_t k = 0; k < cs.lines.size(); ++k) {
        const auto& L = cs.lines[k];
        o << "Y" << k + 1 << ": " << L.name << tr("rep.coeficientes");
        for (size_t i = 0; i < L.coef.size(); ++i) { std::ostringstream c; c << L.coef[i]; o << (i ? " " : "") << c.str(); }
        o << "\n";
        if (!L.error.empty()) { o << tr("rep.contraste_invalido") << L.error << ".\n\n"; continue; }
        o << std::setprecision(4) << tr("rep.estimativa") << L.estimate << tr("rep.erro_padrao") << L.std_error << tr("rep.sq") << L.ss
          << "   F = " << L.f << (L.p < 0.0001 ? "   p " : "   p = ") << fmt_p(L.p) << "   " << (L.p < 0.01 ? "**" : (L.p < 0.05 ? "*" : "ns")) << "\n";
        o << tr("rep.p_de_scheffe_ajustado_para_contrastes") << (L.p_scheffe < 0.0001 ? " " : " = ") << fmt_p(L.p_scheffe) << "\n\n";
    }
    if (!valid.empty()) {
        if (cs.all_orthogonal) {
            o << tr("rep.os_contrastes_validos_sao_ortogonais");
            if (cs.complete) o << tr("rep.e_formam_um_conjunto_completo") << t - 1 << tr("rep.gl_de_tratamentos_soma_das_sq") << cs.ss_sum
                               << tr("rep.sq_tratamentos") << cs.ss_treatments << ").\n";
            else o << tr("rep.com_2") << t - 1 << tr("rep.contrastes_ortogonais_a_soma_das_sq") << cs.ss_treatments << ").\n";
        } else {
            o << tr("rep.atencao_ha_contrastes_nao_ortogonais");
            for (size_t i = 0; i < cs.non_orthogonal.size(); ++i)
                o << (i ? ", " : "") << "Y" << cs.non_orthogonal[i].first + 1 << " e Y" << cs.non_orthogonal[i].second + 1;
            o << tr("rep.os_testes_nao_sao_independentes_prefira_o");
        }
        o << tr("rep.f_de_cada_contraste_com_1_e") << dfe << tr("rep.gl_a") << (alpha < 0.02 ? "1" : "5") << tr("rep.de_probabilidade_f_tabelado")
          << f_inv_cdf(1.0 - alpha, 1, dfe) << ".\n";
        o << tr("rep.contrastes_planejados_antes_do");
    }
    cs.report = o.str();
    return cs;
}

// =============================================================
// Joint analysis of experiments (locations / years)
// =============================================================
AnovaEngine::JointAnalysis AnovaEngine::run_joint(const std::vector<std::vector<std::vector<double>>>& data, bool is_blocks,
                                                  const std::vector<std::string>& local_names,
                                                  const std::vector<std::string>& trt_names,
                                                  const std::string& local_name, const std::string& trt_name) {
    const std::string local_label = local_name.empty() ? tr("rep.locais") : local_name;
    const std::string trt_label = trt_name.empty() ? tr("rep.tratamentos") : trt_name;
    JointAnalysis ja;
    int L = (int)data.size();
    if (L < 2) { ja.error = tr("rep.a_analise_conjunta_precisa_de_pelo_menos"); return ja; }
    int t = (int)data[0].size();
    int r = t > 0 ? (int)data[0][0].size() : 0;
    if (t < 2 || r < 2) { ja.error = tr("rep.cada_local_precisa_de_pelo_menos_2") + std::string(is_blocks ? tr("rep.blocos_2") : tr("rep.repeticoes")); return ja; }
    for (const auto& loc : data) {
        if ((int)loc.size() != t) { ja.error = tr("rep.todos_os_locais_precisam_ter_os_mesmos"); return ja; }
        for (const auto& cell : loc) {
            if ((int)cell.size() != r) { ja.error = tr("rep.todos_os_locais_precisam_ter_o_mesmo") + std::string(is_blocks ? tr("rep.blocos_2") : tr("rep.repeticoes")); return ja; }
            for (double v : cell) if (std::isnan(v)) { ja.error = tr("rep.ha_valores_faltando_a_analise_conjunta"); return ja; }
        }
    }
    for (int l = 0; l < L; ++l)
        ja.local_names.push_back(l < (int)local_names.size() && !local_names[l].empty() ? local_names[l] : "L" + std::to_string(l + 1));

    // 1. Individual analyses (data[t][r] for each location)
    double mse_min = 1e300, mse_max = 0.0, sum_nu = 0.0, sum_nu_ls = 0.0, sum_inv_nu = 0.0, sum_ss = 0.0;
    for (int l = 0; l < L; ++l) {
        AnovaResult ind = is_blocks ? run_rcbd(data[l], trt_names) : run_crd(data[l], trt_names);
        if (ind.df_error <= 0 || !(ind.ms_error > 0.0)) { ja.error = tr("rep.o_local") + ja.local_names[l] + tr("rep.nao_tem_variacao_residual"); return ja; }
        mse_min = std::min(mse_min, ind.ms_error);
        mse_max = std::max(mse_max, ind.ms_error);
        double nu = ind.df_error;
        sum_nu += nu; sum_nu_ls += nu * std::log(ind.ms_error); sum_inv_nu += 1.0 / nu; sum_ss += nu * ind.ms_error;
        ja.individual.push_back(ind);
    }
    ja.mse_ratio = mse_max / mse_min;
    double sp = sum_ss / sum_nu;
    double cc = 1.0 + (sum_inv_nu - 1.0 / sum_nu) / (3.0 * (L - 1));
    ja.bartlett_chi2 = (sum_nu * std::log(sp) - sum_nu_ls) / cc;
    ja.bartlett_df = L - 1;
    ja.bartlett_p = chi_square_p_value(ja.bartlett_chi2, L - 1);

    // 2. Joint table: L x T factorial with replicates, then (DBC) blocks within locations split from the residual
    AnovaResult j = run_factorial_2(data, false, local_label, trt_label, ja.local_names, trt_names);
    if (j.table.size() < 5) { ja.error = tr("rep.nao_foi_possivel_calcular_a_analise"); return ja; }
    j.design = DesignKind::Joint;
    j.blocks = is_blocks;
    j.design_name = is_blocks ? tr("rep.analise_conjunta_de_experimentos_em")
                              : tr("rep.analise_conjunta_de_experimentos");
    AnovaRow rl = j.table[0], rt = j.table[1], rlt = j.table[2], re = j.table[3], rtot = j.table[4];
    double ss_blk = 0.0;
    int df_blk = 0;
    if (is_blocks) {
        for (int l = 0; l < L; ++l) {
            double tl = 0.0;
            for (int k = 0; k < r; ++k) {
                double bk = 0.0;
                for (int i = 0; i < t; ++i) bk += data[l][i][k];
                ss_blk += bk * bk / t;
                tl += bk;
            }
            ss_blk -= tl * tl / (t * r);
        }
        df_blk = L * (r - 1);
    }
    double ss_e = re.ss - ss_blk;
    int df_e = re.df - df_blk;
    double ms_e = ss_e / df_e;
    double ms_blk = df_blk > 0 ? ss_blk / df_blk : 0.0;
    auto test = [&](const AnovaRow& row, double ms_den, int df_den) {
        double f = ms_den > 0.0 ? row.ms / ms_den : 0.0;
        return make_row(row.kind, row.source, row.df, row.ss, row.ms, f, f_inv_cdf(0.95, row.df, df_den), f_inv_cdf(0.99, row.df, df_den),
                        f_p_value(f, row.df, df_den), true);
    };
    j.table.clear();
    if (is_blocks) {
        AnovaRow b = make_row(RowKind::Block, tr("rep.blocos_3") + local_label, df_blk, ss_blk, ms_blk, ms_blk / ms_e, f_inv_cdf(0.95, df_blk, df_e),
                              f_inv_cdf(0.99, df_blk, df_e), f_p_value(ms_blk / ms_e, df_blk, df_e), true);
        j.table.push_back(b);
        j.table.push_back(test(rl, ms_blk, df_blk));      // Locais against blocks within locations
    } else {
        j.table.push_back(test(rl, ms_e, df_e));
    }
    j.table.push_back(test(rt, ms_e, df_e));
    j.table.push_back(test(rlt, ms_e, df_e));
    j.table.push_back(make_row(RowKind::Error, tr("rep.residuo"), df_e, ss_e, ms_e, 0.0, 0.0, 0.0, 1.0, false));
    j.table.push_back(rtot);
    j.ms_error = ms_e;
    j.df_error = df_e;
    j.ms_error_a = is_blocks ? ms_blk : ms_e;
    j.df_error_a = is_blocks ? df_blk : df_e;
    j.cv_percent = j.grand_mean != 0.0 ? std::sqrt(ms_e) / j.grand_mean * 100.0 : 0.0;
    for (auto& m : j.factor_a_means) m.std_error = std::sqrt(ms_e / m.n);
    for (auto& m : j.factor_b_means) m.std_error = std::sqrt(ms_e / m.n);
    for (auto& m : j.treatment_means) m.std_error = std::sqrt(ms_e / m.n);
    // Residuals of the joint model: within each location, y - cell mean - block mean + location mean
    j.residuals.clear(); j.fitted.clear(); j.treatment_groups.clear();
    for (int l = 0; l < L; ++l) {
        double ml = 0.0;
        std::vector<double> mb(r, 0.0);
        for (int i = 0; i < t; ++i) for (int k = 0; k < r; ++k) { ml += data[l][i][k]; mb[k] += data[l][i][k]; }
        ml /= t * r;
        for (auto& v : mb) v /= t;
        for (int i = 0; i < t; ++i) {
            double mc = 0.0;
            for (int k = 0; k < r; ++k) mc += data[l][i][k];
            mc /= r;
            for (int k = 0; k < r; ++k) {
                double fit = mc + (is_blocks ? mb[k] - ml : 0.0);
                j.fitted.push_back(fit);
                j.residuals.push_back(data[l][i][k] - fit);
            }
            j.treatment_groups.push_back(data[l][i]);
        }
    }
    // Random locations: treatments tested against the T x L interaction
    ja.f_trt_random = rlt.ms > 0.0 ? rt.ms / rlt.ms : 0.0;
    ja.p_trt_random = f_p_value(ja.f_trt_random, rt.df, rlt.df);
    ja.joint = j;

    // 3. Report of the individual analyses and of the homogeneity of the residual variances
    i18n::Out o;
    std::string bar(89, '-');
    o << bar << tr("rep.analises_individuais_uma_anova_por") << (local_name.empty() ? tr("rep.local") : local_label) << ")\n" << bar << "\n";
    o << std::left << std::setw(18) << local_label << std::right << std::setw(12) << tr("rep.media") << std::setw(12) << tr("rep.qm_trat")
      << std::setw(10) << "F" << std::setw(10) << "p" << std::setw(14) << tr("rep.qm_residuo") << std::setw(6) << tr("rep.gl_2") << std::setw(9) << tr("rep.cv") << "\n";
    for (int l = 0; l < L; ++l) {
        const AnovaResult& ind = ja.individual[l];
        const AnovaRow* tr = nullptr;
        for (const auto& row : ind.table) if (row.kind == RowKind::Factor) tr = &row;
        std::string nm = ja.local_names[l];
        nm = i18n::clip(nm, 17);
        o << std::left << std::setw(18) << nm << std::right << std::fixed << std::setprecision(4) << std::setw(12) << ind.grand_mean
          << std::setw(12) << (tr ? tr->ms : 0.0) << std::setw(10) << (tr ? tr->f_calc : 0.0) << std::setw(10) << fmt_p(tr ? tr->p_value : 1.0)
          << std::setw(14) << ind.ms_error << std::setw(6) << ind.df_error << std::setprecision(2) << std::setw(9) << ind.cv_percent << "\n";
    }
    o << bar << tr("rep.homogeneidade_das_variancias_residuais");
    o << tr("rep.razao_entre_o_maior_e_o_menor_qm_residuo") << std::setprecision(4) << ja.mse_ratio
      << (ja.mse_ratio <= 7.0 ? tr("rep.ate_7_residuos_homogeneos_a_analise")
                              : tr("rep.acima_de_7_residuos_heterogeneos"));
    o << tr("rep.teste_de_bartlett_qui_quadrado") << ja.bartlett_chi2 << tr("rep.gl_3") << ja.bartlett_df << "   p = " << fmt_p(ja.bartlett_p)
      << (ja.bartlett_p < 0.05 ? tr("rep.variancias_diferentes_entre_os_locais") : tr("rep.variancias_homogeneas"));
    if (ja.mse_ratio > 7.0)
        o << tr("rep.sugestao_analise_os_locais_separadamente");
    o << "\n";
    ja.header_report = o.str();
    return ja;
}

// =============================================================
// Box-Cox (profile log-likelihood of the ANOVA model)
// =============================================================
std::string AnovaEngine::box_cox_name(double l) {
    if (std::abs(l - 1.0) < 1e-9) return tr("rep.sem_transformacao_y");
    if (std::abs(l - 0.5) < 1e-9) return tr("rep.raiz_quadrada_raiz_de_y");
    if (std::abs(l) < 1e-9) return tr("rep.logaritmo_log_y");
    if (std::abs(l + 0.5) < 1e-9) return tr("rep.inversa_da_raiz_1_raiz_de_y");
    if (std::abs(l + 1.0) < 1e-9) return tr("rep.inversa_1_y");
    if (std::abs(l - 2.0) < 1e-9) return tr("rep.quadrado_y_2");
    i18n::Out o;
    o << tr("rep.potencia_y") << l;
    return o.str();
}

AnovaEngine::BoxCoxResult AnovaEngine::box_cox(const std::vector<double>& y, const std::function<double(double)>& sse_of_power,
                                               double lmin, double lmax) {
    BoxCoxResult bc;
    if (y.size() < 4) { bc.error = tr("rep.poucas_observacoes"); return bc; }
    double slog = 0.0;
    for (double v : y) {
        if (!(v > 0.0) || !std::isfinite(v)) { bc.error = tr("rep.a_box_cox_exige_todos_os_valores_maiores"); return bc; }
        slog += std::log(v);
    }
    double n = (double)y.size();
    double lgm = slog / n;   // log of the geometric mean
    auto loglik = [&](double l) {
        double sse = sse_of_power(std::abs(l) < 1e-12 ? 0.0 : l);
        if (!(sse > 0.0) || !std::isfinite(sse)) return -std::numeric_limits<double>::infinity();
        // SSE of the normalized variable z = (y^l - 1) / (l * gm^(l-1))  (z = gm * ln y when l = 0)
        double log_sse_z = std::abs(l) < 1e-12 ? std::log(sse) + 2.0 * lgm
                                               : std::log(sse) - 2.0 * (std::log(std::abs(l)) + (l - 1.0) * lgm);
        return -0.5 * n * (log_sse_z - std::log(n));
    };
    // Grid scan, then golden-section refinement around the best grid point
    double step = 0.05;
    int best = 0;
    for (double l = lmin; l <= lmax + 1e-9; l += step) {
        bc.grid.push_back(l);
        bc.loglik.push_back(loglik(l));
        if (bc.loglik.back() > bc.loglik[best]) best = (int)bc.grid.size() - 1;
    }
    if (!std::isfinite(bc.loglik[best])) { bc.error = tr("rep.nao_foi_possivel_calcular_a"); return bc; }
    double a = std::max(lmin, bc.grid[best] - step), b = std::min(lmax, bc.grid[best] + step);
    const double gr = 0.6180339887498949;
    double c = b - gr * (b - a), d = a + gr * (b - a);
    double fc = loglik(c), fd = loglik(d);
    for (int it = 0; it < 80 && b - a > 1e-8; ++it) {
        if (fc > fd) { b = d; d = c; fd = fc; c = b - gr * (b - a); fc = loglik(c); }
        else { a = c; c = d; fc = fd; d = a + gr * (b - a); fd = loglik(d); }
    }
    bc.lambda = 0.5 * (a + b);
    bc.loglik_max = loglik(bc.lambda);
    bc.loglik_at_1 = loglik(1.0);
    // 95% CI: loglik >= max - qchisq(0.95, 1) / 2
    double cut = bc.loglik_max - 0.5 * 3.841458820694124;
    auto root = [&](double inside, double outside) {
        for (int it = 0; it < 80; ++it) {
            double mid = 0.5 * (inside + outside);
            if (loglik(mid) >= cut) inside = mid; else outside = mid;
        }
        return 0.5 * (inside + outside);
    };
    if (loglik(lmin) >= cut) { bc.ci_low = lmin; bc.ci_low_open = true; } else bc.ci_low = root(bc.lambda, lmin);
    if (loglik(lmax) >= cut) { bc.ci_high = lmax; bc.ci_high_open = true; } else bc.ci_high = root(bc.lambda, lmax);

    bc.transform_needed = !(bc.ci_low <= 1.0 && 1.0 <= bc.ci_high);
    if (!bc.transform_needed) {
        bc.suggested = 1.0;
    } else {
        const double cand[] = { -1.0, -0.5, 0.0, 0.5, 2.0 };
        double best_in = std::numeric_limits<double>::quiet_NaN(), best_any = cand[0];
        for (double cv : cand) {
            if (std::abs(cv - bc.lambda) < std::abs(best_any - bc.lambda)) best_any = cv;
            if (cv >= bc.ci_low && cv <= bc.ci_high && (std::isnan(best_in) || std::abs(cv - bc.lambda) < std::abs(best_in - bc.lambda))) best_in = cv;
        }
        bc.suggested_in_ci = !std::isnan(best_in);
        bc.suggested = bc.suggested_in_ci ? best_in : best_any;
    }
    bc.suggested_name = box_cox_name(bc.suggested);
    bc.ok = true;
    return bc;
}

// =============================================================
// Factorial A x B + additional treatment (DIC or DBC), balanced
// =============================================================
AnovaResult AnovaEngine::run_factorial_2_additional(const std::vector<std::vector<std::vector<double>>>& data,
                                                    const std::vector<double>& additional,
                                                    bool is_blocks,
                                                    const std::string& fa, const std::string& fb,
                                                    const std::vector<std::string>& na,
                                                    const std::vector<std::string>& nb,
                                                    const std::string& add_name) {
    AnovaResult res;
    int a = (int)data.size();
    int b = a > 0 ? (int)data[0].size() : 0;
    int r = (int)additional.size();
    if (a < 2 || b < 2 || r < 2) {
        res.error_message = tr("rep.o_fatorial_com_tratamento_adicional");
        return res;
    }
    for (const auto& row : data) {
        if ((int)row.size() != b) { res.error_message = tr("rep.dados_do_fatorial_incompletos"); return res; }
        for (const auto& cell : row) {
            if ((int)cell.size() != r) {
                res.error_message = tr("rep.o_tratamento_adicional_e_todas_as");
                return res;
            }
            for (double v : cell) if (std::isnan(v)) { res.error_message = tr("rep.o_fatorial_com_tratamento_adicional_2"); return res; }
        }
    }
    for (double v : additional) if (std::isnan(v)) { res.error_message = tr("rep.o_tratamento_adicional_tem_valor_ausente"); return res; }

    // Factorial part on its own gives A, B and A x B (and the layout of the means)
    res = run_factorial_2(data, is_blocks, fa, fb, na, nb);
    if (!res.error_message.empty() || res.table.empty()) return res;
    res.design = DesignKind::FactorialAdditional;
    res.blocks = is_blocks;
    res.design_name = is_blocks ? tr("rep.fatorial_com_tratamento_adicional_em")
                                : tr("rep.fatorial_com_tratamento_adicional");

    int t = a * b + 1;
    int N = t * r;
    double G = 0.0, sq = 0.0, Gf = 0.0, Gad = 0.0;
    std::vector<double> blk(r, 0.0);
    double ss_cells = 0.0;   // sum of T_i^2 / r over all t treatments
    for (int i = 0; i < a; ++i)
        for (int j = 0; j < b; ++j) {
            double T = 0.0;
            for (int k = 0; k < r; ++k) { double v = data[i][j][k]; T += v; sq += v * v; blk[k] += v; }
            Gf += T;
            ss_cells += T * T / r;
        }
    for (int k = 0; k < r; ++k) { double v = additional[k]; Gad += v; sq += v * v; blk[k] += v; }
    ss_cells += Gad * Gad / r;
    G = Gf + Gad;
    double C = G * G / N;
    double ss_total = sq - C;
    double ss_trt = ss_cells - C;
    double ss_contrast = std::max(0.0, Gf * Gf / (a * b * r) + Gad * Gad / r - C);
    double ss_blk = 0.0;
    if (is_blocks) { for (double x : blk) ss_blk += x * x / t; ss_blk -= C; }
    double ss_error = std::max(0.0, ss_total - ss_trt - ss_blk);
    int df_error = is_blocks ? (t - 1) * (r - 1) : t * (r - 1);
    double ms_error = ss_error / df_error;

    // Keep A, B, A x B sums of squares; rebuild the table with the new residual
    std::vector<AnovaRow> fact_rows;
    for (const auto& row : res.table) if (row.has_f && row.kind != RowKind::Block) fact_rows.push_back(row);
    res.table.clear();
    auto add_row = [&](RowKind kind, const std::string& name, int df, double ss) {
        double ms = ss / df;
        double f = ms_error > 0.0 ? ms / ms_error : 0.0;
        res.table.push_back(make_row(kind, name, df, ss, ms, f, f_inv_cdf(0.95, df, df_error), f_inv_cdf(0.99, df, df_error),
                                     f_p_value(f, df, df_error), true));
    };
    if (is_blocks) add_row(RowKind::Block, tr("rep.blocos"), r - 1, ss_blk);
    for (const auto& row : fact_rows) add_row(row.kind, row.source, row.df, row.ss);
    add_row(RowKind::Contrast, tr("rep.fatorial_vs_adicional"), 1, ss_contrast);
    res.table.push_back(make_row(RowKind::Error, tr("rep.residuo"), df_error, ss_error, ms_error, 0.0, 0.0, 0.0, 1.0, false));
    res.table.push_back(make_row(RowKind::Total, "Total", N - 1, ss_total, ss_total / (N - 1), 0.0, 0.0, 0.0, 1.0, false));

    res.ms_error = ms_error;
    res.df_error = df_error;
    res.total_n = N;
    res.grand_total = G;
    res.grand_mean = G / N;
    res.cv_percent = res.grand_mean != 0.0 ? std::sqrt(ms_error) / res.grand_mean * 100.0 : 0.0;
    for (auto* v : { &res.treatment_means, &res.factor_a_means, &res.factor_b_means })
        for (auto& m : *v) m.std_error = std::sqrt(ms_error / m.n);

    res.has_additional = true;
    TreatmentMean& am = res.additional_mean;
    am.id = a * b + 1;
    am.label = add_name;
    am.sum = Gad;
    am.n = r;
    am.mean = Gad / r;
    double sd = 0.0;
    for (double v : additional) sd += (v - am.mean) * (v - am.mean);
    am.std_dev = std::sqrt(sd / (r - 1));
    am.std_error = std::sqrt(ms_error / r);

    // Residuals of the whole model (treatments [+ blocks])
    res.residuals.clear();
    res.fitted.clear();
    res.treatment_groups.clear();
    double gm = G / N;
    auto push = [&](double v, double tmean, int k) {
        double fit = is_blocks ? tmean + blk[k] / t - gm : tmean;
        res.fitted.push_back(fit);
        res.residuals.push_back(v - fit);
    };
    for (int i = 0; i < a; ++i)
        for (int j = 0; j < b; ++j) {
            double m = res.treatment_means[i * b + j].mean;
            for (int k = 0; k < r; ++k) push(data[i][j][k], m, k);
            res.treatment_groups.push_back(data[i][j]);
        }
    for (int k = 0; k < r; ++k) push(additional[k], am.mean, k);
    res.treatment_groups.push_back(additional);
    if (is_blocks) {
        res.block_means.clear();
        for (int k = 0; k < r; ++k) {
            TreatmentMean m;
            m.id = k + 1; m.label = tr("rep.bloco") + std::to_string(k + 1); m.sum = blk[k]; m.n = t; m.mean = blk[k] / t;
            m.std_dev = 0.0; m.std_error = std::sqrt(ms_error / t);
            res.block_means.push_back(m);
        }
    }
    return res;
}

// =============================================================
// Triple factorial A x B x C (DIC or DBC), balanced
// =============================================================
AnovaResult AnovaEngine::run_factorial_3(const std::vector<std::vector<std::vector<std::vector<double>>>>& data,
                                         bool is_blocks,
                                         const std::string& fa, const std::string& fb, const std::string& fc,
                                         const std::vector<std::string>& na,
                                         const std::vector<std::string>& nb,
                                         const std::vector<std::string>& nc) {
    AnovaResult res;
    res.design = DesignKind::FactorialTriple;
    res.blocks = is_blocks;
    res.design_name = is_blocks ? tr("rep.experimento_fatorial_triplo_em_blocos_ao") : tr("rep.experimento_fatorial_triplo_inteiramente");
    int a = (int)data.size();
    int b = a > 0 ? (int)data[0].size() : 0;
    int c = b > 0 ? (int)data[0][0].size() : 0;
    int r = c > 0 ? (int)data[0][0][0].size() : 0;
    if (a < 2 || b < 2 || c < 2 || r < 2) {
        res.error_message = tr("rep.o_fatorial_triplo_precisa_de_pelo_menos_2");
        return res;
    }
    for (int i = 0; i < a; ++i) {
        if ((int)data[i].size() != b) { res.error_message = tr("rep.dados_do_fatorial_triplo_incompletos"); return res; }
        for (int j = 0; j < b; ++j) {
            if ((int)data[i][j].size() != c) { res.error_message = tr("rep.dados_do_fatorial_triplo_incompletos"); return res; }
            for (int k = 0; k < c; ++k) {
                if ((int)data[i][j][k].size() != r) { res.error_message = tr("rep.dados_do_fatorial_triplo_incompletos"); return res; }
                for (double v : data[i][j][k])
                    if (std::isnan(v)) {
                        res.error_message = tr("rep.o_fatorial_triplo_precisa_estar_completo");
                        return res;
                    }
            }
        }
    }
    auto name_of = [](const std::vector<std::string>& names, int i) {
        return (i < (int)names.size() && !names[i].empty()) ? names[i] : tr("rep.nivel") + std::to_string(i + 1);
    };
    res.levels_a = a; res.levels_b = b; res.levels_c = c;
    for (int i = 0; i < a; ++i) res.names_a.push_back(name_of(na, i));
    for (int j = 0; j < b; ++j) res.names_b.push_back(name_of(nb, j));
    for (int k = 0; k < c; ++k) res.names_c.push_back(name_of(nc, k));

    int N = a * b * c * r;
    std::vector<double> sa(a, 0.0), sb(b, 0.0), sc(c, 0.0), sk(r, 0.0);
    std::vector<std::vector<double>> sab(a, std::vector<double>(b, 0.0)), sac(a, std::vector<double>(c, 0.0)),
                                     sbc(b, std::vector<double>(c, 0.0));
    std::vector<double> scell(a * b * c, 0.0);
    double G = 0.0, sq = 0.0;
    for (int i = 0; i < a; ++i)
        for (int j = 0; j < b; ++j)
            for (int k = 0; k < c; ++k)
                for (int l = 0; l < r; ++l) {
                    double v = data[i][j][k][l];
                    sa[i] += v; sb[j] += v; sc[k] += v; sk[l] += v;
                    sab[i][j] += v; sac[i][k] += v; sbc[j][k] += v;
                    scell[(i * b + j) * c + k] += v;
                    G += v; sq += v * v;
                }
    double C = G * G / N;
    auto ss_from = [&](const std::vector<double>& sums, double per) {
        double t = 0.0;
        for (double x : sums) t += x * x / per;
        return t - C;
    };
    auto flat = [](const std::vector<std::vector<double>>& m) {
        std::vector<double> v;
        for (const auto& row : m) v.insert(v.end(), row.begin(), row.end());
        return v;
    };
    double ss_total = sq - C;
    double ss_a = ss_from(sa, (double)b * c * r);
    double ss_b = ss_from(sb, (double)a * c * r);
    double ss_c = ss_from(sc, (double)a * b * r);
    double ss_ab = ss_from(flat(sab), (double)c * r) - ss_a - ss_b;
    double ss_ac = ss_from(flat(sac), (double)b * r) - ss_a - ss_c;
    double ss_bc = ss_from(flat(sbc), (double)a * r) - ss_b - ss_c;
    double ss_cells = ss_from(scell, (double)r);
    double ss_abc = ss_cells - ss_a - ss_b - ss_c - ss_ab - ss_ac - ss_bc;
    double ss_blk = is_blocks ? ss_from(sk, (double)a * b * c) : 0.0;
    double ss_error = std::max(0.0, ss_total - ss_cells - ss_blk);

    int df_a = a - 1, df_b = b - 1, df_c = c - 1;
    int df_blk = is_blocks ? r - 1 : 0;
    int df_error = N - 1 - (a * b * c - 1) - df_blk;
    double ms_error = df_error > 0 ? ss_error / df_error : 0.0;
    res.ms_error = ms_error;
    res.df_error = df_error;
    res.total_n = N;
    res.grand_total = G;
    res.grand_mean = G / N;
    res.cv_percent = res.grand_mean != 0.0 ? std::sqrt(ms_error) / res.grand_mean * 100.0 : 0.0;

    auto add = [&](RowKind kind, const std::string& name, int df, double ss) {
        ss = std::max(0.0, ss);
        double ms = ss / df;
        double f = ms_error > 0.0 ? ms / ms_error : 0.0;
        res.table.push_back(make_row(kind, name, df, ss, ms, f, f_inv_cdf(0.95, df, df_error), f_inv_cdf(0.99, df, df_error),
                                     f_p_value(f, df, df_error), true));
    };
    if (is_blocks) add(RowKind::Block, tr("rep.blocos"), df_blk, ss_blk);
    add(RowKind::Factor, fa, df_a, ss_a);
    add(RowKind::Factor, fb, df_b, ss_b);
    add(RowKind::Factor, fc, df_c, ss_c);
    add(RowKind::Interaction, fa + " x " + fb, df_a * df_b, ss_ab);
    add(RowKind::Interaction, fa + " x " + fc, df_a * df_c, ss_ac);
    add(RowKind::Interaction, fb + " x " + fc, df_b * df_c, ss_bc);
    add(RowKind::Interaction, fa + " x " + fb + " x " + fc, df_a * df_b * df_c, ss_abc);
    res.table.push_back(make_row(RowKind::Error, tr("rep.residuo"), df_error, ss_error, ms_error, 0.0, 0.0, 0.0, 1.0, false));
    res.table.push_back(make_row(RowKind::Total, "Total", N - 1, ss_total, ss_total / (N - 1), 0.0, 0.0, 0.0, 1.0, false));

    auto mean_entry = [&](int id, const std::string& label, double sum, int n) {
        TreatmentMean m;
        m.id = id; m.label = label; m.sum = sum; m.n = n; m.mean = sum / n;
        m.std_dev = 0.0; m.std_error = std::sqrt(ms_error / n);
        return m;
    };
    for (int i = 0; i < a; ++i) res.factor_a_means.push_back(mean_entry(i + 1, res.names_a[i], sa[i], b * c * r));
    for (int j = 0; j < b; ++j) res.factor_b_means.push_back(mean_entry(j + 1, res.names_b[j], sb[j], a * c * r));
    for (int k = 0; k < c; ++k) res.factor_c_means.push_back(mean_entry(k + 1, res.names_c[k], sc[k], a * b * r));
    if (is_blocks)
        for (int l = 0; l < r; ++l) res.block_means.push_back(mean_entry(l + 1, tr("rep.bloco") + std::to_string(l + 1), sk[l], a * b * c));
    std::vector<double> kmean(r, 0.0);
    for (int l = 0; l < r; ++l) kmean[l] = sk[l] / (a * b * c);
    for (int i = 0; i < a; ++i)
        for (int j = 0; j < b; ++j)
            for (int k = 0; k < c; ++k) {
                int id = (i * b + j) * c + k;
                TreatmentMean m = mean_entry(id + 1, res.names_a[i] + " x " + res.names_b[j] + " x " + res.names_c[k], scell[id], r);
                std::vector<double> g;
                double sd = 0.0;
                for (int l = 0; l < r; ++l) {
                    double v = data[i][j][k][l];
                    g.push_back(v);
                    sd += (v - m.mean) * (v - m.mean);
                    res.residuals.push_back(is_blocks ? v - m.mean - kmean[l] + res.grand_mean : v - m.mean);
                    res.fitted.push_back(v - res.residuals.back());
                }
                m.std_dev = std::sqrt(sd / (r - 1));
                res.treatment_means.push_back(m);
                res.treatment_groups.push_back(g);
            }
    return res;
}

// =============================================================
// Missing plots: least-squares estimation (Yates / EM) on a balanced grid
// =============================================================

namespace {

struct MissGrid {
    std::vector<double> y;                 // NaN = missing plot
    std::vector<std::vector<int>> f;       // f[factor][plot] = level
    std::vector<int> nlev;
};

// Fits an additive model whose terms are mutually orthogonal on the complete grid
// (main effects, blocks, or the A x B cell factor without A and B). Missing plots are
// filled with their fitted values until they stop changing.
bool em_fit(const MissGrid& g, const std::vector<int>& model, std::vector<double>& filled,
            std::vector<double>& fitted, double& sse, std::string& err) {
    size_t N = g.y.size();
    double obs_sum = 0.0;
    int n_obs = 0;
    for (double v : g.y) if (!std::isnan(v)) { obs_sum += v; ++n_obs; }
    if (n_obs == 0) { err = tr("rep.nao_ha_observacoes"); return false; }
    for (int fi : model) {
        std::vector<int> seen(g.nlev[fi], 0);
        for (size_t i = 0; i < N; ++i) if (!std::isnan(g.y[i])) seen[g.f[fi][i]] = 1;
        for (int l = 0; l < g.nlev[fi]; ++l) if (!seen[l]) { err = tr("rep.nivel_sem_observacoes"); return false; }
    }
    double m0 = obs_sum / n_obs;
    double scale = 0.0;
    for (double v : g.y) if (!std::isnan(v)) scale = std::max(scale, std::abs(v - m0));
    filled = g.y;
    for (auto& v : filled) if (std::isnan(v)) v = m0;
    fitted.assign(N, 0.0);

    std::vector<std::vector<double>> cnt(g.nlev.size());
    for (int fi : model) {
        cnt[fi].assign(g.nlev[fi], 0.0);
        for (size_t i = 0; i < N; ++i) cnt[fi][g.f[fi][i]] += 1.0;
    }
    bool converged = false;
    for (int it = 0; it < 200000; ++it) {
        double grand = 0.0;
        for (double v : filled) grand += v;
        grand /= (double)N;
        std::fill(fitted.begin(), fitted.end(), grand);
        for (int fi : model) {
            std::vector<double> sum(g.nlev[fi], 0.0);
            for (size_t i = 0; i < N; ++i) sum[g.f[fi][i]] += filled[i];
            for (size_t i = 0; i < N; ++i) fitted[i] += sum[g.f[fi][i]] / cnt[fi][g.f[fi][i]] - grand;
        }
        double change = 0.0;
        for (size_t i = 0; i < N; ++i) {
            if (!std::isnan(g.y[i])) continue;
            change = std::max(change, std::abs(fitted[i] - filled[i]));
            filled[i] = fitted[i];
        }
        if (change <= 1e-12 * (1.0 + scale)) { converged = true; break; }
    }
    if (!converged) { err = tr("rep.a_estimacao_das_parcelas_perdidas_nao"); return false; }
    sse = 0.0;
    for (size_t i = 0; i < N; ++i)
        if (!std::isnan(g.y[i])) sse += (g.y[i] - fitted[i]) * (g.y[i] - fitted[i]);
    return true;
}

// Rewrites a complete-data ANOVA (computed on the filled grid) with the exact tests
void apply_missing(AnovaResult& res, const MissGrid& g, int n_missing, const std::vector<double>& adj_ss,
                   double sse_full, const std::vector<double>& fitted_full) {
    double obs_sum = 0.0, obs_sq = 0.0;
    int n_obs = 0;
    for (double v : g.y) if (!std::isnan(v)) { obs_sum += v; obs_sq += v * v; ++n_obs; }
    double mean_obs = obs_sum / n_obs;

    size_t k = 0;
    int df_error = 0;
    for (auto& row : res.table) {
        if (row.kind == RowKind::Error) {
            row.df -= n_missing;
            row.ss = sse_full;
            row.ms = row.df > 0 ? sse_full / row.df : 0.0;
            df_error = row.df;
        } else if (row.kind == RowKind::Total) {
            row.df = n_obs - 1;
            row.ss = obs_sq - obs_sum * obs_sum / n_obs;
            row.ms = row.df > 0 ? row.ss / row.df : 0.0;
        }
    }
    double ms_error = df_error > 0 ? sse_full / df_error : 0.0;
    for (auto& row : res.table) {
        if (!row.has_f) continue;
        if (k < adj_ss.size()) row.ss = std::max(0.0, adj_ss[k]);
        ++k;
        row.ms = row.df > 0 ? row.ss / row.df : 0.0;
        row.f_calc = ms_error > 0.0 ? row.ms / ms_error : 0.0;
        row.f_tab_5 = math::f_inv_cdf(0.95, row.df, df_error);
        row.f_tab_1 = math::f_inv_cdf(0.99, row.df, df_error);
        row.p_value = math::f_p_value(row.f_calc, row.df, df_error);
        row.significance = significance_code(row.p_value);
    }
    res.ms_error = ms_error;
    res.df_error = df_error;
    res.total_n = n_obs;
    res.grand_mean = mean_obs;
    res.grand_total = obs_sum;
    res.cv_percent = mean_obs != 0.0 ? std::sqrt(ms_error) / mean_obs * 100.0 : 0.0;
    res.n_missing = n_missing;
    res.design_name += tr("rep.com_parcelas_perdidas_estimadas");
    res.residuals.clear();
    res.fitted.clear();
    for (size_t i = 0; i < g.y.size(); ++i)
        if (!std::isnan(g.y[i])) { res.residuals.push_back(g.y[i] - fitted_full[i]); res.fitted.push_back(fitted_full[i]); }
}

// Observed count per level of factor fi, written into the means (n drives the tests)
void set_observed_n(std::vector<TreatmentMean>& means, const MissGrid& g, int fi, double ms_error) {
    std::vector<int> n(g.nlev[fi], 0);
    for (size_t i = 0; i < g.y.size(); ++i) if (!std::isnan(g.y[i])) ++n[g.f[fi][i]];
    for (size_t l = 0; l < means.size() && l < n.size(); ++l) {
        means[l].n = n[l];
        means[l].sum = means[l].mean * n[l];
        means[l].std_error = n[l] > 0 ? std::sqrt(ms_error / n[l]) : 0.0;
    }
}

std::string plot_value(double v) {
    i18n::Out o;
    o << std::fixed << std::setprecision(4) << v;
    return o.str();
}

std::string level_name(const std::vector<std::string>& names, size_t i, const char* prefix) {
    return i < names.size() ? names[i] : std::string(prefix) + std::to_string(i + 1);
}

} // namespace

AnovaResult AnovaEngine::run_rcbd_missing(const std::vector<std::vector<double>>& data,
                                          const std::vector<std::string>& treat_names,
                                          const std::vector<std::string>& block_names) {
    AnovaResult res;
    int k = (int)data.size();
    int b = k > 0 ? (int)data[0].size() : 0;
    MissGrid g;
    g.nlev = { k, b };
    g.f.assign(2, {});
    int m = 0;
    for (int i = 0; i < k; ++i)
        for (int j = 0; j < b; ++j) {
            g.y.push_back(data[i][j]);
            g.f[0].push_back(i);
            g.f[1].push_back(j);
            if (std::isnan(data[i][j])) ++m;
        }
    std::vector<double> filled, fit_full, fit_red, tmp;
    double sse_full, sse_blk, sse_trt;
    std::string err;
    if (!em_fit(g, { 0, 1 }, filled, fit_full, sse_full, err) ||
        !em_fit(g, { 1 }, tmp, fit_red, sse_blk, err) ||
        !em_fit(g, { 0 }, tmp, fit_red, sse_trt, err)) {
        res.error_message = tr("rep.nao_foi_possivel_estimar_as_parcelas") + err +
                            tr("rep.cada_tratamento_e_cada_bloco_precisam_de");
        return res;
    }
    if ((k - 1) * (b - 1) - m < 1) {
        res.error_message = tr("rep.ha_parcelas_perdidas_demais_nao_sobram");
        return res;
    }
    std::vector<std::vector<double>> comp(k, std::vector<double>(b));
    for (int i = 0; i < k; ++i)
        for (int j = 0; j < b; ++j) comp[i][j] = filled[i * b + j];
    res = run_rcbd(comp, treat_names, block_names);
    apply_missing(res, g, m, { sse_blk - sse_full, sse_trt - sse_full }, sse_full, fit_full);
    set_observed_n(res.treatment_means, g, 0, res.ms_error);
    set_observed_n(res.block_means, g, 1, res.ms_error);
    res.treatment_groups.assign(k, {});
    for (int i = 0; i < k; ++i)
        for (int j = 0; j < b; ++j) {
            if (std::isnan(data[i][j])) res.estimated_plots.push_back(level_name(treat_names, i, "T") + tr("rep.bloco_2") +
                                                                      level_name(block_names, j, "B") + " = " + plot_value(comp[i][j]));
            else res.treatment_groups[i].push_back(data[i][j]);
        }
    return res;
}

AnovaResult AnovaEngine::run_latin_square_missing(const std::vector<std::vector<double>>& data,
                                                  const std::vector<std::vector<int>>& latin_treats,
                                                  const std::vector<std::string>& treat_names) {
    AnovaResult res;
    int t = (int)data.size();
    MissGrid g;
    g.nlev = { t, t, t };   // treatment, row, column
    g.f.assign(3, {});
    int m = 0;
    for (int r = 0; r < t; ++r)
        for (int c = 0; c < t; ++c) {
            g.y.push_back(data[r][c]);
            g.f[0].push_back(latin_treats[r][c]);
            g.f[1].push_back(r);
            g.f[2].push_back(c);
            if (std::isnan(data[r][c])) ++m;
        }
    std::vector<double> filled, fit_full, fit_red, tmp;
    double sse_full, s_no_trt, s_no_row, s_no_col;
    std::string err;
    if (!em_fit(g, { 0, 1, 2 }, filled, fit_full, sse_full, err) ||
        !em_fit(g, { 1, 2 }, tmp, fit_red, s_no_trt, err) ||
        !em_fit(g, { 0, 2 }, tmp, fit_red, s_no_row, err) ||
        !em_fit(g, { 0, 1 }, tmp, fit_red, s_no_col, err)) {
        res.error_message = tr("rep.nao_foi_possivel_estimar_as_parcelas") + err +
                            tr("rep.cada_tratamento_linha_e_coluna_precisam");
        return res;
    }
    if ((t - 1) * (t - 2) - m < 1) {
        res.error_message = tr("rep.ha_parcelas_perdidas_demais_nao_sobram");
        return res;
    }
    std::vector<std::vector<double>> comp(t, std::vector<double>(t));
    for (int r = 0; r < t; ++r)
        for (int c = 0; c < t; ++c) comp[r][c] = filled[r * t + c];
    res = run_latin_square(comp, latin_treats, treat_names);
    if (!res.error_message.empty()) return res;
    apply_missing(res, g, m, { s_no_trt - sse_full, s_no_row - sse_full, s_no_col - sse_full }, sse_full, fit_full);
    set_observed_n(res.treatment_means, g, 0, res.ms_error);
    res.treatment_groups.assign(t, {});
    for (int r = 0; r < t; ++r)
        for (int c = 0; c < t; ++c) {
            if (std::isnan(data[r][c])) res.estimated_plots.push_back(tr("rep.linha") + std::to_string(r + 1) + tr("rep.coluna") + std::to_string(c + 1) +
                                                                      " (" + level_name(treat_names, latin_treats[r][c], "T") + ") = " + plot_value(comp[r][c]));
            else res.treatment_groups[latin_treats[r][c]].push_back(data[r][c]);
        }
    return res;
}

AnovaResult AnovaEngine::run_factorial_2_missing(const std::vector<std::vector<std::vector<double>>>& data,
                                                 bool is_blocks,
                                                 const std::string& factor_a_name,
                                                 const std::string& factor_b_name,
                                                 const std::vector<std::string>& levels_a_names,
                                                 const std::vector<std::string>& levels_b_names) {
    AnovaResult res;
    int a = (int)data.size();
    int b = a > 0 ? (int)data[0].size() : 0;
    int r = 0;
    for (const auto& row : data) for (const auto& cell : row) r = std::max(r, (int)cell.size());
    // factors: 0 = A, 1 = B, 2 = cell A x B, 3 = block (or replicate slot)
    MissGrid g;
    g.nlev = { a, b, a * b, r };
    g.f.assign(4, {});
    int m = 0;
    for (int i = 0; i < a; ++i)
        for (int j = 0; j < b; ++j)
            for (int k = 0; k < r; ++k) {
                double v = k < (int)data[i][j].size() ? data[i][j][k] : std::numeric_limits<double>::quiet_NaN();
                g.y.push_back(v);
                g.f[0].push_back(i);
                g.f[1].push_back(j);
                g.f[2].push_back(i * b + j);
                g.f[3].push_back(k);
                if (std::isnan(v)) ++m;
            }
    std::vector<int> blk;
    if (is_blocks) blk.push_back(3);
    auto with = [&](std::vector<int> v) { v.insert(v.end(), blk.begin(), blk.end()); return v; };

    std::vector<double> filled, fit_full, fit_red, tmp;
    double sse_full, s_add, s_no_a, s_no_b, s_no_blk = 0.0;
    std::string err;
    bool ok = em_fit(g, with({ 2 }), filled, fit_full, sse_full, err) &&
              em_fit(g, with({ 0, 1 }), tmp, fit_red, s_add, err) &&
              em_fit(g, with({ 1 }), tmp, fit_red, s_no_a, err) &&
              em_fit(g, with({ 0 }), tmp, fit_red, s_no_b, err);
    if (ok && is_blocks) ok = em_fit(g, { 2 }, tmp, fit_red, s_no_blk, err);
    if (!ok) {
        res.error_message = tr("rep.nao_foi_possivel_estimar_as_parcelas") + err +
                            tr("rep.cada_combinacao") + factor_a_name + " x " + factor_b_name +
                            (is_blocks ? tr("rep.e_cada_bloco_precisam") : tr("rep.precisa")) + tr("rep.de_pelo_menos_uma_parcela_observada");
        return res;
    }
    int df_err_full = is_blocks ? (a * b - 1) * (r - 1) : a * b * (r - 1);
    if (df_err_full - m < 1) {
        res.error_message = tr("rep.ha_parcelas_perdidas_demais_nao_sobram");
        return res;
    }
    std::vector<std::vector<std::vector<double>>> comp(a, std::vector<std::vector<double>>(b, std::vector<double>(r)));
    for (int i = 0; i < a; ++i)
        for (int j = 0; j < b; ++j)
            for (int k = 0; k < r; ++k) comp[i][j][k] = filled[(i * b + j) * r + k];
    res = run_factorial_2(comp, is_blocks, factor_a_name, factor_b_name, levels_a_names, levels_b_names);
    if (!res.error_message.empty()) return res;
    std::vector<double> adj;
    if (is_blocks) adj.push_back(s_no_blk - sse_full);
    adj.push_back(s_no_a - s_add);        // A adjusted for B (type II)
    adj.push_back(s_no_b - s_add);        // B adjusted for A
    adj.push_back(s_add - sse_full);      // interaction
    apply_missing(res, g, m, adj, sse_full, fit_full);
    if (!is_blocks) {
        // Unequal replication rather than lost plots
        const std::string tag = tr("rep.com_parcelas_perdidas_estimadas");
        res.design_name = res.design_name.substr(0, res.design_name.size() - tag.size()) + tr("rep.desbalanceado_sq_ajustadas");
    }
    set_observed_n(res.factor_a_means, g, 0, res.ms_error);
    set_observed_n(res.factor_b_means, g, 1, res.ms_error);
    set_observed_n(res.treatment_means, g, 2, res.ms_error);
    if (is_blocks) set_observed_n(res.block_means, g, 3, res.ms_error);
    res.treatment_groups.assign(a * b, {});
    for (int i = 0; i < a; ++i)
        for (int j = 0; j < b; ++j)
            for (int k = 0; k < r; ++k) {
                double v = g.y[(i * b + j) * r + k];
                if (!std::isnan(v)) { res.treatment_groups[i * b + j].push_back(v); continue; }
                if (is_blocks)
                    res.estimated_plots.push_back(level_name(levels_a_names, i, "A") + " x " + level_name(levels_b_names, j, "B") +
                                                  tr("rep.bloco_2") + std::to_string(k + 1) + " = " + plot_value(comp[i][j][k]));
            }
    return res;
}

AnovaEngine::LeveneResult AnovaEngine::levene_test(const std::vector<std::vector<double>>& groups) {
    LeveneResult lr;
    std::vector<std::vector<double>> z;
    int n = 0;
    for (const auto& g : groups) {
        if (g.size() < 2) return lr;
        std::vector<double> s = g;
        std::sort(s.begin(), s.end());
        size_t m = s.size();
        double med = m % 2 ? s[m / 2] : 0.5 * (s[m / 2 - 1] + s[m / 2]);
        std::vector<double> d;
        for (double v : g) d.push_back(std::abs(v - med));
        z.push_back(d);
        n += (int)m;
    }
    int k = (int)z.size();
    if (k < 2 || n <= k) return lr;
    double grand = 0.0;
    for (const auto& d : z) for (double v : d) grand += v;
    grand /= n;
    double ssb = 0.0, ssw = 0.0;
    for (const auto& d : z) {
        double mean = 0.0;
        for (double v : d) mean += v;
        mean /= d.size();
        ssb += d.size() * (mean - grand) * (mean - grand);
        for (double v : d) ssw += (v - mean) * (v - mean);
    }
    lr.df1 = k - 1;
    lr.df2 = n - k;
    if (ssw <= 0.0) return lr;
    lr.f = (ssb / lr.df1) / (ssw / lr.df2);
    lr.p = f_p_value(lr.f, lr.df1, lr.df2);
    lr.ok = true;
    return lr;
}

std::vector<double> AnovaEngine::standardized_residuals(const AnovaResult& res) {
    std::vector<double> z;
    double ms = res.ms_error;
    if (!(ms > 0.0)) return z;
    double s = std::sqrt(ms);
    for (double e : res.residuals) z.push_back(e / s);
    return z;
}

std::string AnovaEngine::format_assumptions(const AnovaResult& res) {
    i18n::Out oss;
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << tr("rep.verificacao_das_pressuposicoes_da_anova");
    oss << "-----------------------------------------------------------------------------------------\n";
    if (res.residuals.size() >= 3 && res.residuals.size() <= 5000) {
        auto sw = NormalityEngine::run_shapiro_wilk(res.residuals);
        if (!sw.ok) {
            oss << tr("rep.normalidade_dos_residuos_shapiro_wilk_nao");
        } else {
            oss << tr("rep.normalidade_dos_residuos_shapiro_wilk_w") << std::fixed << std::setprecision(4) << sw.statistic
                << "   p = " << fmt_p(sw.p_value)
                << (sw.p_value >= 0.05 ? tr("rep.nao_se_rejeita_a_normalidade")
                                       : tr("rep.atencao_residuos_nao_normais_considere"));
        }
    }
    if (res.treatment_groups.size() >= 2) {
        bool ok = true;
        for (const auto& g : res.treatment_groups) if (g.size() < 2) ok = false;
        if (ok) {
            auto bt = NonParametricEngine::run_bartlett(res.treatment_groups);
            if (bt.statistic >= 1e98) {
                oss << tr("rep.homogeneidade_de_variancias_bartlett_ha");
            } else if (bt.ok) {
                oss << tr("rep.homogeneidade_de_variancias_bartlett_x2") << std::fixed << std::setprecision(4) << bt.statistic
                    << "   p = " << fmt_p(bt.p_value)
                    << (bt.p_value >= 0.05 ? tr("rep.variancias_homogeneas_2")
                                           : tr("rep.atencao_variancias_heterogeneas"));
            }
            auto lv = levene_test(res.treatment_groups);
            if (lv.ok) {
                oss << tr("rep.homogeneidade_de_variancias_levene") << std::fixed << std::setprecision(4) << lv.f
                    << tr("rep.gl_4") << lv.df1 << tr("rep.e") << lv.df2 << ")   p = " << fmt_p(lv.p)
                    << (lv.p >= 0.05 ? tr("rep.variancias_homogeneas_2") : tr("rep.atencao_variancias_heterogeneas"));
            }
            oss << tr("rep.bartlett_e_sensivel_a_falta_de");
        }
    }
    // Outliers: standardized residuals beyond +-3
    std::vector<double> z = standardized_residuals(res);
    if (!z.empty()) {
        std::vector<size_t> out;
        for (size_t i = 0; i < z.size(); ++i) if (std::abs(z[i]) > 3.0) out.push_back(i);
        if (out.empty()) {
            oss << tr("rep.valores_discrepantes_nenhum_residuo");
        } else {
            oss << tr("rep.atencao_possiveis_valores_discrepantes");
            for (size_t i : out) {
                double fit = i < res.fitted.size() ? res.fitted[i] : 0.0;
                oss << tr("rep.observado") << std::fixed << std::setprecision(4) << fit + res.residuals[i]
                    << tr("rep.ajustado") << fit << tr("rep.residuo_padronizado") << std::setprecision(2) << z[i] << "\n";
            }
            oss << tr("rep.confira_se_nao_ha_erro_de_digitacao_ou_de");
        }
        oss << tr("rep.graficos_de_diagnostico_secao_graficos");
    }
    return oss.str();
}

std::string AnovaEngine::format_datavance_report(const AnovaResult& res, const std::string& before_assumptions) {
    i18n::Out oss;
    oss << "=========================================================================================\n";
    oss << tr("rep.datavance_estatistica_experimental");
    oss << tr("rep.relatorio_de_analise_de_variancia");
    oss << "=========================================================================================\n\n";

    oss << tr("rep.delineamento") << res.design_name << "\n";
    oss << tr("rep.numero_de_observacoes") << res.total_n << "\n";
    if (res.n_missing > 0) {
        if (!res.estimated_plots.empty()) {
            oss << tr("rep.parcelas_perdidas") << res.n_missing << tr("rep.estimadas_por_minimos_quadrados_o_residuo")
                << res.n_missing << tr("rep.gl_5");
            for (const auto& e : res.estimated_plots) oss << "   " << e << "\n";
        } else {
            oss << tr("rep.repeticoes_desiguais_faltam") << res.n_missing << tr("rep.parcelas_em_relacao_ao_fatorial_completo");
        }
        oss << tr("rep.as_sq_dos_efeitos_sao_ajustadas_tipo_ii");
    }
    oss << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << tr("rep.quadro_da_analise_de_variancia_anova");
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << std::left << std::setw(28) << tr("rep.fonte_de_variacao")
        << std::right << std::setw(5) << tr("rep.gl_2")
        << std::setw(14) << tr("rep.sq_2")
        << std::setw(13) << tr("rep.qm")
        << std::setw(11) << tr("rep.f_calc")
        << std::setw(10) << tr("rep.p_valor")
        << tr("rep.signif") << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";

    for (const auto& row : res.table) {
        oss << std::left << std::setw(28) << row.source
            << std::right << std::setw(5) << row.df
            << std::setw(14) << std::fixed << std::setprecision(4) << row.ss
            << std::setw(13) << std::fixed << std::setprecision(4) << row.ms;
        if (row.has_f) {
            oss << std::setw(11) << std::fixed << std::setprecision(4) << row.f_calc
                << std::setw(10) << fmt_p(row.p_value)
                << "  " << row.significance;
        }
        oss << "\n";
    }

    oss << "-----------------------------------------------------------------------------------------\n";
    oss << tr("rep.significativo_ao_nivel_de_1_de");
    oss << tr("rep.significativo_ao_nivel_de_5_de");
    oss << tr("rep.ns_nao_significativo_p_05");
    bool first_ftab = true;
    for (const auto& row : res.table) {
        if (!row.has_f) continue;
        if (first_ftab) { oss << tr("rep.f_tabelado_5_1"); first_ftab = false; }
        else oss << "; ";
        oss << row.source << " = " << std::fixed << std::setprecision(2) << row.f_tab_5 << " / " << row.f_tab_1;
    }
    if (!first_ftab) oss << "\n";
    oss << "\n";

    oss << tr("rep.media_geral") << std::fixed << std::setprecision(4) << res.grand_mean << "\n";
    if (res.cv_percent_b > 0.0) {
        oss << tr("rep.coeficiente_de_variacao_da_parcela_c_v_a") << std::fixed << std::setprecision(2) << res.cv_percent << " %\n";
        oss << tr("rep.coeficiente_de_variacao_da_subparcela_c_v") << std::fixed << std::setprecision(2) << res.cv_percent_b << " %\n";
    } else {
        oss << tr("rep.coeficiente_de_variacao_c_v") << std::fixed << std::setprecision(2) << res.cv_percent << " %\n";
    }
    oss << "\n";
    if (res.has_sphericity) {
        std::string bar(89, '-');
        const AnovaRow* rb = res.table.size() > 3 ? &res.table[res.table.size() - 4] : nullptr;
        const AnovaRow* rab = res.table.size() > 3 ? &res.table[res.table.size() - 3] : nullptr;
        oss << bar << tr("rep.esfericidade_medidas_repetidas_no_tempo") << bar << "\n";
        if (res.sphericity_testable) {
            oss << tr("rep.teste_de_mauchly_w") << std::fixed << std::setprecision(4) << res.mauchly_w << tr("rep.qui_quadrado") << res.mauchly_chi2
                << tr("rep.gl_3") << res.mauchly_df << "   p = " << fmt_p(res.mauchly_p) << "\n";
            oss << (res.mauchly_p < 0.05 ? tr("rep.a_esfericidade_e_rejeitada_p_0_05_use_os")
                                         : tr("rep.a_esfericidade_nao_e_rejeitada_p_0_05_os"));
        } else if (res.levels_b == 2) {
            oss << tr("rep.com_2_tempos_a_esfericidade_vale_sempre");
        } else {
            oss << tr("rep.teste_de_mauchly_nao_calculado_poucas");
        }
        oss << tr("rep.epsilon_de_greenhouse_geisser") << std::setprecision(4) << res.gg_eps << tr("rep.epsilon_de_huynh_feldt") << res.hf_eps
            << (res.hf_eps > 1.0 ? tr("rep.usado_1") : "") << "\n\n";
        if (rb && rab) {
            oss << std::left << std::setw(30) << tr("rep.fonte") << std::right << std::setw(12) << tr("rep.p_quadro") << std::setw(16) << "p (G-G)" << std::setw(16) << "p (H-F)" << "\n";
            oss << std::left << std::setw(30) << rb->source << std::right << std::setw(12) << fmt_p(rb->p_value) << std::setw(16) << fmt_p(res.p_gg_b)
                << std::setw(16) << fmt_p(res.p_hf_b) << "\n";
            oss << std::left << std::setw(30) << rab->source << std::right << std::setw(12) << fmt_p(rab->p_value) << std::setw(16) << fmt_p(res.p_gg_ab)
                << std::setw(16) << fmt_p(res.p_hf_ab) << "\n" << std::right;
        }
        oss << tr("rep.greenhouse_geisser_e_mais_conservador");
    }

    if (!before_assumptions.empty()) oss << before_assumptions << "\n";    // repeated measures, right after the sphericity section
    oss << format_assumptions(res) << "\n";

    if (!res.treatment_means.empty()) {
        oss << "-----------------------------------------------------------------------------------------\n";
        oss << tr("rep.tabela_de_medias_dos_tratamentos");
        oss << "-----------------------------------------------------------------------------------------\n";
        oss << std::left << std::setw(6) << tr("rep.id")
            << std::setw(30) << tr("rep.tratamento_2")
            << std::right << std::setw(6) << tr("rep.rep")
            << std::setw(14) << tr("rep.soma")
            << std::setw(14) << tr("rep.media")
            << std::setw(12) << tr("rep.erro_padrao_2") << "\n";
        oss << "-----------------------------------------------------------------------------------------\n";

        for (const auto& tm : res.treatment_means) {
            oss << std::left << std::setw(6) << tm.id
                << std::setw(30) << tm.label
                << std::right << std::setw(6) << tm.n
                << std::setw(14) << std::fixed << std::setprecision(3) << tm.sum
                << std::setw(14) << std::fixed << std::setprecision(4) << tm.mean
                << std::setw(12) << std::fixed << std::setprecision(4) << tm.std_error << "\n";
        }
        oss << "-----------------------------------------------------------------------------------------\n";
        if (res.has_additional) {
            const auto& am = res.additional_mean;
            double mf = 0.0;
            int nf = 0;
            for (const auto& tm : res.treatment_means) { mf += tm.sum; nf += tm.n; }
            mf = nf > 0 ? mf / nf : 0.0;
            oss << std::left << std::setw(6) << tr("rep.ad") << std::setw(30) << am.label << std::right << std::setw(6) << am.n
                << std::setw(14) << std::fixed << std::setprecision(3) << am.sum << std::setw(14) << std::setprecision(4) << am.mean
                << std::setw(12) << am.std_error << tr("rep.tratamento_adicional");
            oss << tr("rep.media_do_fatorial") << std::fixed << std::setprecision(4) << mf << tr("rep.media_do_adicional") << am.mean << "\n";
        }
        oss << tr("rep.erro_padrao_da_media_raiz_qm_residuo");
    }

    return oss.str();
}

} // namespace core
} // namespace datavance
