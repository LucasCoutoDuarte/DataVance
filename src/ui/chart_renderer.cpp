#include "chart_renderer.h"
#include <algorithm>
#include <numeric>
#include <cstdio>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <fstream>
#include "../core/distributions.h"

namespace datavance {
namespace ui {

using namespace Gdiplus;

ULONG_PTR ChartRenderer::gdiplus_token = 0;
std::vector<double> ChartRenderer::diag_fitted;
std::vector<double> ChartRenderer::diag_residuals;
double ChartRenderer::diag_ms_error = 0.0;
ScatterSpec ChartRenderer::profile_store;
HeatmapData ChartRenderer::heat_store;

// -----------------------------------------------------------------------------
// Residual diagnostics (shared scatter layout)
// -----------------------------------------------------------------------------

namespace {

std::vector<double> nice_ticks(double lo, double hi, int target = 6) {
    std::vector<double> t;
    if (!(hi > lo)) { t.push_back(lo); return t; }
    double raw = (hi - lo) / target;
    double mag = std::pow(10.0, std::floor(std::log10(raw)));
    double step = mag;
    for (double m : { 1.0, 2.0, 2.5, 5.0, 10.0 }) { if (m * mag >= raw) { step = m * mag; break; } }
    for (double v = std::ceil(lo / step) * step; v <= hi + step * 1e-9; v += step) t.push_back(std::abs(v) < step * 1e-9 ? 0.0 : v);
    return t;
}

std::string tick_text(double v, double step) {
    std::ostringstream o;
    int dec = step >= 1.0 ? 0 : std::min(6, (int)std::ceil(-std::log10(step) - 1e-9));
    if (step < 1.0 && std::abs(step * std::pow(10.0, dec) - std::round(step * std::pow(10.0, dec))) > 1e-6) ++dec;
    o << std::fixed << std::setprecision(dec) << v;
    return o.str();
}

struct ScatterFrame {
    double left, right, top, bottom;
    double x0, x1, y0, y1;
    std::vector<double> xt, yt;
    double px(double x) const { return left + (x - x0) / (x1 - x0) * (right - left); }
    double py(double y) const { return bottom - (y - y0) / (y1 - y0) * (bottom - top); }
};

ScatterFrame make_frame(const ScatterSpec& s, int width, int height) {
    ScatterFrame f;
    f.left = 80; f.right = width - 40; f.top = 62; f.bottom = height - 72;
    double xmin = 0, xmax = 1, ymin = s.y_min_hint, ymax = s.y_max_hint;
    if (!s.series.empty()) {
        f.top = s.series.size() > 6 ? 100 : 84;              // room for the legend row(s)
        bool first = true;
        for (const auto& se : s.series)
            for (size_t i = 0; i < se.x.size(); ++i) {
                double e = i < se.err.size() ? se.err[i] : 0.0;
                if (first) { xmin = xmax = se.x[i]; ymin = se.y[i] - e; ymax = se.y[i] + e; first = false; }
                xmin = std::min(xmin, se.x[i]); xmax = std::max(xmax, se.x[i]);
                ymin = std::min(ymin, se.y[i] - e); ymax = std::max(ymax, se.y[i] + e);
            }
    } else if (!s.x.empty()) {
        xmin = *std::min_element(s.x.begin(), s.x.end());
        xmax = *std::max_element(s.x.begin(), s.x.end());
        ymin = std::min(ymin, *std::min_element(s.y.begin(), s.y.end()));
        ymax = std::max(ymax, *std::max_element(s.y.begin(), s.y.end()));
    }
    double px = (xmax - xmin) * 0.06, py = (ymax - ymin) * 0.08;
    if (px <= 0) px = std::max(1.0, std::abs(xmin) * 0.1);
    if (py <= 0) py = 1.0;
    f.x0 = xmin - px; f.x1 = xmax + px; f.y0 = ymin - py; f.y1 = ymax + py;
    f.xt = nice_ticks(f.x0, f.x1);
    f.yt = nice_ticks(f.y0, f.y1);
    if (!s.series.empty()) { f.xt = s.series[0].x; std::sort(f.xt.begin(), f.xt.end()); }   // one tick per evaluated time
    return f;
}

// Text of an x tick: the time name when the axis is categorical
std::string x_tick(const ScatterSpec& s, double v, double step) {
    if (!s.x_names.empty() && !s.series.empty())
        for (size_t i = 0; i < s.series[0].x.size() && i < s.x_names.size(); ++i)
            if (std::abs(s.series[0].x[i] - v) < 1e-9) return s.x_names[i];
    return tick_text(v, step);
}

// Series colours (colour-blind safe order) and the legend layout shared by every renderer
const unsigned char kSeriesRGB[8][3] = { {37, 99, 235}, {225, 29, 72}, {22, 163, 74}, {217, 119, 6}, {124, 58, 237}, {8, 145, 178}, {219, 39, 119}, {75, 85, 99} };

struct LegendItem { double x, y; std::string name; int color; };
std::vector<LegendItem> legend_layout(const ScatterSpec& s, int width) {
    std::vector<LegendItem> out;
    double total = 0.0;
    std::vector<double> w;
    for (const auto& se : s.series) { double ww = 34.0 + 7.0 * se.name.size() + 18.0; w.push_back(ww); total += ww; }
    int rows = 1;
    double maxw = width - 120.0;
    if (total > maxw) rows = (int)std::ceil(total / maxw);
    double x = (width - std::min(total, maxw)) / 2.0, y = 54.0;
    for (size_t i = 0; i < s.series.size(); ++i) {
        if (x + w[i] > (width + std::min(total, maxw)) / 2.0 + 1 && i > 0) { x = (width - std::min(total, maxw)) / 2.0; y += 16.0; }
        out.push_back({ x, y, s.series[i].name, (int)(i % 8) });
        x += w[i];
    }
    (void)rows;
    return out;
}

double tick_step(const std::vector<double>& t) { return t.size() >= 2 ? t[1] - t[0] : 1.0; }

// Reference line clipped to the plot rectangle
bool ref_segment(const ScatterSpec& s, const ScatterFrame& f, double& xa, double& ya, double& xb, double& yb) {
    xa = f.x0; xb = f.x1;
    ya = s.ref_a + s.ref_b * xa; yb = s.ref_a + s.ref_b * xb;
    if (s.ref_b != 0.0) {
        auto clip = [&](double& x, double& y) {
            if (y < f.y0) { y = f.y0; x = (y - s.ref_a) / s.ref_b; }
            if (y > f.y1) { y = f.y1; x = (y - s.ref_a) / s.ref_b; }
        };
        clip(xa, ya); clip(xb, yb);
    }
    return ya >= f.y0 - 1e-9 && ya <= f.y1 + 1e-9;
}

} // namespace

void ChartRenderer::set_residual_diagnostics(const std::vector<double>& fitted,
                                             const std::vector<double>& residuals, double ms_error) {
    diag_fitted = fitted;
    diag_residuals = residuals;
    diag_ms_error = ms_error;
}

bool ChartRenderer::has_residual_diagnostics() {
    return diag_residuals.size() >= 3 && diag_fitted.size() == diag_residuals.size() && diag_ms_error > 0.0;
}

void ChartRenderer::set_profile_spec(const ScatterSpec& spec) { profile_store = spec; }

bool ChartRenderer::has_scatter_data(ChartType type) {
    if (type == ChartType::TimeProfiles) return !profile_store.series.empty();
    if (type == ChartType::CorrelationHeatmap) return has_heatmap();
    return has_residual_diagnostics();
}

ScatterSpec ChartRenderer::diagnostic_spec(ChartType type) {
    if (type == ChartType::TimeProfiles) return profile_store;
    ScatterSpec s;
    if (!has_residual_diagnostics()) return s;
    double sd = std::sqrt(diag_ms_error);
    std::vector<double> z;
    for (double e : diag_residuals) z.push_back(e / sd);
    int n_out = 0;
    for (double v : z) if (std::abs(v) > 3.0) ++n_out;
    s.note = n_out == 0 ? "Nenhum residuo padronizado fora de -3 a +3."
                        : std::to_string(n_out) + (n_out == 1 ? " ponto fora de -3 a +3 (em vermelho)." : " pontos fora de -3 a +3 (em vermelho).");
    if (type == ChartType::ResidualsVsFitted) {
        s.title = "Residuos padronizados x Valores ajustados";
        s.x_label = "Valor ajustado pelo modelo";
        s.y_label = "Residuo padronizado";
        s.x = diag_fitted;
        s.y = z;
        s.hlines = { -3.0, 3.0 };
        s.y_min_hint = -3.2; s.y_max_hint = 3.2;
        s.ref_a = 0.0; s.ref_b = 0.0;
        s.note += "  Esperado: pontos espalhados ao acaso em torno de zero, sem funil nem curva.";
    } else {
        std::vector<double> sorted = z;
        std::sort(sorted.begin(), sorted.end());
        size_t n = sorted.size();
        double a = n <= 10 ? 3.0 / 8.0 : 0.5;
        for (size_t i = 0; i < n; ++i) s.x.push_back(math::normal_inv_cdf((i + 1 - a) / (n + 1 - 2 * a)));
        s.y = sorted;
        auto q = [&](double p) {   // quantile type 7
            double h = (n - 1) * p;
            size_t lo = (size_t)std::floor(h);
            size_t hi = std::min(n - 1, lo + 1);
            return sorted[lo] + (h - lo) * (sorted[hi] - sorted[lo]);
        };
        double x1 = math::normal_inv_cdf(0.25), x3 = math::normal_inv_cdf(0.75);
        s.ref_b = (q(0.75) - q(0.25)) / (x3 - x1);
        s.ref_a = q(0.25) - s.ref_b * x1;
        s.title = "QQ-plot normal dos residuos padronizados";
        s.x_label = "Quantil teorico da distribuicao normal";
        s.y_label = "Residuo padronizado (ordenado)";
        s.note += "  Esperado: pontos proximos da reta (linha pelos quartis).";
    }
    for (double v : s.y) s.flag.push_back(type == ChartType::ResidualsVsFitted ? std::abs(v) > 3.0 : std::abs(v) > 3.0);
    return s;
}

void ChartRenderer::render_scatter(Graphics& g, int width, int height, const ScatterSpec& s) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    SolidBrush bg(Color(255, 255, 255, 255));
    g.FillRectangle(&bg, 0, 0, width, height);
    if ((s.x.empty() && s.series.empty()) || width < 200 || height < 150) return;
    ScatterFrame f = make_frame(s, width, height);

    FontFamily ff(L"Segoe UI");
    Font title_font(&ff, 14, FontStyleBold, UnitPixel);
    Font label_font(&ff, 11, FontStyleRegular, UnitPixel);
    Font axis_font(&ff, 12, FontStyleRegular, UnitPixel);
    SolidBrush text(Color(255, 30, 41, 59));
    SolidBrush muted(Color(255, 100, 116, 139));
    StringFormat center; center.SetAlignment(StringAlignmentCenter);
    StringFormat right_fmt; right_fmt.SetAlignment(StringAlignmentFar);

    g.DrawString(string_utils::utf8_to_wide(s.title).c_str(), -1, &title_font, RectF(0, 18, (REAL)width, 24), &center, &text);

    Pen grid(Color(255, 226, 232, 240), 1.0f);
    Pen axis(Color(255, 148, 163, 184), 1.5f);
    double xs = tick_step(f.xt), ys = tick_step(f.yt);
    for (double v : f.yt) {
        REAL y = (REAL)f.py(v);
        g.DrawLine(&grid, (REAL)f.left, y, (REAL)f.right, y);
        g.DrawString(string_utils::utf8_to_wide(tick_text(v, ys)).c_str(), -1, &label_font, RectF(0, y - 8, (REAL)f.left - 8, 18), &right_fmt, &text);
    }
    for (double v : f.xt) {
        REAL x = (REAL)f.px(v);
        g.DrawLine(&grid, x, (REAL)f.top, x, (REAL)f.bottom);
        g.DrawString(string_utils::utf8_to_wide(x_tick(s, v, xs)).c_str(), -1, &label_font, RectF(x - 40, (REAL)f.bottom + 6, 80, 18), &center, &text);
    }
    g.DrawRectangle(&axis, (REAL)f.left, (REAL)f.top, (REAL)(f.right - f.left), (REAL)(f.bottom - f.top));

