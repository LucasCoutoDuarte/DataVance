#include "../core/i18n.h"
#include "file_io.h"
#include "rio.h"
#include <fstream>
#include <sstream>
#include <cmath>
#include <algorithm>
#include <limits>
#include <cctype>

namespace datavance {
namespace data {

static std::string trim_cell(std::string s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '"')) s.erase(s.begin());
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n' || s.back() == '"')) s.pop_back();
    return s;
}

double FileIO::parse_number(const std::string& raw, bool* ok) {
    const double NA = std::numeric_limits<double>::quiet_NaN();
    std::string s = trim_cell(raw);
    if (ok) *ok = false;
    if (s.empty() || s == "NA" || s == "na" || s == "NaN" || s == "nan" || s == "." || s == "-" || s == "NULL") return NA;
    size_t last_dot = s.rfind('.');
    size_t last_comma = s.rfind(',');
    if (last_dot != std::string::npos && last_comma != std::string::npos) {
        char thousands = (last_comma > last_dot) ? '.' : ',';
        s.erase(std::remove(s.begin(), s.end(), thousands), s.end());
        std::replace(s.begin(), s.end(), ',', '.');
    } else if (last_comma != std::string::npos) {
        if (std::count(s.begin(), s.end(), ',') != 1) return NA;
        std::replace(s.begin(), s.end(), ',', '.');
    }
    try {
        size_t idx = 0;
        double v = std::stod(s, &idx);
        if (idx != s.size() || !std::isfinite(v)) return NA;
        if (ok) *ok = true;
        return v;
    } catch (...) {
        return NA;
    }
}

static bool is_missing_token(const std::string& raw) {
    std::string s = trim_cell(raw);
    return s.empty() || s == "NA" || s == "na" || s == "NaN" || s == "nan" || s == "." || s == "-" || s == "NULL";
}

std::vector<double> FileIO::load_txt_data(const std::string& filepath) {
    std::vector<double> res;
    std::ifstream file(filepath);
    if (!file.is_open()) return res;

    std::string line;
    while (std::getline(file, line)) {
        // Strip comments or whitespace
        while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.erase(line.begin());
        while (!line.empty() && (line.back() == ' ' || line.back() == '\t' || line.back() == '\r')) line.pop_back();
        if (line.empty()) continue;

        bool ok = false;
        double v = parse_number(line, &ok);
        if (ok) res.push_back(v);
    }
    return res;
}

DataMatrix FileIO::load_table_file(const std::string& filepath, char delimiter) {
    rio::RioImportOptions opts;
    opts.delimiter = delimiter;
    auto ds = rio::Rio::import_data(filepath, opts);
    DataMatrix mat = ds.to_data_matrix();
    mat.source_path = filepath;
    mat.detected_format = tr(ds.info.format_name.c_str());
    mat.detected_extension = ds.info.input;
    mat.raw_cells = ds.raw_cells;
    return mat;
}

DataMatrix FileIO::parse_clipboard_text(const std::string& text) {
    return parse_table_text(text);
}

