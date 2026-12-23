#pragma once

#include "../core/i18n.h"
#include <windows.h>
#include <gdiplus.h>
#include <string>
#include <vector>
#include "../core/anova.h"
#include "../core/regression.h"
#include "../core/multivariate.h"

namespace datavance {
namespace ui {

namespace string_utils {
inline std::wstring utf8_to_wide(const std::string& str) {
    if (str.empty()) return L"";
    int wlen = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), (int)str.size(), NULL, 0);
    if (wlen <= 0) return L"";
    std::wstring wstr(wlen, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, str.c_str(), (int)str.size(), &wstr[0], wlen);
    return wstr;
}

inline std::string wide_to_utf8(const std::wstring& wstr) {
    if (wstr.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), (int)wstr.size(), NULL, 0, NULL, NULL);
    if (len <= 0) return "";
    std::string str(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), (int)wstr.size(), &str[0], len, NULL, NULL);
    return str;
}
} // namespace string_utils

enum class ChartType {
    None,
    MeansBarChart,
    RegressionCurve,
    PcaScreePlot,
    ResidualsVsFitted,     // ANOVA diagnostics: standardized residual x fitted value
    ResidualsQQ,           // ANOVA diagnostics: normal QQ-plot of the standardized residuals
    TimeProfiles,          // repeated measures: mean of each treatment over time (lines + error bars)
    CorrelationHeatmap     // correlation matrix in colours (red positive, blue negative)
};

// Correlation heatmap: data and the geometry every renderer draws
struct HeatmapData {
    std::vector<std::string> names;
    std::vector<std::vector<double>> r, p;   // p used for the stars (adjusted when requested)
    std::string title, note;
};
struct HeatGeometry {
    bool ok = false;
    struct Cell { double x, y, s; unsigned char rgb[3]; std::string text; bool light_text; };
    struct Label { double x, y; std::string text; };
    std::vector<Cell> cells;
    std::vector<Label> rows, cols;            // rows: right-aligned at x; cols: vertical, ending at y
    double left = 0, top = 0, size = 0, font = 11;
    double bar_x = 0, bar_y = 0, bar_w = 0, bar_h = 0;
    std::vector<std::pair<double, std::string>> bar_ticks;   // y position, text
    std::string title, note;
};

inline bool is_diagnostic_chart(ChartType t) {
    return t == ChartType::ResidualsVsFitted || t == ChartType::ResidualsQQ || t == ChartType::TimeProfiles;   // drawn from a ScatterSpec
}

// Scatter plot description shared by the GDI+, SVG and PDF renderers
struct ScatterSpec {
    std::string title, x_label, y_label, note;
    std::vector<double> x, y;
    std::vector<bool> flag;            // highlighted points (possible outliers)
    double ref_a = 0.0, ref_b = 0.0;   // reference line y = a + b x
    std::vector<double> hlines;        // dashed horizontal guide lines
    double y_min_hint = 0.0, y_max_hint = 0.0;   // y range must include these
    // Line series (profile chart): each one drawn as markers joined by lines, with error bars and a legend
    struct Series { std::string name; std::vector<double> x, y, err; };
    std::vector<Series> series;
    std::vector<std::string> x_names;  // labels of the x positions of series[0] (non-numeric times)
};

// Publication options of the means bar chart (shared by screen, PNG, JPEG, SVG and PDF)
struct BarChartOptions {
    int error_kind = 0;        // 0 erro padrao, 1 desvio padrao, 2 IC 95% da media, 3 sem barra
    int order = 0;             // 0 ordem original, 1 decrescente, 2 crescente
    int palette = 0;           // 0 azul, 1 escala de cinza, 2 branco com contorno preto
    bool show_letters = true;
    bool show_values = false;
    std::string title = tr("cht.medias_dos_tratamentos");
    std::string y_label = tr("cht.media");
    int df_error = 0;          // GL do residuo, para o IC 95%
    bool adjusted = false;     // medias ajustadas (ANCOVA): cada media tem o proprio erro padrao
};

// Geometry of the bar chart in pixels; every renderer draws exactly this
struct BarGeometry {
    struct Bar {
        std::string label, annotation;
        double mean = 0.0, x = 0.0, w = 0.0, rect_top = 0.0, rect_h = 0.0;
        bool has_err = false;
        double err_hi_y = 0.0, err_lo_y = 0.0, annot_y = 0.0, center = 0.0;
    };
    struct Tick { double y; std::string text; };
    bool ok = false;
    double k = 1.0;
    double left = 0, right = 0, top = 0, bottom = 0, zero_y = 0, slot_w = 0, cap_w = 0;
    double title_font = 15, tick_font = 12, label_font = 12, annot_font = 14, axis_font = 13, note_font = 10.5;
    std::vector<Bar> bars;
    std::vector<Tick> ticks;
    std::string title, y_label, note;
    int fill[3] = { 14, 165, 233 }, stroke[3] = { 2, 132, 199 }, annot_rgb[3] = { 30, 41, 59 };
};

enum class ChartExportFormat {
    PNG,
    JPEG,
    SVG,
    PDF
};

class ChartRenderer {
public:
    static void init();
    static void shutdown();

