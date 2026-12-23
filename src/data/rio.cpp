#include "rio.h"
#include <limits>
#include <cmath>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <windows.h>
#include <wininet.h>

namespace datavance {
namespace data {
namespace rio {

// Helper: Trim whitespace and surrounding quotes
template <typename Stream>
static void write_value(Stream& f, double v) {
    if (std::isfinite(v)) f << v;
    else f << "NA";
}

static std::string trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\r\n\"");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\r\n\"");
    return str.substr(first, (last - first + 1));
}

static std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}

static std::string format_bytes(size_t bytes) {
    std::ostringstream oss;
    if (bytes < 1024) {
        oss << bytes << " B";
    } else if (bytes < 1024 * 1024) {
        oss << std::fixed << std::setprecision(1) << (bytes / 1024.0) << " KB";
    } else {
        oss << std::fixed << std::setprecision(2) << (bytes / (1024.0 * 1024.0)) << " MB";
    }
    return oss.str();
}

// -------------------------------------------------------------
// 1. Format Detection and Information (rio::get_ext, rio::get_info)
// -------------------------------------------------------------

std::string Rio::get_ext(const std::string& file_path_or_url) {
    std::string s = to_lower(file_path_or_url);
    if (s == "clipboard") return "clipboard";
    if (s.rfind("http://", 0) == 0 || s.rfind("https://", 0) == 0) {
        // Check if google sheets
        if (s.find("docs.google.com/spreadsheets") != std::string::npos) {
            return "gsheet";
        }
        // Extract extension from URL if present
        size_t qmark = s.find('?');
        std::string base = (qmark != std::string::npos) ? s.substr(0, qmark) : s;
        size_t dot = base.find_last_of('.');
        if (dot != std::string::npos && dot + 1 < base.size()) {
            return base.substr(dot + 1);
        }
        return "url";
    }

    // Local file path
    size_t dot = s.find_last_of('.');
    if (dot == std::string::npos) return "";
    std::string ext = s.substr(dot + 1);

    // Check for double extension like .csv.zip, .csv.gz
    size_t prev_dot = s.find_last_of('.', dot - 1);
    if (prev_dot != std::string::npos) {
        std::string sub = s.substr(prev_dot + 1);
        if (sub == "csv.zip" || sub == "csv.gz" || sub == "tsv.zip" || sub == "xlsx.zip") {
            return sub;
        }
    }
    return ext;
}

RioFileInfo Rio::get_info(const std::string& file_path_or_url) {
    RioFileInfo info;
    info.file = file_path_or_url;
    std::string ext = get_ext(file_path_or_url);
    info.input = ext.empty() ? "" : ("." + ext);

    std::string lower_path = to_lower(file_path_or_url);
    info.is_url = (lower_path.rfind("http://", 0) == 0 || lower_path.rfind("https://", 0) == 0);
    info.is_clipboard = (lower_path == "clipboard");

    // Check file size if it is a local file
    if (!info.is_url && !info.is_clipboard) {
        std::ifstream f(file_path_or_url, std::ios::binary | std::ios::ate);
        if (f.is_open()) {
            info.file_size_bytes = (size_t)f.tellg();
            info.file_size_formatted = format_bytes(info.file_size_bytes);
            f.close();
        }
    }

    // Default configuration
    info.type = FormatType::Import;
    info.type_str = "import";

    if (ext == "clipboard") {
        info.format = "clipboard";
        info.format_name = "Area de Transferencia (Windows Clipboard)";
        info.import_function = "utils::read.table() / rio::import('clipboard')";
        info.export_function = "utils::write.table() / clipr::write_clip()";
    } else if (ext == "gsheet" || ext == "url") {
        info.format = "url";
        info.format_name = "Base de Dados Web / Google Sheets (HTTPS)";
        info.import_function = "curl::curl() / rio::import(url)";
        info.export_function = "rio::export()";
    } else if (ext == "csv") {
        info.format = "csv";
        info.format_name = "Comma-Separated Values (.csv)";
        info.import_function = "data.table::fread()";
        info.export_function = "data.table::fwrite()";
    } else if (ext == "tsv" || ext == "tab") {
        info.format = "tsv";
        info.format_name = "Tab-Separated Values (.tsv)";
        info.import_function = "data.table::fread()";
        info.export_function = "data.table::fwrite()";
    } else if (ext == "psv") {
        info.format = "psv";
        info.format_name = "Pipe-Separated Values (.psv)";
        info.import_function = "data.table::fread()";
        info.export_function = "data.table::fwrite()";
    } else if (ext == "fwf" || ext == "txt" || ext == "dat") {
        info.format = "fwf";
        info.format_name = "Fixed-Width / Delimited Text (.txt, .fwf, .dat)";
        info.import_function = "utils::read.fwf() / data.table::fread()";
        info.export_function = "utils::write.table()";
    } else if (ext == "json") {
        info.format = "json";
        info.format_name = "JavaScript Object Notation (.json)";
        info.import_function = "jsonlite::fromJSON()";
        info.export_function = "jsonlite::toJSON()";
    } else if (ext == "xml") {
        info.format = "xml";
        info.format_name = "Extensible Markup Language (.xml)";
        info.import_function = "xml2::read_xml()";
        info.export_function = "xml2::write_xml()";
    } else if (ext == "html" || ext == "htm") {
        info.format = "html";
        info.format_name = "Tabela de Documento HTML (.html)";
        info.import_function = "xml2::read_html()";
        info.export_function = "xml2::write_xml()";
    } else if (ext == "yaml" || ext == "yml") {
        info.format = "yaml";
        info.format_name = "YAML Data Records (.yaml, .yml)";
        info.import_function = "yaml::yaml.load()";
        info.export_function = "yaml::write_yaml()";
    } else if (ext == "dbf") {
        info.format = "dbf";
        info.format_name = "dBASE / XBase Database File (.dbf)";
        info.import_function = "foreign::read.dbf()";
        info.export_function = "foreign::write.dbf()";
    } else if (ext == "arff") {
        info.format = "arff";
        info.format_name = "Weka Attribute-Relation File Format (.arff)";
        info.import_function = "foreign::read.arff()";
        info.export_function = "foreign::write.arff()";
    } else if (ext == "dif") {
        info.format = "dif";
        info.format_name = "Data Interchange Format (.dif)";
        info.import_function = "utils::read.DIF()";
        info.export_function = "rio::export()";
    } else if (ext == "xlsx" || ext == "xls" || ext == "xlsm") {
        info.format = "excel";
        info.format_name = "Microsoft Excel Spreadsheet (.xlsx, .xls)";
        info.import_function = "readxl::read_xlsx() / readxl::read_xls()";
        info.export_function = "writexl::write_xlsx()";
    } else if (ext == "ods" || ext == "fods") {
        info.format = "ods";
        info.format_name = "OpenDocument Spreadsheet (.ods, .fods)";
        info.import_function = "readODS::read_ods()";
        info.export_function = "readODS::write_ods()";
    } else if (ext == "sav" || ext == "zsav" || ext == "por") {
        info.format = "spss";
        info.format_name = "SPSS Statistics Data File (.sav, .zsav, .por)";
        info.import_function = "haven::read_sav() / haven::read_por()";
        info.export_function = "haven::write_sav()";
    } else if (ext == "dta") {
        info.format = "stata";
        info.format_name = "Stata Data File (.dta)";
        info.import_function = "haven::read_dta()";
        info.export_function = "haven::write_dta()";
    } else if (ext == "sas7bdat" || ext == "xpt") {
        info.format = "sas";
        info.format_name = "SAS Data File (.sas7bdat, .xpt)";
        info.import_function = "haven::read_sas() / haven::read_xpt()";
        info.export_function = "haven::write_sas()";
    } else if (ext == "parquet") {
        info.format = "parquet";
        info.format_name = "Apache Arrow Parquet (.parquet)";
        info.import_function = "nanoparquet::read_parquet()";
        info.export_function = "nanoparquet::write_parquet()";
    } else if (ext == "feather" || ext == "arrow") {
        info.format = "feather";
        info.format_name = "Arrow / Feather Interchange Format (.feather)";
        info.import_function = "arrow::read_feather()";
        info.export_function = "arrow::write_feather()";
    } else if (ext == "rds" || ext == "rda" || ext == "rdata" || ext == "r") {
        info.format = "rdata";
        info.format_name = "Objeto R Serializado (.rds, .RData, .R)";
        info.import_function = "base::readRDS() / base::load()";
        info.export_function = "base::saveRDS() / base::save()";
    } else if (ext == "zip" || ext == "csv.zip" || ext == "tar" || ext == "gz" || ext == "bz2") {
        info.format = "archive";
        info.is_compressed = true;
        info.compression_type = ext;
        info.format_name = "Arquivo Compactado / Pacote Rio (.zip, .tar, .gz)";
        info.import_function = "R.utils::decompressFile() / rio::import()";
        info.export_function = "rio::export_list(..., archive = TRUE)";
    } else {
        info.format = ext.empty() ? "unknown" : ext;
        info.format_name = "Formato Generico de Dados (." + ext + ")";
        info.import_function = "rio::import()";
        info.export_function = "rio::export()";
    }

    return info;
}