    g.SetClip(RectF((REAL)f.left, (REAL)f.top, (REAL)(f.right - f.left), (REAL)(f.bottom - f.top)));
    Pen dash(Color(255, 225, 29, 72), 1.2f);
    dash.SetDashStyle(DashStyleDash);
    for (double h : s.hlines) g.DrawLine(&dash, (REAL)f.left, (REAL)f.py(h), (REAL)f.right, (REAL)f.py(h));
    double xa, ya, xb, yb;
    Pen ref(Color(255, 71, 85, 105), 1.6f);
    if (ref_segment(s, f, xa, ya, xb, yb)) g.DrawLine(&ref, (REAL)f.px(xa), (REAL)f.py(ya), (REAL)f.px(xb), (REAL)f.py(yb));
    SolidBrush pt(Color(200, 14, 165, 233));
    Pen pt_edge(Color(255, 2, 132, 199), 1.0f);
    SolidBrush hot(Color(255, 225, 29, 72));
    for (size_t i = 0; i < s.x.size(); ++i) {
        REAL x = (REAL)f.px(s.x[i]), y = (REAL)f.py(s.y[i]);
        bool flag = i < s.flag.size() && s.flag[i];
        REAL r = flag ? 5.5f : 4.5f;
        g.FillEllipse(flag ? (Brush*)&hot : (Brush*)&pt, x - r, y - r, 2 * r, 2 * r);
        if (!flag) g.DrawEllipse(&pt_edge, x - r, y - r, 2 * r, 2 * r);
    }
    for (size_t k = 0; k < s.series.size(); ++k) {
        const auto& se = s.series[k];
        const unsigned char* c = kSeriesRGB[k % 8];
        Color col(255, c[0], c[1], c[2]);
        Pen line(col, 2.2f), bar(col, 1.3f);
        SolidBrush fill(col);
        for (size_t i = 0; i + 1 < se.x.size(); ++i)
            g.DrawLine(&line, (REAL)f.px(se.x[i]), (REAL)f.py(se.y[i]), (REAL)f.px(se.x[i + 1]), (REAL)f.py(se.y[i + 1]));
        for (size_t i = 0; i < se.x.size(); ++i) {
            REAL x = (REAL)f.px(se.x[i]), y = (REAL)f.py(se.y[i]);
            double e = i < se.err.size() ? se.err[i] : 0.0;
            if (e > 0) {
                REAL y1 = (REAL)f.py(se.y[i] - e), y2 = (REAL)f.py(se.y[i] + e);
                g.DrawLine(&bar, x, y1, x, y2);
                g.DrawLine(&bar, x - 4, y1, x + 4, y1);
                g.DrawLine(&bar, x - 4, y2, x + 4, y2);
            }
            g.FillEllipse(&fill, x - 4.0f, y - 4.0f, 8.0f, 8.0f);
        }
    }
    g.ResetClip();
    for (const auto& L : legend_layout(s, width)) {
        const unsigned char* c = kSeriesRGB[L.color];
        Pen lp(Color(255, c[0], c[1], c[2]), 2.2f);
        SolidBrush lb(Color(255, c[0], c[1], c[2]));
        g.DrawLine(&lp, (REAL)L.x, (REAL)L.y + 7, (REAL)L.x + 24, (REAL)L.y + 7);
        g.FillEllipse(&lb, (REAL)L.x + 8, (REAL)L.y + 3, 8.0f, 8.0f);
        g.DrawString(string_utils::utf8_to_wide(L.name).c_str(), -1, &label_font, PointF((REAL)L.x + 30, (REAL)L.y - 1), &text);
    }

    g.DrawString(string_utils::utf8_to_wide(s.x_label).c_str(), -1, &axis_font, RectF((REAL)f.left, (REAL)f.bottom + 26, (REAL)(f.right - f.left), 18), &center, &text);
    g.DrawString(string_utils::utf8_to_wide(s.note).c_str(), -1, &label_font, RectF(10, (REAL)height - 24, (REAL)width - 20, 18), &center, &muted);
    GraphicsState st = g.Save();
    g.TranslateTransform(18.0f, (REAL)((f.top + f.bottom) / 2));
    g.RotateTransform(-90.0f);
    g.DrawString(string_utils::utf8_to_wide(s.y_label).c_str(), -1, &axis_font, RectF(-150, -8, 300, 18), &center, &text);
    g.Restore(st);
}

void ChartRenderer::render_scatter(HDC hdc, int width, int height, const ScatterSpec& spec) {
    Graphics g(hdc);
    render_scatter(g, width, height, spec);
}

void ChartRenderer::init() {
    if (gdiplus_token == 0) {
        GdiplusStartupInput input;
        GdiplusStartup(&gdiplus_token, &input, NULL);
    }
}

void ChartRenderer::shutdown() {
    if (gdiplus_token != 0) {
        GdiplusShutdown(gdiplus_token);
        gdiplus_token = 0;
    }
}

int ChartRenderer::get_encoder_clsid(const WCHAR* format, CLSID* pClsid) {
    UINT num = 0;
    UINT size = 0;
    GetImageEncodersSize(&num, &size);
    if (size == 0) return -1;

    std::vector<BYTE> buffer(size);
    ImageCodecInfo* pImageCodecInfo = reinterpret_cast<ImageCodecInfo*>(buffer.data());
    GetImageEncoders(num, size, pImageCodecInfo);

    for (UINT j = 0; j < num; ++j) {
        if (wcscmp(pImageCodecInfo[j].MimeType, format) == 0) {
            *pClsid = pImageCodecInfo[j].Clsid;
            return (int)j;
        }
    }
    return -1;
}

ChartExportFormat ChartRenderer::detect_format_from_path(const std::string& filepath) {
    std::string ext;
    size_t dot_pos = filepath.find_last_of('.');
    if (dot_pos != std::string::npos) {
        ext = filepath.substr(dot_pos);
        for (char& c : ext) c = (char)tolower((unsigned char)c);
    }
    if (ext == ".svg") return ChartExportFormat::SVG;
    if (ext == ".pdf") return ChartExportFormat::PDF;
    if (ext == ".jpg" || ext == ".jpeg") return ChartExportFormat::JPEG;
    return ChartExportFormat::PNG;
}

// -----------------------------------------------------------------------------
// GDI+ Drawing Methods
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// Means bar chart: options and geometry shared by every renderer
// -----------------------------------------------------------------------------
BarChartOptions ChartRenderer::bar_opts;

void ChartRenderer::set_bar_options(const BarChartOptions& o) { bar_opts = o; }
const BarChartOptions& ChartRenderer::bar_options() { return bar_opts; }

double ChartRenderer::bar_error(const core::TreatmentMean& m, const BarChartOptions& o) {
    switch (o.error_kind) {
        case 0: return m.std_error;
        case 1: return m.std_dev;
        case 2:
            if (o.df_error > 0) return math::student_t_inv_cdf(0.975, o.df_error) * m.std_error;
            if (m.n > 1) return math::student_t_inv_cdf(0.975, m.n - 1) * m.std_dev / std::sqrt((double)m.n);
            return 0.0;
        default: return 0.0;
    }
}

static size_t utf8_len(const std::string& s) {
    size_t n = 0;
    for (unsigned char c : s) if ((c & 0xC0) != 0x80) ++n;
    return n;
}

BarGeometry ChartRenderer::bar_geometry(const std::vector<core::TreatmentMean>& means, int width, int height) {
    BarGeometry G;
    const BarChartOptions& o = bar_opts;
    int n = (int)means.size();
    if (n == 0 || width < 100 || height < 100) return G;
    double k = std::max(1.0, std::min(width / 900.0, height / 560.0));
    G.k = k;
    G.title_font = 15 * k; G.tick_font = 12 * k; G.annot_font = 14 * k; G.axis_font = 13 * k; G.note_font = 10.5 * k;
    G.title = o.title; G.y_label = o.y_label;

    std::vector<int> idx(n);
    for (int i = 0; i < n; ++i) idx[i] = i;
    if (o.order == 1) std::stable_sort(idx.begin(), idx.end(), [&](int a, int b) { return means[a].mean > means[b].mean; });
    else if (o.order == 2) std::stable_sort(idx.begin(), idx.end(), [&](int a, int b) { return means[a].mean < means[b].mean; });

    // Value range, with room above the bars for letters and values
    double lo = 0.0, hi = 0.0;
    std::vector<double> err(n);
    for (int i = 0; i < n; ++i) {
        err[i] = bar_error(means[i], o);
        if (!std::isfinite(err[i]) || err[i] < 0.0) err[i] = 0.0;
        lo = std::min({ lo, means[i].mean, means[i].mean - err[i] });
        hi = std::max({ hi, means[i].mean, means[i].mean + err[i] });
    }
    if (hi - lo <= 0.0) hi = lo + 1.0;
    bool letters = false;
    if (o.show_letters) for (const auto& m : means) if (!m.group_5.empty() || !m.group_1.empty()) letters = true;
    if (letters || o.show_values) hi += (hi - lo) * 0.12;
    double raw = (hi - lo) / 5.0;
    double mag = std::pow(10.0, std::floor(std::log10(raw)));
    double r = raw / mag;
    double step = (r <= 1.0 ? 1.0 : r <= 2.0 ? 2.0 : r <= 2.5 ? 2.5 : r <= 5.0 ? 5.0 : 10.0) * mag;
    double axis_lo = lo < 0.0 ? std::floor(lo / step - 1e-9) * step : 0.0;
    double axis_hi = std::ceil(hi / step - 1e-9) * step;
    int dec = std::max(0, (int)-std::floor(std::log10(step) + 1e-9));
    if (std::abs(step * std::pow(10.0, dec) - std::round(step * std::pow(10.0, dec))) > 1e-6) ++dec;

    std::vector<std::string> tick_txt;
    size_t tick_chars = 1;
    for (double v = axis_lo; v <= axis_hi + step * 0.5; v += step) {
        std::ostringstream s;
        s << std::fixed << std::setprecision(dec) << (std::abs(v) < step * 1e-9 ? 0.0 : v);
        std::string t = s.str();
        for (auto& c : t) if (c == '.') c = ',';
        tick_txt.push_back(t);
        tick_chars = std::max(tick_chars, t.size());
    }

    G.top = (G.title.empty() ? 26 : 56) * k;
    G.left = (G.y_label.empty() ? 14 : 40) * k + tick_chars * G.tick_font * 0.58 + 10 * k;
    G.right = width - 24 * k;
    G.slot_w = (G.right - G.left) / n;
    size_t max_label = 1;
    for (const auto& m : means) max_label = std::max(max_label, utf8_len(m.label));
    G.label_font = std::max(8.0 * k, std::min(12.0 * k, G.slot_w * 0.95 / (max_label * 0.56)));

    // Footnote: what the bars and the letters mean
    std::string note;
    if (o.error_kind == 0 && o.adjusted) note = "Barras: erro padr\xC3\xA3o da m\xC3\xA9" "dia ajustada (ANCOVA).";
    else if (o.error_kind == 0) note = "Barras: erro padr\xC3\xA3o da m\xC3\xA9" "dia (raiz do QM do res\xC3\xAD" "duo / repeti\xC3\xA7\xC3\xB5" "es).";
    else if (o.error_kind == 1) note = "Barras: desvio padr\xC3\xA3o das repeti\xC3\xA7\xC3\xB5" "es.";
    else if (o.error_kind == 2) note = o.df_error > 0 ? "Barras: intervalo de 95% da m\xC3\xA9" "dia (t com " + std::to_string(o.df_error) + " GL do res\xC3\xAD" "duo)."
                                                    : std::string("Barras: intervalo de 95% da m\xC3\xA9" "dia.");
    if (letters) {
        bool five = false;
        for (const auto& m : means) if (!m.group_5.empty()) five = true;
        note += std::string(note.empty() ? "" : "  ") + "M\xC3\xA9" "dias com a mesma letra n\xC3\xA3o diferem entre si a " + (five ? "5" : "1") + "%.";
    }
    G.note = note;
    G.bottom = height - (G.label_font * 2.6 + 12 * k + (note.empty() ? 0.0 : G.note_font * 2.0));

    double span = axis_hi - axis_lo;
    auto Y = [&](double v) { return G.bottom - (v - axis_lo) / span * (G.bottom - G.top); };
    for (size_t i = 0; i < tick_txt.size(); ++i) G.ticks.push_back({ Y(axis_lo + step * i), tick_txt[i] });
    G.zero_y = Y(0.0);

    double bar_w = std::min(G.slot_w * 0.62, 90.0 * k);
    G.cap_w = std::min(bar_w * 0.22, 9.0 * k);
    double amax = 0.0;
    for (const auto& m : means) amax = std::max(amax, std::abs(m.mean));
    int vdec = amax >= 1000.0 ? 0 : amax >= 10.0 ? 1 : amax >= 1.0 ? 2 : 3;   // 4120 / 41,0 / 4,12 / 0,412
    for (int p = 0; p < n; ++p) {
        const auto& m = means[idx[p]];
        double e = err[idx[p]];
        BarGeometry::Bar b;
        b.label = m.label;
        b.mean = m.mean;
        b.center = G.left + G.slot_w * (p + 0.5);
        b.x = b.center - bar_w * 0.5;
        b.w = bar_w;
        double ym = Y(m.mean);
        b.rect_top = std::min(ym, G.zero_y);
        b.rect_h = std::abs(ym - G.zero_y);
        b.has_err = o.error_kind != 3 && e > 0.0;
        b.err_hi_y = Y(m.mean + e);
        b.err_lo_y = Y(m.mean - e);
        double top_y = m.mean >= 0.0 ? std::min(ym, b.has_err ? b.err_hi_y : ym) : std::min(G.zero_y, b.has_err ? b.err_hi_y : G.zero_y);
        b.annot_y = top_y - 5 * k;     // text baseline
        std::string ann;
        if (o.show_values) {
            std::ostringstream s;
            s << std::fixed << std::setprecision(vdec) << m.mean;
            ann = s.str();
            for (auto& c : ann) if (c == '.') c = ',';
        }
        if (o.show_letters) {
            std::string let = !m.group_5.empty() ? m.group_5 : m.group_1;
            if (!let.empty()) ann += (ann.empty() ? "" : " ") + let;
        }
        b.annotation = ann;
        G.bars.push_back(b);
    }
    if (o.palette == 1) { int f[3] = { 165, 165, 165 }, s[3] = { 40, 40, 40 }, a[3] = { 0, 0, 0 }; std::copy(f, f + 3, G.fill); std::copy(s, s + 3, G.stroke); std::copy(a, a + 3, G.annot_rgb); }
    else if (o.palette == 2) { int f[3] = { 255, 255, 255 }, s[3] = { 0, 0, 0 }, a[3] = { 0, 0, 0 }; std::copy(f, f + 3, G.fill); std::copy(s, s + 3, G.stroke); std::copy(a, a + 3, G.annot_rgb); }
    G.ok = true;
    return G;
}

void ChartRenderer::render_means_bar_chart(Graphics& g, int width, int height,
                                          const std::vector<core::TreatmentMean>& means,
                                          const std::string& title,
                                          bool show_letters) {
    (void)title; (void)show_letters;       // title and letters come from the bar options
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    SolidBrush bg_brush(Color(255, 255, 255, 255));
    g.FillRectangle(&bg_brush, 0, 0, width, height);
    BarGeometry G = bar_geometry(means, width, height);
    if (!G.ok) return;
    const REAL k = (REAL)G.k;

    FontFamily ff(L"Segoe UI");
    Font title_font(&ff, (REAL)G.title_font, FontStyleBold, UnitPixel);
    Font tick_font(&ff, (REAL)G.tick_font, FontStyleRegular, UnitPixel);
    Font label_font(&ff, (REAL)G.label_font, FontStyleRegular, UnitPixel);
    Font axis_font(&ff, (REAL)G.axis_font, FontStyleRegular, UnitPixel);
    Font annot_font(&ff, (REAL)G.annot_font, FontStyleBold, UnitPixel);
    Font note_font(&ff, (REAL)G.note_font, FontStyleRegular, UnitPixel);
    SolidBrush text_brush(Color(255, 30, 41, 59));
    SolidBrush annot_brush(Color(255, G.annot_rgb[0], G.annot_rgb[1], G.annot_rgb[2]));
    StringFormat center; center.SetAlignment(StringAlignmentCenter);
    StringFormat right_fmt; right_fmt.SetAlignment(StringAlignmentFar); right_fmt.SetLineAlignment(StringAlignmentCenter);
    StringFormat bottom_center; bottom_center.SetAlignment(StringAlignmentCenter); bottom_center.SetLineAlignment(StringAlignmentFar);

    if (!G.title.empty()) {
        std::wstring w = string_utils::utf8_to_wide(G.title);
        g.DrawString(w.c_str(), -1, &title_font, RectF(0, 14 * k, (REAL)width, (REAL)G.title_font * 2), &center, &text_brush);
    }
    Pen grid_pen(Color(255, 232, 236, 241), 1.0f * k);
    Pen axis_pen(Color(255, 70, 70, 70), 1.3f * k);
    for (const auto& t : G.ticks) {
        g.DrawLine(&grid_pen, (REAL)G.left, (REAL)t.y, (REAL)G.right, (REAL)t.y);
        g.DrawLine(&axis_pen, (REAL)G.left - 4 * k, (REAL)t.y, (REAL)G.left, (REAL)t.y);
        std::wstring w = string_utils::utf8_to_wide(t.text);
        g.DrawString(w.c_str(), -1, &tick_font, RectF(0, (REAL)t.y - 10 * k, (REAL)G.left - 7 * k, 20 * k), &right_fmt, &text_brush);
    }
    g.DrawLine(&axis_pen, (REAL)G.left, (REAL)G.top, (REAL)G.left, (REAL)G.bottom);
    g.DrawLine(&axis_pen, (REAL)G.left, (REAL)G.bottom, (REAL)G.right, (REAL)G.bottom);
    if (G.zero_y < G.bottom - 0.5) g.DrawLine(&axis_pen, (REAL)G.left, (REAL)G.zero_y, (REAL)G.right, (REAL)G.zero_y);

    SolidBrush bar_brush(Color(255, G.fill[0], G.fill[1], G.fill[2]));
    Pen bar_pen(Color(255, G.stroke[0], G.stroke[1], G.stroke[2]), 1.2f * k);
    Pen err_pen(Color(255, 30, 30, 30), 1.4f * k);
    for (const auto& b : G.bars) {
        g.FillRectangle(&bar_brush, (REAL)b.x, (REAL)b.rect_top, (REAL)b.w, (REAL)b.rect_h);
        g.DrawRectangle(&bar_pen, (REAL)b.x, (REAL)b.rect_top, (REAL)b.w, (REAL)b.rect_h);
        if (b.has_err) {
            REAL cx = (REAL)b.center, c = (REAL)G.cap_w;
            g.DrawLine(&err_pen, cx, (REAL)b.err_hi_y, cx, (REAL)b.err_lo_y);
            g.DrawLine(&err_pen, cx - c, (REAL)b.err_hi_y, cx + c, (REAL)b.err_hi_y);
            g.DrawLine(&err_pen, cx - c, (REAL)b.err_lo_y, cx + c, (REAL)b.err_lo_y);
        }
        if (!b.annotation.empty()) {
            std::wstring w = string_utils::utf8_to_wide(b.annotation);
            g.DrawString(w.c_str(), -1, &annot_font, RectF((REAL)(b.center - G.slot_w * 0.6), (REAL)(b.annot_y - G.annot_font * 1.5), (REAL)(G.slot_w * 1.2), (REAL)(G.annot_font * 1.5 + 2 * k)), &bottom_center, &annot_brush);
        }
        std::wstring wl = string_utils::utf8_to_wide(b.label);
        g.DrawString(wl.c_str(), -1, &label_font, RectF((REAL)(b.center - G.slot_w * 0.5), (REAL)G.bottom + 6 * k, (REAL)G.slot_w, (REAL)G.label_font * 2.6f), &center, &text_brush);
    }
    if (!G.y_label.empty()) {
        std::wstring w = string_utils::utf8_to_wide(G.y_label);
        GraphicsState st = g.Save();
        g.TranslateTransform(12 * k, (REAL)((G.top + G.bottom) / 2));
        g.RotateTransform(-90.0f);
        g.DrawString(w.c_str(), -1, &axis_font, RectF(-(REAL)(G.bottom - G.top) / 2, 0, (REAL)(G.bottom - G.top), (REAL)G.axis_font * 1.6f), &center, &text_brush);
        g.Restore(st);
    }
    if (!G.note.empty()) {
        std::wstring w = string_utils::utf8_to_wide(G.note);
        g.DrawString(w.c_str(), -1, &note_font, RectF((REAL)G.left, (REAL)(height - G.note_font * 2.0 - 4 * k), (REAL)(width - G.left - 8 * k), (REAL)G.note_font * 2.0f), NULL, &text_brush);
    }
}

void ChartRenderer::render_means_bar_chart(HDC hdc, int width, int height,
                                          const std::vector<core::TreatmentMean>& means,
                                          const std::string& title,
                                          bool show_letters) {
    Graphics g(hdc);
    render_means_bar_chart(g, width, height, means, title, show_letters);
}

void ChartRenderer::render_regression_chart(Graphics& g, int width, int height,
                                           const std::vector<double>& x,
                                           const std::vector<double>& y,
                                           const core::RegressionResult& reg) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    SolidBrush bg_brush(Color(255, 255, 255, 255));
    g.FillRectangle(&bg_brush, 0, 0, width, height);