    // Render bar chart with error bars and significance letters (GDI+)
    static void render_means_bar_chart(Gdiplus::Graphics& g, int width, int height,
                                       const std::vector<core::TreatmentMean>& means,
                                       const std::string& title,
                                       bool show_letters = true);
    static void render_means_bar_chart(HDC hdc, int width, int height,
                                       const std::vector<core::TreatmentMean>& means,
                                       const std::string& title,
                                       bool show_letters = true);

    // Bar chart publication options and geometry
    static void set_bar_options(const BarChartOptions& o);
    static const BarChartOptions& bar_options();
    static double bar_error(const core::TreatmentMean& m, const BarChartOptions& o);   // half-length of the error bar
    static BarGeometry bar_geometry(const std::vector<core::TreatmentMean>& means, int width, int height);

    // Render regression scatter plot and fitted polynomial curve (GDI+)
    static void render_regression_chart(Gdiplus::Graphics& g, int width, int height,
                                        const std::vector<double>& x,
                                        const std::vector<double>& y,
                                        const core::RegressionResult& reg);
    static void render_regression_chart(HDC hdc, int width, int height,
                                        const std::vector<double>& x,
                                        const std::vector<double>& y,
                                        const core::RegressionResult& reg);

    // Render PCA Scree plot (GDI+)
    static void render_scree_plot(Gdiplus::Graphics& g, int width, int height,
                                  const core::PcaResult& pca);
    static void render_scree_plot(HDC hdc, int width, int height,
                                  const core::PcaResult& pca);

    // ANOVA residual diagnostics. The data are kept here so every exporter can draw them.
    static void set_residual_diagnostics(const std::vector<double>& fitted,
                                         const std::vector<double>& residuals, double ms_error);
    static bool has_residual_diagnostics();
    static ScatterSpec diagnostic_spec(ChartType type);
    // Repeated-measures profile chart
    static void set_profile_spec(const ScatterSpec& spec);
    // Correlation heatmap
    static void set_heatmap(const HeatmapData& data);
    static bool has_heatmap();
    static HeatGeometry heat_geometry(int width, int height);
    static void render_heatmap(Gdiplus::Graphics& g, int width, int height);
    static void render_heatmap(HDC hdc, int width, int height);
    static bool has_scatter_data(ChartType type);
    static void render_scatter(Gdiplus::Graphics& g, int width, int height, const ScatterSpec& spec);
    static void render_scatter(HDC hdc, int width, int height, const ScatterSpec& spec);

    // Render clean placeholder when no chart is active
    static void render_placeholder(Gdiplus::Graphics& g, int width, int height,
                                   const std::string& message = "");
    static void render_placeholder(HDC hdc, int width, int height,
                                   const std::string& message = "");

    // Export chart to file (detects format from extension or uses explicit format)
    static bool export_chart_to_file(const std::string& filepath, ChartExportFormat format,
                                     ChartType type,
                                     const std::vector<core::TreatmentMean>& means,
                                     const std::vector<double>& x,
                                     const std::vector<double>& y,
                                     const core::RegressionResult& reg,
                                     const core::PcaResult& pca,
                                     int width = 1200, int height = 800,
                                     const std::string& custom_title = "");

    // Format-specific exporters
    static bool export_png(const std::string& filepath, ChartType type,
                           const std::vector<core::TreatmentMean>& means,
                           const std::vector<double>& x,
                           const std::vector<double>& y,
                           const core::RegressionResult& reg,
                           const core::PcaResult& pca,
                           int width = 1200, int height = 800,
                           const std::string& title = "");

    static bool export_jpeg(const std::string& filepath, ChartType type,
                            const std::vector<core::TreatmentMean>& means,
                            const std::vector<double>& x,
                            const std::vector<double>& y,
                            const core::RegressionResult& reg,
                            const core::PcaResult& pca,
                            int width = 1200, int height = 800,
                            int quality = 95,
                            const std::string& title = "");

    static bool export_svg(const std::string& filepath, ChartType type,
                           const std::vector<core::TreatmentMean>& means,
                           const std::vector<double>& x,
                           const std::vector<double>& y,
                           const core::RegressionResult& reg,
                           const core::PcaResult& pca,
                           int width = 1200, int height = 800,
                           const std::string& title = "");

    static bool export_pdf(const std::string& filepath, ChartType type,
                           const std::vector<core::TreatmentMean>& means,
                           const std::vector<double>& x,
                           const std::vector<double>& y,
                           const core::RegressionResult& reg,
                           const core::PcaResult& pca,
                           int width = 1200, int height = 800,
                           const std::string& title = "");

    // Copy rendered chart to Windows clipboard (CF_BITMAP)
    static bool copy_chart_to_clipboard(HWND hwndOwner, ChartType type,
                                        const std::vector<core::TreatmentMean>& means,
                                        const std::vector<double>& x,
                                        const std::vector<double>& y,
                                        const core::RegressionResult& reg,
                                        const core::PcaResult& pca,
                                        int width = 1200, int height = 800,
                                        const std::string& title = "");

    // Format auto-detection helper
    static ChartExportFormat detect_format_from_path(const std::string& filepath);

    // GDI+ Image encoder helper
    static int get_encoder_clsid(const WCHAR* format, CLSID* pClsid);

private:
    static ULONG_PTR gdiplus_token;
    static std::vector<double> diag_fitted, diag_residuals;
    static double diag_ms_error;
    static ScatterSpec profile_store;
    static HeatmapData heat_store;
    static BarChartOptions bar_opts;
};

} // namespace ui
} // namespace datavance