// -------------------------------------------------------------
// Web Download via Windows WinINet (HTTP/HTTPS)
// -------------------------------------------------------------

bool Rio::download_url_to_string(const std::string& url, std::string& out_content, std::string& error_msg) {
    std::string download_url = url;

    // Transform Google Sheets edit URL into direct CSV export URL if needed
    // e.g. https://docs.google.com/spreadsheets/d/SPREADSHEET_ID/edit#gid=0 -> /export?format=csv
    if (download_url.find("docs.google.com/spreadsheets") != std::string::npos) {
        size_t edit_pos = download_url.find("/edit");
        if (edit_pos != std::string::npos) {
            download_url = download_url.substr(0, edit_pos) + "/export?format=csv";
        }
    }

    HINTERNET hInternet = InternetOpenA("DataVance-Rio/1.3.0", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
    if (!hInternet) {
        error_msg = "Falha ao inicializar o subsistema de rede Windows (WinINet).";
        return false;
    }

    DWORD flags = INTERNET_FLAG_RELOAD | INTERNET_FLAG_DONT_CACHE | INTERNET_FLAG_KEEP_CONNECTION;
    if (download_url.rfind("https://", 0) == 0) {
        flags |= INTERNET_FLAG_SECURE | INTERNET_FLAG_IGNORE_CERT_CN_INVALID | INTERNET_FLAG_IGNORE_CERT_DATE_INVALID;
    }

    HINTERNET hUrl = InternetOpenUrlA(hInternet, download_url.c_str(), NULL, 0, flags, 0);
    if (!hUrl) {
        DWORD err = GetLastError();
        InternetCloseHandle(hInternet);
        error_msg = "Nao foi possivel acessar o endereco URL (Codigo Win32: " + std::to_string(err) + ").";
        return false;
    }

    char buffer[8192];
    DWORD bytesRead = 0;
    out_content.clear();

    while (InternetReadFile(hUrl, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0) {
        out_content.append(buffer, bytesRead);
    }

    InternetCloseHandle(hUrl);
    InternetCloseHandle(hInternet);

    if (out_content.empty()) {
        error_msg = "O servidor retornou uma resposta vazia.";
        return false;
    }

    return true;
}

// -------------------------------------------------------------
// Delimiter Detection & Parsing
// -------------------------------------------------------------

char Rio::detect_best_delimiter(const std::string& content) {
    std::istringstream stream(content);
    std::string line;
    int line_count = 0;

    int semi_count = 0;
    int comma_count = 0;
    int tab_count = 0;
    int pipe_count = 0;

    while (std::getline(stream, line) && line_count < 15) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        for (char c : line) {
            if (c == ';') semi_count++;
            else if (c == ',') comma_count++;
            else if (c == '\t') tab_count++;
            else if (c == '|') pipe_count++;
        }
        line_count++;
    }

    if (tab_count >= line_count && tab_count >= comma_count && tab_count >= semi_count) return '\t';
    if (semi_count >= line_count && semi_count >= comma_count) return ';';
    if (pipe_count >= line_count && pipe_count >= comma_count) return '|';
    if (comma_count >= line_count) return ',';

    return ';'; // Default to semicolon if ambiguous
}

double Rio::parse_numeric(const std::string& str, bool* is_num) {
    const double NA = std::numeric_limits<double>::quiet_NaN();
    std::string s = trim(str);
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') s = trim(s.substr(1, s.size() - 2));
    if (s.empty() || s == "NA" || s == "NaN" || s == "nan" || s == "null" || s == "NULL" || s == "." || s == "-") {
        if (is_num) *is_num = false;
        return NA;
    }

    // Decimal separator handling: "12,5" (pt-BR), "1.234,56" and "1,234.56"
    std::string clean = s;
    size_t last_dot = clean.rfind('.');
    size_t last_comma = clean.rfind(',');
    if (last_dot != std::string::npos && last_comma != std::string::npos) {
        char thousands = (last_comma > last_dot) ? '.' : ',';
        clean.erase(std::remove(clean.begin(), clean.end(), thousands), clean.end());
        std::replace(clean.begin(), clean.end(), ',', '.');
    } else if (last_comma != std::string::npos) {
        if (std::count(clean.begin(), clean.end(), ',') == 1) std::replace(clean.begin(), clean.end(), ',', '.');
    }

    try {
        size_t idx = 0;
        double val = std::stod(clean, &idx);
        if (idx == clean.size() && std::isfinite(val)) {
            if (is_num) *is_num = true;
            return val;
        }
    } catch (...) {}

    if (is_num) *is_num = false;
    return NA;
}

// Tokenize delimited row respecting quotes
static std::vector<std::string> tokenize_delimited_row(const std::string& line, char delim) {
    std::vector<std::string> tokens;
    std::string token;
    bool in_quotes = false;

    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (c == '"') {
            if (in_quotes && i + 1 < line.size() && line[i + 1] == '"') {
                token += '"';
                ++i;
            } else {
                in_quotes = !in_quotes;
            }
        } else if (c == delim && !in_quotes) {
            tokens.push_back(trim(token));
            token.clear();
        } else {
            token += c;
        }
    }
    tokens.push_back(trim(token));
    return tokens;
}

RioDataset Rio::parse_delimited(const std::string& content, char explicit_delim, bool auto_header) {
    RioDataset ds;
    if (content.empty()) return ds;

    char delim = (explicit_delim != 0) ? explicit_delim : detect_best_delimiter(content);

    std::istringstream stream(content);
    std::string line;
    std::vector<std::vector<std::string>> all_rows;

    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        // Skip comments starting with # or %
        if (line[0] == '#' || line[0] == '%') continue;

        auto tokens = tokenize_delimited_row(line, delim);
        if (!tokens.empty()) all_rows.push_back(tokens);
    }

    if (all_rows.empty()) return ds;

    int max_cols = 0;
    for (const auto& r : all_rows) {
        max_cols = std::max(max_cols, (int)r.size());
    }

    // Determine if first row is header
    bool has_header = false;
    if (auto_header && all_rows.size() >= 2) {
        int non_numeric_row0 = 0;
        int non_numeric_row1 = 0;
        for (const auto& t : all_rows[0]) {
            bool is_n = false;
            parse_numeric(t, &is_n);
            if (!is_n && !t.empty()) non_numeric_row0++;
        }
        for (const auto& t : all_rows[1]) {
            bool is_n = false;
            parse_numeric(t, &is_n);
            if (!is_n && !t.empty()) non_numeric_row1++;
        }
        if (non_numeric_row0 > 0 && non_numeric_row1 == 0) {
            has_header = true;
        } else if (non_numeric_row0 == (int)all_rows[0].size()) {
            has_header = true;
        }
    }

    ds.cols = max_cols;
    ds.col_names.resize(max_cols);

    if (has_header) {
        for (int c = 0; c < max_cols; ++c) {
            if (c < (int)all_rows[0].size() && !all_rows[0][c].empty()) {
                ds.col_names[c] = all_rows[0][c];
            } else {
                ds.col_names[c] = "V" + std::to_string(c + 1);
            }
        }
    } else {
        for (int c = 0; c < max_cols; ++c) {
            ds.col_names[c] = "V" + std::to_string(c + 1);
        }
    }

    size_t start_r = has_header ? 1 : 0;
    for (size_t r = start_r; r < all_rows.size(); ++r) {
        std::vector<std::string> s_row(max_cols, "");
        std::vector<double> n_row(max_cols, std::numeric_limits<double>::quiet_NaN());
        for (size_t c = 0; c < all_rows[r].size(); ++c) {
            s_row[c] = all_rows[r][c];
            bool is_n = false;
            n_row[c] = parse_numeric(all_rows[r][c], &is_n);
        }
        ds.raw_cells.push_back(s_row);
        ds.values.push_back(n_row);
    }
    ds.rows = (int)ds.values.size();

    compute_summaries(ds);
    return ds;
}

// -------------------------------------------------------------
// JSON Parser (Native, supporting objects, arrays, tables)
// -------------------------------------------------------------