DataMatrix FileIO::parse_table_text(const std::string& text) {
    DataMatrix mat;
    std::vector<std::string> lines;
    {
        std::istringstream stream(text);
        std::string line;
        while (std::getline(stream, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::string t = trim_cell(line);
            if (t.empty() || t[0] == '#') continue;
            lines.push_back(line);
        }
    }
    if (lines.empty()) return mat;

    // Delimiter: tab > semicolon > comma (only when it cannot be a decimal comma) > whitespace.
    bool has_tab = false, has_semi = false, has_dot = false, has_comma_space = false;
    bool all_lines_one_comma = true;
    for (const auto& l : lines) {
        if (l.find('\t') != std::string::npos) has_tab = true;
        if (l.find(';') != std::string::npos) has_semi = true;
        if (l.find('.') != std::string::npos) has_dot = true;
        if (l.find(", ") != std::string::npos) has_comma_space = true;
        if (std::count(l.begin(), l.end(), ',') > 1) all_lines_one_comma = false;
    }
    bool all_commas_between_digits = true, has_inner_space = false;
    for (const auto& l : lines) {
        for (size_t i = 0; i < l.size(); ++i) {
            if (l[i] == ',') {
                bool d1 = i > 0 && std::isdigit((unsigned char)l[i - 1]);
                bool d2 = i + 1 < l.size() && std::isdigit((unsigned char)l[i + 1]);
                if (!(d1 && d2)) all_commas_between_digits = false;
            }
        }
        std::string t = trim_cell(l);
        if (t.find(' ') != std::string::npos) has_inner_space = true;
    }
    // Dots used only as pt-BR thousands separators ("1.234,56") do not imply a dot decimal
    if (has_dot && all_commas_between_digits) {
        bool only_thousands = true;
        for (const auto& l : lines) {
            for (size_t i = 0; i < l.size(); ++i) {
                if (l[i] != '.') continue;
                bool ok = i > 0 && std::isdigit((unsigned char)l[i - 1]) && i + 3 < l.size() + 1;
                for (size_t k = 1; ok && k <= 3; ++k) ok = (i + k < l.size()) && std::isdigit((unsigned char)l[i + k]);
                if (ok && i + 4 < l.size()) ok = (l[i + 4] == ',' || l[i + 4] == '.' || l[i + 4] == ' ');
                if (!ok) { only_thousands = false; break; }
            }
            if (!only_thousands) break;
        }
        if (only_thousands) has_dot = false;
    }
    char delim = ' ';
    if (has_tab) delim = '\t';
    else if (has_semi) delim = ';';
    else if (text.find(',') != std::string::npos) {
        if (has_dot || has_comma_space || !all_commas_between_digits) delim = ',';
        else if (has_inner_space || all_lines_one_comma) delim = ' ';   // "12,5 13,1" or "12,5": decimal comma
        else delim = ',';                                              // "1,2,3": comma-separated integers
    }
    // A single comma per line (e.g. "12,5") is treated as a decimal comma: pt-BR default.

    std::vector<std::vector<std::string>> raw_cells;
    for (const auto& line : lines) {
        std::vector<std::string> row;
        if (delim == ' ') {
            std::istringstream ls(line);
            std::string tok;
            while (ls >> tok) row.push_back(trim_cell(tok));
        } else {
            std::istringstream ls(line);
            std::string tok;
            while (std::getline(ls, tok, delim)) row.push_back(trim_cell(tok));
            if (!line.empty() && line.back() == delim) row.push_back("");
        }
        if (!row.empty()) raw_cells.push_back(row);
    }
    if (raw_cells.empty()) return mat;

    // Header: the first row has a text token in a column whose other cells are
    // numeric ("Trat Valor" over "T1 35"), or the whole first row is text.
    // A label column without header ("T1 35" / "T1 19") is not taken as a header.
    auto is_num = [](const std::string& t) { bool ok = false; parse_number(t, &ok); return ok; };
    bool has_header = false;
    bool all_text = !raw_cells[0].empty();
    for (size_t c = 0; c < raw_cells[0].size(); ++c) {
        const std::string& token = raw_cells[0][c];
        bool text0 = !is_num(token) && !is_missing_token(token);
        if (!text0) { all_text = false; continue; }
        for (size_t r = 1; r < raw_cells.size(); ++r) {
            if (c < raw_cells[r].size() && is_num(raw_cells[r][c])) { has_header = true; break; }
        }
        if (has_header) break;
    }
    if (!has_header && all_text && raw_cells.size() > 1) has_header = true;

    int start_row = has_header ? 1 : 0;
    int max_cols = 0;
    for (const auto& r : raw_cells) max_cols = std::max(max_cols, (int)r.size());

    mat.cols = max_cols;
    mat.col_names.resize(max_cols);
    for (int c = 0; c < max_cols; ++c) {
        if (has_header && c < (int)raw_cells[0].size() && !raw_cells[0][c].empty()) mat.col_names[c] = raw_cells[0][c];
        else mat.col_names[c] = tr("dat.col") + std::to_string(c + 1);
    }

    for (size_t r = start_row; r < raw_cells.size(); ++r) {
        std::vector<double> row_vals(max_cols, std::numeric_limits<double>::quiet_NaN());
        std::vector<std::string> row_raw(max_cols, "");
        for (size_t c = 0; c < raw_cells[r].size(); ++c) {
            row_vals[c] = parse_number(raw_cells[r][c]);
            row_raw[c] = raw_cells[r][c];
        }
        mat.values.push_back(row_vals);
        mat.raw_cells.push_back(row_raw);
    }
    mat.rows = (int)mat.values.size();
    return mat;
}

bool FileIO::save_text_file(const std::string& filepath, const std::string& content) {
    std::ofstream file(filepath);
    if (!file.is_open()) return false;
    file << content;
    return true;
}

bool FileIO::save_csv(const std::string& filepath, const DataMatrix& matrix, char delimiter) {
    std::ofstream file(filepath);
    if (!file.is_open()) return false;

    // Header
    for (int c = 0; c < matrix.cols; ++c) {
        file << matrix.col_names[c];
        if (c + 1 < matrix.cols) file << delimiter;
    }
    file << "\n";

    // Values
    for (int r = 0; r < matrix.rows; ++r) {
        for (int c = 0; c < matrix.cols; ++c) {
            if (std::isfinite(matrix.values[r][c])) file << matrix.values[r][c];
            else file << "NA";
            if (c + 1 < matrix.cols) file << delimiter;
        }
        file << "\n";
    }
    return true;
}

bool FileIO::export_html_report(const std::string& filepath, const std::string& title, const std::string& text_content) {
    std::ofstream file(filepath);
    if (!file.is_open()) return false;

    file << "<!DOCTYPE html>\n<html lang=\"" << i18n::language_code(i18n::get_language()) << "\">\n<head>\n";
    file << "<meta charset=\"UTF-8\">\n";
    auto esc = [](const std::string& in) {
        std::string o;
        for (char c : in) {
            if (c == '&') o += "&amp;";
            else if (c == '<') o += "&lt;";
            else if (c == '>') o += "&gt;";
            else o += c;
        }
        return o;
    };
    file << "<title>" << esc(title) << " - DataVance</title>\n";
    file << "<style>\n";
    file << "body { font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif; margin: 30px; background-color: #f7f9fc; color: #1e293b; }\n";
    file << ".container { max-width: 900px; margin: auto; background: white; padding: 30px; border-radius: 8px; box-shadow: 0 4px 12px rgba(0,0,0,0.08); }\n";
    file << "h1 { color: #0284c7; border-bottom: 2px solid #e2e8f0; padding-bottom: 10px; font-size: 24px; }\n";
    file << "pre { font-family: 'Consolas', 'Courier New', monospace; font-size: 13px; background: #0f172a; color: #f8fafc; padding: 20px; border-radius: 6px; overflow-x: auto; line-height: 1.45; }\n";
    file << ".footer { margin-top: 20px; font-size: 12px; color: #64748b; text-align: center; border-top: 1px solid #e2e8f0; padding-top: 10px; }\n";
    file << "</style>\n</head>\n<body>\n";
    file << "<div class=\"container\">\n";
    file << tr("dat.h1_datavance_relatorio_estatistico_h1");
    file << "<pre>" << esc(text_content) << "</pre>\n";
    file << tr("dat.div_class_footer_gerado_por_datavance");
    file << "</div>\n</body>\n</html>\n";

    return true;
}

std::vector<double> FileIO::apply_transformation(const std::vector<double>& input, DataTransformation transform) {
    std::vector<double> res = input;
    for (double& v : res) {
        switch (transform) {
            case DataTransformation::None:
                break;
            case DataTransformation::Sqrt:
                v = (v >= 0.0) ? std::sqrt(v) : std::numeric_limits<double>::quiet_NaN();
                break;
            case DataTransformation::SqrtPlusHalf:
                v = (v >= -0.5) ? std::sqrt(v + 0.5) : std::numeric_limits<double>::quiet_NaN();
                break;
            case DataTransformation::Log10:
                v = (v > 0.0) ? std::log10(v) : std::numeric_limits<double>::quiet_NaN();
                break;
            case DataTransformation::Log10PlusOne:
                v = (v > -1.0) ? std::log10(v + 1.0) : std::numeric_limits<double>::quiet_NaN();
                break;
            case DataTransformation::NaturalLog:
                v = (v > 0.0) ? std::log(v) : std::numeric_limits<double>::quiet_NaN();
                break;
            case DataTransformation::ArcSinSqrtPerc: {
                double frac = v / 100.0;
                if (frac < 0.0 || frac > 1.0) { v = std::numeric_limits<double>::quiet_NaN(); break; }
                // Radians or degrees (in agronomy often in degrees: arcsin(sqrt(p)) * 180 / PI)
                v = std::asin(std::sqrt(frac)) * (180.0 / 3.14159265358979323846);
                break;
            }
            case DataTransformation::Inverse:
                v = (v != 0.0) ? (1.0 / v) : std::numeric_limits<double>::quiet_NaN();
                break;
            case DataTransformation::Square:
                v = v * v;
                break;
            case DataTransformation::InverseSqrt:
                v = (v > 0.0) ? (1.0 / std::sqrt(v)) : std::numeric_limits<double>::quiet_NaN();
                break;
        }
    }
    return res;
}

std::string FileIO::transformation_name(DataTransformation transform) {
    switch (transform) {
        case DataTransformation::None: return tr("dat.nenhuma_dados_originais");
        case DataTransformation::Sqrt: return tr("dat.raiz_quadrada_sqrt_x");
        case DataTransformation::SqrtPlusHalf: return tr("dat.raiz_quadrada_com_constante_sqrt_x_0_5");
        case DataTransformation::Log10: return tr("dat.logaritmo_na_base_10_log10_x");
        case DataTransformation::Log10PlusOne: return tr("dat.logaritmo_com_constante_log10_x_1");
        case DataTransformation::NaturalLog: return tr("dat.logaritmo_natural_ln_x");
        case DataTransformation::ArcSinSqrtPerc: return tr("dat.arco_seno_da_raiz_de_arcsin_sqrt_x_100_em");
        case DataTransformation::Inverse: return tr("dat.inversa_1_x");
        case DataTransformation::Square: return tr("dat.quadratica_x_2");
        case DataTransformation::InverseSqrt: return tr("dat.inversa_da_raiz_1_sqrt_x");
    }
    return tr("dat.nenhuma");
}

} // namespace data
} // namespace datavance
