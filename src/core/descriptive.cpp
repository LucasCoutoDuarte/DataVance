#include "i18n.h"
#include "descriptive.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <map>
#include <numeric>
#include <sstream>

namespace datavance {
namespace core {

DescriptiveStats DescriptiveEngine::compute(const std::vector<double>& data, const std::string& variable_name) {
    DescriptiveStats s;
    int n = (int)data.size();
    s.n = n;
    if (n == 0) return s;

    std::vector<double> sorted = data;
    std::sort(sorted.begin(), sorted.end());

    s.min_val = sorted.front();
    s.max_val = sorted.back();
    s.range = s.max_val - s.min_val;

    s.sum = std::accumulate(sorted.begin(), sorted.end(), 0.0);
    s.mean = s.sum / n;

    // Median
    if (n % 2 == 1) {
        s.median = sorted[n / 2];
    } else {
        s.median = 0.5 * (sorted[n / 2 - 1] + sorted[n / 2]);
    }

    // Quartiles
    auto get_percentile = [&](double p) {
        double idx = p * (n - 1);
        int low = (int)std::floor(idx);
        int high = (int)std::ceil(idx);
        double frac = idx - low;
        return sorted[low] * (1.0 - frac) + sorted[high] * frac;
    };
    s.q1 = get_percentile(0.25);
    s.q3 = get_percentile(0.75);
    s.iqr = s.q3 - s.q1;

    // Mode
    std::map<double, int> counts;
    for (double v : sorted) counts[v]++;
    int max_freq = 0;
    double mode_val = s.median;
    for (const auto& pair : counts) {
        if (pair.second > max_freq) {
            max_freq = pair.second;
            mode_val = pair.first;
        }
    }
    if (max_freq > 1) {
        s.has_mode = true;
        s.mode = mode_val;
    }

    // Moments: variance, skewness, kurtosis
    if (n > 1) {
        double ss = 0.0, sum3 = 0.0, sum4 = 0.0;
        for (double v : sorted) {
            double diff = v - s.mean;
            ss += diff * diff;
            sum3 += diff * diff * diff;
            sum4 += diff * diff * diff * diff;
        }

        s.variance = ss / (n - 1);
        s.std_dev = std::sqrt(s.variance);
        s.std_error = s.std_dev / std::sqrt((double)n);
        s.cv_percent = (s.mean != 0.0) ? (s.std_dev / s.mean) * 100.0 : 0.0;

        if (n > 2 && s.std_dev > 1e-12) {
            // Skewness Cs (Apache Commons / SAS / STATISTICA)
            s.skewness = ((double)n / ((n - 1.0) * (n - 2.0))) * (sum3 / std::pow(s.std_dev, 3.0));
        }

        if (n > 3 && s.std_dev > 1e-12) {
            // Kurtosis Kk (Apache Commons / SAS / STATISTICA)
            double term1 = ((double)n * (n + 1.0)) / ((n - 1.0) * (n - 2.0) * (n - 3.0));
            double term2 = sum4 / std::pow(s.std_dev, 4.0);
            double term3 = (3.0 * (n - 1.0) * (n - 1.0)) / ((n - 2.0) * (n - 3.0));
            s.kurtosis = term1 * term2 - term3;
        }
    }

    i18n::Out oss;
    oss << "=========================================================================================\n";
    oss << tr("rep.estatistica_descritiva_da_amostra");
    oss << "=========================================================================================\n\n";
    oss << tr("rep.variavel") << variable_name << "\n\n";
    oss << tr("rep.numero_de_observacoes_n_2") << s.n << "\n";
    oss << tr("rep.soma_dos_valores") << std::fixed << std::setprecision(4) << s.sum << "\n";
    oss << tr("rep.valor_minimo") << std::fixed << std::setprecision(4) << s.min_val << "\n";
    oss << tr("rep.valor_maximo") << std::fixed << std::setprecision(4) << s.max_val << "\n";
    oss << tr("rep.amplitude_total_range") << std::fixed << std::setprecision(4) << s.range << "\n";
    oss << tr("rep.media_aritmetica") << std::fixed << std::setprecision(4) << s.mean << "\n";
    oss << tr("rep.mediana") << std::fixed << std::setprecision(4) << s.median << "\n";
    if (s.has_mode) {
        oss << tr("rep.moda") << std::fixed << std::setprecision(4) << s.mode << tr("rep.freq") << max_freq << ")\n";
    }
    oss << tr("rep.primeiro_quartil_q1_25") << std::fixed << std::setprecision(4) << s.q1 << "\n";
    oss << tr("rep.terceiro_quartil_q3_75") << std::fixed << std::setprecision(4) << s.q3 << "\n";
    oss << tr("rep.intervalo_interquartil_iqr") << std::fixed << std::setprecision(4) << s.iqr << "\n";
    oss << tr("rep.variancia_amostral_s2") << std::fixed << std::setprecision(4) << s.variance << "\n";
    oss << tr("rep.desvio_padrao_s") << std::fixed << std::setprecision(4) << s.std_dev << "\n";
    oss << tr("rep.erro_padrao_da_media_se") << std::fixed << std::setprecision(4) << s.std_error << "\n";
    oss << tr("rep.coeficiente_de_variacao_c_v_2") << std::fixed << std::setprecision(2) << s.cv_percent << " %\n";
    oss << tr("rep.coeficiente_de_assimetria_cs") << std::fixed << std::setprecision(4) << s.skewness << "\n";
    oss << tr("rep.coeficiente_de_curtose_kk") << std::fixed << std::setprecision(4) << s.kurtosis << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";

    s.formatted_report = oss.str();
    return s;
}

} // namespace core
} // namespace datavance