RioDataset Rio::parse_json(const std::string& content) {
    RioDataset ds;
    std::string s = trim(content);
    if (s.empty()) return ds;

    // 1. Array of Objects: [ {"col1": 10, "col2": 20}, {"col1": 15, "col2": 25} ]
    if (s.front() == '[' && s.find('{') != std::string::npos) {
        std::vector<std::map<std::string, std::string>> records;
        std::vector<std::string> col_order;
        std::map<std::string, bool> col_seen;

        size_t pos = 0;
        while (pos < s.size()) {
            size_t start_obj = s.find('{', pos);
            if (start_obj == std::string::npos) break;
            size_t end_obj = s.find('}', start_obj);
            if (end_obj == std::string::npos) break;

            std::string obj_str = s.substr(start_obj + 1, end_obj - start_obj - 1);
            std::map<std::string, std::string> row_map;

            // Parse key-value pairs
            std::istringstream stream(obj_str);
            std::string pair_str;
            while (std::getline(stream, pair_str, ',')) {
                size_t colon = pair_str.find(':');
                if (colon != std::string::npos) {
                    std::string key = trim(pair_str.substr(0, colon));
                    std::string val = trim(pair_str.substr(colon + 1));
                    if (!key.empty()) {
                        row_map[key] = val;
                        if (!col_seen[key]) {
                            col_seen[key] = true;
                            col_order.push_back(key);
                        }
                    }
                }
            }

            if (!row_map.empty()) records.push_back(row_map);
            pos = end_obj + 1;
        }

        if (!records.empty()) {
            ds.cols = (int)col_order.size();
            ds.col_names = col_order;
            ds.rows = (int)records.size();

            for (const auto& rec : records) {
                std::vector<std::string> s_row(ds.cols, "");
                std::vector<double> n_row(ds.cols, 0.0);
                for (int c = 0; c < ds.cols; ++c) {
                    auto it = rec.find(col_order[c]);
                    if (it != rec.end()) {
                        s_row[c] = it->second;
                        n_row[c] = parse_numeric(it->second);
                    }
                }
                ds.raw_cells.push_back(s_row);
                ds.values.push_back(n_row);
            }
            compute_summaries(ds);
            return ds;
        }
    }

    // 2. 2D Array or Table: [ [1, 2], [3, 4] ]
    if (s.front() == '[') {
        std::vector<std::vector<double>> rows_data;
        size_t pos = 1;
        while (pos < s.size()) {
            size_t start_arr = s.find('[', pos);
            if (start_arr == std::string::npos) break;
            size_t end_arr = s.find(']', start_arr);
            if (end_arr == std::string::npos) break;

            std::string arr_str = s.substr(start_arr + 1, end_arr - start_arr - 1);
            std::istringstream stream(arr_str);
            std::string token;
            std::vector<double> row;
            while (std::getline(stream, token, ',')) {
                token = trim(token);
                if (!token.empty()) {
                    row.push_back(parse_numeric(token));
                }
            }
            if (!row.empty()) rows_data.push_back(row);
            pos = end_arr + 1;
        }

        if (!rows_data.empty()) {
            int max_c = 0;
            for (const auto& r : rows_data) max_c = std::max(max_c, (int)r.size());
            ds.cols = max_c;
            ds.rows = (int)rows_data.size();
            for (int c = 0; c < max_c; ++c) ds.col_names.push_back("V" + std::to_string(c + 1));
            for (const auto& r : rows_data) {
                std::vector<double> nv(max_c, 0.0);
                std::vector<std::string> sv(max_c, "");
                for (size_t c = 0; c < r.size(); ++c) {
                    nv[c] = r[c];
                    sv[c] = std::to_string(r[c]);
                }
                ds.values.push_back(nv);
                ds.raw_cells.push_back(sv);
            }
            compute_summaries(ds);
            return ds;
        }
    }

    return ds;
}

// -------------------------------------------------------------
// XML & HTML Table Parsers
// -------------------------------------------------------------

RioDataset Rio::parse_xml(const std::string& content) {
    RioDataset ds;
    // Extract row nodes: <row>, <record>, <entry>, <observation>, etc.
    std::vector<std::string> row_tags = { "row", "record", "entry", "item", "observation", "data" };
    std::string matched_tag = "";

    for (const auto& tag : row_tags) {
        if (content.find("<" + tag) != std::string::npos) {
            matched_tag = tag;
            break;
        }
    }

    if (matched_tag.empty()) return ds;

    std::vector<std::map<std::string, std::string>> records;
    std::vector<std::string> col_order;
    std::map<std::string, bool> col_seen;

    std::string open_tag = "<" + matched_tag;
    std::string close_tag = "</" + matched_tag + ">";

    size_t pos = 0;
    while (pos < content.size()) {
        size_t start = content.find(open_tag, pos);
        if (start == std::string::npos) break;
        size_t start_body = content.find('>', start);
        if (start_body == std::string::npos) break;
        size_t end = content.find(close_tag, start_body);
        if (end == std::string::npos) break;

        std::string body = content.substr(start_body + 1, end - start_body - 1);
        std::map<std::string, std::string> rec;

        // Parse child tags <field>val</field>
        size_t cpos = 0;
        while (cpos < body.size()) {
            size_t tag_open = body.find('<', cpos);
            if (tag_open == std::string::npos) break;
            size_t tag_close = body.find('>', tag_open);
            if (tag_close == std::string::npos) break;

            std::string field_name = body.substr(tag_open + 1, tag_close - tag_open - 1);
            // Skip closing or self-closing tags
            if (field_name.empty() || field_name[0] == '/' || field_name.back() == '/') {
                cpos = tag_close + 1;
                continue;
            }

            std::string end_field_tag = "</" + field_name + ">";
            size_t val_end = body.find(end_field_tag, tag_close + 1);
            if (val_end != std::string::npos) {
                std::string val = trim(body.substr(tag_close + 1, val_end - tag_close - 1));
                rec[field_name] = val;
                if (!col_seen[field_name]) {
                    col_seen[field_name] = true;
                    col_order.push_back(field_name);
                }
                cpos = val_end + end_field_tag.size();
            } else {
                cpos = tag_close + 1;
            }
        }

        if (!rec.empty()) records.push_back(rec);
        pos = end + close_tag.size();
    }

    if (!records.empty()) {
        ds.cols = (int)col_order.size();
        ds.col_names = col_order;
        ds.rows = (int)records.size();

        for (const auto& rec : records) {
            std::vector<std::string> s_row(ds.cols, "");
            std::vector<double> n_row(ds.cols, 0.0);
            for (int c = 0; c < ds.cols; ++c) {
                auto it = rec.find(col_order[c]);
                if (it != rec.end()) {
                    s_row[c] = it->second;
                    n_row[c] = parse_numeric(it->second);
                }
            }
            ds.raw_cells.push_back(s_row);
            ds.values.push_back(n_row);
        }
        compute_summaries(ds);
    }

    return ds;
}

RioDataset Rio::parse_html(const std::string& content) {
    RioDataset ds;
    // Extract <table>...</table>
    std::string lower = to_lower(content);
    size_t table_start = lower.find("<table");
    if (table_start == std::string::npos) return ds;
    size_t table_end = lower.find("</table>", table_start);
    if (table_end == std::string::npos) table_end = content.size();

    std::string table_str = content.substr(table_start, table_end - table_start);
    std::string lower_table = to_lower(table_str);

    std::vector<std::string> headers;
    std::vector<std::vector<std::string>> rows;

    size_t pos = 0;
    while (pos < table_str.size()) {
        size_t tr_start = lower_table.find("<tr", pos);
        if (tr_start == std::string::npos) break;
        size_t tr_end = lower_table.find("</tr>", tr_start);
        if (tr_end == std::string::npos) break;

        std::string row_html = table_str.substr(tr_start, tr_end - tr_start);
        std::string lower_row = to_lower(row_html);

        // Check for <th>
        if (headers.empty() && lower_row.find("<th") != std::string::npos) {
            size_t hpos = 0;
            while (hpos < row_html.size()) {
                size_t th_s = lower_row.find("<th", hpos);
                if (th_s == std::string::npos) break;
                size_t th_close = lower_row.find('>', th_s);
                if (th_close == std::string::npos) break;
                size_t th_e = lower_row.find("</th>", th_close);
                if (th_e == std::string::npos) break;

                std::string cell = trim(row_html.substr(th_close + 1, th_e - th_close - 1));
                headers.push_back(cell);
                hpos = th_e + 5;
            }
        } else {
            // Check for <td>
            std::vector<std::string> cells;
            size_t cpos = 0;
            while (cpos < row_html.size()) {
                size_t td_s = lower_row.find("<td", cpos);
                if (td_s == std::string::npos) break;
                size_t td_close = lower_row.find('>', td_s);
                if (td_close == std::string::npos) break;
                size_t td_e = lower_row.find("</td>", td_close);
                if (td_e == std::string::npos) break;

                std::string cell = trim(row_html.substr(td_close + 1, td_e - td_close - 1));
                cells.push_back(cell);
                cpos = td_e + 5;
            }
            if (!cells.empty()) rows.push_back(cells);
        }

        pos = tr_end + 5;
    }

    if (rows.empty() && headers.empty()) return ds;

    int max_cols = (int)headers.size();
    for (const auto& r : rows) max_cols = std::max(max_cols, (int)r.size());

    ds.cols = max_cols;
    ds.rows = (int)rows.size();
    ds.col_names.resize(max_cols);

    for (int c = 0; c < max_cols; ++c) {
        if (c < (int)headers.size() && !headers[c].empty()) {
            ds.col_names[c] = headers[c];
        } else {
            ds.col_names[c] = "Col " + std::to_string(c + 1);
        }
    }

    for (const auto& r : rows) {
        std::vector<std::string> s_row(max_cols, "");
        std::vector<double> n_row(max_cols, 0.0);
        for (size_t c = 0; c < r.size(); ++c) {
            s_row[c] = r[c];
            n_row[c] = parse_numeric(r[c]);
        }
        ds.raw_cells.push_back(s_row);
        ds.values.push_back(n_row);
    }

    compute_summaries(ds);
    return ds;
}