    if (x.empty() || y.empty() || width < 100 || height < 100) return;

    int left = 70, right = width - 40;
    int top = 60, bottom = height - 60;
    int chart_w = right - left;
    int chart_h = bottom - top;

    FontFamily font_family(L"Segoe UI");
    Font title_font(&font_family, 14, FontStyleBold, UnitPixel);
    Font label_font(&font_family, 11, FontStyleRegular, UnitPixel);
    Font eq_font(&font_family, 12, FontStyleBold, UnitPixel);
    SolidBrush text_brush(Color(255, 30, 41, 59));

    std::wstring wtitle = L"Ajuste de Regressao: " + string_utils::utf8_to_wide(reg.model_name);
    RectF title_rect(0, 15, (REAL)width, 30);
    StringFormat center_fmt;
    center_fmt.SetAlignment(StringAlignmentCenter);
    g.DrawString(wtitle.c_str(), -1, &title_font, title_rect, &center_fmt, &text_brush);

    double min_x = *std::min_element(x.begin(), x.end());
    double max_x = *std::max_element(x.begin(), x.end());
    double min_y = *std::min_element(y.begin(), y.end());
    double max_y = *std::max_element(y.begin(), y.end());

    double pad_x = (max_x - min_x) * 0.1;
    if (pad_x <= 0.0) pad_x = 1.0;
    min_x -= pad_x; max_x += pad_x;

    double pad_y = (max_y - min_y) * 0.1;
    if (pad_y <= 0.0) pad_y = 1.0;
    min_y -= pad_y; max_y += pad_y;

    auto map_x = [&](double xv) -> REAL {
        return (REAL)(left + (xv - min_x) / (max_x - min_x) * chart_w);
    };
    auto map_y = [&](double yv) -> REAL {
        return (REAL)(bottom - (yv - min_y) / (max_y - min_y) * chart_h);
    };

    Pen grid_pen(Color(255, 226, 232, 240), 1.0f);
    Pen axis_pen(Color(255, 148, 163, 184), 1.5f);

    int num_ticks = 5;
    for (int t = 0; t <= num_ticks; ++t) {
        REAL y_pos = (REAL)(bottom - (chart_h * t) / num_ticks);
        g.DrawLine(&grid_pen, (REAL)left, y_pos, (REAL)right, y_pos);

        double y_val = min_y + (max_y - min_y) * t / num_ticks;
        std::wostringstream oss_y;
        oss_y << std::fixed << std::setprecision(1) << y_val;
        RectF r_y(0, y_pos - 8, (REAL)left - 8, 20);
        StringFormat right_fmt;
        right_fmt.SetAlignment(StringAlignmentFar);
        g.DrawString(oss_y.str().c_str(), -1, &label_font, r_y, &right_fmt, &text_brush);

        REAL x_pos = (REAL)(left + (chart_w * t) / num_ticks);
        g.DrawLine(&grid_pen, x_pos, (REAL)top, x_pos, (REAL)bottom);

        double x_val = min_x + (max_x - min_x) * t / num_ticks;
        std::wostringstream oss_x;
        oss_x << std::fixed << std::setprecision(1) << x_val;
        RectF r_x(x_pos - 30, (REAL)bottom + 6, 60, 20);
        g.DrawString(oss_x.str().c_str(), -1, &label_font, r_x, &center_fmt, &text_brush);
    }
    g.DrawLine(&axis_pen, (REAL)left, (REAL)bottom, (REAL)right, (REAL)bottom);
    g.DrawLine(&axis_pen, (REAL)left, (REAL)top, (REAL)left, (REAL)bottom);

    if (!reg.coefficients.empty()) {
        Pen curve_pen(Color(255, 225, 29, 72), 2.5f); // Rose-600
        int curve_steps = 150;
        const double data_x0 = *std::min_element(x.begin(), x.end()), data_x1 = *std::max_element(x.begin(), x.end());   // no extrapolation
        double step_dx = (data_x1 - data_x0) / curve_steps;
        PointF prev_pt;
        for (int i = 0; i <= curve_steps; ++i) {
            double cur_x = data_x0 + i * step_dx;
            double cur_y = core::RegressionEngine::predict(reg, cur_x);
            PointF cur_pt(map_x(cur_x), map_y(cur_y));
            if (i > 0) {
                g.DrawLine(&curve_pen, prev_pt, cur_pt);
            }
            prev_pt = cur_pt;
        }
    }

    SolidBrush pt_brush(Color(255, 14, 165, 233));
    Pen pt_pen(Color(255, 2, 132, 199), 1.5f);
    REAL pt_radius = 4.5f;
    for (size_t i = 0; i < x.size(); ++i) {
        REAL px = map_x(x[i]);
        REAL py = map_y(y[i]);
        g.FillEllipse(&pt_brush, px - pt_radius, py - pt_radius, pt_radius * 2, pt_radius * 2);
        g.DrawEllipse(&pt_pen, px - pt_radius, py - pt_radius, pt_radius * 2, pt_radius * 2);
    }

    std::wstring weq = string_utils::utf8_to_wide(reg.equation_str);
    std::wostringstream oss_legend;
    oss_legend << weq << L"  |  R2 = " << std::fixed << std::setprecision(4) << reg.r_squared;
    SolidBrush legend_bg(Color(220, 241, 245, 249));
    Pen legend_border(Color(255, 203, 213, 225), 1.0f);
    RectF legend_rect((REAL)left + 15, (REAL)top + 15, 340, 30);
    g.FillRectangle(&legend_bg, legend_rect);
    g.DrawRectangle(&legend_border, legend_rect);
    StringFormat left_mid;
    left_mid.SetLineAlignment(StringAlignmentCenter);
    RectF legend_text_rect((REAL)left + 25, (REAL)top + 15, 320, 30);
    g.DrawString(oss_legend.str().c_str(), -1, &eq_font, legend_text_rect, &left_mid, &text_brush);
}

void ChartRenderer::render_regression_chart(HDC hdc, int width, int height,
                                           const std::vector<double>& x,
                                           const std::vector<double>& y,
                                           const core::RegressionResult& reg) {
    Graphics g(hdc);
    render_regression_chart(g, width, height, x, y, reg);
}