RioDataset Rio::parse_yaml(const std::string& content) {
    // Parse YAML list of mappings:
    // - col1: val
    //   col2: val
    RioDataset ds;
    std::istringstream stream(content);
    std::string line;

    std::vector<std::map<std::string, std::string>> records;
    std::vector<std::string> col_order;
    std::map<std::string, bool> col_seen;

    std::map<std::string, std::string> current_record;

    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string trimmed = trim(line);
        if (trimmed.empty() || trimmed[0] == '#') continue;

        if (trimmed[0] == '-') {
            if (!current_record.empty()) {
                records.push_back(current_record);
                current_record.clear();
            }
            trimmed = trim(trimmed.substr(1));
        }

        size_t colon = trimmed.find(':');
        if (colon != std::string::npos) {
            std::string key = trim(trimmed.substr(0, colon));
            std::string val = trim(trimmed.substr(colon + 1));
            if (!key.empty()) {
                current_record[key] = val;
                if (!col_seen[key]) {
                    col_seen[key] = true;
                    col_order.push_back(key);
                }
            }
        }
    }

    if (!current_record.empty()) records.push_back(current_record);

    if (!records.empty()) {
        ds.cols = (int)col_order.size();
        ds.col_names = col_order;
        ds.rows = (int)records.size();

        for (const auto& rec : records) {
            std::vector<std::string> s_row(ds.cols, "");
            std::vector<double> n_row(ds.cols, 0.0);
            for (int c = 0; c < ds.cols; ++c) {
                auto it = rec.find(col_order[c]);
                if (it != rec.end()) {
                    s_row[c] = it->second;
                    n_row[c] = parse_numeric(it->second);
                }
            }
            ds.raw_cells.push_back(s_row);
            ds.values.push_back(n_row);
        }
        compute_summaries(ds);
    }

    return ds;
}

// -------------------------------------------------------------
// Weka ARFF Parser
// -------------------------------------------------------------

RioDataset Rio::parse_arff(const std::string& content) {
    RioDataset ds;
    std::istringstream stream(content);
    std::string line;

    bool in_data = false;
    std::vector<std::string> attributes;
    std::vector<std::vector<std::string>> data_rows;

    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string trimmed = trim(line);
        if (trimmed.empty() || trimmed[0] == '%') continue;

        std::string lower = to_lower(trimmed);

        if (!in_data) {
            if (lower.rfind("@relation", 0) == 0) {
                ds.name = trim(trimmed.substr(9));
            } else if (lower.rfind("@attribute", 0) == 0) {
                std::istringstream attr_stream(trimmed.substr(10));
                std::string attr_name;
                attr_stream >> attr_name;
                attributes.push_back(attr_name);
            } else if (lower.rfind("@data", 0) == 0) {
                in_data = true;
            }
        } else {
            auto tokens = tokenize_delimited_row(trimmed, ',');
            if (!tokens.empty()) data_rows.push_back(tokens);
        }
    }

    if (attributes.empty() && data_rows.empty()) return ds;

    ds.cols = (int)attributes.size();
    ds.col_names = attributes;
    ds.rows = (int)data_rows.size();

    for (const auto& r : data_rows) {
        std::vector<std::string> s_row(ds.cols, "");
        std::vector<double> n_row(ds.cols, 0.0);
        for (size_t c = 0; c < r.size() && c < (size_t)ds.cols; ++c) {
            s_row[c] = r[c];
            n_row[c] = parse_numeric(r[c]);
        }
        ds.raw_cells.push_back(s_row);
        ds.values.push_back(n_row);
    }

    compute_summaries(ds);
    return ds;
}

// -------------------------------------------------------------
// DIF (Data Interchange Format) Parser
// -------------------------------------------------------------

RioDataset Rio::parse_dif(const std::string& content) {
    RioDataset ds;
    std::istringstream stream(content);
    std::string line;

    int n_vectors = 0;
    int n_tuples = 0;

    while (std::getline(stream, line)) {
        std::string t = trim(line);
        if (t == "VECTORS") {
            std::string code, count;
            std::getline(stream, code);
            std::getline(stream, count);
            n_vectors = std::atoi(trim(count).c_str());
        } else if (t == "TUPLES") {
            std::string code, count;
            std::getline(stream, code);
            std::getline(stream, count);
            n_tuples = std::atoi(trim(count).c_str());
        } else if (t == "DATA") {
            std::string code, count;
            std::getline(stream, code);
            std::getline(stream, count);
            break;
        }
    }

    if (n_vectors <= 0) n_vectors = 2;
    ds.cols = n_vectors;

    std::vector<std::vector<std::string>> cell_grid;
    std::vector<std::string> current_row;

    while (std::getline(stream, line)) {
        std::string t = trim(line);
        std::string val_line;
        if (!std::getline(stream, val_line)) break;
        val_line = trim(val_line);

        if (t == "-1,0") { // BOT (Beginning of Tuple)
            if (!current_row.empty()) {
                cell_grid.push_back(current_row);
                current_row.clear();
            }
        } else if (t == "1,0") { // String value
            current_row.push_back(val_line);
        } else if (t == "0,0" || t.rfind("0,", 0) == 0) { // Numeric value
            size_t comma = t.find(',');
            current_row.push_back(t.substr(comma + 1));
        }
    }
    if (!current_row.empty()) cell_grid.push_back(current_row);

    if (cell_grid.empty()) return ds;

    for (int c = 0; c < ds.cols; ++c) {
        ds.col_names.push_back("V" + std::to_string(c + 1));
    }

    for (const auto& r : cell_grid) {
        std::vector<std::string> s_row(ds.cols, "");
        std::vector<double> n_row(ds.cols, 0.0);
        for (size_t c = 0; c < r.size() && c < (size_t)ds.cols; ++c) {
            s_row[c] = r[c];
            n_row[c] = parse_numeric(r[c]);
        }
        ds.raw_cells.push_back(s_row);
        ds.values.push_back(n_row);
    }
    ds.rows = (int)ds.values.size();

    compute_summaries(ds);
    return ds;
}

// -------------------------------------------------------------
// dBASE / XBase Database (.dbf) Binary Parser
// -------------------------------------------------------------

#pragma pack(push, 1)
struct DbfHeader {
    uint8_t  version;
    uint8_t  year;
    uint8_t  month;
    uint8_t  day;
    uint32_t num_records;
    uint16_t header_bytes;
    uint16_t record_bytes;
    uint8_t  reserved[20];
};

struct DbfFieldDescriptor {
    char     field_name[11];
    char     field_type;
    uint32_t displacement;
    uint8_t  field_length;
    uint8_t  decimal_count;
    uint8_t  flags;
    uint32_t autoincrement_next;
    uint8_t  autoincrement_step;
    uint8_t  reserved[8];
};
#pragma pack(pop)

RioDataset Rio::parse_dbf(const std::string& filepath) {
    RioDataset ds;
    std::ifstream file(filepath, std::ios::binary);
    if (!file.is_open()) return ds;

    DbfHeader header = {};
    file.read((char*)&header, sizeof(DbfHeader));
    if (!file) return ds;

    int num_fields = (header.header_bytes - sizeof(DbfHeader) - 1) / sizeof(DbfFieldDescriptor);
    if (num_fields <= 0 || num_fields > 1024) return ds;

    std::vector<DbfFieldDescriptor> fields(num_fields);
    for (int i = 0; i < num_fields; ++i) {
        file.read((char*)&fields[i], sizeof(DbfFieldDescriptor));
    }

    // Skip to data section (past header terminator 0x0D)
    file.seekg(header.header_bytes, std::ios::beg);

    ds.cols = num_fields;
    for (int i = 0; i < num_fields; ++i) {
        char name[12] = {};
        std::memcpy(name, fields[i].field_name, 11);
        ds.col_names.push_back(trim(name));
    }

    std::vector<char> record_buf(header.record_bytes);
    for (uint32_t r = 0; r < header.num_records; ++r) {
        file.read(record_buf.data(), header.record_bytes);
        if (!file) break;

        // Deleted records have '*' as the first byte
        if (record_buf[0] == '*') continue;

        std::vector<std::string> s_row(num_fields);
        std::vector<double> n_row(num_fields, 0.0);
        size_t offset = 1; // skip deleted flag byte

        for (int c = 0; c < num_fields; ++c) {
            int len = fields[c].field_length;
            if (offset + len <= (size_t)header.record_bytes) {
                std::string raw_field(&record_buf[offset], len);
                s_row[c] = trim(raw_field);
                n_row[c] = parse_numeric(s_row[c]);
                offset += len;
            }
        }

        ds.raw_cells.push_back(s_row);
        ds.values.push_back(n_row);
    }
    ds.rows = (int)ds.values.size();

    compute_summaries(ds);
    return ds;
}

// -------------------------------------------------------------
// Summary Statistics Computation
// -------------------------------------------------------------

void Rio::compute_summaries(RioDataset& ds) {
    ds.summaries.resize(ds.cols);
    ds.is_numeric_col.resize(ds.cols, true);

    for (int c = 0; c < ds.cols; ++c) {
        ColumnSummary& cs = ds.summaries[c];
        cs.name = ds.col_names[c];

        int numeric_count = 0;
        int valid_count = 0;
        std::vector<double> num_vals;
        std::map<std::string, int> category_freq;

        for (int r = 0; r < ds.rows; ++r) {
            std::string s = (c < (int)ds.raw_cells[r].size()) ? trim(ds.raw_cells[r][c]) : "";
            bool is_missing = (s.empty() || s == "NA" || s == "NaN" || s == "nan" || s == "null" || s == "NULL" || s == ".");
            if (!is_missing) {
                valid_count++;
                category_freq[s]++;
                bool is_n = false;
                double v = parse_numeric(s, &is_n);
                if (is_n) {
                    numeric_count++;
                    num_vals.push_back(v);
                }
            }
        }

        cs.valid_count = valid_count;
        cs.missing_count = ds.rows - valid_count;

        if (valid_count > 0 && (double)numeric_count / valid_count >= 0.7) {
            cs.is_numeric = true;
            ds.is_numeric_col[c] = true;

            // Check if all are integers
            bool all_int = true;
            for (double v : num_vals) {
                if (std::abs(v - std::round(v)) > 1e-9) {
                    all_int = false;
                    break;
                }
            }
            cs.type_name = all_int ? "Integer" : "Numeric";

            if (!num_vals.empty()) {
                std::sort(num_vals.begin(), num_vals.end());
                cs.min_val = num_vals.front();
                cs.max_val = num_vals.back();

                double sum = 0.0;
                for (double v : num_vals) sum += v;
                cs.mean_val = sum / num_vals.size();

                size_t n = num_vals.size();
                cs.median_val = (n % 2 == 1) ? num_vals[n / 2] : (num_vals[n / 2 - 1] + num_vals[n / 2]) / 2.0;

                double sq_diff = 0.0;
                for (double v : num_vals) sq_diff += (v - cs.mean_val) * (v - cs.mean_val);
                cs.sd_val = (n > 1) ? std::sqrt(sq_diff / (n - 1)) : 0.0;
            }
        } else {
            cs.is_numeric = false;
            ds.is_numeric_col[c] = false;
            cs.type_name = "Factor / Character";
            for (const auto& pair : category_freq) {
                if (cs.unique_categories.size() < 10) {
                    cs.unique_categories.push_back(pair.first);
                }
            }
        }
    }
}

// Helper: current formatted timestamp
static std::string get_current_timestamp_str() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    char buf[64];
    snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return std::string(buf);
}

// -------------------------------------------------------------
// 0. R Environment & Rio Package Integration
// -------------------------------------------------------------

std::string Rio::get_rscript_path() {
    static std::string cached_path;
    static bool checked = false;
    if (checked) return cached_path;
    checked = true;

    // 1. Check C:\Program Files\R
    WIN32_FIND_DATAA ffd;
    HANDLE hFind = FindFirstFileA("C:\\Program Files\\R\\R-*", &ffd);
    if (hFind != INVALID_HANDLE_VALUE) {
        std::vector<std::string> r_dirs;
        do {
            if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                r_dirs.push_back(std::string("C:\\Program Files\\R\\") + ffd.cFileName);
            }
        } while (FindNextFileA(hFind, &ffd));
        FindClose(hFind);

        std::sort(r_dirs.rbegin(), r_dirs.rend());
        for (const auto& rdir : r_dirs) {
            std::string candidate64 = rdir + "\\bin\\x64\\Rscript.exe";
            if (GetFileAttributesA(candidate64.c_str()) != INVALID_FILE_ATTRIBUTES) {
                cached_path = candidate64;
                return cached_path;
            }
            std::string candidate = rdir + "\\bin\\Rscript.exe";
            if (GetFileAttributesA(candidate.c_str()) != INVALID_FILE_ATTRIBUTES) {
                cached_path = candidate;
                return cached_path;
            }
        }
    }

    // 2. Check Windows Registry (HKLM and HKCU)
    HKEY hKey;
    const char* regKeys[] = {
        "SOFTWARE\\R-core\\R64",
        "SOFTWARE\\R-core\\R",
        "SOFTWARE\\WOW6432Node\\R-core\\R"
    };

    for (const char* k : regKeys) {
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, k, 0, KEY_READ, &hKey) == ERROR_SUCCESS ||
            RegOpenKeyExA(HKEY_CURRENT_USER, k, 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
            char pathBuf[MAX_PATH] = { 0 };
            DWORD dwSize = sizeof(pathBuf);
            if (RegQueryValueExA(hKey, "InstallPath", NULL, NULL, (LPBYTE)pathBuf, &dwSize) == ERROR_SUCCESS) {
                std::string regPath = pathBuf;
                std::string candidate64 = regPath + "\\bin\\x64\\Rscript.exe";
                if (GetFileAttributesA(candidate64.c_str()) != INVALID_FILE_ATTRIBUTES) {
                    RegCloseKey(hKey);
                    cached_path = candidate64;
                    return cached_path;
                }
                std::string candidate = regPath + "\\bin\\Rscript.exe";
                if (GetFileAttributesA(candidate.c_str()) != INVALID_FILE_ATTRIBUTES) {
                    RegCloseKey(hKey);
                    cached_path = candidate;
                    return cached_path;
                }
            }
            RegCloseKey(hKey);
        }
    }

    // 3. Check System PATH
    char foundInPath[MAX_PATH] = { 0 };
    if (SearchPathA(NULL, "Rscript.exe", NULL, MAX_PATH, foundInPath, NULL) > 0) {
        cached_path = foundInPath;
        return cached_path;
    }

    return "";
}

bool Rio::has_r_environment() {
    return !get_rscript_path().empty();
}