void ChartRenderer::render_scree_plot(Graphics& g, int width, int height,
                                     const core::PcaResult& pca) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    SolidBrush bg_brush(Color(255, 255, 255, 255));
    g.FillRectangle(&bg_brush, 0, 0, width, height);

    int n_comp = (int)pca.eigenvalues.size();
    if (n_comp == 0 || width < 100 || height < 100) return;

    int left = 70, right = width - 40;
    int top = 60, bottom = height - 60;
    int chart_w = right - left;
    int chart_h = bottom - top;

    FontFamily font_family(L"Segoe UI");
    Font title_font(&font_family, 14, FontStyleBold, UnitPixel);
    Font label_font(&font_family, 11, FontStyleRegular, UnitPixel);
    SolidBrush text_brush(Color(255, 30, 41, 59));

    RectF title_rect(0, 15, (REAL)width, 30);
    StringFormat center_fmt;
    center_fmt.SetAlignment(StringAlignmentCenter);
    g.DrawString(L"Grafico de Sedimentacao (Scree Plot dos Autovalores)", -1, &title_font, title_rect, &center_fmt, &text_brush);

    double max_ev = pca.eigenvalues.empty() ? 1.0 : pca.eigenvalues[0];
    if (max_ev <= 0.0) max_ev = 1.0;
    max_ev *= 1.15;

    Pen grid_pen(Color(255, 226, 232, 240), 1.0f);
    Pen axis_pen(Color(255, 148, 163, 184), 1.5f);

    int num_ticks = 5;
    for (int t = 0; t <= num_ticks; ++t) {
        REAL y_pos = (REAL)(bottom - (chart_h * t) / num_ticks);
        g.DrawLine(&grid_pen, (REAL)left, y_pos, (REAL)right, y_pos);
        double val = (max_ev * t) / num_ticks;
        std::wostringstream oss;
        oss << std::fixed << std::setprecision(2) << val;
        RectF r_y(0, y_pos - 8, (REAL)left - 8, 20);
        StringFormat right_fmt;
        right_fmt.SetAlignment(StringAlignmentFar);
        g.DrawString(oss.str().c_str(), -1, &label_font, r_y, &right_fmt, &text_brush);
    }
    g.DrawLine(&axis_pen, (REAL)left, (REAL)bottom, (REAL)right, (REAL)bottom);
    g.DrawLine(&axis_pen, (REAL)left, (REAL)top, (REAL)left, (REAL)bottom);

    REAL slot_w = (REAL)chart_w / n_comp;
    Pen line_pen(Color(255, 79, 70, 229), 2.5f); // Indigo-600
    SolidBrush pt_brush(Color(255, 79, 70, 229));
    PointF prev_pt;

    for (int i = 0; i < n_comp; ++i) {
        REAL px = left + slot_w * (i + 0.5f);
        REAL py = bottom - (REAL)(chart_h * (pca.eigenvalues[i] / max_ev));
        PointF cur_pt(px, py);

        if (i > 0) {
            g.DrawLine(&line_pen, prev_pt, cur_pt);
        }
        g.FillEllipse(&pt_brush, px - 5.0f, py - 5.0f, 10.0f, 10.0f);
        prev_pt = cur_pt;

        std::wstring wlbl = L"CP" + std::to_wstring(i + 1);
        RectF lbl_rect(px - slot_w * 0.5f, (REAL)bottom + 6, slot_w, 20);
        g.DrawString(wlbl.c_str(), -1, &label_font, lbl_rect, &center_fmt, &text_brush);
    }
}

void ChartRenderer::render_scree_plot(HDC hdc, int width, int height,
                                     const core::PcaResult& pca) {
    Graphics g(hdc);
    render_scree_plot(g, width, height, pca);
}

// -----------------------------------------------------------------------------
// Correlation heatmap
// -----------------------------------------------------------------------------
void ChartRenderer::set_heatmap(const HeatmapData& data) { heat_store = data; }
bool ChartRenderer::has_heatmap() { return heat_store.names.size() >= 2 && heat_store.r.size() == heat_store.names.size(); }

// Diverging colour scale (ColorBrewer RdBu): -1 blue, 0 white, +1 red
static void heat_color(double r, unsigned char out[3]) {
    static const double neg[3] = { 33, 102, 172 }, pos[3] = { 178, 24, 43 }, mid[3] = { 247, 247, 247 };
    if (!std::isfinite(r)) { out[0] = out[1] = out[2] = 200; return; }
    double t = std::min(1.0, std::abs(r));
    const double* e = r < 0 ? neg : pos;
    for (int c = 0; c < 3; ++c) out[c] = (unsigned char)std::lround(mid[c] + (e[c] - mid[c]) * t);
}

HeatGeometry ChartRenderer::heat_geometry(int width, int height) {
    HeatGeometry G;
    const HeatmapData& d = heat_store;
    int k = (int)d.names.size();
    if (k < 2 || width < 250 || height < 200) return G;
    size_t longest = 0;
    for (const auto& nm : d.names) longest = std::max(longest, utf8_len(nm));
    double k_font = std::max(1.0, std::min(width / 900.0, height / 600.0));
    double label_w = std::min(260.0 * k_font, (longest * 6.6 + 16) * k_font);
    double top = 64 * k_font, bottom_room = label_w + 34 * k_font, right_room = 110 * k_font;
    double avail_w = width - label_w - right_room - 20, avail_h = height - top - bottom_room;
    double size = std::min(avail_w, avail_h);
    if (size < 60) return G;
    double cell = size / k;
    G.left = label_w + 10 + (avail_w - size) / 2.0;
    G.top = top;
    G.size = size;
    G.font = std::max(7.0, std::min(13.0 * k_font, cell * 0.24));
    for (int i = 0; i < k; ++i)
        for (int j = 0; j < k; ++j) {
            HeatGeometry::Cell c;
            c.x = G.left + j * cell; c.y = G.top + i * cell; c.s = cell;
            double r = i == j ? 1.0 : d.r[i][j];
            heat_color(r, c.rgb);
            c.light_text = std::isfinite(r) && std::abs(r) > 0.6;
            if (i == j) c.text = "1";
            else if (!std::isfinite(r)) c.text = "-";
            else {
                std::ostringstream o;
                o << std::fixed << std::setprecision(2) << r;
                std::string t = o.str();
                for (auto& ch : t) if (ch == '.') ch = ',';
                double pv = (i < (int)d.p.size() && j < (int)d.p[i].size()) ? d.p[i][j] : 1.0;
                if (pv < 0.01) t += "**"; else if (pv < 0.05) t += "*";
                c.text = t;
            }
            G.cells.push_back(c);
        }
    for (int i = 0; i < k; ++i) {
        G.rows.push_back({ G.left - 8, G.top + (i + 0.5) * cell, d.names[i] });
        G.cols.push_back({ G.left + (i + 0.5) * cell, G.top + size + 8, d.names[i] });
    }
    G.bar_w = 16 * k_font;
    G.bar_h = size;
    G.bar_x = G.left + size + 34 * k_font;
    G.bar_y = G.top;
    for (int q = 0; q <= 4; ++q) {
        double v = 1.0 - q * 0.5;
        std::string t = q == 2 ? "0" : (v > 0 ? (q == 0 ? "1" : "0,5") : (q == 4 ? "-1" : "-0,5"));
        G.bar_ticks.push_back({ G.bar_y + G.bar_h * q / 4.0, t });
    }
    G.title = d.title;
    G.note = d.note;
    G.ok = true;
    return G;
}

void ChartRenderer::render_heatmap(Graphics& g, int width, int height) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    SolidBrush bg(Color(255, 255, 255, 255));
    g.FillRectangle(&bg, 0, 0, width, height);
    HeatGeometry G = heat_geometry(width, height);
    if (!G.ok) return;
    double k_font = std::max(1.0, std::min(width / 900.0, height / 600.0));
    FontFamily ff(L"Segoe UI");
    Font title_font(&ff, (REAL)(14 * k_font), FontStyleBold, UnitPixel);
    Font cell_font(&ff, (REAL)G.font, FontStyleRegular, UnitPixel);
    Font label_font(&ff, (REAL)(11.5 * k_font), FontStyleRegular, UnitPixel);
    Font note_font(&ff, (REAL)(10.5 * k_font), FontStyleRegular, UnitPixel);
    SolidBrush text(Color(255, 30, 41, 59)), white(Color(255, 255, 255, 255)), muted(Color(255, 100, 116, 139));
    StringFormat center; center.SetAlignment(StringAlignmentCenter); center.SetLineAlignment(StringAlignmentCenter);
    StringFormat right_fmt; right_fmt.SetAlignment(StringAlignmentFar); right_fmt.SetLineAlignment(StringAlignmentCenter);
    StringFormat left_fmt; left_fmt.SetLineAlignment(StringAlignmentCenter);
    g.DrawString(string_utils::utf8_to_wide(G.title).c_str(), -1, &title_font, RectF(0, (REAL)(16 * k_font), (REAL)width, (REAL)(26 * k_font)), &center, &text);
    Pen grid(Color(255, 255, 255, 255), 1.0f);
    for (const auto& c : G.cells) {
        SolidBrush b(Color(255, c.rgb[0], c.rgb[1], c.rgb[2]));
        g.FillRectangle(&b, (REAL)c.x, (REAL)c.y, (REAL)c.s, (REAL)c.s);
        g.DrawRectangle(&grid, (REAL)c.x, (REAL)c.y, (REAL)c.s, (REAL)c.s);
        g.DrawString(string_utils::utf8_to_wide(c.text).c_str(), -1, &cell_font, RectF((REAL)c.x, (REAL)c.y, (REAL)c.s, (REAL)c.s), &center,
                     c.light_text ? &white : &text);
    }
    for (const auto& L : G.rows)
        g.DrawString(string_utils::utf8_to_wide(L.text).c_str(), -1, &label_font, RectF(0, (REAL)L.y - 10, (REAL)L.x, 20), &right_fmt, &text);
    for (const auto& L : G.cols) {
        GraphicsState st = g.Save();
        g.TranslateTransform((REAL)L.x, (REAL)L.y);
        g.RotateTransform(-90.0f);
        g.DrawString(string_utils::utf8_to_wide(L.text).c_str(), -1, &label_font, RectF(-400, -10, 400, 20), &right_fmt, &text);
        g.Restore(st);
    }
    const int steps = 60;
    for (int q = 0; q < steps; ++q) {
        unsigned char rgb[3];
        heat_color(1.0 - 2.0 * (q + 0.5) / steps, rgb);
        SolidBrush b(Color(255, rgb[0], rgb[1], rgb[2]));
        g.FillRectangle(&b, (REAL)G.bar_x, (REAL)(G.bar_y + G.bar_h * q / steps), (REAL)G.bar_w, (REAL)(G.bar_h / steps + 1));
    }
    Pen edge(Color(255, 148, 163, 184), 1.0f);
    g.DrawRectangle(&edge, (REAL)G.bar_x, (REAL)G.bar_y, (REAL)G.bar_w, (REAL)G.bar_h);
    for (const auto& t : G.bar_ticks) {
        g.DrawLine(&edge, (REAL)(G.bar_x + G.bar_w), (REAL)t.first, (REAL)(G.bar_x + G.bar_w + 4), (REAL)t.first);
        g.DrawString(string_utils::utf8_to_wide(t.second).c_str(), -1, &label_font, RectF((REAL)(G.bar_x + G.bar_w + 6), (REAL)t.first - 10, 60, 20), &left_fmt, &text);
    }
    g.DrawString(L"r", -1, &label_font, RectF((REAL)G.bar_x - 4, (REAL)(G.bar_y - 22 * k_font), (REAL)(G.bar_w + 8), 18), &center, &text);
    g.DrawString(string_utils::utf8_to_wide(G.note).c_str(), -1, &note_font, RectF(10, (REAL)(height - 22 * k_font), (REAL)width - 20, (REAL)(18 * k_font)), &center, &muted);
}

void ChartRenderer::render_heatmap(HDC hdc, int width, int height) {
    Graphics g(hdc);
    render_heatmap(g, width, height);
}

void ChartRenderer::render_placeholder(Graphics& g, int width, int height,
                                       const std::string& message) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    SolidBrush bg_brush(Color(255, 250, 250, 252));
    g.FillRectangle(&bg_brush, 0, 0, width, height);

    Pen border_pen(Color(255, 226, 232, 240), 1.5f);
    border_pen.SetDashStyle(DashStyleDash);
    g.DrawRectangle(&border_pen, 20, 20, width - 40, height - 40);

    FontFamily font_family(L"Segoe UI");
    Font title_font(&font_family, 15, FontStyleBold, UnitPixel);
    Font sub_font(&font_family, 12, FontStyleRegular, UnitPixel);
    SolidBrush text_brush(Color(255, 100, 116, 139));

    std::wstring main_msg = message.empty() ?
        L"Nenhum Grafico Disponivel no Momento" :
        string_utils::utf8_to_wide(message);

    RectF r1(0, (REAL)height * 0.40f, (REAL)width, 30);
    StringFormat center_fmt;
    center_fmt.SetAlignment(StringAlignmentCenter);
    g.DrawString(main_msg.c_str(), -1, &title_font, r1, &center_fmt, &text_brush);

    RectF r2(0, (REAL)height * 0.40f + 32, (REAL)width, 50);
    g.DrawString(L"Execute uma Analise (ANOVA, Regressao ou PCA) para visualizar e exportar graficos.\nFormatos de exportacao disponiveis: PNG, SVG, PDF e JPEG.",
                 -1, &sub_font, r2, &center_fmt, &text_brush);
}

void ChartRenderer::render_placeholder(HDC hdc, int width, int height,
                                       const std::string& message) {
    Graphics g(hdc);
    render_placeholder(g, width, height, message);
}

// -----------------------------------------------------------------------------
// PNG & JPEG Export (GDI+)
// -----------------------------------------------------------------------------

bool ChartRenderer::export_png(const std::string& filepath, ChartType type,
                               const std::vector<core::TreatmentMean>& means,
                               const std::vector<double>& x,
                               const std::vector<double>& y,
                               const core::RegressionResult& reg,
                               const core::PcaResult& pca,
                               int width, int height,
                               const std::string& title) {
    init();
    CLSID clsid;
    if (get_encoder_clsid(L"image/png", &clsid) < 0) return false;

    Bitmap bmp(width, height, PixelFormat32bppARGB);
    bmp.SetResolution(300.0f, 300.0f);
    {
        Graphics g(&bmp);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.Clear(Color(255, 255, 255, 255));

        std::string chart_title = title;
        if (type == ChartType::MeansBarChart) {
            if (chart_title.empty()) chart_title = "Medias dos Tratamentos com Letras Estatisticas";
            render_means_bar_chart(g, width, height, means, chart_title, true);
        } else if (type == ChartType::RegressionCurve) {
            render_regression_chart(g, width, height, x, y, reg);
        } else if (type == ChartType::PcaScreePlot) {
            render_scree_plot(g, width, height, pca);
        } else if (type == ChartType::CorrelationHeatmap) {
            render_heatmap(g, width, height);
        } else if (is_diagnostic_chart(type)) {
            render_scatter(g, width, height, diagnostic_spec(type));
        } else {
            render_placeholder(g, width, height);
        }
    }

    int wlen = MultiByteToWideChar(CP_UTF8, 0, filepath.c_str(), -1, NULL, 0);
    std::wstring wpath(wlen, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, filepath.c_str(), -1, &wpath[0], wlen);

    return bmp.Save(wpath.c_str(), &clsid, NULL) == Ok;
}