bool Rio::has_r_package(const std::string& pkg_name) {
    std::string rscript = get_rscript_path();
    if (rscript.empty()) return false;

    static std::map<std::string, bool> package_cache;
    auto it = package_cache.find(pkg_name);
    if (it != package_cache.end()) return it->second;

    std::string cmd = "\"" + rscript + "\" --vanilla -e \"quit(status=as.integer(!requireNamespace('" + pkg_name + "', quietly=TRUE)))\"";

    STARTUPINFOA si = { sizeof(si) };
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};

    std::vector<char> cmdVec(cmd.begin(), cmd.end());
    cmdVec.push_back('\0');

    if (!CreateProcessA(NULL, cmdVec.data(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        package_cache[pkg_name] = false;
        return false;
    }

    WaitForSingleObject(pi.hProcess, 6000);
    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    bool ok = (exitCode == 0);
    package_cache[pkg_name] = ok;
    return ok;
}

RioDataset Rio::import_via_r(const std::string& filepath, const RioImportOptions& opts) {
    RioDataset ds;
    RioFileInfo info = get_info(filepath);
    ds.info = info;
    ds.source_path = filepath;

    std::string rscript = get_rscript_path();
    if (rscript.empty()) {
        ds.error_message = "Ambiente R nao encontrado no sistema. Para importar formatos como Excel (.xlsx), SPSS (.sav), SAS ou Stata, instale o R.";
        return ds;
    }

    if (!has_r_package("rio")) {
        ds.error_message = "O pacote R 'rio' nao esta instalado no ambiente R detectado.\n"
                           "Procedimento: Execute no console do R:\ninstall.packages('rio')";
        return ds;
    }

    // Generate safe temp file in Windows TEMP
    char tempPath[MAX_PATH];
    GetTempPathA(MAX_PATH, tempPath);
    char tempFile[MAX_PATH];
    GetTempFileNameA(tempPath, "rio", 0, tempFile);

    std::string r_infile = filepath;
    std::string escaped_in;
    for (char c : r_infile) {
        if (c == '\\') escaped_in += "/";
        else if (c == '\'') escaped_in += "\\'";
        else escaped_in += c;
    }

    std::string r_outfile = tempFile;
    std::string escaped_out;
    for (char c : r_outfile) {
        if (c == '\\') escaped_out += "/";
        else escaped_out += c;
    }

    // Safe execution of rio::import in R
    // Security note: We use tryCatch without eval of arbitrary scripts.
    // For .RData / .rds, rio loads the data object without executing expressions.
    std::string r_code = 
        "tryCatch({"
        "  if (!requireNamespace('rio', quietly=TRUE)) {"
        "    cat('ERR_DEPENDENCY: Pacote rio ausente'); quit(status=2);"
        "  };"
        "  res <- rio::import('" + escaped_in + "');"
        "  if (is.null(res) || (is.data.frame(res) && nrow(res) == 0)) {"
        "    cat('ERR_EMPTY: O arquivo nao contem dados estruturados'); quit(status=3);"
        "  };"
        "  if (!is.data.frame(res)) res <- as.data.frame(res);"
        "  write.table(res, '" + escaped_out + "', sep='\\t', row.names=FALSE, col.names=TRUE, na='NA', qmethod='double', fileEncoding='UTF-8');"
        "  cat('IMPORT_SUCCESS');"
        "}, error=function(e) {"
        "  cat(paste0('ERR_EXEC: ', conditionMessage(e))); quit(status=1);"
        "})";

    std::string cmd = "\"" + rscript + "\" --vanilla -e \"" + r_code + "\"";

    STARTUPINFOA si = { sizeof(si) };
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};

    std::vector<char> cmdVec(cmd.begin(), cmd.end());
    cmdVec.push_back('\0');

    if (!CreateProcessA(NULL, cmdVec.data(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        DeleteFileA(tempFile);
        ds.error_message = "Falha ao inicializar o processo do Rscript.";
        return ds;
    }

    DWORD waitRes = WaitForSingleObject(pi.hProcess, 35000);
    if (waitRes == WAIT_TIMEOUT) {
        TerminateProcess(pi.hProcess, 99);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        DeleteFileA(tempFile);
        ds.error_message = "Tempo limite excedido ao processar o arquivo no R rio::import.";
        return ds;
    }

    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    if (exitCode != 0) {
        DeleteFileA(tempFile);
        if (exitCode == 2) {
            ds.error_message = "Dependencia ausente: O pacote 'rio' nao esta instalado no ambiente R.";
        } else if (exitCode == 3) {
            ds.error_message = "Arquivo vazio ou sem registros estruturados utilizaveis.";
        } else {
            ds.error_message = "Erro ao processar arquivo com o pacote R 'rio'. O arquivo pode estar corrompido ou requerer pacote adicional.";
        }
        return ds;
    }

    std::ifstream tsv(tempFile, std::ios::binary);
    std::string content;
    if (tsv.is_open()) {
        content.assign((std::istreambuf_iterator<char>(tsv)), std::istreambuf_iterator<char>());
        tsv.close();
    }
    DeleteFileA(tempFile);

    if (content.empty()) {
        ds.error_message = "Arquivo vazio ou sem dados utilizaveis apos conversao pelo rio.";
        return ds;
    }

    ds = parse_delimited(content, '\t', true);
    ds.info = info;
    ds.source_path = filepath;
    ds.import_status = "Sucesso";
    ds.import_timestamp = get_current_timestamp_str();
    return ds;
}

// -------------------------------------------------------------
// 2. High-Level Data Import (rio::import, rio::import_list)
// -------------------------------------------------------------

RioDataset Rio::import_data(const std::string& source, const RioImportOptions& opts) {
    RioFileInfo info = get_info(source);
    std::string content;
    RioDataset ds;
    ds.info = info;
    ds.source_path = source;

    // Check if source is URL
    if (info.is_url) {
        std::string err;
        if (!download_url_to_string(source, content, err)) {
            ds.error_message = err;
            return ds;
        }
    } else if (info.is_clipboard) {
        // Read text from clipboard
        if (OpenClipboard(NULL)) {
            HANDLE hData = GetClipboardData(CF_UNICODETEXT);
            if (hData) {
                wchar_t* pText = (wchar_t*)GlobalLock(hData);
                if (pText) {
                    int len = WideCharToMultiByte(CP_UTF8, 0, pText, -1, NULL, 0, NULL, NULL);
                    content.resize(len);
                    WideCharToMultiByte(CP_UTF8, 0, pText, -1, &content[0], len, NULL, NULL);
                    GlobalUnlock(hData);
                }
            }
            CloseClipboard();
        }
        if (content.empty()) {
            ds.error_message = "A area de transferencia nao contem texto utilizavel.";
            return ds;
        }
    } else {
        // Local file validation
        DWORD attrs = GetFileAttributesA(source.c_str());
        if (attrs == INVALID_FILE_ATTRIBUTES) {
            ds.error_message = "Arquivo inexistente ou inacessivel: O caminho especificado nao foi encontrado.";
            return ds;
        }

        std::string ext = to_lower(opts.format.empty() ? get_ext(source) : opts.format);

        // Check if format requires R (Excel, SPSS, Stata, SAS, RData, ODS)
        bool is_r_format = (ext == "xlsx" || ext == "xls" || ext == "xlsm" ||
                            ext == "sav" || ext == "zsav" || ext == "por" ||
                            ext == "dta" || ext == "sas7bdat" || ext == "xpt" ||
                            ext == "rds" || ext == "rda" || ext == "rdata" ||
                            ext == "ods" || ext == "fods" || ext == "parquet" || ext == "feather");

        if (is_r_format || opts.prefer_r) {
            if (has_r_environment() && has_r_package("rio")) {
                ds = import_via_r(source, opts);
                return ds;
            } else {
                if (!has_r_environment()) {
                    ds.error_message = "Dependencia ausente para formato '." + ext + "':\n"
                                       "O ambiente R nao foi encontrado no sistema.\n\n"
                                       "Procedimento:\n1. Baixe e instale o R oficial (https://cran.r-project.org)\n"
                                       "2. Execute no console do R: install.packages(c('rio', 'readxl', 'haven'))";
                } else {
                    ds.error_message = "Dependencia ausente para formato '." + ext + "':\n"
                                       "O pacote 'rio' (ou suas dependencias como 'readxl'/'haven') nao esta instalado no ambiente R.\n\n"
                                       "Procedimento:\nAbra o console do R e instale os pacotes executando:\n"
                                       "install.packages(c('rio', 'readxl', 'haven'))";
                }
                return ds;
            }
        }

        // Binary dBASE / XBase file
        if (ext == "dbf") {
            ds = parse_dbf(source);
            ds.info = info;
            ds.source_path = source;
            if (ds.rows == 0 && ds.cols == 0) {
                ds.error_message = "Arquivo DBF vazio ou corrompido.";
            } else {
                ds.import_status = "Sucesso";
                ds.import_timestamp = get_current_timestamp_str();
            }
            return ds;
        }

        // Read text file
        std::ifstream file(source, std::ios::binary);
        if (file.is_open()) {
            content.assign((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
            file.close();
        } else {
            ds.error_message = "Nao foi possivel abrir o arquivo para leitura. Verifique se ele esta em uso por outro programa.";
            return ds;
        }
    }

    if (content.empty()) {
        ds.error_message = "Arquivo vazio: O arquivo selecionado nao contem dados utilizaveis.";
        return ds;
    }

    std::string fmt = to_lower(opts.format.empty() ? info.format : opts.format);

    if (fmt == "json") {
        ds = parse_json(content);
    } else if (fmt == "xml") {
        ds = parse_xml(content);
    } else if (fmt == "html") {
        ds = parse_html(content);
    } else if (fmt == "yaml") {
        ds = parse_yaml(content);
    } else if (fmt == "arff") {
        ds = parse_arff(content);
    } else if (fmt == "dif") {
        ds = parse_dif(content);
    } else {
        // Delimited (CSV, TSV, PSV, FWF, TXT, Clipboard, URL)
        char delim = opts.delimiter;
        if (delim == 0) {
            if (fmt == "tsv" || fmt == "tab") delim = '\t';
            else if (fmt == "psv") delim = '|';
            else if (fmt == "csv") delim = detect_best_delimiter(content);
        }
        ds = parse_delimited(content, delim, opts.header);
    }

    ds.info = info;
    ds.source_path = source;

    // Extract filename basename for ds.name
    size_t last_slash = source.find_last_of("\\/");
    ds.name = (last_slash != std::string::npos) ? source.substr(last_slash + 1) : source;

    if (ds.rows == 0 && ds.cols == 0) {
        ds.error_message = "Arquivo sem dados utilizaveis ou formato incompativel.";
    } else {
        ds.import_status = "Sucesso";
        ds.import_timestamp = get_current_timestamp_str();
    }

    return ds;
}

RioDataset Rio::import_list(const std::vector<std::string>& sources,
                            bool rbind,
                            const std::string& rbind_label,
                            const RioImportOptions& opts) {
    if (sources.empty()) return RioDataset{};

    RioDataset combined = import_data(sources[0], opts);
    if (!rbind || sources.size() == 1) return combined;

    // Add rbind_label column if requested
    combined.col_names.insert(combined.col_names.begin(), rbind_label);
    combined.cols++;
    for (int r = 0; r < combined.rows; ++r) {
        combined.raw_cells[r].insert(combined.raw_cells[r].begin(), sources[0]);
        combined.values[r].insert(combined.values[r].begin(), 1.0);
    }

    for (size_t i = 1; i < sources.size(); ++i) {
        RioDataset ds = import_data(sources[i], opts);
        for (int r = 0; r < ds.rows; ++r) {
            std::vector<std::string> s_row = ds.raw_cells[r];
            std::vector<double> n_row = ds.values[r];
            s_row.insert(s_row.begin(), sources[i]);
            n_row.insert(n_row.begin(), (double)(i + 1));
            combined.raw_cells.push_back(s_row);
            combined.values.push_back(n_row);
        }
    }
    combined.rows = (int)combined.values.size();
    compute_summaries(combined);
    return combined;
}

// -------------------------------------------------------------
// 3. High-Level Data Export (rio::export)
// -------------------------------------------------------------

bool Rio::export_csv(const RioDataset& ds, const std::string& filepath, char delim) {
    std::ofstream f(filepath);
    if (!f.is_open()) return false;

    // Header
    for (int c = 0; c < ds.cols; ++c) {
        f << "\"" << ds.col_names[c] << "\"";
        if (c + 1 < ds.cols) f << delim;
    }
    f << "\n";

    // Rows
    for (int r = 0; r < ds.rows; ++r) {
        for (int c = 0; c < ds.cols; ++c) {
            if (c < (int)ds.raw_cells[r].size()) {
                std::string cellv = ds.raw_cells[r][c];
                std::string esc;
                for (char ch : cellv) { if (ch == '"') esc += '"'; esc += ch; }
                f << "\"" << esc << "\"";
            } else if (c < (int)ds.values[r].size()) {
                write_value(f, ds.values[r][c]);
            }
            if (c + 1 < ds.cols) f << delim;
        }
        f << "\n";
    }
    return true;
}

bool Rio::export_json(const RioDataset& ds, const std::string& filepath) {
    std::ofstream f(filepath);
    if (!f.is_open()) return false;

    f << "[\n";
    for (int r = 0; r < ds.rows; ++r) {
        f << "  {";
        for (int c = 0; c < ds.cols; ++c) {
            f << "\"" << ds.col_names[c] << "\": ";
            if (c < (int)ds.is_numeric_col.size() && ds.is_numeric_col[c]) {
                write_value(f, ds.values[r][c]);
            } else {
                f << "\"" << (c < (int)ds.raw_cells[r].size() ? ds.raw_cells[r][c] : "") << "\"";
            }
            if (c + 1 < ds.cols) f << ", ";
        }
        f << "}" << (r + 1 < ds.rows ? ",\n" : "\n");
    }
    f << "]\n";
    return true;
}

bool Rio::export_xml(const RioDataset& ds, const std::string& filepath) {
    std::ofstream f(filepath);
    if (!f.is_open()) return false;

    f << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    f << "<dataset name=\"" << (ds.name.empty() ? "DataVanceRioDataset" : ds.name) << "\">\n";
    for (int r = 0; r < ds.rows; ++r) {
        f << "  <record id=\"" << (r + 1) << "\">\n";
        for (int c = 0; c < ds.cols; ++c) {
            std::string tag = ds.col_names[c];
            // Sanitize tag name
            for (char& ch : tag) if (!std::isalnum((unsigned char)ch)) ch = '_';
            f << "    <" << tag << ">";
            if (c < (int)ds.raw_cells[r].size()) f << ds.raw_cells[r][c];
            else write_value(f, ds.values[r][c]);
            f << "</" << tag << ">\n";
        }
        f << "  </record>\n";
    }
    f << "</dataset>\n";
    return true;
}

bool Rio::export_html(const RioDataset& ds, const std::string& filepath) {
    std::ofstream f(filepath);
    if (!f.is_open()) return false;

    f << "<!DOCTYPE html>\n<html>\n<head>\n";
    f << "<meta charset=\"UTF-8\">\n";
    f << "<title>DataVance Rio Table</title>\n";
    f << "<style>\n";
    f << "table { border-collapse: collapse; width: 100%; font-family: Segoe UI, sans-serif; }\n";
    f << "th, td { border: 1px solid #cbd5e1; padding: 8px 12px; text-align: left; }\n";
    f << "th { background-color: #0284c7; color: white; }\n";
    f << "tr:nth-child(even) { background-color: #f8fafc; }\n";
    f << "</style>\n</head>\n<body>\n";
    f << "<h2>" << (ds.name.empty() ? "Rio Dataset Export" : ds.name) << " (" << ds.rows << " obs. x " << ds.cols << " vars)</h2>\n";
    f << "<table>\n<thead><tr>";
    for (int c = 0; c < ds.cols; ++c) f << "<th>" << ds.col_names[c] << "</th>";
    f << "</tr></thead>\n<tbody>\n";
    for (int r = 0; r < ds.rows; ++r) {
        f << "<tr>";
        for (int c = 0; c < ds.cols; ++c) {
            f << "<td>" << (c < (int)ds.raw_cells[r].size() ? ds.raw_cells[r][c] : (std::isfinite(ds.values[r][c]) ? std::to_string(ds.values[r][c]) : std::string("NA"))) << "</td>";
        }
        f << "</tr>\n";
    }
    f << "</tbody></table>\n</body></html>\n";
    return true;
}

bool Rio::export_arff(const RioDataset& ds, const std::string& filepath) {
    std::ofstream f(filepath);
    if (!f.is_open()) return false;

    f << "@relation " << (ds.name.empty() ? "DataVanceDataset" : ds.name) << "\n\n";
    for (int c = 0; c < ds.cols; ++c) {
        bool is_num = (c < (int)ds.is_numeric_col.size()) ? ds.is_numeric_col[c] : true;
        f << "@attribute \"" << ds.col_names[c] << "\" " << (is_num ? "numeric" : "string") << "\n";
    }
    f << "\n@data\n";
    for (int r = 0; r < ds.rows; ++r) {
        for (int c = 0; c < ds.cols; ++c) {
            if (c < (int)ds.raw_cells[r].size()) f << ds.raw_cells[r][c];
            else write_value(f, ds.values[r][c]);
            if (c + 1 < ds.cols) f << ",";
        }
        f << "\n";
    }
    return true;
}

bool Rio::export_yaml(const RioDataset& ds, const std::string& filepath) {
    std::ofstream f(filepath);
    if (!f.is_open()) return false;

    for (int r = 0; r < ds.rows; ++r) {
        f << "- " << ds.col_names[0] << ": " << (0 < (int)ds.raw_cells[r].size() ? ds.raw_cells[r][0] : "") << "\n";
        for (int c = 1; c < ds.cols; ++c) {
            f << "  " << ds.col_names[c] << ": " << (c < (int)ds.raw_cells[r].size() ? ds.raw_cells[r][c] : "") << "\n";
        }
    }
    return true;
}

bool Rio::export_data(const RioDataset& dataset,
                      const std::string& destination,
                      const std::string& format,
                      const RioExportOptions& opts) {
    std::string fmt = to_lower(format.empty() ? get_ext(destination) : format);

    if (fmt == "json") return export_json(dataset, destination);
    if (fmt == "xml") return export_xml(dataset, destination);
    if (fmt == "html" || fmt == "htm") return export_html(dataset, destination);
    if (fmt == "arff") return export_arff(dataset, destination);
    if (fmt == "yaml" || fmt == "yml") return export_yaml(dataset, destination);
    if (fmt == "tsv" || fmt == "tab") return export_csv(dataset, destination, '\t');
    if (fmt == "psv") return export_csv(dataset, destination, '|');

    // Default to CSV
    return export_csv(dataset, destination, opts.delimiter);
}

// -------------------------------------------------------------
// 4. File Conversion (rio::convert)
// -------------------------------------------------------------

bool Rio::convert_data(const std::string& in_file,
                       const std::string& out_file,
                       const RioImportOptions& in_opts,
                       const RioExportOptions& out_opts) {
    RioDataset ds = import_data(in_file, in_opts);
    if (ds.rows == 0 && ds.cols == 0) return false;
    return export_data(ds, out_file, "", out_opts);
}

// -------------------------------------------------------------
// 5. Data Attributes and Characterization
// -------------------------------------------------------------

RioDataset Rio::characterize(const RioDataset& ds) {
    RioDataset res = ds;
    for (int c = 0; c < res.cols; ++c) {
        res.is_numeric_col[c] = false;
        res.summaries[c].type_name = "Character";
    }
    return res;
}

RioDataset Rio::factorize(const RioDataset& ds) {
    RioDataset res = ds;
    for (int c = 0; c < res.cols; ++c) {
        if (!res.is_numeric_col[c]) {
            res.summaries[c].type_name = "Factor";
        }
    }
    return res;
}

// -------------------------------------------------------------
// 6. Inspection & Dashboard Reporting
// -------------------------------------------------------------

std::string Rio::generate_dashboard_report(const RioDataset& ds) {
    std::ostringstream oss;

    oss << "=========================================================================================\n";
    oss << "            PACOTE RIO (R) - IMPORTACAO AUTOMATICA DE BANCO DE DADOS                     \n";
    oss << "           DataVance Swiss-Army Knife for Data I/O (Versao 1.3.0 Engine)                 \n";
    oss << "=========================================================================================\n\n";

    // 1. File Metadata & Diagnostics (rio::get_info)
    oss << "[DIAGNOSTICO E METADADOS DO ARQUIVO (rio::get_info)]\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "  Arquivo / Origem:       " << ds.info.file << "\n";
    oss << "  Extensao Detectada:     " << (ds.info.input.empty() ? "(Sem extensao explicita)" : ds.info.input) << "\n";
    oss << "  Formato Identificado:   " << ds.info.format_name << " [Codigo Rio: " << ds.info.format << "]\n";
    oss << "  Classificacao R/Rio:    data.frame (" << ds.rows << " linhas x " << ds.cols << " colunas)\n";
    oss << "  Tipo de Suporte:        " << ds.info.type_str << " (Motor nativo C++ de alta precisao)\n";
    oss << "  Funcao de Leitura Rio:  " << ds.info.import_function << "\n";
    oss << "  Funcao de Escrita Rio:  " << ds.info.export_function << "\n";
    if (!ds.info.file_size_formatted.empty()) {
        oss << "  Tamanho do Arquivo:     " << ds.info.file_size_formatted << " (" << ds.info.file_size_bytes << " bytes)\n";
    }
    if (!ds.import_timestamp.empty()) {
        oss << "  Data/Hora Importacao:   " << ds.import_timestamp << "\n";
    }
    oss << "  Status da Importacao:   " << (ds.import_status.empty() ? "Concluida com sucesso" : ds.import_status) << "\n";
    oss << "  Status de Integracao:   Base carregada e sincronizada com o Dashboard de Analise\n\n";

    // 2. Variable Summary (rio::str & summary)
    oss << "[ESTRUTURA DAS VARIAVEIS (rio::str & summary)]\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << std::left << std::setw(6)  << "No"
        << std::left << std::setw(20) << "Variavel"
        << std::left << std::setw(18) << "Tipo"
        << std::right << std::setw(8) << "Validos"
        << std::right << std::setw(8) << "NAs"
        << std::right << std::setw(11) << "Minimo"
        << std::right << std::setw(11) << "Media"
        << std::right << std::setw(11) << "Maximo"
        << std::right << std::setw(11) << "Desv.Pad."
        << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";

    for (int c = 0; c < ds.cols; ++c) {
        const auto& cs = ds.summaries[c];
        oss << std::left << std::setw(6)  << (c + 1)
            << std::left << std::setw(20) << (cs.name.size() > 18 ? cs.name.substr(0, 15) + "..." : cs.name)
            << std::left << std::setw(18) << cs.type_name
            << std::right << std::setw(8) << cs.valid_count
            << std::right << std::setw(8) << cs.missing_count;

        if (cs.is_numeric) {
            oss << std::right << std::setw(11) << std::fixed << std::setprecision(2) << cs.min_val
                << std::right << std::setw(11) << std::fixed << std::setprecision(2) << cs.mean_val
                << std::right << std::setw(11) << std::fixed << std::setprecision(2) << cs.max_val
                << std::right << std::setw(11) << std::fixed << std::setprecision(2) << cs.sd_val;
        } else {
            oss << std::right << std::setw(11) << "-"
                << std::right << std::setw(11) << "-"
                << std::right << std::setw(11) << "-"
                << std::right << std::setw(11) << "-";
        }
        oss << "\n";
    }
    oss << "-----------------------------------------------------------------------------------------\n\n";

    // 3. Head Preview (Primeiras 10 linhas)
    oss << "[PREVIA DOS DADOS (Primeiras " << std::min(10, ds.rows) << " linhas / head)]\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << std::left << std::setw(6) << "Obs";
    for (int c = 0; c < std::min(8, ds.cols); ++c) {
        std::string n = ds.col_names[c];
        if (n.size() > 11) n = n.substr(0, 8) + "...";
        oss << std::right << std::setw(12) << n;
    }
    if (ds.cols > 8) oss << "   [+" << (ds.cols - 8) << " colunas...]";
    oss << "\n";
    oss << "-----------------------------------------------------------------------------------------\n";

    int preview_rows = std::min(10, ds.rows);
    for (int r = 0; r < preview_rows; ++r) {
        oss << std::left << std::setw(6) << (r + 1);
        for (int c = 0; c < std::min(8, ds.cols); ++c) {
            std::string cell = (c < (int)ds.raw_cells[r].size()) ? ds.raw_cells[r][c] : "";
            if (cell.size() > 10) cell = cell.substr(0, 7) + "...";
            oss << std::right << std::setw(12) << cell;
        }
        oss << "\n";
    }
    if (ds.rows > preview_rows) {
        oss << "... (" << (ds.rows - preview_rows) << " observacoes restantes omitidas na previa)\n";
    }
    oss << "-----------------------------------------------------------------------------------------\n\n";

    // 4. Instructions for dashboard analysis
    oss << "[SINCRONIZACAO COM MODULOS DE ANALISE DO DATAVANCE]\n";
    oss << "-----------------------------------------------------------------------------------------\n";
    oss << "* ANOVA e Delineamentos:  Parametros pre-ajustados (K=" << ds.cols << " tratamentos, R=" << ds.rows << " repeticoes).\n";
    oss << "* Estatistica Descritiva: Execute na aba '4. Descritiva e Normalidade' para testes completos.\n";
    oss << "* Regressao e Curvas:     Primeira coluna (X) e segunda (Y) disponiveis para ajuste polinomial.\n";
    oss << "* Analise Multivariada:   " << ds.cols << " variaveis numericas preparadas para ACP / PCA.\n";
    oss << "* Graficos Visuais:       Prontos para renderizacao de medias e curvas na aba '8. Graficos'.\n";
    oss << "=========================================================================================\n";

    return oss.str();
}

// -------------------------------------------------------------
// RioDataset Helper Implementations
// -------------------------------------------------------------

DataMatrix RioDataset::to_data_matrix() const {
    DataMatrix mat;
    mat.rows = rows;
    mat.cols = cols;
    mat.col_names = col_names;
    mat.row_names = row_names;
    mat.values = values;
    return mat;
}

std::vector<double> RioDataset::flatten_numeric() const {
    std::vector<double> flat;
    flat.reserve(rows * cols);
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            if (c < (int)values[r].size()) {
                flat.push_back(values[r][c]);
            }
        }
    }
    return flat;
}

std::vector<double> RioDataset::get_numeric_column(int col_idx) const {
    std::vector<double> col;
    if (col_idx < 0 || col_idx >= cols) return col;
    col.reserve(rows);
    for (int r = 0; r < rows; ++r) {
        if (col_idx < (int)values[r].size()) {
            col.push_back(values[r][col_idx]);
        }
    }
    return col;
}

std::vector<std::vector<double>> RioDataset::get_numeric_matrix() const {
    std::vector<int> num_indices;
    for (int c = 0; c < cols; ++c) {
        if (c < (int)is_numeric_col.size() && is_numeric_col[c]) {
            num_indices.push_back(c);
        }
    }

    if (num_indices.empty()) return values;

    std::vector<std::vector<double>> res(rows, std::vector<double>(num_indices.size()));
    for (int r = 0; r < rows; ++r) {
        for (size_t i = 0; i < num_indices.size(); ++i) {
            int c = num_indices[i];
            res[r][i] = (c < (int)values[r].size()) ? values[r][c] : 0.0;
        }
    }
    return res;
}

} // namespace rio
} // namespace data
} // namespace datavance