bool ChartRenderer::export_jpeg(const std::string& filepath, ChartType type,
                                const std::vector<core::TreatmentMean>& means,
                                const std::vector<double>& x,
                                const std::vector<double>& y,
                                const core::RegressionResult& reg,
                                const core::PcaResult& pca,
                                int width, int height,
                                int quality,
                                const std::string& title) {
    init();
    CLSID clsid;
    if (get_encoder_clsid(L"image/jpeg", &clsid) < 0) return false;

    Bitmap bmp(width, height, PixelFormat24bppRGB);
    bmp.SetResolution(300.0f, 300.0f);
    {
        Graphics g(&bmp);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.Clear(Color(255, 255, 255, 255));

        std::string chart_title = title;
        if (type == ChartType::MeansBarChart) {
            if (chart_title.empty()) chart_title = "Medias dos Tratamentos com Letras Estatisticas";
            render_means_bar_chart(g, width, height, means, chart_title, true);
        } else if (type == ChartType::RegressionCurve) {
            render_regression_chart(g, width, height, x, y, reg);
        } else if (type == ChartType::PcaScreePlot) {
            render_scree_plot(g, width, height, pca);
        } else if (type == ChartType::CorrelationHeatmap) {
            render_heatmap(g, width, height);
        } else if (is_diagnostic_chart(type)) {
            render_scatter(g, width, height, diagnostic_spec(type));
        } else {
            render_placeholder(g, width, height);
        }
    }

    EncoderParameters encoderParams;
    encoderParams.Count = 1;
    encoderParams.Parameter[0].Guid = EncoderQuality;
    encoderParams.Parameter[0].Type = EncoderParameterValueTypeLong;
    encoderParams.Parameter[0].NumberOfValues = 1;
    ULONG q = (ULONG)quality;
    if (q < 1) q = 1;
    if (q > 100) q = 100;
    encoderParams.Parameter[0].Value = &q;

    int wlen = MultiByteToWideChar(CP_UTF8, 0, filepath.c_str(), -1, NULL, 0);
    std::wstring wpath(wlen, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, filepath.c_str(), -1, &wpath[0], wlen);

    return bmp.Save(wpath.c_str(), &clsid, &encoderParams) == Ok;
}

// -----------------------------------------------------------------------------
// Clipboard Copy (CF_BITMAP)
// -----------------------------------------------------------------------------

bool ChartRenderer::copy_chart_to_clipboard(HWND hwndOwner, ChartType type,
                                            const std::vector<core::TreatmentMean>& means,
                                            const std::vector<double>& x,
                                            const std::vector<double>& y,
                                            const core::RegressionResult& reg,
                                            const core::PcaResult& pca,
                                            int width, int height,
                                            const std::string& title) {
    init();
    Bitmap bmp(width, height, PixelFormat32bppARGB);
    bmp.SetResolution(300.0f, 300.0f);
    {
        Graphics g(&bmp);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.Clear(Color(255, 255, 255, 255));

        std::string chart_title = title;
        if (type == ChartType::MeansBarChart) {
            if (chart_title.empty()) chart_title = "Medias dos Tratamentos com Letras Estatisticas";
            render_means_bar_chart(g, width, height, means, chart_title, true);
        } else if (type == ChartType::RegressionCurve) {
            render_regression_chart(g, width, height, x, y, reg);
        } else if (type == ChartType::PcaScreePlot) {
            render_scree_plot(g, width, height, pca);
        } else if (type == ChartType::CorrelationHeatmap) {
            render_heatmap(g, width, height);
        } else if (is_diagnostic_chart(type)) {
            render_scatter(g, width, height, diagnostic_spec(type));
        } else {
            render_placeholder(g, width, height);
        }
    }

    HBITMAP hBitmap = NULL;
    Color bg(255, 255, 255, 255);
    bmp.GetHBITMAP(bg, &hBitmap);
    if (!hBitmap) return false;

    if (OpenClipboard(hwndOwner)) {
        EmptyClipboard();
        SetClipboardData(CF_BITMAP, hBitmap);
        CloseClipboard();
        DeleteObject(hBitmap);
        return true;
    }

    DeleteObject(hBitmap);
    return false;
}

// -----------------------------------------------------------------------------
// SVG Vector Export Helper
// -----------------------------------------------------------------------------

static std::string escape_xml(const std::string& str) {
    std::string res;
    for (char c : str) {
        if (c == '&') res += "&amp;";
        else if (c == '<') res += "&lt;";
        else if (c == '>') res += "&gt;";
        else if (c == '"') res += "&quot;";
        else if (c == '\'') res += "&apos;";
        else res += c;
    }
    return res;
}

bool ChartRenderer::export_svg(const std::string& filepath, ChartType type,
                              const std::vector<core::TreatmentMean>& means,
                              const std::vector<double>& x,
                              const std::vector<double>& y,
                              const core::RegressionResult& reg,
                              const core::PcaResult& pca,
                              int width, int height,
                              const std::string& title) {
    std::ostringstream svg;
    svg << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"no\"?>\n";
    svg << "<svg xmlns=\"http://www.w3.org/2000/svg\" version=\"1.1\" "
        << "width=\"" << width << "\" height=\"" << height << "\" "
        << "viewBox=\"0 0 " << width << " " << height << "\">\n";

    svg << "<defs>\n<style>\n"
        << "  .bg { fill: #ffffff; }\n"
        << "  .chart-title { font-family: 'Segoe UI', Arial, sans-serif; font-size: 16px; font-weight: bold; fill: #1e293b; text-anchor: middle; }\n"
        << "  .axis-line { stroke: #94a3b8; stroke-width: 1.5; }\n"
        << "  .grid-line { stroke: #e2e8f0; stroke-width: 1.0; }\n"
        << "  .tick-text { font-family: 'Segoe UI', Arial, sans-serif; font-size: 11px; fill: #1e293b; }\n"
        << "  .bar-rect { fill: #0ea5e9; stroke: #0284c7; stroke-width: 1.2; rx: 1; }\n"
        << "  .err-bar { stroke: #475569; stroke-width: 1.5; stroke-linecap: round; }\n"
        << "  .stat-letter { font-family: 'Segoe UI', Arial, sans-serif; font-size: 12px; font-weight: bold; fill: #e11d48; text-anchor: middle; }\n"
        << "  .curve-line { fill: none; stroke: #e11d48; stroke-width: 2.5; stroke-linecap: round; stroke-linejoin: round; }\n"
        << "  .scatter-circle { fill: #0ea5e9; stroke: #0284c7; stroke-width: 1.5; }\n"
        << "  .scree-path { fill: none; stroke: #4f46e5; stroke-width: 2.5; stroke-linecap: round; stroke-linejoin: round; }\n"
        << "  .scree-circle { fill: #4f46e5; stroke: #3730a3; stroke-width: 1.5; }\n"
        << "  .legend-box { fill: #f1f5f9; stroke: #cbd5e1; stroke-width: 1; rx: 4; }\n"
        << "  .legend-text { font-family: 'Segoe UI', Arial, sans-serif; font-size: 12px; font-weight: bold; fill: #1e293b; }\n"
        << "</style>\n</defs>\n";

    // Background
    svg << "<rect class=\"bg\" width=\"100%\" height=\"100%\" />\n";

    if (type == ChartType::MeansBarChart) {
        BarGeometry G = bar_geometry(means, width, height);
        if (!G.ok) return false;
        auto rgb = [](const int* c) { std::ostringstream s; s << "rgb(" << c[0] << "," << c[1] << "," << c[2] << ")"; return s.str(); };
        const char* font = "font-family=\"'Segoe UI', Arial, sans-serif\"";
        double k = G.k;
        if (!G.title.empty())
            svg << "<text " << font << " font-size=\"" << G.title_font << "\" font-weight=\"bold\" fill=\"#1e293b\" text-anchor=\"middle\" x=\"" << width / 2.0
                << "\" y=\"" << 14 * k + G.title_font << "\">" << escape_xml(G.title) << "</text>\n";
        for (const auto& t : G.ticks) {
            svg << "<line stroke=\"#e8ecf1\" stroke-width=\"" << k << "\" x1=\"" << G.left << "\" y1=\"" << t.y << "\" x2=\"" << G.right << "\" y2=\"" << t.y << "\" />\n";
            svg << "<line stroke=\"#464646\" stroke-width=\"" << 1.3 * k << "\" x1=\"" << G.left - 4 * k << "\" y1=\"" << t.y << "\" x2=\"" << G.left << "\" y2=\"" << t.y << "\" />\n";
            svg << "<text " << font << " font-size=\"" << G.tick_font << "\" fill=\"#1e293b\" text-anchor=\"end\" x=\"" << G.left - 7 * k
                << "\" y=\"" << t.y + G.tick_font * 0.35 << "\">" << escape_xml(t.text) << "</text>\n";
        }
        svg << "<line stroke=\"#464646\" stroke-width=\"" << 1.3 * k << "\" x1=\"" << G.left << "\" y1=\"" << G.top << "\" x2=\"" << G.left << "\" y2=\"" << G.bottom << "\" />\n";
        svg << "<line stroke=\"#464646\" stroke-width=\"" << 1.3 * k << "\" x1=\"" << G.left << "\" y1=\"" << G.bottom << "\" x2=\"" << G.right << "\" y2=\"" << G.bottom << "\" />\n";
        if (G.zero_y < G.bottom - 0.5)
            svg << "<line stroke=\"#464646\" stroke-width=\"" << 1.3 * k << "\" x1=\"" << G.left << "\" y1=\"" << G.zero_y << "\" x2=\"" << G.right << "\" y2=\"" << G.zero_y << "\" />\n";
        for (const auto& b : G.bars) {
            svg << "<rect fill=\"" << rgb(G.fill) << "\" stroke=\"" << rgb(G.stroke) << "\" stroke-width=\"" << 1.2 * k << "\" x=\"" << b.x << "\" y=\"" << b.rect_top
                << "\" width=\"" << b.w << "\" height=\"" << b.rect_h << "\" />\n";
            if (b.has_err) {
                double c = G.cap_w;
                svg << "<path fill=\"none\" stroke=\"#1e1e1e\" stroke-width=\"" << 1.4 * k << "\" d=\"M" << b.center << " " << b.err_hi_y << " V" << b.err_lo_y
                    << " M" << b.center - c << " " << b.err_hi_y << " H" << b.center + c << " M" << b.center - c << " " << b.err_lo_y << " H" << b.center + c << "\" />\n";
            }
            if (!b.annotation.empty())
                svg << "<text " << font << " font-size=\"" << G.annot_font << "\" font-weight=\"bold\" fill=\"" << rgb(G.annot_rgb) << "\" text-anchor=\"middle\" x=\"" << b.center
                    << "\" y=\"" << b.annot_y << "\">" << escape_xml(b.annotation) << "</text>\n";
            svg << "<text " << font << " font-size=\"" << G.label_font << "\" fill=\"#1e293b\" text-anchor=\"middle\" x=\"" << b.center
                << "\" y=\"" << G.bottom + 6 * k + G.label_font << "\">" << escape_xml(b.label) << "</text>\n";
        }
        if (!G.y_label.empty()) {
            double cy = (G.top + G.bottom) / 2, cx = 12 * k + G.axis_font;
            svg << "<text " << font << " font-size=\"" << G.axis_font << "\" fill=\"#1e293b\" text-anchor=\"middle\" transform=\"rotate(-90 " << cx << " " << cy
                << ")\" x=\"" << cx << "\" y=\"" << cy << "\">" << escape_xml(G.y_label) << "</text>\n";
        }
        if (!G.note.empty())
            svg << "<text " << font << " font-size=\"" << G.note_font << "\" fill=\"#1e293b\" x=\"" << G.left << "\" y=\"" << height - G.note_font * 0.9 - 4 * k << "\">"
                << escape_xml(G.note) << "</text>\n";
    } else if (type == ChartType::RegressionCurve) {
        if (x.empty() || y.empty()) return false;
        int left = 70, right = width - 40;
        int top = 60, bottom = height - 60;
        int chart_w = right - left;
        int chart_h = bottom - top;

        std::string reg_title = "Ajuste de Regressao: " + reg.model_name;
        svg << "<text class=\"chart-title\" x=\"" << (width / 2) << "\" y=\"35\">"
            << escape_xml(reg_title) << "</text>\n";

        double min_x = *std::min_element(x.begin(), x.end());
        double max_x = *std::max_element(x.begin(), x.end());
        double min_y = *std::min_element(y.begin(), y.end());
        double max_y = *std::max_element(y.begin(), y.end());

        double pad_x = (max_x - min_x) * 0.1;
        if (pad_x <= 0.0) pad_x = 1.0;
        min_x -= pad_x; max_x += pad_x;

        double pad_y = (max_y - min_y) * 0.1;
        if (pad_y <= 0.0) pad_y = 1.0;
        min_y -= pad_y; max_y += pad_y;

        auto map_x = [&](double xv) -> double {
            return left + (xv - min_x) / (max_x - min_x) * chart_w;
        };
        auto map_y = [&](double yv) -> double {
            return bottom - (yv - min_y) / (max_y - min_y) * chart_h;
        };

        int num_ticks = 5;
        for (int t = 0; t <= num_ticks; ++t) {
            double y_pos = bottom - (chart_h * (double)t) / num_ticks;
            svg << "<line class=\"grid-line\" x1=\"" << left << "\" y1=\"" << y_pos
                << "\" x2=\"" << right << "\" y2=\"" << y_pos << "\" />\n";
            double y_val = min_y + (max_y - min_y) * t / num_ticks;
            std::ostringstream oss_y;
            oss_y << std::fixed << std::setprecision(1) << y_val;
            svg << "<text class=\"tick-text\" text-anchor=\"end\" x=\"" << (left - 8)
                << "\" y=\"" << (y_pos + 4) << "\">" << oss_y.str() << "</text>\n";

            double x_pos = left + (chart_w * (double)t) / num_ticks;
            svg << "<line class=\"grid-line\" x1=\"" << x_pos << "\" y1=\"" << top
                << "\" x2=\"" << x_pos << "\" y2=\"" << bottom << "\" />\n";
            double x_val = min_x + (max_x - min_x) * t / num_ticks;
            std::ostringstream oss_x;
            oss_x << std::fixed << std::setprecision(1) << x_val;
            svg << "<text class=\"tick-text\" text-anchor=\"middle\" x=\"" << x_pos
                << "\" y=\"" << (bottom + 18) << "\">" << oss_x.str() << "</text>\n";
        }

        svg << "<line class=\"axis-line\" x1=\"" << left << "\" y1=\"" << bottom
            << "\" x2=\"" << right << "\" y2=\"" << bottom << "\" />\n";
        svg << "<line class=\"axis-line\" x1=\"" << left << "\" y1=\"" << top
            << "\" x2=\"" << left << "\" y2=\"" << bottom << "\" />\n";

        // Fitted curve path
        if (!reg.coefficients.empty()) {
            svg << "<path class=\"curve-line\" d=\"";
            int curve_steps = 150;
            const double data_x0 = *std::min_element(x.begin(), x.end()), data_x1 = *std::max_element(x.begin(), x.end());   // no extrapolation
            double step_dx = (data_x1 - data_x0) / curve_steps;
            for (int i = 0; i <= curve_steps; ++i) {
                double cur_x = data_x0 + i * step_dx;
                double cur_y = core::RegressionEngine::predict(reg, cur_x);
                double px = map_x(cur_x);
                double py = map_y(cur_y);
                svg << (i == 0 ? "M " : " L ") << std::fixed << std::setprecision(1) << px << " " << py;
            }
            svg << "\" />\n";
        }

        // Scatter points
        for (size_t i = 0; i < x.size(); ++i) {
            double px = map_x(x[i]);
            double py = map_y(y[i]);
            svg << "<circle class=\"scatter-circle\" cx=\"" << px << "\" cy=\"" << py << "\" r=\"4.5\" />\n";
        }

        // Legend box
        std::ostringstream oss_leg;
        oss_leg << reg.equation_str << "  |  R2 = " << std::fixed << std::setprecision(4) << reg.r_squared;
        svg << "<rect class=\"legend-box\" x=\"" << (left + 15) << "\" y=\"" << (top + 15)
            << "\" width=\"360\" height=\"30\" />\n";
        svg << "<text class=\"legend-text\" x=\"" << (left + 25) << "\" y=\"" << (top + 35) << "\">"
            << escape_xml(oss_leg.str()) << "</text>\n";
    } else if (type == ChartType::CorrelationHeatmap) {
        HeatGeometry G = heat_geometry(width, height);
        if (!G.ok) return false;
        double k = std::max(1.0, std::min(width / 900.0, height / 600.0));
        const char* font = "font-family=\"'Segoe UI', Arial, sans-serif\"";
        auto rgb = [](const unsigned char* c) { std::ostringstream s; s << "rgb(" << (int)c[0] << "," << (int)c[1] << "," << (int)c[2] << ")"; return s.str(); };
        svg << std::fixed << std::setprecision(2);
        svg << "<text " << font << " font-size=\"" << 14 * k << "\" font-weight=\"bold\" fill=\"#1e293b\" text-anchor=\"middle\" x=\"" << width / 2.0
            << "\" y=\"" << 34 * k << "\">" << escape_xml(G.title) << "</text>\n";
        for (const auto& c : G.cells) {
            svg << "<rect fill=\"" << rgb(c.rgb) << "\" stroke=\"#ffffff\" stroke-width=\"1\" x=\"" << c.x << "\" y=\"" << c.y << "\" width=\"" << c.s
                << "\" height=\"" << c.s << "\" />\n";
            svg << "<text " << font << " font-size=\"" << G.font << "\" fill=\"" << (c.light_text ? "#ffffff" : "#1e293b") << "\" text-anchor=\"middle\" x=\""
                << c.x + c.s / 2 << "\" y=\"" << c.y + c.s / 2 + G.font * 0.35 << "\">" << escape_xml(c.text) << "</text>\n";
        }
        double lf = 11.5 * k;
        for (const auto& L : G.rows)
            svg << "<text " << font << " font-size=\"" << lf << "\" fill=\"#1e293b\" text-anchor=\"end\" x=\"" << L.x << "\" y=\"" << L.y + lf * 0.35
                << "\">" << escape_xml(L.text) << "</text>\n";
        for (const auto& L : G.cols)
            svg << "<text " << font << " font-size=\"" << lf << "\" fill=\"#1e293b\" text-anchor=\"end\" transform=\"translate(" << L.x + lf * 0.35 << ","
                << L.y << ") rotate(-90)\">" << escape_xml(L.text) << "</text>\n";
        svg << "<defs><linearGradient id=\"heatbar\" x1=\"0\" y1=\"0\" x2=\"0\" y2=\"1\">";
        for (int q = 0; q <= 10; ++q) {
            unsigned char c[3];
            heat_color(1.0 - q * 0.2, c);
            svg << "<stop offset=\"" << q / 10.0 << "\" stop-color=\"" << rgb(c) << "\" />";
        }
        svg << "</linearGradient></defs>\n";
        svg << "<rect fill=\"url(#heatbar)\" stroke=\"#94a3b8\" stroke-width=\"1\" x=\"" << G.bar_x << "\" y=\"" << G.bar_y << "\" width=\"" << G.bar_w
            << "\" height=\"" << G.bar_h << "\" />\n";
        for (const auto& t : G.bar_ticks) {
            svg << "<line stroke=\"#94a3b8\" stroke-width=\"1\" x1=\"" << G.bar_x + G.bar_w << "\" y1=\"" << t.first << "\" x2=\"" << G.bar_x + G.bar_w + 4
                << "\" y2=\"" << t.first << "\" />\n";
            svg << "<text " << font << " font-size=\"" << lf << "\" fill=\"#1e293b\" x=\"" << G.bar_x + G.bar_w + 7 << "\" y=\"" << t.first + lf * 0.35
                << "\">" << escape_xml(t.second) << "</text>\n";
        }
        svg << "<text " << font << " font-size=\"" << lf << "\" fill=\"#1e293b\" text-anchor=\"middle\" x=\"" << G.bar_x + G.bar_w / 2 << "\" y=\""
            << G.bar_y - 8 * k << "\">r</text>\n";
        svg << "<text " << font << " font-size=\"" << 10.5 * k << "\" fill=\"#64748b\" text-anchor=\"middle\" x=\"" << width / 2.0 << "\" y=\""
            << height - 10 * k << "\">" << escape_xml(G.note) << "</text>\n";
    } else if (is_diagnostic_chart(type)) {
        ScatterSpec sp = diagnostic_spec(type);
        if (sp.x.empty() && sp.series.empty()) return false;
        ScatterFrame f = make_frame(sp, width, height);
        svg << "<text class=\"chart-title\" x=\"" << (width / 2) << "\" y=\"35\">" << escape_xml(sp.title) << "</text>\n";
        double xs = tick_step(f.xt), ys = tick_step(f.yt);
        svg << std::fixed << std::setprecision(2);
        for (double v : f.yt) {
            svg << "<line class=\"grid-line\" x1=\"" << f.left << "\" y1=\"" << f.py(v) << "\" x2=\"" << f.right << "\" y2=\"" << f.py(v) << "\" />\n";
            svg << "<text class=\"tick-text\" text-anchor=\"end\" x=\"" << (f.left - 8) << "\" y=\"" << (f.py(v) + 4) << "\">" << tick_text(v, ys) << "</text>\n";
        }
        for (double v : f.xt) {
            svg << "<line class=\"grid-line\" x1=\"" << f.px(v) << "\" y1=\"" << f.top << "\" x2=\"" << f.px(v) << "\" y2=\"" << f.bottom << "\" />\n";
            svg << "<text class=\"tick-text\" text-anchor=\"middle\" x=\"" << f.px(v) << "\" y=\"" << (f.bottom + 18) << "\">" << escape_xml(x_tick(sp, v, xs)) << "</text>\n";
        }
        svg << "<rect x=\"" << f.left << "\" y=\"" << f.top << "\" width=\"" << (f.right - f.left) << "\" height=\"" << (f.bottom - f.top)
            << "\" fill=\"none\" stroke=\"#94a3b8\" stroke-width=\"1.5\" />\n";
        for (double h : sp.hlines)
            svg << "<line x1=\"" << f.left << "\" y1=\"" << f.py(h) << "\" x2=\"" << f.right << "\" y2=\"" << f.py(h)
                << "\" stroke=\"#e11d48\" stroke-width=\"1.2\" stroke-dasharray=\"6 4\" />\n";
        double xa, ya, xb, yb;
        if (ref_segment(sp, f, xa, ya, xb, yb))
            svg << "<line x1=\"" << f.px(xa) << "\" y1=\"" << f.py(ya) << "\" x2=\"" << f.px(xb) << "\" y2=\"" << f.py(yb)
                << "\" stroke=\"#475569\" stroke-width=\"1.6\" />\n";
        for (size_t i = 0; i < sp.x.size(); ++i) {
            bool flag = i < sp.flag.size() && sp.flag[i];
            svg << "<circle cx=\"" << f.px(sp.x[i]) << "\" cy=\"" << f.py(sp.y[i]) << "\" r=\"" << (flag ? 5.5 : 4.5)
                << "\" fill=\"" << (flag ? "#e11d48" : "#0ea5e9") << "\" stroke=\"" << (flag ? "#be123c" : "#0284c7") << "\" stroke-width=\"1\" />\n";
        }
        for (size_t k = 0; k < sp.series.size(); ++k) {
            const auto& se = sp.series[k];
            const unsigned char* c = kSeriesRGB[k % 8];
            char col[16];
            snprintf(col, sizeof(col), "#%02x%02x%02x", c[0], c[1], c[2]);
            svg << "<polyline fill=\"none\" stroke=\"" << col << "\" stroke-width=\"2.2\" points=\"";
            for (size_t i = 0; i < se.x.size(); ++i) svg << (i ? " " : "") << f.px(se.x[i]) << "," << f.py(se.y[i]);
            svg << "\" />\n";
            for (size_t i = 0; i < se.x.size(); ++i) {
                double x = f.px(se.x[i]), e = i < se.err.size() ? se.err[i] : 0.0;
                if (e > 0) {
                    double y1 = f.py(se.y[i] - e), y2 = f.py(se.y[i] + e);
                    svg << "<path d=\"M" << x << " " << y1 << " L" << x << " " << y2 << " M" << x - 4 << " " << y1 << " L" << x + 4 << " " << y1
                        << " M" << x - 4 << " " << y2 << " L" << x + 4 << " " << y2 << "\" stroke=\"" << col << "\" stroke-width=\"1.3\" fill=\"none\" />\n";
                }
                svg << "<circle cx=\"" << x << "\" cy=\"" << f.py(se.y[i]) << "\" r=\"4\" fill=\"" << col << "\" />\n";
            }
        }
        for (const auto& L : legend_layout(sp, width)) {
            const unsigned char* c = kSeriesRGB[L.color];
            char col[16];
            snprintf(col, sizeof(col), "#%02x%02x%02x", c[0], c[1], c[2]);
            svg << "<line x1=\"" << L.x << "\" y1=\"" << L.y + 7 << "\" x2=\"" << L.x + 24 << "\" y2=\"" << L.y + 7 << "\" stroke=\"" << col
                << "\" stroke-width=\"2.2\" /><circle cx=\"" << L.x + 12 << "\" cy=\"" << L.y + 7 << "\" r=\"4\" fill=\"" << col << "\" />\n";
            svg << "<text class=\"tick-text\" x=\"" << L.x + 30 << "\" y=\"" << L.y + 11 << "\">" << escape_xml(L.name) << "</text>\n";
        }
        svg << "<text class=\"tick-text\" text-anchor=\"middle\" font-size=\"12\" x=\"" << (f.left + f.right) / 2 << "\" y=\"" << (f.bottom + 40)
            << "\">" << escape_xml(sp.x_label) << "</text>\n";
        svg << "<text class=\"tick-text\" text-anchor=\"middle\" font-size=\"12\" transform=\"translate(20," << (f.top + f.bottom) / 2
            << ") rotate(-90)\">" << escape_xml(sp.y_label) << "</text>\n";
        svg << "<text class=\"tick-text\" text-anchor=\"middle\" fill=\"#64748b\" x=\"" << (width / 2) << "\" y=\"" << (height - 12)
            << "\">" << escape_xml(sp.note) << "</text>\n";
    } else if (type == ChartType::PcaScreePlot) {
        if (pca.eigenvalues.empty()) return false;
        int n_comp = (int)pca.eigenvalues.size();
        int left = 70, right = width - 40;
        int top = 60, bottom = height - 60;
        int chart_w = right - left;
        int chart_h = bottom - top;

        svg << "<text class=\"chart-title\" x=\"" << (width / 2) << "\" y=\"35\">"
            << "Grafico de Sedimentacao (Scree Plot dos Autovalores)</text>\n";

        double max_ev = pca.eigenvalues[0];
        if (max_ev <= 0.0) max_ev = 1.0;
        max_ev *= 1.15;

        int num_ticks = 5;
        for (int t = 0; t <= num_ticks; ++t) {
            double y_pos = bottom - (chart_h * (double)t) / num_ticks;
            svg << "<line class=\"grid-line\" x1=\"" << left << "\" y1=\"" << y_pos
                << "\" x2=\"" << right << "\" y2=\"" << y_pos << "\" />\n";
            double val = (max_ev * t) / num_ticks;
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(2) << val;
            svg << "<text class=\"tick-text\" text-anchor=\"end\" x=\"" << (left - 8)
                << "\" y=\"" << (y_pos + 4) << "\">" << oss.str() << "</text>\n";
        }

        svg << "<line class=\"axis-line\" x1=\"" << left << "\" y1=\"" << bottom
            << "\" x2=\"" << right << "\" y2=\"" << bottom << "\" />\n";
        svg << "<line class=\"axis-line\" x1=\"" << left << "\" y1=\"" << top
            << "\" x2=\"" << left << "\" y2=\"" << bottom << "\" />\n";

        double slot_w = (double)chart_w / n_comp;
        svg << "<path class=\"scree-path\" d=\"";
        for (int i = 0; i < n_comp; ++i) {
            double px = left + slot_w * (i + 0.5);
            double py = bottom - (chart_h * (pca.eigenvalues[i] / max_ev));
            svg << (i == 0 ? "M " : " L ") << std::fixed << std::setprecision(1) << px << " " << py;
        }
        svg << "\" />\n";

        for (int i = 0; i < n_comp; ++i) {
            double px = left + slot_w * (i + 0.5);
            double py = bottom - (chart_h * (pca.eigenvalues[i] / max_ev));
            svg << "<circle class=\"scree-circle\" cx=\"" << px << "\" cy=\"" << py << "\" r=\"5\" />\n";
            svg << "<text class=\"tick-text\" text-anchor=\"middle\" x=\"" << px
                << "\" y=\"" << (bottom + 18) << "\">CP" << (i + 1) << "</text>\n";
        }
    }

    svg << "</svg>\n";

    std::ofstream out(filepath, std::ios::out | std::ios::trunc);
    if (!out.is_open()) return false;
    out << svg.str();
    return true;
}

// -----------------------------------------------------------------------------
// PDF Vector Generator Helper
// -----------------------------------------------------------------------------

class PdfWriter {
public:
    PdfWriter(double width_pt, double height_pt) : w(width_pt), h(height_pt) {}

    void set_fill_color(double r, double g, double b) {
        stream << std::fixed << std::setprecision(3)
               << (r / 255.0) << " " << (g / 255.0) << " " << (b / 255.0) << " rg\n";
    }

    void set_stroke_color(double r, double g, double b) {
        stream << std::fixed << std::setprecision(3)
               << (r / 255.0) << " " << (g / 255.0) << " " << (b / 255.0) << " RG\n";
    }

    void set_line_width(double width) {
        stream << std::fixed << std::setprecision(2) << width << " w\n";
    }

    void draw_rect(double x, double y, double rw, double rh, bool fill, bool stroke) {
        double y_pdf = h - (y + rh);
        stream << std::fixed << std::setprecision(2)
               << x << " " << y_pdf << " " << rw << " " << rh << " re ";
        if (fill && stroke) stream << "B\n";
        else if (fill) stream << "f\n";
        else if (stroke) stream << "S\n";
    }

    void draw_line(double x1, double y1, double x2, double y2) {
        stream << std::fixed << std::setprecision(2)
               << x1 << " " << (h - y1) << " m "
               << x2 << " " << (h - y2) << " l S\n";
    }

    void draw_polyline(const std::vector<std::pair<double, double>>& pts, bool close_path = false, bool fill = false, bool stroke = true) {
        if (pts.empty()) return;
        stream << std::fixed << std::setprecision(2) << pts[0].first << " " << (h - pts[0].second) << " m ";
        for (size_t i = 1; i < pts.size(); ++i) {
            stream << pts[i].first << " " << (h - pts[i].second) << " l ";
        }
        if (close_path) stream << "h ";
        if (fill && stroke) stream << "B\n";
        else if (fill) stream << "f\n";
        else if (stroke) stream << "S\n";
    }

    void draw_circle(double cx, double cy, double r, bool fill, bool stroke) {
        std::vector<std::pair<double, double>> pts;
        const int N = 20;
        for (int i = 0; i < N; ++i) {
            double angle = 2.0 * 3.141592653589793 * i / N;
            pts.push_back({cx + r * cos(angle), cy + r * sin(angle)});
        }
        draw_polyline(pts, true, fill, stroke);
    }

    void draw_text(const std::string& text, double x, double y, double font_size, bool bold = false, int align = 0) {
        size_t chars = 0;
        std::string escaped = sanitize_pdf_text(text, &chars);
        std::string font_id = bold ? "/F2" : "/F1";
        double approx_w = (double)chars * font_size * 0.52;
        double tx = x;
        if (align == 0) tx = x - approx_w / 2.0;
        else if (align == 1) tx = x - approx_w;

        double ty = h - y;
        stream << "BT " << font_id << " " << std::fixed << std::setprecision(1) << font_size << " Tf "
               << std::fixed << std::setprecision(2) << tx << " " << ty << " Td ("
               << escaped << ") Tj ET\n";
    }

    // Text rotated 90 degrees (reads bottom to top), centered at (x, y)
    void draw_text_vertical(const std::string& text, double x, double y, double font_size, bool bold = false) {
        size_t chars = 0;
        std::string escaped = sanitize_pdf_text(text, &chars);
        double approx_w = (double)chars * font_size * 0.52;
        stream << "BT " << (bold ? "/F2" : "/F1") << " " << std::fixed << std::setprecision(1) << font_size << " Tf "
               << std::setprecision(2) << "0 1 -1 0 " << x << " " << (h - y - approx_w / 2.0) << " Tm (" << escaped << ") Tj ET\n";
    }

    std::string build_pdf() {
        std::string content = stream.str();
        std::ostringstream out;
        std::vector<size_t> offsets;

        out << "%PDF-1.4\n%\xe2\xe3\xcf\xd3\n";

        auto add_obj = [&](const std::string& obj_str) {
            offsets.push_back((size_t)out.tellp());
            out << obj_str;
        };

        // 1: Catalog
        add_obj("1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>\nendobj\n");

        // 2: Pages
        add_obj("2 0 obj\n<< /Type /Pages /Kids [3 0 R] /Count 1 >>\nendobj\n");

        // 3: Page
        std::ostringstream page_obj;
        page_obj << "3 0 obj\n<< /Type /Page /Parent 2 0 R /MediaBox [0 0 "
                 << std::fixed << std::setprecision(2) << w << " " << h << "] "
                 << "/Contents 4 0 R /Resources << /Font << /F1 5 0 R /F2 6 0 R >> /ProcSet [/PDF /Text] >> >>\nendobj\n";
        add_obj(page_obj.str());

        // 4: Stream
        std::ostringstream stream_obj;
        stream_obj << "4 0 obj\n<< /Length " << content.size() << " >>\nstream\n"
                   << content << "\nendstream\nendobj\n";
        add_obj(stream_obj.str());

        // 5: Font F1 (Helvetica)
        add_obj("5 0 obj\n<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>\nendobj\n");

        // 6: Font F2 (Helvetica-Bold)
        add_obj("6 0 obj\n<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica-Bold /Encoding /WinAnsiEncoding >>\nendobj\n");

        // Xref table
        size_t xref_offset = (size_t)out.tellp();
        out << "xref\n0 7\n";
        out << "0000000000 65535 f \n";
        for (size_t off : offsets) {
            out << std::setfill('0') << std::setw(10) << off << " 00000 n \n";
        }

        // Trailer
        out << "trailer\n<< /Size 7 /Root 1 0 R >>\nstartxref\n"
            << xref_offset << "\n%%EOF\n";

        return out.str();
    }

private:
    double w, h;
    std::ostringstream stream;

    // UTF-8 -> PDF string in WinAnsiEncoding (Latin-1 accents kept, other characters become spaces)
    static std::string sanitize_pdf_text(const std::string& str, size_t* chars = nullptr) {
        std::string res;
        size_t n = 0;
        for (size_t i = 0; i < str.size(); ++i) {
            unsigned char c = (unsigned char)str[i];
            unsigned cp = c;
            if (c >= 0xC0 && c < 0xE0 && i + 1 < str.size()) { cp = ((c & 0x1F) << 6) | ((unsigned char)str[i + 1] & 0x3F); i += 1; }
            else if (c >= 0xE0 && c < 0xF0 && i + 2 < str.size()) {
                cp = ((c & 0x0F) << 12) | (((unsigned char)str[i + 1] & 0x3F) << 6) | ((unsigned char)str[i + 2] & 0x3F);
                i += 2;
                if (cp == 0x2212 || cp == 0x207B || cp == 0x2013 || cp == 0x2010) cp = '-';     // minus signs and dashes
                else cp = 0xFFFF;
            }
            else if (c >= 0xF0 && i + 3 < str.size()) { cp = 0xFFFF; i += 3; }
            ++n;
            if (cp == '(' || cp == ')' || cp == '\\') { res += '\\'; res += (char)cp; }
            else if (cp >= 32 && cp <= 126) res += (char)cp;
            else if (cp >= 0xA0 && cp <= 0xFF) {
                char o[5];
                snprintf(o, sizeof(o), "\\%03o", cp);
                res += o;
            } else res += ' ';
        }
        if (chars) *chars = n;
        return res;
    }
};

bool ChartRenderer::export_pdf(const std::string& filepath, ChartType type,
                              const std::vector<core::TreatmentMean>& means,
                              const std::vector<double>& x,
                              const std::vector<double>& y,
                              const core::RegressionResult& reg,
                              const core::PcaResult& pca,
                              int width, int height,
                              const std::string& title) {
    PdfWriter pdf((double)width, (double)height);

    // Background white
    pdf.set_fill_color(255, 255, 255);
    pdf.draw_rect(0, 0, width, height, true, false);

    if (type == ChartType::MeansBarChart) {
        BarGeometry G = bar_geometry(means, width, height);
        if (!G.ok) return false;
        double k = G.k;
        pdf.set_fill_color(30, 41, 59);
        if (!G.title.empty()) pdf.draw_text(G.title, width / 2.0, 14 * k + G.title_font, G.title_font, true, 0);
        for (const auto& t : G.ticks) {
            pdf.set_stroke_color(232, 236, 241); pdf.set_line_width(k);
            pdf.draw_line(G.left, t.y, G.right, t.y);
            pdf.set_stroke_color(70, 70, 70); pdf.set_line_width(1.3 * k);
            pdf.draw_line(G.left - 4 * k, t.y, G.left, t.y);
            pdf.set_fill_color(30, 41, 59);
            pdf.draw_text(t.text, G.left - 7 * k, t.y + G.tick_font * 0.35, G.tick_font, false, 1);
        }
        pdf.set_stroke_color(70, 70, 70); pdf.set_line_width(1.3 * k);
        pdf.draw_line(G.left, G.top, G.left, G.bottom);
        pdf.draw_line(G.left, G.bottom, G.right, G.bottom);
        if (G.zero_y < G.bottom - 0.5) pdf.draw_line(G.left, G.zero_y, G.right, G.zero_y);
        for (const auto& b : G.bars) {
            pdf.set_fill_color(G.fill[0], G.fill[1], G.fill[2]);
            pdf.set_stroke_color(G.stroke[0], G.stroke[1], G.stroke[2]);
            pdf.set_line_width(1.2 * k);
            pdf.draw_rect(b.x, b.rect_top, b.w, b.rect_h, true, true);
            if (b.has_err) {
                double c = G.cap_w;
                pdf.set_stroke_color(30, 30, 30); pdf.set_line_width(1.4 * k);
                pdf.draw_line(b.center, b.err_hi_y, b.center, b.err_lo_y);
                pdf.draw_line(b.center - c, b.err_hi_y, b.center + c, b.err_hi_y);
                pdf.draw_line(b.center - c, b.err_lo_y, b.center + c, b.err_lo_y);
            }
            if (!b.annotation.empty()) {
                pdf.set_fill_color(G.annot_rgb[0], G.annot_rgb[1], G.annot_rgb[2]);
                pdf.draw_text(b.annotation, b.center, b.annot_y, G.annot_font, true, 0);
            }
            pdf.set_fill_color(30, 41, 59);
            pdf.draw_text(b.label, b.center, G.bottom + 6 * k + G.label_font, G.label_font, false, 0);
        }
        if (!G.y_label.empty()) pdf.draw_text_vertical(G.y_label, 12 * k + G.axis_font, (G.top + G.bottom) / 2, G.axis_font);
        if (!G.note.empty()) pdf.draw_text(G.note, G.left, height - G.note_font * 0.9 - 4 * k, G.note_font, false, 2);
    } else if (type == ChartType::RegressionCurve) {
        if (x.empty() || y.empty()) return false;
        int left = 70, right = width - 40;
        int top = 60, bottom = height - 60;
        int chart_w = right - left;
        int chart_h = bottom - top;

        std::string reg_title = "Ajuste de Regressao: " + reg.model_name;
        pdf.set_fill_color(30, 41, 59);
        pdf.draw_text(reg_title, width / 2.0, 35, 14, true, 0);

        double min_x = *std::min_element(x.begin(), x.end());
        double max_x = *std::max_element(x.begin(), x.end());
        double min_y = *std::min_element(y.begin(), y.end());
        double max_y = *std::max_element(y.begin(), y.end());

        double pad_x = (max_x - min_x) * 0.1;
        if (pad_x <= 0.0) pad_x = 1.0;
        min_x -= pad_x; max_x += pad_x;

        double pad_y = (max_y - min_y) * 0.1;
        if (pad_y <= 0.0) pad_y = 1.0;
        min_y -= pad_y; max_y += pad_y;

        auto map_x = [&](double xv) -> double {
            return left + (xv - min_x) / (max_x - min_x) * chart_w;
        };
        auto map_y = [&](double yv) -> double {
            return bottom - (yv - min_y) / (max_y - min_y) * chart_h;
        };

        int num_ticks = 5;
        for (int t = 0; t <= num_ticks; ++t) {
            double y_pos = bottom - (chart_h * (double)t) / num_ticks;
            pdf.set_stroke_color(226, 232, 240);
            pdf.set_line_width(1.0);
            pdf.draw_line(left, y_pos, right, y_pos);

            double y_val = min_y + (max_y - min_y) * t / num_ticks;
            std::ostringstream oss_y;
            oss_y << std::fixed << std::setprecision(1) << y_val;
            pdf.set_fill_color(30, 41, 59);
            pdf.draw_text(oss_y.str(), left - 8, y_pos - 4, 11, false, 1);

            double x_pos = left + (chart_w * (double)t) / num_ticks;
            pdf.set_stroke_color(226, 232, 240);
            pdf.set_line_width(1.0);
            pdf.draw_line(x_pos, top, x_pos, bottom);

            double x_val = min_x + (max_x - min_x) * t / num_ticks;
            std::ostringstream oss_x;
            oss_x << std::fixed << std::setprecision(1) << x_val;
            pdf.set_fill_color(30, 41, 59);
            pdf.draw_text(oss_x.str(), x_pos, bottom + 18, 11, false, 0);
        }

        pdf.set_stroke_color(148, 163, 184);
        pdf.set_line_width(1.5);
        pdf.draw_line(left, bottom, right, bottom);
        pdf.draw_line(left, top, left, bottom);

        // Fitted curve
        if (!reg.coefficients.empty()) {
            std::vector<std::pair<double, double>> pts;
            int curve_steps = 150;
            const double data_x0 = *std::min_element(x.begin(), x.end()), data_x1 = *std::max_element(x.begin(), x.end());   // no extrapolation
            double step_dx = (data_x1 - data_x0) / curve_steps;
            for (int i = 0; i <= curve_steps; ++i) {
                double cur_x = data_x0 + i * step_dx;
                double cur_y = core::RegressionEngine::predict(reg, cur_x);
                pts.push_back({map_x(cur_x), map_y(cur_y)});
            }
            pdf.set_stroke_color(225, 29, 72);
            pdf.set_line_width(2.5);
            pdf.draw_polyline(pts, false, false, true);
        }

        // Scatter points
        pdf.set_fill_color(14, 165, 233);
        pdf.set_stroke_color(2, 132, 199);
        pdf.set_line_width(1.5);
        for (size_t i = 0; i < x.size(); ++i) {
            pdf.draw_circle(map_x(x[i]), map_y(y[i]), 4.5, true, true);
        }

        // Legend box
        pdf.set_fill_color(241, 245, 249);
        pdf.set_stroke_color(203, 213, 225);
        pdf.set_line_width(1.0);
        pdf.draw_rect(left + 15, top + 15, 360, 30, true, true);

        std::ostringstream oss_leg;
        oss_leg << reg.equation_str << "  |  R2 = " << std::fixed << std::setprecision(4) << reg.r_squared;
        pdf.set_fill_color(30, 41, 59);
        pdf.draw_text(oss_leg.str(), left + 25, top + 34, 12, true, -1);
    } else if (type == ChartType::CorrelationHeatmap) {
        HeatGeometry G = heat_geometry(width, height);
        if (!G.ok) return false;
        double k = std::max(1.0, std::min(width / 900.0, height / 600.0));
        pdf.set_fill_color(30, 41, 59);
        pdf.draw_text(G.title, width / 2.0, 34 * k, 14 * k, true, 0);
        pdf.set_stroke_color(255, 255, 255);
        pdf.set_line_width(1.0);
        for (const auto& c : G.cells) {
            pdf.set_fill_color(c.rgb[0], c.rgb[1], c.rgb[2]);
            pdf.draw_rect(c.x, c.y, c.s, c.s, true, true);
            if (c.light_text) pdf.set_fill_color(255, 255, 255); else pdf.set_fill_color(30, 41, 59);
            pdf.draw_text(c.text, c.x + c.s / 2, c.y + c.s / 2 + G.font * 0.35, G.font, false, 0);
        }
        double lf = 11.5 * k;
        pdf.set_fill_color(30, 41, 59);
        // Helvetica is wider than the 0.52 em the writer assumes: anchor labels by their start with a generous width
        for (const auto& L : G.rows) pdf.draw_text(L.text, L.x - utf8_len(L.text) * lf * 0.60, L.y + lf * 0.35, lf, false, -1);
        for (const auto& L : G.cols) {
            double start = L.y + utf8_len(L.text) * lf * 0.60;            // baseline start (bottom of the vertical text)
            double w_assumed = utf8_len(L.text) * lf * 0.52;               // draw_text_vertical centres with this width
            pdf.draw_text_vertical(L.text, L.x + lf * 0.35, start - w_assumed / 2.0, lf, false);
        }
        const int steps = 60;
        for (int q = 0; q < steps; ++q) {
            unsigned char c[3];
            heat_color(1.0 - 2.0 * (q + 0.5) / steps, c);
            pdf.set_fill_color(c[0], c[1], c[2]);
            pdf.draw_rect(G.bar_x, G.bar_y + G.bar_h * q / steps, G.bar_w, G.bar_h / steps + 0.5, true, false);
        }
        pdf.set_stroke_color(148, 163, 184);
        pdf.draw_rect(G.bar_x, G.bar_y, G.bar_w, G.bar_h, false, true);
        pdf.set_fill_color(30, 41, 59);
        for (const auto& t : G.bar_ticks) {
            pdf.draw_line(G.bar_x + G.bar_w, t.first, G.bar_x + G.bar_w + 4, t.first);
            pdf.draw_text(t.second, G.bar_x + G.bar_w + 7, t.first + lf * 0.35, lf, false, -1);
        }
        pdf.draw_text("r", G.bar_x + G.bar_w / 2, G.bar_y - 8 * k, lf, false, 0);
        pdf.set_fill_color(100, 116, 139);
        pdf.draw_text(G.note, width / 2.0, height - 10 * k, 10.5 * k, false, 0);
    } else if (is_diagnostic_chart(type)) {
        ScatterSpec sp = diagnostic_spec(type);
        if (sp.x.empty() && sp.series.empty()) return false;
        ScatterFrame f = make_frame(sp, width, height);
        pdf.set_fill_color(30, 41, 59);
        pdf.draw_text(sp.title, width / 2.0, 35, 14, true, 0);
        double xs = tick_step(f.xt), ys = tick_step(f.yt);
        pdf.set_line_width(1.0);
        for (double v : f.yt) {
            pdf.set_stroke_color(226, 232, 240);
            pdf.draw_line(f.left, f.py(v), f.right, f.py(v));
            pdf.draw_text(tick_text(v, ys), f.left - 8, f.py(v) - 4, 11, false, 1);
        }
        for (double v : f.xt) {
            pdf.set_stroke_color(226, 232, 240);
            pdf.draw_line(f.px(v), f.top, f.px(v), f.bottom);
            pdf.draw_text(x_tick(sp, v, xs), f.px(v), f.bottom + 16, 11, false, 0);
        }
        pdf.set_stroke_color(148, 163, 184);
        pdf.set_line_width(1.5);
        pdf.draw_rect(f.left, f.top, f.right - f.left, f.bottom - f.top, false, true);
        pdf.set_stroke_color(225, 29, 72);
        pdf.set_line_width(1.0);
        for (double h : sp.hlines) {
            // dashed guide line drawn as short segments
            for (double x = f.left; x < f.right; x += 10.0) pdf.draw_line(x, f.py(h), std::min(x + 6.0, f.right), f.py(h));
        }
        double xa, ya, xb, yb;
        if (ref_segment(sp, f, xa, ya, xb, yb)) {
            pdf.set_stroke_color(71, 85, 105);
            pdf.set_line_width(1.6);
            pdf.draw_line(f.px(xa), f.py(ya), f.px(xb), f.py(yb));
        }
        pdf.set_line_width(1.0);
        for (size_t i = 0; i < sp.x.size(); ++i) {
            bool flag = i < sp.flag.size() && sp.flag[i];
            if (flag) { pdf.set_fill_color(225, 29, 72); pdf.set_stroke_color(190, 18, 60); }
            else { pdf.set_fill_color(14, 165, 233); pdf.set_stroke_color(2, 132, 199); }
            pdf.draw_circle(f.px(sp.x[i]), f.py(sp.y[i]), flag ? 5.5 : 4.5, true, true);
        }
        for (size_t k = 0; k < sp.series.size(); ++k) {
            const auto& se = sp.series[k];
            const unsigned char* c = kSeriesRGB[k % 8];
            pdf.set_stroke_color(c[0], c[1], c[2]);
            pdf.set_fill_color(c[0], c[1], c[2]);
            pdf.set_line_width(2.2);
            std::vector<std::pair<double, double>> pts;
            for (size_t i = 0; i < se.x.size(); ++i) pts.push_back({ f.px(se.x[i]), f.py(se.y[i]) });
            pdf.draw_polyline(pts, false, false, true);
            pdf.set_line_width(1.3);
            for (size_t i = 0; i < se.x.size(); ++i) {
                double x = f.px(se.x[i]), e = i < se.err.size() ? se.err[i] : 0.0;
                if (e > 0) {
                    double y1 = f.py(se.y[i] - e), y2 = f.py(se.y[i] + e);
                    pdf.draw_line(x, y1, x, y2);
                    pdf.draw_line(x - 4, y1, x + 4, y1);
                    pdf.draw_line(x - 4, y2, x + 4, y2);
                }
                pdf.draw_circle(x, f.py(se.y[i]), 4.0, true, false);
            }
        }
        for (const auto& L : legend_layout(sp, width)) {
            const unsigned char* c = kSeriesRGB[L.color];
            pdf.set_stroke_color(c[0], c[1], c[2]);
            pdf.set_fill_color(c[0], c[1], c[2]);
            pdf.set_line_width(2.2);
            pdf.draw_line(L.x, L.y + 7, L.x + 24, L.y + 7);
            pdf.draw_circle(L.x + 12, L.y + 7, 4.0, true, false);
            pdf.set_fill_color(30, 41, 59);
            pdf.draw_text(L.name, L.x + 30, L.y + 11, 11, false, -1);
        }
        pdf.set_fill_color(30, 41, 59);
        pdf.draw_text(sp.x_label, (f.left + f.right) / 2.0, f.bottom + 36, 12, false, 0);
        pdf.draw_text(sp.y_label, f.left, f.top - 10, 11, false, -1);
        pdf.set_fill_color(100, 116, 139);
        pdf.draw_text(sp.note, width / 2.0, height - 14, 10, false, 0);
    } else if (type == ChartType::PcaScreePlot) {
        if (pca.eigenvalues.empty()) return false;
        int n_comp = (int)pca.eigenvalues.size();
        int left = 70, right = width - 40;
        int top = 60, bottom = height - 60;
        int chart_w = right - left;
        int chart_h = bottom - top;

        pdf.set_fill_color(30, 41, 59);
        pdf.draw_text("Grafico de Sedimentacao (Scree Plot dos Autovalores)", width / 2.0, 35, 14, true, 0);

        double max_ev = pca.eigenvalues[0];
        if (max_ev <= 0.0) max_ev = 1.0;
        max_ev *= 1.15;

        int num_ticks = 5;
        for (int t = 0; t <= num_ticks; ++t) {
            double y_pos = bottom - (chart_h * (double)t) / num_ticks;
            pdf.set_stroke_color(226, 232, 240);
            pdf.set_line_width(1.0);
            pdf.draw_line(left, y_pos, right, y_pos);

            double val = (max_ev * t) / num_ticks;
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(2) << val;
            pdf.set_fill_color(30, 41, 59);
            pdf.draw_text(oss.str(), left - 8, y_pos - 4, 11, false, 1);
        }

        pdf.set_stroke_color(148, 163, 184);
        pdf.set_line_width(1.5);
        pdf.draw_line(left, bottom, right, bottom);
        pdf.draw_line(left, top, left, bottom);

        double slot_w = (double)chart_w / n_comp;
        std::vector<std::pair<double, double>> pts;
        for (int i = 0; i < n_comp; ++i) {
            double px = left + slot_w * (i + 0.5);
            double py = bottom - (chart_h * (pca.eigenvalues[i] / max_ev));
            pts.push_back({px, py});
        }

        pdf.set_stroke_color(79, 70, 229);
        pdf.set_line_width(2.5);
        pdf.draw_polyline(pts, false, false, true);

        pdf.set_fill_color(79, 70, 229);
        pdf.set_stroke_color(55, 48, 163);
        pdf.set_line_width(1.5);
        for (int i = 0; i < n_comp; ++i) {
            pdf.draw_circle(pts[i].first, pts[i].second, 5.0, true, true);
            pdf.set_fill_color(30, 41, 59);
            pdf.draw_text("CP" + std::to_string(i + 1), pts[i].first, bottom + 18, 11, false, 0);
            pdf.set_fill_color(79, 70, 229);
        }
    }

    std::string pdf_data = pdf.build_pdf();
    std::ofstream out(filepath, std::ios::out | std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return false;
    out.write(pdf_data.data(), pdf_data.size());
    return true;
}

// -----------------------------------------------------------------------------
// Unified Export Dispatcher
// -----------------------------------------------------------------------------

bool ChartRenderer::export_chart_to_file(const std::string& filepath, ChartExportFormat format,
                                         ChartType type,
                                         const std::vector<core::TreatmentMean>& means,
                                         const std::vector<double>& x,
                                         const std::vector<double>& y,
                                         const core::RegressionResult& reg,
                                         const core::PcaResult& pca,
                                         int width, int height,
                                         const std::string& custom_title) {
    switch (format) {
        case ChartExportFormat::PNG:
            return export_png(filepath, type, means, x, y, reg, pca, width, height, custom_title);
        case ChartExportFormat::JPEG:
            return export_jpeg(filepath, type, means, x, y, reg, pca, width, height, 95, custom_title);
        case ChartExportFormat::SVG:
            return export_svg(filepath, type, means, x, y, reg, pca, width, height, custom_title);
        case ChartExportFormat::PDF:
            return export_pdf(filepath, type, means, x, y, reg, pca, width, height, custom_title);
    }
    return false;
}

} // namespace ui
} // namespace datavance
