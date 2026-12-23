// Analysis handlers, data I/O and exports for the DataVance main window.
// The window shell (layout, theme, painting, message routing) lives in main_shell.cpp.
#include "main_window.h"
#include "../data/demo_data.h"
#include "../data/docx_writer.h"
#include "../core/nonlinear.h"
#include "../core/effect_size.h"
#include "../core/ancova.h"
#include "../core/repeated.h"
#include "../core/correlation.h"
#include "../core/distributions.h"
#include <commdlg.h>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <cmath>
#include <map>
#include <limits>
#include <cstring>
#include <ctime>
#include <functional>
#include "../core/normality.h"

namespace datavance {
namespace ui {

// =============================================================
// Reading the data editor as a table
// =============================================================
namespace {

const double kNaN = std::numeric_limits<double>::quiet_NaN();

// Role of a column, inferred from its header name
enum class Role { None, Trt, Blk, Rep, Row, Col, A, B, C, Loc };

std::string normalize_name(const std::string& s) {
    std::string out;
    for (unsigned char ch : s) {
        if (ch >= 0x80) continue;                 // drop accents (UTF-8 bytes)
        if (std::isalnum(ch)) out += (char)std::tolower(ch);
    }
    return out;
}

bool starts_with(const std::string& s, const char* p) {
    return s.rfind(p, 0) == 0;
}

Role role_from_name(const std::string& name) {
    std::string n = normalize_name(name);
    if (n.empty()) return Role::None;
    if (n == "a" || n == "fa" || n == "fatora" || n == "fator1") return Role::A;
    if (n == "b" || n == "fb" || n == "fatorb" || n == "fator2") return Role::B;
    if (n == "c" || n == "fc" || n == "fatorc" || n == "fator3") return Role::C;
    // Names with digits are treatment columns of a wide table ("Trat1", "T2")
    for (char ch : n) if (std::isdigit((unsigned char)ch)) return Role::None;
    if (starts_with(n, "subp")) return Role::B;
    // Experiment of a joint analysis: Local, Ano, Safra, Ambiente, Experimento...
    if (starts_with(n, "local") || starts_with(n, "ambiente") || n == "amb" || n == "ano" || n == "anos" || starts_with(n, "safra") ||
        starts_with(n, "experimento") || n == "exp" || n == "site" || starts_with(n, "municip") || n == "cidade" || n == "fazenda" ||
        n == "env" || n == "environment" || n == "location" || n == "year") return Role::Loc;
    // Time of evaluation (split plot in time): Tempo, Dia(s), Epoca, Avaliacao, Semana, Mes, DAS/DAP/DAE/DAT
    if (starts_with(n, "tempo") || n == "dia" || n == "dias" || starts_with(n, "epoca") || starts_with(n, "avalia") ||
        starts_with(n, "semana") || n == "mes" || n == "meses" || n == "das" || n == "dap" || n == "dae" || n == "dat" ||
        n == "time" || n == "day" || n == "days") return Role::B;
    if (starts_with(n, "parc")) return Role::A;
    if (starts_with(n, "trat") || n == "trt" || starts_with(n, "tratamento")) return Role::Trt;
    if (starts_with(n, "dose") || starts_with(n, "dosag") || starts_with(n, "nivel") || starts_with(n, "niveis")) return Role::Trt;
    if (starts_with(n, "bloc") || n == "bl" || n == "block") return Role::Blk;
    if (starts_with(n, "rep")) return Role::Rep;
    if (starts_with(n, "lin") || n == "row") return Role::Row;
    if (starts_with(n, "colun") || n == "col" || n == "column") return Role::Col;
    return Role::None;
}

struct InputTable {
    data::DataMatrix m;
    std::vector<bool> numeric;   // column holds numbers (missing cells allowed)
    std::vector<bool> text;      // column holds labels
    std::vector<Role> role;
    bool has_header = false;

    int rows() const { return m.rows; }
    int cols() const { return m.cols; }
    double val(int r, int c) const {
        if (r < 0 || r >= m.rows || c < 0 || c >= (int)m.values[r].size()) return kNaN;
        return m.values[r][c];
    }
    std::string cell(int r, int c) const {
        if (r < 0 || r >= (int)m.raw_cells.size() || c < 0 || c >= (int)m.raw_cells[r].size()) return "";
        std::string s = m.raw_cells[r][c];
        while (!s.empty() && (s.back() == ' ' || s.back() == '\r')) s.pop_back();
        while (!s.empty() && s.front() == ' ') s.erase(s.begin());
        return s;
    }
    std::string name(int c) const {
        return (c >= 0 && c < (int)m.col_names.size()) ? m.col_names[c] : ("Col " + std::to_string(c + 1));
    }
    int find_role(Role r) const {
        for (int c = 0; c < cols(); ++c) if (role[c] == r) return c;
        return -1;
    }
    // Numeric columns that are not design factors (candidate response variables)
    std::vector<int> response_cols() const {
        std::vector<int> v;
        for (int c = 0; c < cols(); ++c) if (numeric[c] && role[c] == Role::None) v.push_back(c);
        return v;
    }
    bool is_long() const {
        if (cols() < 2) return false;
        for (int c = 0; c < cols(); ++c) if (role[c] != Role::None || text[c]) return true;
        return false;
    }
};

std::string get_edit_utf8(HWND edit_ctrl) {
    int len = GetWindowTextLengthW(edit_ctrl);
    if (len <= 0) return "";
    std::wstring wtext(len + 1, L'\0');
    GetWindowTextW(edit_ctrl, &wtext[0], len + 1);
    wtext.resize(len);
    return string_utils::wide_to_utf8(wtext);
}

InputTable read_input_table(HWND edit_ctrl) {
    InputTable t;
    t.m = data::FileIO::parse_table_text(get_edit_utf8(edit_ctrl));
    int nc = t.m.cols;
    t.numeric.assign(nc, false);
    t.text.assign(nc, false);
    t.role.assign(nc, Role::None);
    for (int c = 0; c < nc; ++c) {
        if (c < (int)t.m.col_names.size() && t.m.col_names[c] != "Col " + std::to_string(c + 1)) t.has_header = true;
    }
    for (int c = 0; c < nc; ++c) {
        int n_num = 0, n_txt = 0;
        for (int r = 0; r < t.m.rows; ++r) {
            std::string s = t.cell(r, c);
            if (s.empty()) continue;
            bool ok = false;
            data::FileIO::parse_number(s, &ok);
            if (ok) ++n_num;
            else if (!std::isnan(t.val(r, c)) || (s != "NA" && s != "na" && s != "." && s != "-" && s != "NaN")) ++n_txt;
        }
        t.numeric[c] = n_num > 0 && n_txt == 0;
        t.text[c] = n_txt > 0;
    }
    if (t.has_header) {
        for (int c = 0; c < nc; ++c) t.role[c] = role_from_name(t.m.col_names[c]);
    }
    return t;
}

// A factor column turned into level indices (levels in order of first appearance)
struct Factor {
    std::vector<std::string> levels;
    std::vector<int> idx;   // per row, -1 when empty
};

Factor make_factor(const InputTable& t, int c) {
    Factor f;
    f.idx.assign(t.rows(), -1);
    std::map<std::string, int> pos;
    for (int r = 0; r < t.rows(); ++r) {
        std::string s = t.cell(r, c);
        if (s.empty()) continue;
        auto it = pos.find(s);
        if (it == pos.end()) {
            int id = (int)f.levels.size();
            pos[s] = id;
            f.levels.push_back(s);
            f.idx[r] = id;
        } else {
            f.idx[r] = it->second;
        }
    }
    return f;
}

std::string fmt_count(int n, const char* singular, const char* plural) {
    return std::to_string(n) + " " + (n == 1 ? singular : plural);
}

std::string join_names(const std::vector<std::string>& v, size_t max_items = 6) {
    std::string s;
    for (size_t i = 0; i < v.size() && i < max_items; ++i) {
        if (i) s += ", ";
        s += v[i];
    }
    if (v.size() > max_items) s += ", ...";
    return s;
}

std::vector<std::string> default_names(const char* prefix, int n) {
    std::vector<std::string> v;
    for (int i = 0; i < n; ++i) v.push_back(std::string(prefix) + std::to_string(i + 1));
    return v;
}

// Factor columns and response for a long-format table.
// needed: roles the design requires, in the order unnamed label columns fill them.
struct LongLayout {
    std::map<Role, int> col;   // role -> column
    int response = -1;
    std::string note;
    std::string error;
};

LongLayout map_long_layout(const InputTable& t, const std::vector<Role>& needed) {
    LongLayout L;
    std::vector<bool> used(t.cols(), false);
    bool factorial = std::find(needed.begin(), needed.end(), Role::B) != needed.end();
    auto is_factor_role = [](Role r) { return r == Role::A || r == Role::B || r == Role::C; };
    for (Role r : needed) {
        int c = t.find_role(r);
        // Accepted aliases
        if (c < 0 && r == Role::Trt) c = t.find_role(Role::A);
        if (c < 0 && r == Role::A && !factorial) c = t.find_role(Role::Trt);
        if (c >= 0 && !used[c]) { L.col[r] = c; used[c] = true; }
    }
    // Unnamed label columns (and, in factorials, a Trat/Dose column) fill the remaining roles, left to right
    for (Role r : needed) {
        if (L.col.count(r)) continue;
        for (int c = 0; c < t.cols(); ++c) {
            if (used[c]) continue;
            bool label = t.text[c] && t.role[c] == Role::None;
            bool trt_as_factor = factorial && is_factor_role(r) && t.role[c] == Role::Trt;
            if (label || trt_as_factor) { L.col[r] = c; used[c] = true; break; }
        }
    }
    // A split-plot or factorial in blocks may call its blocks "Rep"
    for (Role r : needed) {
        if (!L.col.count(r) && r == Role::Blk) {
            int c = t.find_role(Role::Rep);
            if (c >= 0 && !used[c]) {
                L.col[r] = c; used[c] = true;
                L.note += "A coluna '" + t.name(c) + "' foi usada como blocos.\n";
            }
        }
    }
    for (Role r : needed) {
        if (!L.col.count(r)) {
            const char* what = "fator";
            switch (r) {
                case Role::Trt: what = "Trat (tratamentos)"; break;
                case Role::Blk: what = "Bloco"; break;
                case Role::Row: what = "Linha"; break;
                case Role::Col: what = "Coluna"; break;
                case Role::A: what = "A (fator A / parcela)"; break;
                case Role::B: what = "B (fator B / subparcela)"; break;
                case Role::C: what = "C (fator C)"; break;
                case Role::Loc: what = "Local (ou Ano, Safra, Ambiente)"; break;
                default: break;
            }
            L.error = std::string("Falta a coluna ") + what + ".\n"
                      "Nomeie as colunas na primeira linha (ex.: Trat, Bloco, Valor) ou use o botao "
                      "'Carregar exemplo' para ver o formato esperado.";
            return L;
        }
    }
    std::vector<int> resp;
    for (int c : t.response_cols()) if (!used[c]) resp.push_back(c);
    if (resp.empty()) {
        L.error = "Nenhuma coluna numerica de resposta foi encontrada (ex.: Valor, Produtividade).";
        return L;
    }
    L.response = resp[0];
    if (resp.size() > 1) {
        std::vector<std::string> others;
        for (size_t i = 1; i < resp.size(); ++i) others.push_back(t.name(resp[i]));
        L.note += "Variavel resposta analisada: '" + t.name(L.response) + "'. Outras colunas numericas ignoradas: " +
                  join_names(others) + " (para analisa-las, deixe a coluna desejada logo apos os fatores).\n";
    }
    return L;
}

// Groups of observations (one per treatment), for DIC, Kruskal-Wallis, Bartlett, Mann-Whitney
struct Groups {
    std::vector<std::vector<double>> data;
    std::vector<std::string> names;
    std::string note;
    std::string error;
};

// Treatments x blocks matrix, for DBC, Friedman, Cochran
struct TwoWay {
    std::vector<std::vector<double>> data;   // [treatment][block]
    std::vector<std::string> trt_names;
    std::vector<std::string> blk_names;
    std::string note;
    std::string error;
    int n_missing = 0;          // plots without a value (estimated in the ANOVA)
};

// groups_hint: number of groups for a single column of values (0 = unknown)
Groups build_groups(const InputTable& t, int groups_hint, int reps_hint) {
    Groups g;
    if (t.rows() == 0) { g.error = "Nao ha dados. Cole ou digite os valores na secao Dados."; return g; }
    int missing = 0;
    if (t.is_long()) {
        LongLayout L = map_long_layout(t, { Role::Trt });
        if (!L.error.empty()) { g.error = L.error; return g; }
        Factor f = make_factor(t, L.col[Role::Trt]);
        g.names = f.levels;
        g.data.assign(f.levels.size(), {});
        for (int r = 0; r < t.rows(); ++r) {
            double v = t.val(r, L.response);
            if (f.idx[r] < 0) continue;
            if (std::isnan(v)) { ++missing; continue; }
            g.data[f.idx[r]].push_back(v);
        }
        g.note = L.note + "Formato longo: grupos na coluna '" + t.name(L.col[Role::Trt]) + "', resposta em '" + t.name(L.response) + "'.\n";
    } else {
        std::vector<int> num = t.response_cols();
        if (num.size() >= 2) {
            for (int c : num) {
                std::vector<double> col;
                for (int r = 0; r < t.rows(); ++r) {
                    double v = t.val(r, c);
                    if (std::isnan(v)) { ++missing; continue; }
                    col.push_back(v);
                }
                g.data.push_back(col);
                g.names.push_back(t.has_header ? t.name(c) : "T" + std::to_string(g.names.size() + 1));
            }
            g.note = "Formato largo: cada coluna e um tratamento/grupo, cada linha uma repeticao.\n";
        } else if (num.size() == 1) {
            std::vector<double> vals;
            for (int r = 0; r < t.rows(); ++r) {
                double v = t.val(r, num[0]);
                if (!std::isnan(v)) vals.push_back(v); else ++missing;
            }
            int k = groups_hint;
            if (k < 2) { g.error = "Informe o numero de tratamentos/grupos (ou use uma coluna Trat com os nomes)."; return g; }
            int n = (int)vals.size();
            int r = reps_hint > 0 ? reps_hint : (n % k == 0 ? n / k : 0);
            if (r <= 0 || r * k != n) {
                g.error = "Coluna unica com " + std::to_string(n) + " valores nao se divide em " + std::to_string(k) +
                          " grupos" + (reps_hint > 0 ? " de " + std::to_string(reps_hint) + " repeticoes" : " iguais") +
                          ".\nConfira os campos ou use o formato longo (colunas Trat e Valor), que aceita grupos de tamanhos diferentes.";
                return g;
            }
            for (int i = 0; i < k; ++i) {
                g.data.emplace_back(vals.begin() + i * r, vals.begin() + (i + 1) * r);
                g.names.push_back("T" + std::to_string(i + 1));
            }
            g.note = "Coluna unica: valores lidos em sequencia, " + fmt_count(k, "grupo", "grupos") + " de " +
                     fmt_count(r, "valor", "valores") + " (T1 primeiro).\n";
        } else {
            g.error = "Nenhuma coluna numerica foi encontrada nos dados.";
            return g;
        }
    }
    // Drop empty groups (levels whose values are all missing)
    for (size_t i = g.data.size(); i-- > 0;) {
        if (g.data[i].empty()) {
            g.note += "Grupo '" + g.names[i] + "' sem valores validos foi ignorado.\n";
            g.data.erase(g.data.begin() + i);
            g.names.erase(g.names.begin() + i);
        }
    }
    if (missing > 0) g.note += fmt_count(missing, "valor ausente (NA ou vazio) foi ignorado", "valores ausentes (NA ou vazios) foram ignorados") + ".\n";
    return g;
}

TwoWay build_two_way(const InputTable& t, int groups_hint, int blocks_hint) {
    TwoWay w;
    if (t.rows() == 0) { w.error = "Nao ha dados. Cole ou digite os valores na secao Dados."; return w; }
    if (t.is_long()) {
        LongLayout L = map_long_layout(t, { Role::Trt, Role::Blk });
        if (!L.error.empty()) { w.error = L.error; return w; }
        Factor ft = make_factor(t, L.col[Role::Trt]);
        Factor fb = make_factor(t, L.col[Role::Blk]);
        w.trt_names = ft.levels;
        w.blk_names = fb.levels;
        w.data.assign(ft.levels.size(), std::vector<double>(fb.levels.size(), kNaN));
        for (int r = 0; r < t.rows(); ++r) {
            if (ft.idx[r] < 0 || fb.idx[r] < 0) continue;
            double& cellv = w.data[ft.idx[r]][fb.idx[r]];
            if (!std::isnan(cellv)) {
                w.error = "Ha mais de uma observacao para o tratamento '" + ft.levels[ft.idx[r]] + "' no bloco '" +
                          fb.levels[fb.idx[r]] + "'. Em blocos, cada tratamento aparece uma vez por bloco.";
                return w;
            }
            cellv = t.val(r, L.response);
        }
        w.note = L.note + "Formato longo: tratamentos em '" + t.name(L.col[Role::Trt]) + "', blocos em '" +
                 t.name(L.col[Role::Blk]) + "', resposta em '" + t.name(L.response) + "'.\n";
    } else {
        std::vector<int> num = t.response_cols();
        if (num.size() >= 2) {
            w.data.assign(num.size(), std::vector<double>(t.rows(), kNaN));
            for (size_t i = 0; i < num.size(); ++i) {
                w.trt_names.push_back(t.has_header ? t.name(num[i]) : "T" + std::to_string(i + 1));
                for (int r = 0; r < t.rows(); ++r) w.data[i][r] = t.val(r, num[i]);
            }
            w.blk_names = default_names("B", t.rows());
            w.note = "Formato largo: cada coluna e um tratamento, cada linha um bloco.\n";
        } else if (num.size() == 1) {
            std::vector<double> vals;
            for (int r = 0; r < t.rows(); ++r) vals.push_back(t.val(r, num[0]));
            int k = groups_hint;
            int n = (int)vals.size();
            int b = blocks_hint > 0 ? blocks_hint : (k > 0 && n % k == 0 ? n / k : 0);
            if (k < 2 || b < 2 || k * b != n) {
                w.error = "Coluna unica com " + std::to_string(n) + " valores, mas sao necessarios tratamentos x blocos = " +
                          std::to_string(std::max(k, 0)) + " x " + std::to_string(std::max(b, 0)) + ".\n"
                          "Confira os campos ou use o formato longo (colunas Trat, Bloco e Valor).";
                return w;
            }
            w.data.assign(k, std::vector<double>(b, kNaN));
            for (int i = 0; i < k; ++i)
                for (int j = 0; j < b; ++j) w.data[i][j] = vals[i * b + j];
            w.trt_names = default_names("T", k);
            w.blk_names = default_names("B", b);
            w.note = "Coluna unica: valores do tratamento 1 em todos os blocos, depois do tratamento 2, e assim por diante.\n";
        } else {
            w.error = "Nenhuma coluna numerica foi encontrada nos dados.";
            return w;
        }
    }
    for (size_t i = 0; i < w.data.size(); ++i)
        for (size_t j = 0; j < w.data[i].size(); ++j)
            if (std::isnan(w.data[i][j])) ++w.n_missing;
    return w;
}

// Two crossed factors with replicates or blocks: data[a][b][r]
struct ThreeWay {
    std::vector<std::vector<std::vector<double>>> data;
    std::vector<std::string> a_names, b_names;
    std::string a_label = "Fator A", b_label = "Fator B";
    std::string note;
    std::string error;
    int n_missing = 0;          // plots without a value (DBC) or absent replicates (DIC)
};

ThreeWay build_crossed(const InputTable& t, bool by_block, int a_hint, int b_hint, int r_hint,
                       const char* a_default, const char* b_default) {
    ThreeWay w;
    w.a_label = a_default;
    w.b_label = b_default;
    if (t.rows() == 0) { w.error = "Nao ha dados. Cole ou digite os valores na secao Dados."; return w; }
    if (t.is_long()) {
        std::vector<Role> need = { Role::A, Role::B };
        if (by_block) need.push_back(Role::Blk);
        LongLayout L = map_long_layout(t, need);
        if (!L.error.empty()) { w.error = L.error; return w; }
        Factor fa = make_factor(t, L.col[Role::A]);
        Factor fb = make_factor(t, L.col[Role::B]);
        w.a_names = fa.levels;
        w.b_names = fb.levels;
        if (t.has_header) {
            w.a_label = t.name(L.col[Role::A]);
            w.b_label = t.name(L.col[Role::B]);
        }
        int na = (int)fa.levels.size(), nb = (int)fb.levels.size();
        if (by_block) {
            Factor fk = make_factor(t, L.col[Role::Blk]);
            int nk = (int)fk.levels.size();
            w.data.assign(na, std::vector<std::vector<double>>(nb, std::vector<double>(nk, kNaN)));
            for (int r = 0; r < t.rows(); ++r) {
                if (fa.idx[r] < 0 || fb.idx[r] < 0 || fk.idx[r] < 0) continue;
                double& cellv = w.data[fa.idx[r]][fb.idx[r]][fk.idx[r]];
                if (!std::isnan(cellv)) {
                    w.error = "Ha mais de uma observacao para " + fa.levels[fa.idx[r]] + " x " + fb.levels[fb.idx[r]] +
                              " no bloco '" + fk.levels[fk.idx[r]] + "'.";
                    return w;
                }
                cellv = t.val(r, L.response);
            }
            for (int i = 0; i < na; ++i)
                for (int j = 0; j < nb; ++j)
                    for (int k = 0; k < nk; ++k)
                        if (std::isnan(w.data[i][j][k])) ++w.n_missing;
            w.note = L.note + "Formato longo: " + w.a_label + " (" + std::to_string(na) + " niveis) x " + w.b_label + " (" +
                     std::to_string(nb) + " niveis), blocos em '" + t.name(L.col[Role::Blk]) + "' (" + std::to_string(nk) +
                     "), resposta em '" + t.name(L.response) + "'.\n";
        } else {
            std::vector<std::vector<std::vector<double>>> cells(na, std::vector<std::vector<double>>(nb));
            int missing = 0;
            for (int r = 0; r < t.rows(); ++r) {
                if (fa.idx[r] < 0 || fb.idx[r] < 0) continue;
                double v = t.val(r, L.response);
                if (std::isnan(v)) { ++missing; continue; }
                cells[fa.idx[r]][fb.idx[r]].push_back(v);
            }
            size_t reps = 0;
            for (int i = 0; i < na; ++i)
                for (int j = 0; j < nb; ++j) reps = std::max(reps, cells[i][j].size());
            for (int i = 0; i < na; ++i)
                for (int j = 0; j < nb; ++j) {
                    if (cells[i][j].empty()) {
                        w.error = "A combinacao " + fa.levels[i] + " x " + fb.levels[j] + " nao tem nenhuma observacao.\n"
                                  "Todas as combinacoes dos fatores precisam de pelo menos uma parcela.";
                        return w;
                    }
                    w.n_missing += (int)(reps - cells[i][j].size());
                    cells[i][j].resize(reps, kNaN);
                }
            w.data = cells;
            w.note = L.note + "Formato longo: " + w.a_label + " (" + std::to_string(na) + " niveis) x " + w.b_label + " (" +
                     std::to_string(nb) + " niveis), " + fmt_count((int)reps, "repeticao", "repeticoes") + ", resposta em '" +
                     t.name(L.response) + "'.\n";
            if (missing > 0) w.note += fmt_count(missing, "valor ausente ignorado", "valores ausentes ignorados") + ".\n";
        }
    } else {
        std::vector<int> num = t.response_cols();
        if (num.size() != 1) {
            w.error = "Para fatorial e parcelas subdivididas use o formato longo, com uma coluna para cada fator, "
                      "por exemplo:\n\nA\tB\tBloco\tValor\nA1\tB1\t1\t44,0\n\nou uma unica coluna de valores na ordem A, B, repeticao.";
            return w;
        }
        std::vector<double> vals;
        for (int r = 0; r < t.rows(); ++r) vals.push_back(t.val(r, num[0]));
        int a = a_hint, b = b_hint, r = r_hint;
        int n = (int)vals.size();
        if (a < 2 || b < 2 || r < 2 || a * b * r != n) {
            w.error = "Coluna unica com " + std::to_string(n) + " valores, mas os campos indicam " + std::to_string(std::max(a, 0)) +
                      " x " + std::to_string(std::max(b, 0)) + " x " + std::to_string(std::max(r, 0)) + " = " +
                      std::to_string(std::max(a, 0) * std::max(b, 0) * std::max(r, 0)) + " valores.\n"
                      "Confira os campos ou use o formato longo (colunas A, B, Bloco/Rep e Valor).";
            return w;
        }
        for (double v : vals) if (std::isnan(v)) ++w.n_missing;
        w.data.assign(a, std::vector<std::vector<double>>(b, std::vector<double>(r)));
        int idx = 0;
        for (int i = 0; i < a; ++i)
            for (int j = 0; j < b; ++j)
                for (int k = 0; k < r; ++k) w.data[i][j][k] = vals[idx++];
        w.a_names = default_names("A", a);
        w.b_names = default_names("B", b);
        w.note = "Coluna unica: valores lidos na ordem A1-B1 (todas as repeticoes), A1-B2, ..., depois A2.\n";
    }
    return w;
}

// Factorial A x B plus an additional treatment: rows whose A (or B) is "Testemunha", "Adicional",
// "Controle"... or empty belong to the additional treatment
struct AdditionalLayout {
    std::vector<std::vector<std::vector<double>>> data;   // data[a][b][rep or block]
    std::vector<double> additional;
    std::vector<std::string> a_names, b_names;
    std::string a_label = "Fator A", b_label = "Fator B", add_label = "Adicional";
    std::string note, error;
};

bool is_additional_label(const std::string& raw) {
    std::string n = normalize_name(raw);
    if (n.empty() || raw == "-") return true;
    for (const char* k : { "adicional", "testemunha", "controle", "control", "padrao", "ad", "test", "check" })
        if (n == k) return true;
    return starts_with(n, "testem") || starts_with(n, "adicion");
}

AdditionalLayout build_additional(const InputTable& t, bool by_block) {
    AdditionalLayout w;
    if (t.rows() == 0) { w.error = "Nao ha dados. Cole ou digite os valores na secao Dados."; return w; }
    if (!t.is_long()) {
        w.error = "Use o formato longo, por exemplo:\n\nFonte\tDose\tBloco\tValor\nUreia\t50\t1\t38,2\n...\n"
                  "Testemunha\t0\t1\t26,0\n\nAs linhas do tratamento adicional tem 'Testemunha' (ou Adicional, Controle, ou vazio) na coluna do fator A ou B.";
        return w;
    }
    std::vector<Role> need = { Role::A, Role::B };
    if (by_block) need.push_back(Role::Blk);
    LongLayout L = map_long_layout(t, need);
    if (!L.error.empty()) { w.error = L.error; return w; }
    int ca = L.col[Role::A], cb = L.col[Role::B];
    if (t.has_header) { w.a_label = t.name(ca); w.b_label = t.name(cb); }
    std::map<std::string, int> pa, pb, pk;
    std::vector<int> ia(t.rows(), -1), ib(t.rows(), -1), ik(t.rows(), 0);
    std::vector<char> is_add(t.rows(), 0);
    std::vector<std::string> blk_levels;
    bool any_add = false;
    for (int r = 0; r < t.rows(); ++r) {
        std::string sa = t.cell(r, ca), sb = t.cell(r, cb);
        if (is_additional_label(sa) || is_additional_label(sb)) {
            if (sa.empty() && sb.empty() && std::isnan(t.val(r, L.response))) continue;
            is_add[r] = 1;
            if (!any_add) {
                std::string lbl = !sa.empty() && is_additional_label(sa) && normalize_name(sa).size() > 0 ? sa
                                : (!sb.empty() && is_additional_label(sb) && normalize_name(sb).size() > 0 ? sb : "Adicional");
                w.add_label = lbl;
            }
            any_add = true;
        } else {
            if (!pa.count(sa)) { pa[sa] = (int)w.a_names.size(); w.a_names.push_back(sa); }
            if (!pb.count(sb)) { pb[sb] = (int)w.b_names.size(); w.b_names.push_back(sb); }
            ia[r] = pa[sa]; ib[r] = pb[sb];
        }
        if (by_block) {
            std::string sk = t.cell(r, L.col[Role::Blk]);
            if (!pk.count(sk)) { pk[sk] = (int)blk_levels.size(); blk_levels.push_back(sk); }
            ik[r] = pk[sk];
        }
    }
    if (!any_add) {
        w.error = "Nao encontrei o tratamento adicional. Nas linhas dele escreva 'Testemunha' (ou Adicional, Controle) "
                  "na coluna '" + t.name(ca) + "', ou deixe essa celula vazia.";
        return w;
    }
    int na = (int)w.a_names.size(), nb = (int)w.b_names.size();
    if (by_block) {
        int nk = (int)blk_levels.size();
        w.data.assign(na, std::vector<std::vector<double>>(nb, std::vector<double>(nk, kNaN)));
        w.additional.assign(nk, kNaN);
        for (int r = 0; r < t.rows(); ++r) {
            double v = t.val(r, L.response);
            double* cellv = is_add[r] ? &w.additional[ik[r]] : (ia[r] >= 0 ? &w.data[ia[r]][ib[r]][ik[r]] : nullptr);
            if (!cellv) continue;
            if (!std::isnan(*cellv)) {
                w.error = std::string("Ha mais de uma observacao para ") + (is_add[r] ? w.add_label : w.a_names[ia[r]] + " x " + w.b_names[ib[r]]) +
                          " no bloco '" + blk_levels[ik[r]] + "'.";
                return w;
            }
            *cellv = v;
        }
        w.note = L.note + "Formato longo: " + w.a_label + " (" + std::to_string(na) + ") x " + w.b_label + " (" + std::to_string(nb) +
                 " niveis) + tratamento adicional '" + w.add_label + "', " + std::to_string(nk) + " blocos, resposta em '" + t.name(L.response) + "'.\n";
    } else {
        w.data.assign(na, std::vector<std::vector<double>>(nb));
        for (int r = 0; r < t.rows(); ++r) {
            double v = t.val(r, L.response);
            if (is_add[r]) w.additional.push_back(v);
            else if (ia[r] >= 0) w.data[ia[r]][ib[r]].push_back(v);
        }
        w.note = L.note + "Formato longo: " + w.a_label + " (" + std::to_string(na) + ") x " + w.b_label + " (" + std::to_string(nb) +
                 " niveis) + tratamento adicional '" + w.add_label + "' (" + fmt_count((int)w.additional.size(), "repeticao", "repeticoes") +
                 "), resposta em '" + t.name(L.response) + "'.\n";
    }
    return w;
}

// Joint analysis: data[local][trat][bloco ou rep] from the long format Local, Trat, [Bloco], Valor
struct JointLayout {
    std::vector<std::vector<std::vector<double>>> data;
    std::vector<std::string> loc_names, trt_names;
    std::string loc_label = "Locais", trt_label = "Tratamentos", note, error;
};

JointLayout build_joint(const InputTable& t, bool by_block) {
    JointLayout w;
    if (t.rows() == 0) { w.error = "Nao ha dados. Cole ou digite os valores na secao Dados."; return w; }
    if (!t.is_long()) {
        w.error = "Use o formato longo, por exemplo:\n\nLocal\tTrat\tBloco\tValor\nRio Verde\tC1\t1\t55,2\n...\n\n"
                  "Uma linha por parcela; a coluna Local (ou Ano, Safra, Ambiente) identifica o experimento.";
        return w;
    }
    std::vector<Role> need = { Role::Loc, Role::Trt };
    if (by_block) need.push_back(Role::Blk);
    LongLayout L = map_long_layout(t, need);
    if (!L.error.empty()) { w.error = L.error; return w; }
    int cl = L.col[Role::Loc], ct = L.col[Role::Trt];
    if (t.has_header) { w.loc_label = t.name(cl); w.trt_label = "Tratamentos"; }
    std::map<std::string, int> pl, pt, pk;
    std::vector<std::string> blk;
    struct Obs { int l, i, k; double v; };
    std::vector<Obs> obs;
    for (int r = 0; r < t.rows(); ++r) {
        std::string sl = t.cell(r, cl), st = t.cell(r, ct);
        double v = t.val(r, L.response);
        if (sl.empty() && st.empty()) continue;
        if (!pl.count(sl)) { pl[sl] = (int)w.loc_names.size(); w.loc_names.push_back(sl); }
        if (!pt.count(st)) { pt[st] = (int)w.trt_names.size(); w.trt_names.push_back(st); }
        int k = 0;
        if (by_block) {
            std::string sk = t.cell(r, L.col[Role::Blk]);
            if (!pk.count(sk)) { pk[sk] = (int)blk.size(); blk.push_back(sk); }
            k = pk[sk];
        }
        obs.push_back({ pl[sl], pt[st], k, v });
    }
    int nl = (int)w.loc_names.size(), nt = (int)w.trt_names.size();
    if (by_block) {
        int nk = (int)blk.size();
        w.data.assign(nl, std::vector<std::vector<double>>(nt, std::vector<double>(nk, kNaN)));
        std::vector<std::vector<std::vector<int>>> seen(nl, std::vector<std::vector<int>>(nt, std::vector<int>(nk, 0)));
        for (const auto& o : obs) {
            if (seen[o.l][o.i][o.k]++) {
                w.error = "Ha mais de uma observacao para o tratamento '" + w.trt_names[o.i] + "' no bloco '" + blk[o.k] +
                          "' de '" + w.loc_names[o.l] + "'.";
                return w;
            }
            w.data[o.l][o.i][o.k] = o.v;
        }
        for (int l = 0; l < nl; ++l)
            for (int i = 0; i < nt; ++i)
                for (int k = 0; k < nk; ++k)
                    if (!seen[l][i][k]) {
                        w.error = "Falta o tratamento '" + w.trt_names[i] + "' no bloco '" + blk[k] + "' de '" + w.loc_names[l] +
                                  "'. Todos os locais precisam dos mesmos tratamentos e blocos.";
                        return w;
                    }
        w.note = L.note + "Formato longo: " + std::to_string(nl) + " locais (coluna '" + w.loc_label + "') x " + std::to_string(nt) + " tratamentos ('" +
                 t.name(ct) + "') x " + std::to_string(nk) + " blocos, resposta em '" + t.name(L.response) + "'.\n";
    } else {
        w.data.assign(nl, std::vector<std::vector<double>>(nt));
        for (const auto& o : obs) w.data[o.l][o.i].push_back(o.v);
        size_t r0 = w.data[0][0].size();
        for (int l = 0; l < nl; ++l)
            for (int i = 0; i < nt; ++i)
                if (w.data[l][i].size() != r0) {
                    w.error = "O tratamento '" + w.trt_names[i] + "' em '" + w.loc_names[l] + "' tem " + std::to_string(w.data[l][i].size()) +
                              " repeticoes; a analise conjunta precisa do mesmo numero (" + std::to_string(r0) + ") em todos.";
                    return w;
                }
        w.note = L.note + "Formato longo: " + std::to_string(nl) + " locais (coluna '" + w.loc_label + "') x " + std::to_string(nt) + " tratamentos ('" +
                 t.name(ct) + "') x " + std::to_string(r0) + " repeticoes, resposta em '" + t.name(L.response) + "'.\n";
    }
    return w;
}

// Three crossed factors with replicates or blocks: data[a][b][c][r] (long format only)
struct FourWay {
    std::vector<std::vector<std::vector<std::vector<double>>>> data;
    std::vector<std::string> a_names, b_names, c_names;
    std::string a_label = "Fator A", b_label = "Fator B", c_label = "Fator C";
    std::string note;
    std::string error;
};

FourWay build_triple(const InputTable& t, bool by_block) {
    FourWay w;
    if (t.rows() == 0) { w.error = "Nao ha dados. Cole ou digite os valores na secao Dados."; return w; }
    if (!t.is_long()) {
        w.error = "Para o fatorial triplo use o formato longo, com uma coluna para cada fator, por exemplo:\n\n"
                  "A\tB\tC\tBloco\tValor\nA1\tB1\tC1\t1\t44,0\n\nUse o botao 'Carregar exemplo' para ver uma tabela completa.";
        return w;
    }
    std::vector<Role> need = { Role::A, Role::B, Role::C };
    if (by_block) need.push_back(Role::Blk);
    LongLayout L = map_long_layout(t, need);
    if (!L.error.empty()) { w.error = L.error; return w; }
    Factor fa = make_factor(t, L.col[Role::A]);
    Factor fb = make_factor(t, L.col[Role::B]);
    Factor fc = make_factor(t, L.col[Role::C]);
    w.a_names = fa.levels; w.b_names = fb.levels; w.c_names = fc.levels;
    if (t.has_header) {
        w.a_label = t.name(L.col[Role::A]);
        w.b_label = t.name(L.col[Role::B]);
        w.c_label = t.name(L.col[Role::C]);
    }
    int na = (int)fa.levels.size(), nb = (int)fb.levels.size(), nc = (int)fc.levels.size();
    auto combo = [&](int i, int j, int k) { return fa.levels[i] + " x " + fb.levels[j] + " x " + fc.levels[k]; };
    if (by_block) {
        Factor fk = make_factor(t, L.col[Role::Blk]);
        int nk = (int)fk.levels.size();
        w.data.assign(na, std::vector<std::vector<std::vector<double>>>(nb, std::vector<std::vector<double>>(nc, std::vector<double>(nk, kNaN))));
        std::vector<char> seen(na * nb * nc * std::max(nk, 1), 0);
        for (int r = 0; r < t.rows(); ++r) {
            if (fa.idx[r] < 0 || fb.idx[r] < 0 || fc.idx[r] < 0 || fk.idx[r] < 0) continue;
            size_t key = ((size_t)(fa.idx[r] * nb + fb.idx[r]) * nc + fc.idx[r]) * nk + fk.idx[r];
            if (seen[key]) {
                w.error = "Ha mais de uma observacao para " + combo(fa.idx[r], fb.idx[r], fc.idx[r]) + " no bloco '" + fk.levels[fk.idx[r]] + "'.";
                return w;
            }
            seen[key] = 1;
            w.data[fa.idx[r]][fb.idx[r]][fc.idx[r]][fk.idx[r]] = t.val(r, L.response);
        }
        for (int i = 0; i < na; ++i)
            for (int j = 0; j < nb; ++j)
                for (int k = 0; k < nc; ++k)
                    for (int l = 0; l < nk; ++l)
                        if (std::isnan(w.data[i][j][k][l])) {
                            w.error = "Falta o valor de " + combo(i, j, k) + " no bloco '" + fk.levels[l] + "'.\n"
                                      "O fatorial triplo precisa estar completo (a estimacao de parcelas perdidas existe para DBC, DQL e fatorial duplo).";
                            return w;
                        }
        w.note = L.note + "Formato longo: " + w.a_label + " (" + std::to_string(na) + ") x " + w.b_label + " (" + std::to_string(nb) +
                 ") x " + w.c_label + " (" + std::to_string(nc) + " niveis), blocos em '" + t.name(L.col[Role::Blk]) + "' (" +
                 std::to_string(nk) + "), resposta em '" + t.name(L.response) + "'.\n";
    } else {
        w.data.assign(na, std::vector<std::vector<std::vector<double>>>(nb, std::vector<std::vector<double>>(nc)));
        int missing = 0;
        for (int r = 0; r < t.rows(); ++r) {
            if (fa.idx[r] < 0 || fb.idx[r] < 0 || fc.idx[r] < 0) continue;
            double v = t.val(r, L.response);
            if (std::isnan(v)) { ++missing; continue; }
            w.data[fa.idx[r]][fb.idx[r]][fc.idx[r]].push_back(v);
        }
        size_t reps = w.data[0][0][0].size();
        for (int i = 0; i < na; ++i)
            for (int j = 0; j < nb; ++j)
                for (int k = 0; k < nc; ++k)
                    if (w.data[i][j][k].size() != reps) {
                        w.error = "O fatorial triplo esta desbalanceado: " + combo(i, j, k) + " tem " + std::to_string(w.data[i][j][k].size()) +
                                  " repeticoes e " + combo(0, 0, 0) + " tem " + std::to_string(reps) +
                                  ".\nNo fatorial triplo todas as combinacoes precisam do mesmo numero de repeticoes.";
                        return w;
                    }
        w.note = L.note + "Formato longo: " + w.a_label + " (" + std::to_string(na) + ") x " + w.b_label + " (" + std::to_string(nb) +
                 ") x " + w.c_label + " (" + std::to_string(nc) + " niveis), " + fmt_count((int)reps, "repeticao", "repeticoes") +
                 ", resposta em '" + t.name(L.response) + "'.\n";
        if (missing > 0) w.note += fmt_count(missing, "valor ausente ignorado", "valores ausentes ignorados") + ".\n";
    }
    return w;
}

// Numeric variables (excluding design factors) with listwise deletion
struct NumericBlock {
    std::vector<std::vector<double>> rows;   // complete rows only
    std::vector<std::string> names;
    std::vector<int> cols;
    int dropped = 0;
};

NumericBlock numeric_block(const InputTable& t) {
    NumericBlock nb;
    nb.cols = t.response_cols();
    for (int c : nb.cols) nb.names.push_back(t.name(c));
    for (int r = 0; r < t.rows(); ++r) {
        std::vector<double> row;
        bool ok = true;
        for (int c : nb.cols) {
            double v = t.val(r, c);
            if (std::isnan(v)) { ok = false; break; }
            row.push_back(v);
        }
        if (ok) nb.rows.push_back(row); else ++nb.dropped;
    }
    return nb;
}

std::vector<double> column_values(const InputTable& t, int c, int* missing) {
    std::vector<double> v;
    for (int r = 0; r < t.rows(); ++r) {
        double x = t.val(r, c);
        if (std::isnan(x)) { if (missing) ++*missing; continue; }
        v.push_back(x);
    }
    return v;
}

int read_int_field(HWND edit) {
    wchar_t buf[32] = {};
    GetWindowTextW(edit, buf, 32);
    return _wtoi(buf);
}

void set_int_field(HWND edit, int v) {
    SetWindowTextW(edit, std::to_wstring(v).c_str());
}

std::string format_value(double v) {
    if (std::isnan(v)) return "NA";
    std::ostringstream oss;
    oss << std::setprecision(10) << v;
    return oss.str();
}

std::string data_section(const std::string& note) {
    if (note.empty()) return "";
    return "LEITURA DOS DADOS\n" + note + "\n";
}

const core::AnovaRow* find_interaction_row(const core::AnovaResult& res) {
    for (const auto& row : res.table) {
        if (row.has_f && row.source.find(" x ") != std::string::npos) return &row;
    }
    return nullptr;
}

std::string run_means_on(core::MeanTestType mt, const core::AnovaResult& base,
                         const std::vector<core::TreatmentMean>& means,
                         double ms, int df, double alpha, const std::string& title) {
    if (means.size() < 2 || df <= 0 || ms <= 0.0) return "";
    core::AnovaResult tmp = base;
    tmp.treatment_means = means;
    tmp.ms_error = ms;
    tmp.df_error = df;
    auto r = core::MeanTestEngine::run_test(mt, tmp, alpha);
    std::string bar(64, '-');
    return "\n" + bar + "\n" + title + "\n" + bar + "\n" + r.formatted_output;
}

// Numeric value of every treatment label ("0", "50", "1,5"); empty when any label is not a number
std::vector<double> numeric_levels(const std::vector<core::TreatmentMean>& means) {
    std::vector<double> v;
    for (const auto& m : means) {
        bool ok = false;
        double x = data::FileIO::parse_number(m.label, &ok);
        if (!ok || std::isnan(x)) return {};
        v.push_back(x);
    }
    return v;
}

// Regression on the levels of one quantitative factor; empty text when not applicable
std::string regression_on_levels(const std::vector<core::TreatmentMean>& means, double ms, int df,
                                 double alpha, const std::string& title,
                                 core::TreatmentRegressionResult* out = nullptr) {
    std::vector<double> lv = numeric_levels(means);
    if (lv.size() < 3) return "";
    std::vector<double> m;
    std::vector<int> n;
    for (const auto& t : means) { m.push_back(t.mean); n.push_back(t.n); }
    auto r = core::RegressionEngine::treatment_regression(lv, m, n, ms, df, title, alpha);
    if (!r.ok) return "\nRegressao nos niveis de " + title + " nao calculada: " + r.error_message + "\n";
    if (out) *out = r;
    return "\n" + r.formatted_report;
}

// Transformation of the response used by the Box-Cox search (applied to every non-missing value)
using ValueMap = std::function<double(double)>;
inline void map_values(double& v, const ValueMap& f) { if (!std::isnan(v)) v = f(v); }
template <class T> void map_values(std::vector<T>& v, const ValueMap& f) { for (auto& x : v) map_values(x, f); }

// Box-Cox section of the ANOVA report; runner reruns the same design on a transformed response
std::string box_cox_section(const core::AnovaResult& res, const std::function<core::AnovaResult(const ValueMap&)>& runner) {
    std::vector<double> y;
    for (size_t i = 0; i < res.residuals.size() && i < res.fitted.size(); ++i) y.push_back(res.fitted[i] + res.residuals[i]);
    std::string bar(89, '-');
    std::string head = bar + "\n                         TRANSFORMACAO DE BOX-COX (sugestao)\n" + bar + "\n";
    for (double v : y) if (!(v > 0.0)) return head + "Nao calculada: a Box-Cox exige todos os valores maiores que zero.\n\n";
    auto sse = [&](double l) {
        ValueMap f = l == 0.0 ? ValueMap([](double v) { return std::log(v); }) : ValueMap([l](double v) { return std::pow(v, l); });
        core::AnovaResult r = runner(f);
        return r.error_message.empty() ? r.ms_error * r.df_error : std::numeric_limits<double>::quiet_NaN();
    };
    auto bc = core::AnovaEngine::box_cox(y, sse);
    if (!bc.ok) return head + "Nao calculada: " + bc.error + ".\n\n";
    std::ostringstream o;
    o << head << std::fixed << std::setprecision(3);
    o << "Lambda estimado = " << bc.lambda << "   IC 95%: [" << (bc.ci_low_open ? "<= " : "") << bc.ci_low << " ; "
      << (bc.ci_high_open ? ">= " : "") << bc.ci_high << "]\n";
    if (!bc.transform_needed) {
        o << "O IC contem lambda = 1: os dados nao precisam de transformacao pela Box-Cox.\n\n";
        return o.str();
    }
    o << "O IC nao contem lambda = 1: uma transformacao tende a melhorar normalidade e homogeneidade.\n";
    o << "Transformacao sugerida (lambda = " << std::setprecision(1) << bc.suggested << "): " << bc.suggested_name;
    if (!bc.suggested_in_ci) o << "  (nenhum lambda usual cai no IC; esta e a mais proxima)";
    o << "\n";
    // Assumptions after the suggested transformation
    double l = bc.suggested;
    ValueMap f = l == 0.0 ? ValueMap([](double v) { return std::log(v); }) : ValueMap([l](double v) { return std::pow(v, l); });
    core::AnovaResult r2 = runner(f);
    if (r2.error_message.empty()) {
        auto sw0 = core::NormalityEngine::run_shapiro_wilk(res.residuals);
        auto sw1 = core::NormalityEngine::run_shapiro_wilk(r2.residuals);
        auto lv0 = core::AnovaEngine::levene_test(res.treatment_groups);
        auto lv1 = core::AnovaEngine::levene_test(r2.treatment_groups);
        auto pf = [](double p) { std::ostringstream q; if (p < 0.0001) q << "<0.0001"; else q << std::fixed << std::setprecision(4) << p; return q.str(); };
        o << "                              Dados originais    Transformados\n";
        o << "Shapiro-Wilk (p)              " << std::left << std::setw(19) << pf(sw0.p_value) << pf(sw1.p_value) << "\n";
        if (lv0.ok && lv1.ok) o << "Levene (p)                    " << std::setw(19) << pf(lv0.p) << pf(lv1.p) << "\n";
        o << std::right;
    }
    const char* where = nullptr;
    if (l == 0.5) where = "'Raiz Quadrada: sqrt(x)'";
    else if (l == 0.0) where = "'Logaritmo: log10(x)'";
    else if (l == -1.0) where = "'Inversa: 1 / x'";
    else if (l == 2.0) where = "'Quadrado: x^2'";
    else if (l == -0.5) where = "'Inversa da Raiz: 1 / sqrt(x)'";
    if (where) o << "Para aplicar: secao Dados -> Transformacao -> " << where << " -> Aplicar, e rode a ANOVA de novo.\n";
    o << "Ao publicar, apresente as medias na escala original (ou retransformadas) e cite a transformacao usada.\n\n";
    return o.str();
}

// Mean comparisons, unfolding and regression for the triple factorial
std::string triple_followup(core::MeanTestType mt, const core::AnovaResult& res, double alpha, bool want_reg,
                            core::TreatmentRegressionResult* chart) {
    int lv[3] = { res.levels_a, res.levels_b, res.levels_c };
    if (lv[0] < 2 || lv[1] < 2 || lv[2] < 2 || (int)res.treatment_means.size() != lv[0] * lv[1] * lv[2]) return "";
    const std::vector<std::string>* names[3] = { &res.names_a, &res.names_b, &res.names_c };
    const std::vector<core::TreatmentMean>* main[3] = { &res.factor_a_means, &res.factor_b_means, &res.factor_c_means };
    int r = res.treatment_means[0].n;
    auto pfmt = [](double p) {
        if (p < 0.0001) return std::string("< 0.0001");
        std::ostringstream o;
        o << std::fixed << std::setprecision(4) << p;
        return o.str();
    };

    // Factor names and p-values from the table: A, B, C, AB, AC, BC, ABC
    std::vector<const core::AnovaRow*> rows;
    for (const auto& row : res.table) if (row.has_f && row.source != "Blocos") rows.push_back(&row);
    if (rows.size() != 7) return "";
    std::string fn[3] = { rows[0]->source, rows[1]->source, rows[2]->source };
    auto sig = [&](int idx) { return rows[idx]->p_value < alpha; };
    // pair (x, y) -> row index of the double interaction
    auto pair_row = [](int x, int y) { int lo = std::min(x, y), hi = std::max(x, y); return lo == 0 ? (hi == 1 ? 3 : 4) : 5; };
    bool s3 = sig(6);
    auto involved = [&](int x) {
        if (s3) return true;
        for (int y = 0; y < 3; ++y) if (y != x && sig(pair_row(x, y))) return true;
        return false;
    };
    auto cell = [&](int i, int j, int k) { return res.treatment_means[(i * lv[1] + j) * lv[2] + k].mean; };
    // Means of factor x with the others fixed (level >= 0) or averaged (-1)
    auto slice = [&](int x, int fix[3]) {
        std::vector<core::TreatmentMean> out;
        int n_avg = 1;
        for (int f = 0; f < 3; ++f) if (f != x && fix[f] < 0) n_avg *= lv[f];
        for (int l = 0; l < lv[x]; ++l) {
            double sum = 0.0;
            int cnt = 0;
            int idx[3];
            for (int i = 0; i < lv[0]; ++i)
                for (int j = 0; j < lv[1]; ++j)
                    for (int k = 0; k < lv[2]; ++k) {
                        idx[0] = i; idx[1] = j; idx[2] = k;
                        if (idx[x] != l) continue;
                        bool ok = true;
                        for (int f = 0; f < 3; ++f) if (f != x && fix[f] >= 0 && idx[f] != fix[f]) ok = false;
                        if (!ok) continue;
                        sum += cell(i, j, k);
                        ++cnt;
                    }
            core::TreatmentMean m;
            m.id = l + 1;
            m.label = (*names[x])[l];
            m.mean = cnt > 0 ? sum / cnt : 0.0;
            m.n = r * n_avg;
            m.sum = m.mean * m.n;
            m.std_dev = 0.0;
            m.std_error = std::sqrt(res.ms_error / m.n);
            out.push_back(m);
        }
        return out;
    };
    auto fixed_text = [&](int fix[3], int x) {
        std::string t;
        for (int f = 0; f < 3; ++f) {
            if (f == x || fix[f] < 0) continue;
            if (!t.empty()) t += " e ";
            t += fn[f] + " = " + (*names[f])[fix[f]];
        }
        return t;
    };

    std::string out = "\n\nCOMPARACAO DE MEDIAS DOS FATORES\n";
    if (s3) out += "A interacao tripla foi significativa (p = " + pfmt(rows[6]->p_value) +
                   "): interprete os fatores dentro de cada combinacao dos outros dois (desdobramento abaixo).\n";
    for (int x = 0; x < 3; ++x)
        out += run_means_on(mt, res, *main[x], res.ms_error, res.df_error, alpha,
                            "Medias de " + fn[x] + (involved(x) ? " (fator envolvido em interacao significativa: use o desdobramento)" : ""));

    std::string unf;
    if (s3) {
        unf += "\n\nDESDOBRAMENTO DA INTERACAO TRIPLA " + rows[6]->source + "\n";
        for (int x = 0; x < 3; ++x) {
            int y = (x + 1) % 3, z = (x + 2) % 3;
            for (int ly = 0; ly < lv[y]; ++ly)
                for (int lz = 0; lz < lv[z]; ++lz) {
                    int fix[3] = { -1, -1, -1 };
                    fix[y] = ly; fix[z] = lz;
                    unf += run_means_on(mt, res, slice(x, fix), res.ms_error, res.df_error, alpha,
                                        fn[x] + " dentro de " + fixed_text(fix, x));
                }
        }
    } else {
        for (int x = 0; x < 3; ++x)
            for (int y = x + 1; y < 3; ++y) {
                int pr = pair_row(x, y);
                if (!sig(pr)) continue;
                int z = 3 - x - y;
                unf += "\n\nDESDOBRAMENTO DA INTERACAO " + rows[pr]->source + " (p = " + pfmt(rows[pr]->p_value) +
                       "; medias sobre os niveis de " + fn[z] + ")\n";
                for (int pass = 0; pass < 2; ++pass) {
                    int u = pass == 0 ? x : y, v = pass == 0 ? y : x;
                    for (int lvv = 0; lvv < lv[v]; ++lvv) {
                        int fix[3] = { -1, -1, -1 };
                        fix[v] = lvv;
                        unf += run_means_on(mt, res, slice(u, fix), res.ms_error, res.df_error, alpha,
                                            fn[u] + " dentro de " + fixed_text(fix, u));
                    }
                }
            }
    }
    out += unf;

    if (want_reg) {
        std::string rs;
        for (int x = 0; x < 3; ++x) {
            if (numeric_levels(*main[x]).size() < 3) continue;
            if (!involved(x)) {
                rs += regression_on_levels(*main[x], res.ms_error, res.df_error, alpha, fn[x], chart && !chart->ok ? chart : nullptr);
            } else if (s3) {
                int y = (x + 1) % 3, z = (x + 2) % 3;
                for (int ly = 0; ly < lv[y]; ++ly)
                    for (int lz = 0; lz < lv[z]; ++lz) {
                        int fix[3] = { -1, -1, -1 };
                        fix[y] = ly; fix[z] = lz;
                        rs += regression_on_levels(slice(x, fix), res.ms_error, res.df_error, alpha, fn[x] + " dentro de " + fixed_text(fix, x));
                    }
            } else {
                for (int y = 0; y < 3; ++y) {
                    if (y == x || !sig(pair_row(x, y))) continue;
                    for (int ly = 0; ly < lv[y]; ++ly) {
                        int fix[3] = { -1, -1, -1 };
                        fix[y] = ly;
                        rs += regression_on_levels(slice(x, fix), res.ms_error, res.df_error, alpha, fn[x] + " dentro de " + fixed_text(fix, x));
                    }
                }
            }
        }
        if (!rs.empty()) out += "\n\nREGRESSAO NOS FATORES QUANTITATIVOS\n" + rs;
    }
    return out;
}

// The combo boxes list the tests in this order: Tukey, Scott-Knott, Duncan, Dunnett, SNK, t,
// Bonferroni, Scheffe, Games-Howell, Waller-Duncan
core::MeanTestType mean_test_from_combo(int idx) {
    switch (idx) {
        case 1: return core::MeanTestType::ScottKnott;
        case 2: return core::MeanTestType::Duncan;
        case 3: return core::MeanTestType::Dunnett;
        case 4: return core::MeanTestType::SNK;
        case 5: return core::MeanTestType::StudentT;
        case 6: return core::MeanTestType::Bonferroni;
        case 7: return core::MeanTestType::Scheffe;
        case 8: return core::MeanTestType::GamesHowell;
        case 9: return core::MeanTestType::WallerDuncan;
        default: return core::MeanTestType::Tukey;
    }
}

} // namespace

void MainWindow::set_status(const std::wstring& text) {
    status_text = text;
    if (!hwndMain) return;
    RECT rc;
    GetClientRect(hwndMain, &rc);
    rc.top = rc.bottom - S(26);
    InvalidateRect(hwndMain, &rc, FALSE);
}

void MainWindow::show_input_error(const std::string& msg) {
    MessageBoxW(hwndMain, string_utils::utf8_to_wide(msg).c_str(), L"DataVance - Verifique os dados", MB_ICONWARNING);
}

// =============================================================
// Demo datasets (written as labelled tables so the layout is visible)
// =============================================================

int MainWindow::demo_index_for_design(int design_idx) {
    switch (design_idx) {
        case 0: return 0;           // DIC
        case 1: return 1;           // DBC
        case 2: return 2;           // DQL
        case 3: case 4: return 3;   // Fatorial
        case 6: case 7: return 5;   // Fatorial triplo (gerado abaixo)
        case 8: case 9: return 6;   // Fatorial + adicional (gerado abaixo)
        case 10: case 11: return 7; // Parcelas no tempo (gerado abaixo)
        case 12: case 13: return 8; // Analise conjunta (gerado abaixo)
        case 14: return 9;          // ANCOVA DIC (gerado abaixo)
        case 15: return 10;         // ANCOVA DBC (gerado abaixo)
        default: return 4;          // Parcelas subdivididas
    }
}

// =============================================================
// Croqui e sorteio
// =============================================================
namespace {
using core::layout::Design;
using core::layout::FieldLayout;

const char* layout_design_name(Design d) {
    switch (d) {
        case Design::DIC: return "Delineamento Inteiramente Casualizado (DIC)";
        case Design::DBC: return "Delineamento em Blocos Casualizados (DBC)";
        case Design::DQL: return "Delineamento em Quadrado Latino (DQL)";
        case Design::FactorialDIC: return "Fatorial A x B, inteiramente casualizado";
        case Design::FactorialDBC: return "Fatorial A x B, em blocos casualizados";
        default: return "Parcelas subdivididas, em blocos casualizados";
    }
}

// Text drawing of the field: one box per plot (number on the first line, treatment below)
std::string draw_croqui(const FieldLayout& L) {
    bool split = L.design == Design::SplitPlot;
    int b = split ? (int)L.fb.levels.size() : 0;
    int lines = split ? 1 + b : 2;
    std::vector<std::vector<std::vector<std::string>>> cell(L.rows, std::vector<std::vector<std::string>>(L.cols));
    for (const auto& p : L.plots) {
        auto& c = cell[p.row][p.col];
        if (split) {
            if (c.empty()) c.push_back(p.number.substr(0, p.number.find('.')) + "  " + L.fa.levels[p.a]);
            c.push_back(" ." + p.number.substr(p.number.find('.') + 1) + " " + L.fb.levels[p.b]);
        } else {
            c.push_back(p.number);
            c.push_back(core::layout::treatment_label(L, p));
        }
    }
    size_t w = 6;
    for (const auto& row : cell) for (const auto& c : row) for (const auto& t : c) w = std::max(w, t.size());
    w += 2;
    bool row_labels = L.design != Design::DIC && L.design != Design::FactorialDIC;
    std::string side = L.design == Design::DQL ? "Linha " : "Bloco ";
    size_t lab_w = row_labels ? side.size() + 4 : 2;
    std::string sep = std::string(lab_w, ' ') + "+";
    for (int j = 0; j < L.cols; ++j) sep += std::string(w, '-') + "+";
    std::ostringstream o;
    if (L.design == Design::DQL) {
        o << std::string(lab_w, ' ');
        for (int j = 0; j < L.cols; ++j) { std::string h = " Coluna " + std::to_string(j + 1); h.resize(w + 1, ' '); o << h; }
        o << "\n";
    }
    o << sep << "\n";
    for (int i = 0; i < L.rows; ++i) {
        for (int k = 0; k < lines; ++k) {
            std::string lab = (row_labels && k == 0) ? side + std::to_string(i + 1) : "";
            lab.resize(lab_w, ' ');
            o << lab << "|";
            for (int j = 0; j < L.cols; ++j) {
                std::string t = k < (int)cell[i][j].size() ? " " + cell[i][j][k] : "";
                t.resize(w, ' ');
                o << t << "|";
            }
            o << "\n";
        }
        o << sep << "\n";
    }
    return o.str();
}

std::string r_seed_text(uint32_t seed) {
    long long s = seed > 2147483647u ? (long long)seed - 4294967296LL : (long long)seed;
    return std::to_string(s);
}
} // namespace

void MainWindow::update_layout_labels() {
    int d = (int)SendMessageW(cb_layout_design, CB_GETCURSEL, 0, 0);
    bool two = d >= 3;
    const wchar_t* fa = d == 5 ? L"Parcelas (A):" : (two ? L"Fator A:" : L"Tratamentos:");
    const wchar_t* fb = d == 5 ? L"Subparcelas (B):" : L"Fator B:";
    const wchar_t* fr = (d == 0 || d == 3) ? L"Repetições:" : L"Blocos:";
    SetWindowTextW(lbl_layout_a, fa);
    SetWindowTextW(lbl_layout_b, fb);
    SetWindowTextW(lbl_layout_reps, d == 2 ? L"(= trat.)" : fr);
    EnableWindow(edit_layout_b, two);
    EnableWindow(lbl_layout_b, two);
    EnableWindow(edit_layout_reps, d != 2);
    EnableWindow(edit_layout_cols, d == 0 || d == 3);
    SetWindowTextW(lbl_layout_hint,
        L"Níveis separados por ponto e vírgula; o nome do fator pode vir antes de dois pontos (Dose: 0; 50; 100). Um número sozinho "
        L"(ex.: 5) gera T1...T5. Mesma semente = mesmo sorteio (também no R).");
}

void MainWindow::on_generate_layout(bool new_seed) {
    int d = (int)SendMessageW(cb_layout_design, CB_GETCURSEL, 0, 0);
    Design design = (Design)d;
    bool two = d >= 3;
    auto fa = core::layout::parse_factor(get_edit_utf8(edit_layout_a), two ? (d == 5 ? "Parcela" : "A") : "Trat", two ? "A" : "T");
    core::layout::Factor fb;
    if (two) fb = core::layout::parse_factor(get_edit_utf8(edit_layout_b), d == 5 ? "Subparcela" : "B", "B");
    int r = read_int_field(edit_layout_reps);
    std::string seed_txt = get_edit_utf8(edit_layout_seed);
    uint32_t seed = 0;
    bool have_seed = false;
    if (!new_seed && !seed_txt.empty()) {
        try { long long v = std::stoll(seed_txt); seed = (uint32_t)(v & 0xffffffffLL); have_seed = true; } catch (...) {}
    }
    if (!have_seed) {
        seed = (uint32_t)(((GetTickCount() ^ (DWORD)time(nullptr) * 2654435761u) % 999999u) + 1u);
        SetWindowTextW(edit_layout_seed, std::to_wstring(seed).c_str());
    }
    FieldLayout L = core::layout::generate(design, fa, fb, r, seed, read_int_field(edit_layout_cols));
    if (!L.error.empty()) { show_input_error(L.error); return; }
    last_layout = L;

    int na = (int)L.fa.levels.size(), nb = (int)L.fb.levels.size();
    std::string bar(89, '=');
    std::ostringstream o;
    o << bar << "\n                         DataVance - Croqui e Sorteio do Experimento\n" << bar << "\n\n";
    o << "DELINEAMENTO: " << layout_design_name(design) << "\n";
    o << (two ? "Fator A" : "Tratamentos") << " (" << L.fa.name << "): ";
    for (int i = 0; i < na; ++i) o << (i ? "; " : "") << L.fa.levels[i];
    o << "\n";
    if (two) {
        o << "Fator B (" << L.fb.name << "): ";
        for (int i = 0; i < nb; ++i) o << (i ? "; " : "") << L.fb.levels[i];
        o << "\n";
    }
    o << (design == Design::DQL ? "Linhas e colunas: " : (d == 0 || d == 3 ? "Repeticoes: " : "Blocos: ")) << L.reps
      << "   Parcelas: " << (design == Design::SplitPlot ? std::to_string(L.plots.size() / nb) + " (" + std::to_string(L.plots.size()) + " subparcelas)"
                                                      : std::to_string(L.plots.size())) << "\n";
    o << "Semente do sorteio: " << L.seed << "  (guarde-a: a mesma semente gera o mesmo croqui)\n\n";

    o << "CROQUI DA AREA";
    if (design == Design::DIC || design == Design::FactorialDIC) o << " (parcelas numeradas da esquerda para a direita, linha por linha)";
    else if (design == Design::SplitPlot) o << " (cada caixa e uma parcela com o nivel de A; dentro dela, as subparcelas .1, .2... com B)";
    else if (design != Design::DQL) o << " (cada linha e um bloco; parcelas 101, 102... no bloco 1)";
    o << "\n\n" << draw_croqui(L) << "\n";

    // Field book
    o << "CADERNO DE CAMPO (copie para a planilha, ou use 'Enviar caderno para Dados')\n";
    std::string hdr = "Parcela";
    if (design == Design::DBC || design == Design::FactorialDBC || design == Design::SplitPlot) hdr += "\tBloco";
    if (design == Design::DQL) hdr += "\tLinha\tColuna";
    hdr += "\t" + L.fa.name;
    if (two) hdr += "\t" + L.fb.name;
    o << hdr << "\tValor\n";
    for (const auto& p : L.plots) {
        o << p.number;
        if (design == Design::DBC || design == Design::FactorialDBC || design == Design::SplitPlot) o << "\t" << p.block + 1;
        if (design == Design::DQL) o << "\t" << p.row + 1 << "\t" << p.col + 1;
        o << "\t" << L.fa.levels[p.a];
        if (two) o << "\t" << L.fb.levels[p.b];
        o << "\t\n";
    }
    std::string sd = r_seed_text(L.seed);
    o << "\nPARA CONFERIR NO R (gera a mesma ordem de sorteio)\n";
    switch (design) {
        case Design::DIC: case Design::FactorialDIC:
            o << "set.seed(" << sd << "); rep(1:" << na * std::max(nb, 1) << ", each = " << L.reps << ")[sample(" << L.plots.size() << ")]\n"; break;
        case Design::DBC: case Design::FactorialDBC:
            o << "set.seed(" << sd << "); for (k in 1:" << L.reps << ") print(sample(" << na * std::max(nb, 1) << "))\n"; break;
        case Design::DQL:
            o << "set.seed(" << sd << "); rr <- sample(" << na << "); cc <- sample(" << na << "); lab <- sample(" << na << ")\n"
              << "matrix(lab[(outer(rr - 1, cc - 1, \"+\") %% " << na << ") + 1], " << na << ")\n"; break;
        default:
            o << "set.seed(" << sd << "); for (k in 1:" << L.reps << ") { print(sample(" << na << ")); for (i in 1:" << na
              << ") print(sample(" << nb << ")) }\n"; break;
    }
    if (two) o << "(o numero da combinacao k corresponde a A = (k - 1) %/% " << nb << " + 1 e B = (k - 1) %% " << nb << " + 1)\n";
    append_report(o.str(), true);
    set_status(L"Croqui sorteado (semente " + std::to_wstring(L.seed) + L"). Use 'Enviar caderno para Dados' para digitar os valores colhidos.");
}

void MainWindow::on_layout_to_data() {
    if (last_layout.plots.empty()) on_generate_layout(false);
    const FieldLayout& L = last_layout;
    if (L.plots.empty()) return;
    bool two = L.design == Design::FactorialDIC || L.design == Design::FactorialDBC || L.design == Design::SplitPlot;
    std::ostringstream o;
    o << "# Caderno de campo do croqui sorteado (semente " << L.seed << "). Linhas na ordem das parcelas.\r\n";
    o << "# Digite os valores colhidos na ultima coluna e rode a ANOVA (F5).\r\n";
    int anova_design = 0;
    std::map<int, int> rep_count;
    switch (L.design) {
        case Design::DIC: o << "Trat\tValor\r\n"; anova_design = 0; break;
        case Design::DBC: o << "Trat\tBloco\tValor\r\n"; anova_design = 1; break;
        case Design::DQL: o << "Linha\tColuna\tTrat\tValor\r\n"; anova_design = 2; break;
        case Design::FactorialDIC: o << "# A = " << L.fa.name << ", B = " << L.fb.name << "\r\nA\tB\tRep\tValor\r\n"; anova_design = 3; break;
        case Design::FactorialDBC: o << "# A = " << L.fa.name << ", B = " << L.fb.name << "\r\nA\tB\tBloco\tValor\r\n"; anova_design = 4; break;
        default: o << "# Parcela = " << L.fa.name << ", Subparcela = " << L.fb.name << "\r\nParcela\tSubparcela\tBloco\tValor\r\n"; anova_design = 5; break;
    }
    int nb = std::max(1, (int)L.fb.levels.size());
    for (const auto& p : L.plots) {
        const std::string& a = L.fa.levels[p.a];
        switch (L.design) {
            case Design::DIC: o << a; break;
            case Design::DBC: o << a << "\t" << p.block + 1; break;
            case Design::DQL: o << p.row + 1 << "\t" << p.col + 1 << "\t" << a; break;
            case Design::FactorialDIC: o << a << "\t" << L.fb.levels[p.b] << "\t" << ++rep_count[p.a * nb + p.b]; break;
            default: o << a << "\t" << L.fb.levels[p.b] << "\t" << p.block + 1; break;
        }
        o << "\t\r\n";
    }
    (void)two;
    SetWindowTextW(edit_data_input, string_utils::utf8_to_wide(o.str()).c_str());
    SendMessageW(cb_design_type, CB_SETCURSEL, anova_design, 0);
    update_design_labels();
    active_rio_dataset = data::rio::RioDataset();
    active_dataset = data::DataMatrix();
    update_rio_status_ui();
    update_data_summary();
    switch_tab(6);
    set_status(L"Caderno de campo enviado para Dados, na ordem das parcelas. Digite os valores e rode a ANOVA; o delineamento ja foi escolhido.");
}

// =============================================================
// Contrastes entre medias de tratamentos
// =============================================================
namespace {
std::string trim_copy(const std::string& x) {
    size_t i = x.find_first_not_of(" \t\r\n");
    if (i == std::string::npos) return "";
    size_t j = x.find_last_not_of(" \t\r\n");
    return x.substr(i, j - i + 1);
}
std::string lower_copy(std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; }

// One line of the contrasts box -> (name, coefficients) or an error message
bool parse_contrast_line(const std::string& raw, const std::vector<core::TreatmentMean>& tm,
                         std::string& name, std::vector<double>& coef, std::string& err) {
    std::string line = trim_copy(raw);
    int t = (int)tm.size();
    std::string body = line;
    name.clear();
    size_t colon = line.find(':');
    if (colon != std::string::npos) { name = trim_copy(line.substr(0, colon)); body = trim_copy(line.substr(colon + 1)); }
    if (name.empty()) name = body;
    // Group syntax: "T1 T2 vs T3" / "T1, T2 x T3"
    std::string lb = lower_copy(body);
    size_t sep = std::string::npos, sep_len = 0;
    for (const char* s : { " vs. ", " vs ", " versus ", " x ", " contra " }) {
        size_t pos = lb.find(s);
        if (pos != std::string::npos) { sep = pos; sep_len = std::strlen(s); break; }
    }
    if (sep != std::string::npos) {
        auto find_trt = [&](const std::string& item) -> int {
            std::string it = lower_copy(trim_copy(item));
            for (int i = 0; i < t; ++i) if (lower_copy(trim_copy(tm[i].label)) == it) return i;
            bool digits = !it.empty() && std::all_of(it.begin(), it.end(), [](char c) { return c >= '0' && c <= '9'; });
            if (digits) { int k = std::stoi(it); if (k >= 1 && k <= t) return k - 1; }
            return -1;
        };
        auto parse_group = [&](const std::string& g, std::vector<int>& idx) -> bool {
            std::string s = trim_copy(g);
            int whole = find_trt(s);
            if (whole >= 0) { idx.push_back(whole); return true; }
            bool commas = s.find(',') != std::string::npos || s.find(';') != std::string::npos;
            std::string cur;
            auto flush = [&]() {
                std::string x = trim_copy(cur);
                cur.clear();
                if (x.empty()) return true;
                int k = find_trt(x);
                if (k < 0) { err = "tratamento '" + x + "' nao encontrado"; return false; }
                idx.push_back(k);
                return true;
            };
            for (char c : s) {
                if (c == ',' || c == ';' || (!commas && (c == ' ' || c == '\t'))) { if (!flush()) return false; }
                else cur += c;
            }
            return flush();
        };
        std::vector<int> g1, g2;
        if (!parse_group(body.substr(0, sep), g1) || !parse_group(body.substr(sep + sep_len), g2)) return false;
        if (g1.empty() || g2.empty()) { err = "cada lado do 'vs' precisa de pelo menos um tratamento"; return false; }
        for (int a : g1) for (int b : g2) if (a == b) { err = "o tratamento '" + tm[a].label + "' aparece nos dois lados"; return false; }
        coef.assign(t, 0.0);
        int n1 = (int)g1.size(), n2 = (int)g2.size();
        int g = 1;
        for (int d = std::min(n1, n2); d >= 1; --d) if (n1 % d == 0 && n2 % d == 0) { g = d; break; }
        for (int a : g1) coef[a] += n2 / g;
        for (int b : g2) coef[b] -= n1 / g;
        return true;
    }
    // Coefficient syntax: "3 -1 -1 -1" (also 1/2)
    coef.clear();
    std::string cur;
    auto flush = [&]() -> bool {
        std::string x = trim_copy(cur);
        cur.clear();
        if (x.empty()) return true;
        try {
            size_t slash = x.find('/');
            double v = slash == std::string::npos ? std::stod(x) : std::stod(x.substr(0, slash)) / std::stod(x.substr(slash + 1));
            coef.push_back(v);
            return true;
        } catch (...) { err = "nao entendi '" + x + "' (use 'T1 vs T2 T3' ou coeficientes como '3 -1 -1 -1')"; return false; }
    };
    for (char c : body) {
        if (c == ' ' || c == '\t' || c == ';' || c == ',') { if (!flush()) return false; }
        else cur += c;
    }
    return flush();
}
} // namespace

void MainWindow::on_plan_replications() {
    if (last_anova_res.treatment_means.empty()) {
        MessageBoxW(hwndMain, L"Execute primeiro a ANOVA de um ensaio parecido (secao Delineamentos e ANOVA): o planejamento usa o QM do residuo "
                              L"dela como estimativa da variancia.", L"DataVance", MB_ICONINFORMATION);
        return;
    }
    wchar_t buf[64] = {0};
    GetWindowTextW(edit_plan_delta, buf, 63);
    std::wstring w(buf);
    for (auto& c : w) if (c == L',') c = L'.';
    double delta = _wtof(w.c_str());
    if (!(delta > 0.0) || delta > 1000.0) { show_input_error("Informe a diferenca a detectar em % da media (ex.: 10 para 10%)."); return; }
    int pi = (int)SendMessageW(cb_plan_power, CB_GETCURSEL, 0, 0);
    double target = pi == 1 ? 0.90 : (pi == 2 ? 0.95 : 0.80);
    int alpha_idx = (int)SendMessageW(cb_mean_test_alpha, CB_GETCURSEL, 0, 0);
    double alpha = (alpha_idx == 1) ? 0.01 : 0.05;
    auto plan = core::es::plan_replications(last_anova_res, delta, target, alpha);
    if (!plan.ok) { show_input_error(plan.error); return; }
    append_report(plan.report, true);
    set_status(plan.r_needed > 0 ? L"Planejamento: " + std::to_wstring(plan.r_needed) + L" repeticoes por tratamento."
                                 : std::wstring(L"Planejamento: mais de 20 repeticoes seriam necessarias."));
}

void MainWindow::on_run_contrasts() {
    const auto& res = last_anova_res;
    if (res.treatment_means.size() < 2 || res.df_error <= 0) {
        show_input_error("Rode a ANOVA primeiro: os contrastes usam as medias e o residuo da ultima analise.");
        return;
    }
    if (res.design_name.find("Covariancia") != std::string::npos) {
        MessageBoxW(hwndMain, L"A ultima analise foi uma ANCOVA: as medias ajustadas tem erros padrao diferentes entre si e ja foram comparadas "
                              L"pelo teste de Tukey (Tukey-Kramer) no relatorio. Os testes desta secao supoem medias com o mesmo erro padrao.",
                    L"DataVance", MB_ICONINFORMATION);
        return;
    }
    if (res.cv_percent_b > 0.0) {
        show_input_error("Em parcelas subdivididas as combinacoes A x B misturam dois residuos; os contrastes aqui exigem um residuo so "
                         "(DIC, DBC, DQL, fatoriais, analise conjunta).");
        return;
    }
    std::string text = get_edit_utf8(edit_contrasts);
    std::vector<std::pair<std::string, std::vector<double>>> list;
    std::string errors;
    std::istringstream in(text);
    std::string line;
    int n = 0;
    while (std::getline(in, line)) {
        if (trim_copy(line).empty()) continue;
        ++n;
        std::string name, err;
        std::vector<double> coef;
        if (!parse_contrast_line(line, res.treatment_means, name, coef, err)) errors += "Linha " + std::to_string(n) + " ('" + trim_copy(line) + "'): " + err + ".\n";
        else list.push_back({ name, coef });
    }
    if (list.empty()) {
        show_input_error(errors.empty() ? std::string("Escreva pelo menos um contraste, por exemplo: T1 vs T2 T3") : errors);
        return;
    }
    int alpha_idx = (int)SendMessageW(cb_mean_test_alpha, CB_GETCURSEL, 0, 0);
    auto cs = core::AnovaEngine::run_contrasts(res, list, alpha_idx == 1 ? 0.01 : 0.05);
    std::string out = "Analise de origem: " + res.design_name + "\n\n" + cs.report;
    if (!errors.empty()) out += "\nLinhas ignoradas:\n" + errors;
    append_report(out, true);
    set_status(L"Contrastes calculados com o residuo da ultima ANOVA.");
}

void MainWindow::on_load_demo(int demo_index) {
    if (demo_index == 9 || demo_index == 10) {
        // 5 hibridos de milho em 4 blocos; covariavel = estande inicial (plantas por parcela, contado antes dos tratamentos agirem)
        static const int x[20] = { 46, 54, 55, 52, 44, 44, 44, 53, 46, 52, 51, 55, 44, 56, 54, 48, 44, 55, 45, 51 };
        static const int y[20] = { 7778, 9117, 8721, 8196, 8564, 8269, 8634, 9258, 7712, 8221, 8568, 8316, 8987, 9899, 9281, 9240, 7996, 8762, 7557, 8556 };
        const char* hib[5] = { "AG 8088", "DKB 390", "P 30F53", "BM 3066", "2B 688" };
        bool blocks = demo_index == 10;
        std::ostringstream oss;
        oss << "# DEMO ANCOVA: 5 hibridos de milho" << (blocks ? " em 4 blocos" : ", 4 repeticoes") << "\r\n"
            << "# Covariavel: estande inicial (plantas/parcela). Resposta: produtividade (kg/ha).\r\n"
            << (blocks ? "Hibrido\tBloco\tEstande\tProdutividade\r\n" : "Hibrido\tEstande\tProdutividade\r\n");
        for (int i = 0; i < 20; ++i) {
            oss << hib[i / 4] << "\t";
            if (blocks) oss << (i % 4 + 1) << "\t";
            oss << x[i] << "\t" << y[i] << "\r\n";
        }
        SetWindowTextW(edit_data_input, string_utils::utf8_to_wide(oss.str()).c_str());
        SendMessageW(cb_design_type, CB_SETCURSEL, blocks ? 15 : 14, 0);
        update_design_labels();
        active_rio_dataset = data::rio::RioDataset();
        active_dataset = data::DataMatrix();
        update_rio_status_ui();
        update_data_summary();
        set_status(L"Exemplo carregado: ANCOVA com estande como covariavel. Pressione F5 para executar.");
        return;
    }
    if (demo_index == 8) {
        // 5 cultivares de soja em 3 locais, blocos ao acaso com 4 blocos em cada local
        static const double v[60] = { 54.5, 56.7, 53.3, 54.5, 61.5, 56.5, 57.5, 56.4, 60.3, 59.7, 62.3, 58.1, 56.1, 56.2, 55.6, 56.2, 58.8, 55, 59.7, 58, 51.2, 50, 51.6, 49.5, 57.1, 54, 57.6, 56.8, 49.7, 48.1, 50.8, 51.2, 60.3, 57.4, 58.7, 56.9, 51.2, 48.3, 49.5, 51.2, 62.3, 57.2, 59.2, 61.4, 61.1, 61.4, 59.9, 59.7, 62.6, 62.4, 65.6, 62.7, 62.4, 58.6, 60.1, 57.9, 67, 64.3, 65.2, 64.8 };
        const char* loc[3] = { "Rio Verde", "Jatai", "Montividiu" };
        const char* cult[5] = { "BRS 7280", "M 8372", "TMG 2381", "NS 7901", "Olimpo" };
        std::ostringstream oss;
        oss << "# DEMO Analise conjunta: 5 cultivares em 3 locais, blocos ao acaso (4 blocos por local)\r\n"
            << "# Produtividade de soja (sc/ha). Mesmos tratamentos e numero de blocos em todos os locais.\r\n"
            << "Local\tCultivar\tBloco\tProdutividade\r\n";
        int idx = 0;
        for (int l = 0; l < 3; ++l)
            for (int i = 0; i < 5; ++i)
                for (int k = 0; k < 4; ++k)
                    oss << loc[l] << "\t" << cult[i] << "\t" << (k + 1) << "\t" << format_value(v[idx++]) << "\r\n";
        SetWindowTextW(edit_data_input, string_utils::utf8_to_wide(oss.str()).c_str());
        SendMessageW(cb_design_type, CB_SETCURSEL, 13, 0);
        update_design_labels();
        active_rio_dataset = data::rio::RioDataset();
        active_dataset = data::DataMatrix();
        update_rio_status_ui();
        update_data_summary();
        set_status(L"Exemplo carregado: analise conjunta de 3 locais. Pressione F5 para executar a ANOVA.");
        return;
    }
    if (demo_index == 7) {
        // Altura de plantas (cm) em 3 adubacoes, medida nas mesmas parcelas aos 0, 15, 30, 45 e 60 dias; 4 blocos
        static const double v[60] = { 9.6, 9.7, 7.1, 12.2, 15.2, 13, 13.8, 17.9, 22.3, 17.4, 18.6, 24, 25.4, 23.2, 24.4, 27.7, 33.1, 28.8, 30.6, 32.1, 9.1, 10.1, 7.6, 10.5, 16.8, 18.1, 15.3, 20.5, 22.4, 23.4, 22.7, 27, 27.1, 28.7, 30.2, 34.3, 32.3, 33.2, 37.3, 40.5, 8.7, 9.4, 9.1, 11.6, 15.7, 18.9, 20.2, 20.2, 23.9, 28.7, 27.6, 26.9, 31, 35.6, 34, 35.1, 40, 39.7, 40.8, 42.5 };
        const char* trt[3] = { "Controle", "Organico", "Mineral" };
        const char* dias[5] = { "0", "15", "30", "45", "60" };
        std::ostringstream oss;
        oss << "# DEMO Parcelas subdivididas no tempo, em blocos (4 blocos)\r\n"
            << "# Altura de plantas (cm) em 3 adubacoes, medida na mesma parcela aos 0, 15, 30, 45 e 60 dias.\r\n"
            << "Adubacao\tDias\tBloco\tAltura\r\n";
        int idx = 0;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 5; ++j)
                for (int l = 0; l < 4; ++l)
                    oss << trt[i] << "\t" << dias[j] << "\t" << (l + 1) << "\t" << format_value(v[idx++]) << "\r\n";
        SetWindowTextW(edit_data_input, string_utils::utf8_to_wide(oss.str()).c_str());
        SendMessageW(cb_design_type, CB_SETCURSEL, 11, 0);
        update_design_labels();
        active_rio_dataset = data::rio::RioDataset();
        active_dataset = data::DataMatrix();
        update_rio_status_ui();
        update_data_summary();
        set_status(L"Exemplo carregado: parcelas subdivididas no tempo em blocos. Pressione F5 para executar a ANOVA.");
        return;
    }
    if (demo_index == 6) {
        // Fonte de N (2) x Dose (3) + testemunha sem adubo, 4 blocos
        static const double v[24] = { 36.7, 37.3, 38.4, 35.9, 42.8, 41.1, 43.9, 43.6, 46.5, 45.0, 45.1, 45.1, 38.4, 40.0, 37.5, 39.2, 46.2, 46.1, 44.6, 48.2, 48.7, 48.6, 48.5, 48.4 };
        static const double ad[4] = { 25.6, 26.2, 27.9, 26.4 };
        const char* fonte[2] = { "Ureia", "Sulfato" };
        const char* dose[3] = { "50", "100", "150" };
        std::ostringstream oss;
        oss << "# DEMO Fatorial 2 x 3 + tratamento adicional, em blocos (4 blocos)\r\n"
            << "# Fonte de N (Ureia/Sulfato) x Dose (50, 100, 150 kg/ha) + Testemunha sem adubo.\r\n"
            << "Fonte\tDose\tBloco\tValor\r\n";
        int idx = 0;
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 3; ++j)
                for (int l = 0; l < 4; ++l)
                    oss << fonte[i] << "\t" << dose[j] << "\t" << (l + 1) << "\t" << format_value(v[idx++]) << "\r\n";
        for (int l = 0; l < 4; ++l) oss << "Testemunha\t0\t" << (l + 1) << "\t" << format_value(ad[l]) << "\r\n";
        SetWindowTextW(edit_data_input, string_utils::utf8_to_wide(oss.str()).c_str());
        SendMessageW(cb_design_type, CB_SETCURSEL, 9, 0);
        update_design_labels();
        active_rio_dataset = data::rio::RioDataset();
        active_dataset = data::DataMatrix();
        update_rio_status_ui();
        update_data_summary();
        set_status(L"Exemplo carregado: fatorial 2 x 3 + testemunha em blocos. Pressione F5 para executar a ANOVA.");
        return;
    }
    if (demo_index == 5) {
        // Fatorial triplo em blocos: Adubo (2) x Dose (3, numerica) x Cultivar (2), 3 blocos
        static const double v[36] = {
            20.9, 23.1, 23.2, 23.0, 23.1, 23.7, 27.4, 28.8, 26.2, 27.3, 29.9, 29.2, 30.4, 30.7, 29.2, 30.3, 33.6, 30.5,
            24.3, 24.8, 25.4, 26.6, 27.0, 26.7, 32.2, 33.4, 33.3, 33.7, 32.7, 34.4, 34.7, 36.6, 35.0, 37.5, 37.6, 38.0 };
        const char* adubo[2] = { "Sem", "Com" };
        const char* dose[3] = { "0", "50", "100" };
        const char* cult[2] = { "C1", "C2" };
        std::ostringstream oss;
        oss << "# DEMO Fatorial triplo 2 x 3 x 2 em blocos (3 blocos)\r\n"
            << "# Adubo organico (Sem/Com) x Dose de N (0, 50, 100 kg/ha) x Cultivar (C1/C2). Dose numerica: sai a regressao.\r\n"
            << "Adubo\tDose\tCultivar\tBloco\tValor\r\n";
        int idx = 0;
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 3; ++j)
                for (int k = 0; k < 2; ++k)
                    for (int l = 0; l < 3; ++l)
                        oss << adubo[i] << "\t" << dose[j] << "\t" << cult[k] << "\t" << (l + 1) << "\t" << format_value(v[idx++]) << "\r\n";
        SetWindowTextW(edit_data_input, string_utils::utf8_to_wide(oss.str()).c_str());
        SendMessageW(cb_design_type, CB_SETCURSEL, 7, 0);
        update_design_labels();
        active_rio_dataset = data::rio::RioDataset();
        active_dataset = data::DataMatrix();
        update_rio_status_ui();
        update_data_summary();
        set_status(L"Exemplo carregado: fatorial triplo 2 x 3 x 2 em blocos. Pressione F5 para executar a ANOVA.");
        return;
    }
    auto demos = data::DemoDataRepo::get_all_demos();
    if (demo_index < 0 || demo_index >= (int)demos.size()) return;
    const auto& d = demos[demo_index];

    std::ostringstream oss;
    oss << "# " << d.title << "\r\n# " << d.description << "\r\n";
    const auto& v = d.values;
    if (d.design_type == "DIC") {
        oss << "Trat\tValor\r\n";
        for (int i = 0; i < d.k_treatments; ++i)
            for (int r = 0; r < d.r_replicates; ++r)
                oss << "T" << (i + 1) << "\t" << format_value(v[i * d.r_replicates + r]) << "\r\n";
    } else if (d.design_type == "DBC") {
        oss << "Trat\tBloco\tValor\r\n";
        for (int i = 0; i < d.k_treatments; ++i)
            for (int b = 0; b < d.b_blocks; ++b)
                oss << "T" << (i + 1) << "\t" << (b + 1) << "\t" << format_value(v[i * d.b_blocks + b]) << "\r\n";
    } else if (d.design_type == "DQL") {
        int t = d.k_treatments;
        oss << "Linha\tColuna\tTrat\tValor\r\n";
        for (int r = 0; r < t; ++r)
            for (int c = 0; c < t; ++c)
                oss << (r + 1) << "\t" << (c + 1) << "\tT" << ((r + c) % t + 1) << "\t" << format_value(v[r * t + c]) << "\r\n";
    } else if (d.design_type == "FATORIAL") {
        int a = d.levels_a, b = d.levels_b, r = d.r_replicates;
        oss << "A\tB\tRep\tValor\r\n";
        int idx = 0;
        for (int i = 0; i < a; ++i)
            for (int j = 0; j < b; ++j)
                for (int k = 0; k < r; ++k)
                    oss << "A" << (i + 1) << "\tB" << (j + 1) << "\t" << (k + 1) << "\t" << format_value(v[idx++]) << "\r\n";
    } else { // PARCELAS
        int a = d.levels_a, b = d.levels_b, r = d.b_blocks;
        oss << "Parcela\tSubparcela\tBloco\tValor\r\n";
        int idx = 0;
        for (int i = 0; i < a; ++i)
            for (int j = 0; j < b; ++j)
                for (int k = 0; k < r; ++k)
                    oss << "A" << (i + 1) << "\tB" << (j + 1) << "\t" << (k + 1) << "\t" << format_value(v[idx++]) << "\r\n";
    }
    SetWindowTextW(edit_data_input, string_utils::utf8_to_wide(oss.str()).c_str());

    // Fields mirror the layout (used only when the data is a single column)
    if (d.design_type == "FATORIAL" || d.design_type == "PARCELAS") {
        set_int_field(edit_anova_trats, d.levels_a);
        set_int_field(edit_anova_blocks, d.levels_b);
        set_int_field(edit_anova_reps, d.design_type == "PARCELAS" ? d.b_blocks : d.r_replicates);
    } else {
        set_int_field(edit_anova_trats, d.k_treatments);
        set_int_field(edit_anova_reps, d.r_replicates);
        set_int_field(edit_anova_blocks, d.b_blocks);
    }

    int design_sel = 0;
    if (d.design_type == "DBC") design_sel = 1;
    else if (d.design_type == "DQL") design_sel = 2;
    else if (d.design_type == "FATORIAL") design_sel = 3;
    else if (d.design_type == "PARCELAS") design_sel = 5;
    SendMessageW(cb_design_type, CB_SETCURSEL, design_sel, 0);
    update_design_labels();

    active_rio_dataset = data::rio::RioDataset();
    active_dataset = data::DataMatrix();
    update_rio_status_ui();
    update_data_summary();

    set_status(L"Exemplo carregado: " + string_utils::utf8_to_wide(d.title) + L" (" + std::to_wstring(d.values.size()) + L" valores)");
}

// =============================================================
// ANOVA
// =============================================================

void MainWindow::on_run_anova() {
    InputTable t = read_input_table(edit_data_input);
    if (t.rows() == 0) {
        show_input_error("Nao ha dados para analisar. Cole ou digite os valores na secao Dados, ou clique em 'Carregar exemplo'.");
        return;
    }

    int design_idx = (int)SendMessageW(cb_design_type, CB_GETCURSEL, 0, 0);
    int mean_test_idx = (int)SendMessageW(cb_anova_mean_test, CB_GETCURSEL, 0, 0);
    ChartRenderer::set_profile_spec(ScatterSpec());      // the profile chart belongs to the last analysis only
    int alpha_idx = (int)SendMessageW(cb_anova_alpha, CB_GETCURSEL, 0, 0);
    double alpha = (alpha_idx == 1) ? 0.01 : 0.05;
    core::MeanTestType mt = mean_test_from_combo(mean_test_idx);

    int f_trats = read_int_field(edit_anova_trats);
    int f_reps = read_int_field(edit_anova_reps);
    int f_blocks = read_int_field(edit_anova_blocks);

    core::AnovaResult res;
    std::string note, joint_header, joint_tail, rm_section;
    std::function<core::AnovaResult(const ValueMap&)> runner;   // same design on a transformed response
    const ValueMap identity = [](double v) { return v; };

    if (design_idx >= 14) { // ANCOVA DIC (14) / DBC (15)
        bool blocks = design_idx == 15;
        if (!t.is_long()) {
            show_input_error(std::string("Para a ANCOVA informe as colunas Trat, ") + (blocks ? "Bloco, " : "") +
                             "Covariavel e Resposta (formato longo, com nomes na primeira linha).");
            return;
        }
        LongLayout L = blocks ? map_long_layout(t, { Role::Trt, Role::Blk }) : map_long_layout(t, { Role::Trt });
        if (!L.error.empty()) { show_input_error(L.error); return; }
        std::vector<int> nums;
        for (int c : t.response_cols()) {
            bool used = false;
            for (const auto& kv : L.col) if (kv.second == c) used = true;
            if (!used) nums.push_back(c);
        }
        if (nums.size() < 2) {
            show_input_error("A ANCOVA precisa de duas colunas numericas: a covariavel (ex.: Estande, Peso inicial) e a resposta.");
            return;
        }
        int cx = nums[0];
        for (int c : nums) {
            std::string nm = normalize_name(t.name(c));
            if (nm.rfind("cov", 0) == 0 || nm.find("estande") != std::string::npos || nm.find("inicial") != std::string::npos || nm == "x") { cx = c; break; }
        }
        int cy = -1;
        for (int c : nums) if (c != cx) { cy = c; break; }
        Factor ft = make_factor(t, L.col[Role::Trt]);
        Factor fb;
        if (blocks) fb = make_factor(t, L.col[Role::Blk]);
        std::vector<double> xv(t.rows()), yv(t.rows());
        for (int r = 0; r < t.rows(); ++r) { xv[r] = t.val(r, cx); yv[r] = t.val(r, cy); }
        auto R = core::ancova::run(ft.idx, blocks ? fb.idx : std::vector<int>{}, xv, yv, ft.levels,
                                   blocks ? fb.levels : std::vector<std::string>{}, t.name(cx), t.name(cy), alpha);
        if (!R.ok) { show_input_error(R.error); return; }
        std::string report = "LEITURA DOS DADOS\nTratamentos em '" + t.name(L.col[Role::Trt]) + "'" +
                             (blocks ? ", blocos em '" + t.name(L.col[Role::Blk]) + "'" : std::string()) + ", covariavel '" + t.name(cx) +
                             "', resposta '" + t.name(cy) + "'.\n";
        if (nums.size() > 2) report += "Outras colunas numericas ignoradas (a covariavel e a 1a numerica, ou a chamada Cov/Estande/Inicial; a resposta e a seguinte).\n";
        report += "\n" + R.report;
        std::string es = core::es::effects_report(R.anova, alpha);
        if (!es.empty()) report += "\n" + es;
        last_anova_res = R.anova;
        ChartRenderer::set_residual_diagnostics(R.fitted, R.residuals, R.anova.ms_error);
        active_chart_type = ChartType::MeansBarChart;
        if (cb_chart_type) SendMessageW(cb_chart_type, CB_SETCURSEL, 0, 0);
        update_chart_info();
        InvalidateRect(hwndChartPanel, NULL, TRUE);
        append_report(report, true);
        set_status(L"ANCOVA concluida: medias ajustadas para " + string_utils::utf8_to_wide(t.name(cx)) + L".");
        return;
    }

    if (design_idx == 0) { // DIC
        Groups g = build_groups(t, f_trats, f_reps);
        if (!g.error.empty()) { show_input_error(g.error); return; }
        if (g.data.size() < 2) { show_input_error("O DIC precisa de pelo menos 2 tratamentos."); return; }
        size_t n_total = 0;
        bool balanced = true;
        for (const auto& grp : g.data) { n_total += grp.size(); if (grp.size() != g.data[0].size()) balanced = false; }
        if (n_total <= g.data.size()) { show_input_error("Sao necessarias repeticoes: o numero de observacoes deve ser maior que o de tratamentos."); return; }
        note = g.note + fmt_count((int)g.data.size(), "tratamento", "tratamentos") + ", " + std::to_string(n_total) + " observacoes" +
               (balanced ? " (" + fmt_count((int)g.data[0].size(), "repeticao", "repeticoes") + " cada).\n" : " (numero de repeticoes diferente entre tratamentos).\n");
        runner = [g](const ValueMap& f) { auto d = g.data; map_values(d, f); return core::AnovaEngine::run_crd(d, g.names); };
        res = runner(identity);
        set_int_field(edit_anova_trats, (int)g.data.size());
        if (balanced) set_int_field(edit_anova_reps, (int)g.data[0].size());
    } else if (design_idx == 1) { // DBC
        TwoWay w = build_two_way(t, f_trats, f_blocks > 0 ? f_blocks : f_reps);
        if (!w.error.empty()) { show_input_error(w.error); return; }
        if (w.data.size() < 2 || w.data[0].size() < 2) { show_input_error("O DBC precisa de pelo menos 2 tratamentos e 2 blocos."); return; }
        note = w.note + fmt_count((int)w.data.size(), "tratamento", "tratamentos") + " em " + fmt_count((int)w.data[0].size(), "bloco", "blocos") + ".\n";
        runner = [w](const ValueMap& f) {
            auto d = w.data; map_values(d, f);
            return w.n_missing > 0 ? core::AnovaEngine::run_rcbd_missing(d, w.trt_names, w.blk_names)
                                   : core::AnovaEngine::run_rcbd(d, w.trt_names, w.blk_names);
        };
        res = runner(identity);
        set_int_field(edit_anova_trats, (int)w.data.size());
        set_int_field(edit_anova_blocks, (int)w.data[0].size());
    } else if (design_idx == 2) { // DQL
        std::vector<std::vector<double>> dql;
        std::vector<std::vector<int>> latin;
        std::vector<std::string> trt_names;
        if (t.is_long()) {
            LongLayout L = map_long_layout(t, { Role::Row, Role::Col, Role::Trt });
            if (!L.error.empty()) { show_input_error(L.error); return; }
            Factor fr = make_factor(t, L.col[Role::Row]);
            Factor fc = make_factor(t, L.col[Role::Col]);
            Factor ft = make_factor(t, L.col[Role::Trt]);
            int n = (int)ft.levels.size();
            if (n < 3 || (int)fr.levels.size() != n || (int)fc.levels.size() != n) {
                show_input_error("No quadrado latino o numero de linhas, colunas e tratamentos deve ser igual (e pelo menos 3).\n"
                                 "Encontrado: " + std::to_string(fr.levels.size()) + " linhas, " + std::to_string(fc.levels.size()) +
                                 " colunas, " + std::to_string(n) + " tratamentos.");
                return;
            }
            dql.assign(n, std::vector<double>(n, kNaN));
            latin.assign(n, std::vector<int>(n, -1));
            for (int r = 0; r < t.rows(); ++r) {
                if (fr.idx[r] < 0 || fc.idx[r] < 0 || ft.idx[r] < 0) continue;
                if (latin[fr.idx[r]][fc.idx[r]] >= 0) {
                    show_input_error("A celula linha '" + fr.levels[fr.idx[r]] + "', coluna '" + fc.levels[fc.idx[r]] + "' aparece mais de uma vez.");
                    return;
                }
                dql[fr.idx[r]][fc.idx[r]] = t.val(r, L.response);
                latin[fr.idx[r]][fc.idx[r]] = ft.idx[r];
            }
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j)
                    if (latin[i][j] < 0) {
                        show_input_error("Falta a linha '" + fr.levels[i] + "', coluna '" + fc.levels[j] + "' na tabela.\n"
                                         "Mesmo para uma parcela perdida informe a linha, a coluna e o tratamento, com o valor NA.");
                        return;
                    }
            trt_names = ft.levels;
            note = L.note + "Formato longo: linhas em '" + t.name(L.col[Role::Row]) + "', colunas em '" + t.name(L.col[Role::Col]) +
                   "', tratamentos em '" + t.name(L.col[Role::Trt]) + "'. Quadrado " + std::to_string(n) + " x " + std::to_string(n) + ".\n";
        } else {
            std::vector<int> num = t.response_cols();
            std::vector<double> vals;
            if (num.size() == 1) for (int r = 0; r < t.rows(); ++r) vals.push_back(t.val(r, num[0]));
            else for (int r = 0; r < t.rows(); ++r) for (int c : num) vals.push_back(t.val(r, c));
            int n = (int)std::lround(std::sqrt((double)vals.size()));
            if (n < 3 || n * n != (int)vals.size()) {
                show_input_error("Para o quadrado latino informe as colunas Linha, Coluna, Trat e Valor (formato longo).\n"
                                 "Foram encontrados " + std::to_string(vals.size()) + " valores sem a identificacao dos tratamentos.");
                return;
            }
            dql.assign(n, std::vector<double>(n));
            latin.assign(n, std::vector<int>(n));
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j) { dql[i][j] = vals[i * n + j]; latin[i][j] = (i + j) % n; }
            note = "ATENCAO: os dados nao identificam os tratamentos. Foi assumido o quadrado ciclico padrao "
                   "(linha i, coluna j recebe o tratamento (i + j) mod t). Se o seu sorteio foi outro, use as colunas Linha, Coluna, Trat e Valor.\n";
        }
        bool dql_missing = false;
        for (const auto& row : dql) for (double v : row) if (std::isnan(v)) dql_missing = true;
        runner = [dql, latin, trt_names, dql_missing](const ValueMap& f) {
            auto d = dql; map_values(d, f);
            return dql_missing ? core::AnovaEngine::run_latin_square_missing(d, latin, trt_names)
                               : core::AnovaEngine::run_latin_square(d, latin, trt_names);
        };
        res = runner(identity);
        set_int_field(edit_anova_trats, (int)dql.size());
    } else if (design_idx >= 12) { // Analise conjunta DIC (12) / DBC (13)
        bool by_block = design_idx == 13;
        JointLayout w = build_joint(t, by_block);
        if (!w.error.empty()) { show_input_error(w.error); return; }
        auto ja = core::AnovaEngine::run_joint(w.data, by_block, w.loc_names, w.trt_names, "Locais", "Tratamentos");
        if (!ja.error.empty()) { show_input_error(ja.error); return; }
        note = w.note;
        joint_header = ja.header_report;
        std::ostringstream o;
        o << "Locais aleatorios (amostra de ambientes): F(Tratamentos) = QM Tratamentos / QM (Locais x Tratamentos) = "
          << std::fixed << std::setprecision(4) << ja.f_trt_random << ", p = "
          << (ja.p_trt_random < 0.0001 ? std::string("< 0.0001") : format_value(ja.p_trt_random)) << ".\n"
          << "O quadro acima trata os locais como fixos (tratamentos testados com o Residuo medio).\n\n";
        joint_tail = o.str();
        res = ja.joint;
    } else if (design_idx >= 10) { // Parcelas subdivididas no tempo DIC (10) / DBC (11)
        bool by_block = design_idx == 11;
        ThreeWay w = build_crossed(t, by_block, f_trats, f_blocks, f_reps, "Tratamento", "Tempo");
        if (!w.error.empty()) { show_input_error(w.error); return; }
        int a = (int)w.data.size(), b = (int)w.data[0].size(), r = (int)w.data[0][0].size();
        if (a < 2 || b < 2 || r < 2) {
            show_input_error("Sao necessarios pelo menos 2 tratamentos, 2 tempos de avaliacao e 2 " + std::string(by_block ? "blocos." : "repeticoes."));
            return;
        }
        if (w.n_missing > 0) {
            show_input_error("Ha " + fmt_count(w.n_missing, "valor faltando", "valores faltando") +
                             ". Parcelas subdivididas no tempo exigem todas as parcelas medidas em todos os tempos.");
            return;
        }
        note = w.note;
        res = core::AnovaEngine::run_split_plot_time(w.data, by_block, w.a_label, w.b_label, w.a_names, w.b_names);
        // Multivariate tests, polynomial contrasts in time and the profile chart
        auto rmr = core::rm::analyze(w.data, by_block, w.a_names, w.b_names, w.a_label, w.b_label, alpha);
        if (rmr.ok) {
            rm_section = rmr.report;
            ScatterSpec ps;
            std::string resp;
            size_t p0 = w.note.find("resposta em '");
            if (p0 != std::string::npos) { p0 += 13; size_t q0 = w.note.find('\'', p0); resp = w.note.substr(p0, q0 == std::string::npos ? std::string::npos : q0 - p0); }
            ps.title = "Perfis no tempo: " + (resp.empty() ? std::string("m\xC3\xA9" "dias") : resp) + " por " + w.a_label;
            ps.x_label = w.b_label;
            ps.y_label = (resp.empty() ? std::string("M\xC3\xA9" "dia") : resp) + " (\xC2\xB1 erro padr\xC3\xA3o)";
            ps.note = "Barras: erro padr\xC3\xA3o da m\xC3\xA9" "dia das " + std::string(by_block ? "parcelas (blocos)" : "repeti\xC3\xA7\xC3\xB5" "es") + " em cada tempo.";
            std::vector<int> ord(rmr.t);
            for (int j = 0; j < rmr.t; ++j) ord[j] = j;
            std::sort(ord.begin(), ord.end(), [&](int u, int v) { return rmr.scores[u] < rmr.scores[v]; });
            for (int i = 0; i < rmr.a; ++i) {
                ScatterSpec::Series se;
                se.name = i < (int)w.a_names.size() ? w.a_names[i] : "T" + std::to_string(i + 1);
                for (int j : ord) { se.x.push_back(rmr.scores[j]); se.y.push_back(rmr.cell_mean[i][j]); se.err.push_back(rmr.cell_se[i][j]); }
                ps.series.push_back(se);
            }
            if (!rmr.numeric_times) for (int j : ord) ps.x_names.push_back(j < (int)w.b_names.size() ? w.b_names[j] : std::to_string(j + 1));
            ChartRenderer::set_profile_spec(ps);
        }
    } else if (design_idx >= 8) { // Fatorial + adicional DIC (8) / DBC (9)
        AdditionalLayout w = build_additional(t, design_idx == 9);
        if (!w.error.empty()) { show_input_error(w.error); return; }
        note = w.note;
        bool blocks = design_idx == 9;
        runner = [w, blocks](const ValueMap& f) {
            auto d = w.data; auto ad = w.additional; map_values(d, f); map_values(ad, f);
            return core::AnovaEngine::run_factorial_2_additional(d, ad, blocks, w.a_label, w.b_label, w.a_names, w.b_names, w.add_label);
        };
        res = runner(identity);
    } else if (design_idx >= 6) { // Fatorial triplo DIC (6) / DBC (7)
        FourWay w = build_triple(t, design_idx == 7);
        if (!w.error.empty()) { show_input_error(w.error); return; }
        if (w.data.empty() || w.data[0].empty() || w.data[0][0].empty() || w.data[0][0][0].size() < 2) {
            show_input_error("O fatorial triplo precisa de pelo menos 2 niveis em cada fator e 2 repeticoes (ou blocos).");
            return;
        }
        note = w.note;
        bool blocks = design_idx == 7;
        runner = [w, blocks](const ValueMap& f) {
            auto d = w.data; map_values(d, f);
            return core::AnovaEngine::run_factorial_3(d, blocks, w.a_label, w.b_label, w.c_label, w.a_names, w.b_names, w.c_names);
        };
        res = runner(identity);
    } else { // Fatorial DIC (3), Fatorial DBC (4), Parcelas subdivididas (5)
        bool split = design_idx == 5;
        bool by_block = design_idx == 4 || split;
        ThreeWay w = build_crossed(t, by_block, f_trats, f_blocks, f_reps,
                                   split ? "Parcela (A)" : "Fator A", split ? "Subparcela (B)" : "Fator B");
        if (!w.error.empty()) { show_input_error(w.error); return; }
        int a = (int)w.data.size(), b = (int)w.data[0].size(), r = (int)w.data[0][0].size();
        if (a < 2 || b < 2 || r < 2) {
            show_input_error("Sao necessarios pelo menos 2 niveis de cada fator e 2 repeticoes/blocos.");
            return;
        }
        note = w.note;
        if (split && w.n_missing > 0) {
            show_input_error("Ha " + fmt_count(w.n_missing, "parcela sem valor", "parcelas sem valor") +
                             ". A estimacao de parcelas perdidas ainda nao esta disponivel para parcelas subdivididas "
                             "(ela existe para DBC, DQL e fatoriais).");
            return;
        }
        if (split) {
            res = core::AnovaEngine::run_split_plot(w.data, w.a_label, w.b_label, w.a_names, w.b_names);   // two error strata: no Box-Cox
        } else {
            runner = [w, by_block](const ValueMap& f) {
                auto d = w.data; map_values(d, f);
                return w.n_missing > 0 ? core::AnovaEngine::run_factorial_2_missing(d, by_block, w.a_label, w.b_label, w.a_names, w.b_names)
                                       : core::AnovaEngine::run_factorial_2(d, by_block, w.a_label, w.b_label, w.a_names, w.b_names);
            };
            res = runner(identity);
        }
        set_int_field(edit_anova_trats, a);
        set_int_field(edit_anova_blocks, b);
        set_int_field(edit_anova_reps, r);
    }

    if (!res.error_message.empty()) { show_input_error(res.error_message); return; }
    if (res.table.empty() || res.treatment_means.empty()) {
        show_input_error("Nao foi possivel calcular a ANOVA com estes dados. Verifique se ha variacao entre as observacoes.");
        return;
    }

    std::string report = data_section(note) + joint_header + core::AnovaEngine::format_datavance_report(res) + joint_tail;
    if (!rm_section.empty()) {          // repeated measures: right after the sphericity section
        size_t pos = report.find("VERIFICACAO DAS PRESSUPOSICOES");
        size_t cut = pos == std::string::npos ? std::string::npos : report.rfind('\n', report.rfind('\n', pos) - 1);
        if (cut != std::string::npos) report.insert(cut + 1, rm_section + "\n");
        else report += "\n\n" + rm_section;
    }
    // Bar chart: the Y axis takes the name of the response column (unless the user typed another label)
    {
        size_t p = note.find("resposta em '");
        if (p != std::string::npos && edit_bar_ylabel) {
            p += 13;
            size_t q = note.find('\'', p);
            std::wstring resp = string_utils::utf8_to_wide(note.substr(p, q == std::string::npos ? std::string::npos : q - p));
            wchar_t cur[256] = {};
            GetWindowTextW(edit_bar_ylabel, cur, 256);
            if (!resp.empty() && (std::wstring(cur).empty() || std::wstring(cur) == bar_auto_ylabel)) {
                SetWindowTextW(edit_bar_ylabel, resp.c_str());
                bar_auto_ylabel = resp;
            }
        }
    }
    if (runner) report += box_cox_section(res, runner);

    bool want_reg = !cb_anova_regression || SendMessageW(cb_anova_regression, CB_GETCURSEL, 0, 0) == 0;
    core::TreatmentRegressionResult chart_reg;   // model shown in the regression chart

    if (design_idx <= 2) {
        if (want_reg) {
            std::string rs = regression_on_levels(res.treatment_means, res.ms_error, res.df_error, alpha, "Tratamentos", &chart_reg);
            if (!rs.empty()) {
                report += "\n" + rs;
                if (res.n_missing > 0) report += "Com parcelas perdidas a regressao usa as medias ajustadas e o n observado (aproximacao).\n";
                report += "Nota: com tratamentos quantitativos (doses, epocas) a regressao e a analise indicada;\n"
                          "o teste de medias abaixo e apenas complementar.\n";
            }
        }
        auto mean_test_res = core::MeanTestEngine::run_test(mt, res, alpha);
        report += "\n\n" + mean_test_res.formatted_output;
    } else if (design_idx == 6 || design_idx == 7) {
        report += triple_followup(mt, res, alpha, want_reg, &chart_reg);
    } else {
        bool split = design_idx == 5 || design_idx == 10 || design_idx == 11;
        bool joint = design_idx >= 12;   // A = Locais, compared with Blocos/Locais (DBC)
        double ms_a = split || joint ? res.ms_error_a : res.ms_error;
        // Levels of A within each level of B (split plot): combined error with Satterthwaite's df
        double ms_comb = res.ms_error;
        int df_comb = res.df_error;
        if (split && res.levels_b > 1) {
            double b = res.levels_b, num = res.ms_error_a + (b - 1.0) * res.ms_error;
            ms_comb = num / b;
            double den = res.ms_error_a * res.ms_error_a / std::max(1, res.df_error_a) +
                         std::pow((b - 1.0) * res.ms_error, 2) / std::max(1, res.df_error);
            df_comb = den > 0.0 ? std::max(1, (int)std::floor(num * num / den + 0.5)) : res.df_error;
        }
        int df_a = split || joint ? res.df_error_a : res.df_error;
        const core::AnovaRow* inter = find_interaction_row(res);
        bool inter_sig = inter && inter->p_value < alpha;

        report += "\n\nCOMPARACAO DE MEDIAS DOS FATORES\n";
        if (inter_sig) {
            std::ostringstream pq;
            if (inter->p_value < 0.0001) pq << "< 0.0001"; else pq << std::fixed << std::setprecision(4) << inter->p_value;
            report += "A interacao foi significativa (p " + std::string(inter->p_value < 0.0001 ? "" : "= ") + pq.str() + "): as medias dos fatores isolados\n"
                      "devem ser interpretadas com cautela; veja o desdobramento abaixo.\n";
        }
        // Factor names as shown in the ANOVA table
        std::string fa = "Fator A", fb = "Fator B";
        for (const auto& row : res.table) {
            if (!row.has_f || starts_with(row.source, "Blocos") || row.source.find(" x ") != std::string::npos) continue;
            if (fa == "Fator A") fa = row.source; else if (fb == "Fator B") fb = row.source;
        }
        report += run_means_on(mt, res, res.factor_a_means, ms_a, df_a, alpha,
                               "Medias de " + fa + (split ? " (testadas com o Erro A)" : ""));
        report += run_means_on(mt, res, res.factor_b_means, res.ms_error, res.df_error, alpha,
                               "Medias de " + fb + (split ? " (testadas com o Erro B)" : ""));

        if (inter_sig && res.levels_a > 0 && res.levels_b > 0 &&
            (int)res.treatment_means.size() == res.levels_a * res.levels_b) {
            // Desdobramento: B within each level of A, and A within each level of B (same residual)
            for (int i = 0; i < res.levels_a; ++i) {
                std::vector<core::TreatmentMean> cells;
                for (int j = 0; j < res.levels_b; ++j) cells.push_back(res.treatment_means[i * res.levels_b + j]);
                std::string lvl = i < (int)res.names_a.size() ? res.names_a[i] : ("A" + std::to_string(i + 1));
                report += run_means_on(mt, res, cells, res.ms_error, res.df_error, alpha, "Desdobramento: " + fb + " dentro de " + lvl);
            }
            for (int j = 0; j < res.levels_b; ++j) {
                std::vector<core::TreatmentMean> cells;
                for (int i = 0; i < res.levels_a; ++i) cells.push_back(res.treatment_means[i * res.levels_b + j]);
                std::string lvl = j < (int)res.names_b.size() ? res.names_b[j] : ("B" + std::to_string(j + 1));
                report += run_means_on(mt, res, cells, ms_comb, df_comb, alpha, "Desdobramento: " + fa + " dentro de " + lvl +
                                       (split ? " (erro combinado, GL de Satterthwaite = " + std::to_string(df_comb) + ")" : ""));
            }
            if (split) {
                std::ostringstream o;
                o << std::fixed << std::setprecision(4) << ms_comb;
                report += "\n" + fb + " dentro de cada " + fa + " usa o Erro B. " + fa + " dentro de cada " + fb + " usa o erro combinado\n"
                          "QM = [QM(Erro A) + (" + std::to_string(res.levels_b) + " - 1) QM(Erro B)] / " +
                          std::to_string(res.levels_b) + " = " + o.str() + ", com GL de Satterthwaite = " + std::to_string(df_comb) + ".\n";
            }
        }

        // Regression for quantitative factors (levels written as numbers: 0, 50, 100...)
        if (want_reg) {
            std::string rs;
            bool a_num = numeric_levels(res.factor_a_means).size() >= 3;
            bool b_num = numeric_levels(res.factor_b_means).size() >= 3;
            bool cells_ok = res.levels_a > 0 && res.levels_b > 0 &&
                            (int)res.treatment_means.size() == res.levels_a * res.levels_b;
            if (!inter_sig) {
                if (a_num) rs += regression_on_levels(res.factor_a_means, ms_a, df_a, alpha,
                                                      fa + (split ? " (Erro A)" : ""), &chart_reg);
                if (b_num) rs += regression_on_levels(res.factor_b_means, res.ms_error, res.df_error, alpha,
                                                      fb, chart_reg.ok ? nullptr : &chart_reg);
            } else if (cells_ok) {
                // Interaction: regression of the quantitative factor within each level of the other
                if (b_num) {
                    for (int i = 0; i < res.levels_a; ++i) {
                        std::vector<core::TreatmentMean> cells;
                        for (int j = 0; j < res.levels_b; ++j) {
                            core::TreatmentMean c = res.treatment_means[i * res.levels_b + j];
                            c.label = res.factor_b_means[j].label;
                            cells.push_back(c);
                        }
                        std::string lvl = i < (int)res.names_a.size() ? res.names_a[i] : ("A" + std::to_string(i + 1));
                        rs += regression_on_levels(cells, res.ms_error, res.df_error, alpha, fb + " dentro de " + lvl);
                    }
                }
                if (a_num) {
                    for (int j = 0; j < res.levels_b; ++j) {
                        std::vector<core::TreatmentMean> cells;
                        for (int i = 0; i < res.levels_a; ++i) {
                            core::TreatmentMean c = res.treatment_means[i * res.levels_b + j];
                            c.label = res.factor_a_means[i].label;
                            cells.push_back(c);
                        }
                        std::string lvl = j < (int)res.names_b.size() ? res.names_b[j] : ("B" + std::to_string(j + 1));
                        rs += regression_on_levels(cells, ms_comb, df_comb, alpha, fa + " dentro de " + lvl + (split ? " (erro combinado)" : ""));
                    }
                }
            }
            if (!rs.empty()) report += "\n\nREGRESSAO NOS FATORES QUANTITATIVOS\n" + rs;
            if (!rs.empty() && res.n_missing > 0)
                report += "Com parcelas perdidas a regressao usa as medias ajustadas e o n observado (aproximacao).\n";
        }
    }

    if (res.has_additional) {
        const core::AnovaRow* cr = nullptr;
        for (const auto& row : res.table) if (row.source == "Fatorial vs Adicional") cr = &row;
        double mf = 0.0;
        int nf = 0;
        for (const auto& tm : res.treatment_means) { mf += tm.sum; nf += tm.n; }
        mf = nf > 0 ? mf / nf : 0.0;
        std::ostringstream o;
        o << "\n\nCONTRASTE FATORIAL vs TRATAMENTO ADICIONAL\n";
        o << "Media do fatorial = " << std::fixed << std::setprecision(4) << mf << "   Media de '" << res.additional_mean.label
          << "' = " << res.additional_mean.mean << "   Diferenca = " << (mf - res.additional_mean.mean) << "\n";
        if (cr) {
            o << "F = " << std::setprecision(4) << cr->f_calc << "   p = " << (cr->p_value < 0.0001 ? std::string("< 0.0001") : format_value(cr->p_value))
              << (cr->p_value < alpha ? "   -> o fatorial difere do tratamento adicional.\n"
                                      : "   -> o fatorial nao difere do tratamento adicional.\n");
        }
        report += o.str();
        // Each factorial combination against the additional treatment (Dunnett)
        core::AnovaResult tmp = res;
        tmp.treatment_means.push_back(res.additional_mean);
        auto dn = core::MeanTestEngine::run_test(core::MeanTestType::Dunnett, tmp, alpha, (int)tmp.treatment_means.size() - 1);
        std::string bar(64, '-');
        report += "\n" + bar + "\nCada combinacao do fatorial vs '" + res.additional_mean.label + "' (teste de Dunnett)\n" + bar + "\n" +
                  dn.formatted_output;
    }

    // The regression chart shows the treatment means and the suggested model
    if (chart_reg.ok && chart_reg.suggested_degree > 0) {
        bool balanced = std::all_of(chart_reg.n.begin(), chart_reg.n.end(), [&](int v) { return v == chart_reg.n[0]; });
        if (balanced) {
            last_x_data = chart_reg.levels;
            last_y_data = chart_reg.means;
            last_reg_res = core::RegressionEngine::fit_polynomial(chart_reg.levels, chart_reg.means, chart_reg.suggested_degree);
            report += "\nO grafico 'Curva de Regressao' (secao Graficos) mostra as medias de " + chart_reg.title +
                      " e o modelo indicado.\n";
        }
    }

    {
        core::AnovaResult es_res = res;
        if (res.has_additional) es_res.treatment_means.push_back(res.additional_mean);
        std::string es = core::es::effects_report(es_res, alpha);
        if (!es.empty()) report += "\n\n" + es;
    }

    last_anova_res = res;
    if (res.has_additional) last_anova_res.treatment_means.push_back(res.additional_mean);
    ChartRenderer::set_residual_diagnostics(res.fitted, res.residuals, res.ms_error);
    active_chart_type = ChartType::MeansBarChart;
    if (cb_chart_type) SendMessageW(cb_chart_type, CB_SETCURSEL, 0, 0);
    update_chart_info();
    InvalidateRect(hwndChartPanel, NULL, TRUE);

    append_report(report, true);
    set_status(L"ANOVA concluida: " + string_utils::utf8_to_wide(res.design_name));
}

void MainWindow::on_run_mean_test() {
    if (last_anova_res.treatment_means.empty()) {
        MessageBoxW(hwndMain, L"Execute primeiro a ANOVA (secao Delineamentos e ANOVA): o teste usa o quadrado medio e os graus de liberdade do residuo.", L"DataVance", MB_ICONINFORMATION);
        return;
    }
    if (last_anova_res.design_name.find("Covariancia") != std::string::npos) {
        MessageBoxW(hwndMain, L"A ultima analise foi uma ANCOVA: as medias ajustadas tem erros padrao diferentes entre si e ja foram comparadas "
                              L"pelo teste de Tukey (Tukey-Kramer) no relatorio. Os testes desta secao supoem medias com o mesmo erro padrao.",
                    L"DataVance", MB_ICONINFORMATION);
        return;
    }

    int test_idx = (int)SendMessageW(cb_mean_test_type, CB_GETCURSEL, 0, 0);
    int alpha_idx = (int)SendMessageW(cb_mean_test_alpha, CB_GETCURSEL, 0, 0);
    double alpha = (alpha_idx == 1) ? 0.01 : 0.05;

    int k = (int)last_anova_res.treatment_means.size();
    int control_idx = read_int_field(edit_control_index) - 1;
    if (mean_test_from_combo(test_idx) == core::MeanTestType::Dunnett && (control_idx < 0 || control_idx >= k)) {
        MessageBoxW(hwndMain, (L"O tratamento controle deve ser um numero entre 1 e " + std::to_wstring(k) + L".").c_str(), L"DataVance", MB_ICONWARNING);
        return;
    }
    if (control_idx < 0) control_idx = 0;

    auto test_res = core::MeanTestEngine::run_test(mean_test_from_combo(test_idx), last_anova_res, alpha, control_idx);
    std::string warn;
    if (test_res.test_type == core::MeanTestType::GamesHowell && last_anova_res.design_name.find("Inteiramente") == std::string::npos)
        warn = "Atencao: o Games-Howell usa a variancia de cada tratamento sem descontar blocos ou outros fatores;\n"
               "foi pensado para o DIC (" + last_anova_res.design_name + " nao e DIC).\n";
    append_report("\n" + warn + test_res.formatted_output, false);

    active_chart_type = ChartType::MeansBarChart;
    if (cb_chart_type) SendMessageW(cb_chart_type, CB_SETCURSEL, 0, 0);
    update_chart_info();
    InvalidateRect(hwndChartPanel, NULL, TRUE);
    set_status(L"Comparacao de medias concluida.");
}

// =============================================================
// Regression and correlation
// =============================================================

// X = first numeric column, Y = second; a single column is regressed on its order
static bool read_xy(const InputTable& t, std::vector<double>& x, std::vector<double>& y,
                    std::string& note, std::string& xname, std::string& yname) {
    // Block/replicate/row/column codes are not variables; a Dose/Trat column can be X
    std::vector<int> num;
    for (int c = 0; c < t.cols(); ++c) {
        if (!t.numeric[c]) continue;
        Role r = t.role[c];
        if (r == Role::Blk || r == Role::Rep || r == Role::Row || r == Role::Col) continue;
        num.push_back(c);
    }
    x.clear(); y.clear();
    int dropped = 0;
    if (num.size() >= 2) {
        int cx = num[0], cy = num[1];
        xname = t.name(cx); yname = t.name(cy);
        for (int r = 0; r < t.rows(); ++r) {
            double vx = t.val(r, cx), vy = t.val(r, cy);
            if (std::isnan(vx) || std::isnan(vy)) { ++dropped; continue; }
            x.push_back(vx); y.push_back(vy);
        }
        note = "X = '" + xname + "', Y = '" + yname + "'.";
        if (num.size() > 2) note += " Outras colunas numericas foram ignoradas (X e Y sao as duas primeiras).";
        note += "\n";
    } else if (num.size() == 1) {
        xname = "Ordem"; yname = t.name(num[0]);
        int i = 0;
        for (int r = 0; r < t.rows(); ++r) {
            ++i;
            double vy = t.val(r, num[0]);
            if (std::isnan(vy)) { ++dropped; continue; }
            x.push_back((double)i); y.push_back(vy);
        }
        note = "Apenas uma coluna numerica: X = ordem das observacoes (1, 2, 3, ...). Para usar doses ou tempos, "
               "cole duas colunas: X (ex.: Dose) e Y (ex.: Produtividade).\n";
    } else {
        return false;
    }
    if (dropped > 0) note += fmt_count(dropped, "linha com valor ausente foi ignorada", "linhas com valor ausente foram ignoradas") + ".\n";
    return true;
}

void MainWindow::on_run_regression() {
    InputTable t = read_input_table(edit_data_input);
    std::vector<double> x, y;
    std::string note, xname, yname;
    if (!read_xy(t, x, y, note, xname, yname)) {
        show_input_error("Nao ha colunas numericas para a regressao. Cole duas colunas: X (ex.: Dose) e Y (resposta).");
        return;
    }
    int model_idx = (int)SendMessageW(cb_reg_degree, CB_GETCURSEL, 0, 0);
    if (model_idx >= 4) {                                  // nonlinear models / comparison
        core::RegressionResult reg;
        std::string report;
        if (model_idx == 9) {
            auto cmp = core::nl::compare_all(x, y);
            if (cmp.best < 0) { show_input_error("Nenhum modelo pode ser ajustado a estes dados.\n" + cmp.report); return; }
            reg = cmp.fits[cmp.best];
            report = cmp.report + "\n" + reg.formatted_report;
        } else {
            reg = core::nl::fit(x, y, model_idx - 3);
            if (!reg.error_message.empty()) { show_input_error(reg.error_message); return; }
            report = reg.formatted_report;
        }
        last_x_data = x;
        last_y_data = y;
        last_reg_res = reg;
        append_report(data_section(note) + report, true);
        active_chart_type = ChartType::RegressionCurve;
        if (cb_chart_type) SendMessageW(cb_chart_type, CB_SETCURSEL, 1, 0);
        update_chart_info();
        InvalidateRect(hwndChartPanel, NULL, TRUE);
        set_status(L"Modelo " + string_utils::utf8_to_wide(reg.model_name) + L" ajustado.");
        return;
    }
    int deg = model_idx + 1;
    if ((int)x.size() < deg + 2) {
        show_input_error("Observacoes insuficientes: um polinomio de grau " + std::to_string(deg) + " precisa de pelo menos " +
                         std::to_string(deg + 2) + " pares (X, Y) completos.");
        return;
    }
    auto reg = core::RegressionEngine::fit_polynomial(x, y, deg);
    if (!reg.error_message.empty()) { show_input_error(reg.error_message); return; }

    last_x_data = x;
    last_y_data = y;
    last_reg_res = reg;
    append_report(data_section(note) + last_reg_res.formatted_report, true);
    active_chart_type = ChartType::RegressionCurve;
    if (cb_chart_type) SendMessageW(cb_chart_type, CB_SETCURSEL, 1, 0);
    update_chart_info();
    InvalidateRect(hwndChartPanel, NULL, TRUE);
    set_status(L"Regressao polinomial de grau " + std::to_wstring(deg) + L" ajustada.");
}

void MainWindow::on_run_correlation() {
    InputTable t = read_input_table(edit_data_input);
    std::vector<double> x, y;
    std::string note, xname, yname;
    if (!read_xy(t, x, y, note, xname, yname)) {
        show_input_error("Nao ha colunas numericas para a correlacao. Cole duas colunas numericas (X e Y).");
        return;
    }
    if (x.size() < 3) { show_input_error("A correlacao precisa de pelo menos 3 pares (X, Y) completos."); return; }

    double r, tc, p, r5, r1;
    core::RegressionEngine::compute_correlation(x, y, r, tc, p, r5, r1);
    std::ostringstream oss;
    std::string bar(64, '-');
    oss << bar << "\n" << "CORRELACAO LINEAR DE PEARSON\n" << bar << "\n";
    oss << "Variaveis: " << xname << " e " << yname << "   (n = " << x.size() << " pares)\n\n";
    oss << "r de Pearson   = " << std::fixed << std::setprecision(4) << r << "\n";
    oss << "r2             = " << std::fixed << std::setprecision(4) << r * r << "\n";
    oss << "t calculado    = " << std::fixed << std::setprecision(4) << tc << "   (GL = " << (x.size() - 2) << ")\n";
    oss << "p-valor        = " << (p < 0.0001 ? std::string("< 0.0001") : format_value(std::round(p * 1e5) / 1e5)) << "\n";
    oss << "|r| critico 5% = " << std::fixed << std::setprecision(4) << r5 << "\n";
    oss << "|r| critico 1% = " << std::fixed << std::setprecision(4) << r1 << "\n\n";
    oss << "Conclusao: " << (p < 0.05 ? "a correlacao e significativa (p < 0,05); H0: rho = 0 e rejeitada.\n"
                                       : "nao ha evidencia de correlacao linear (p >= 0,05).\n");
    oss << "Nota: r mede apenas associacao linear e nao implica causa e efeito.\n";
    append_report(data_section(note) + oss.str(), true);
    set_status(L"Correlacao de Pearson calculada.");
}

// =============================================================
// Nonparametric tests
// =============================================================

void MainWindow::on_run_nonparametric() {
    InputTable t = read_input_table(edit_data_input);
    if (t.rows() == 0) { show_input_error("Nao ha dados para analisar."); return; }
    int np_idx = (int)SendMessageW(cb_nonparam_type, CB_GETCURSEL, 0, 0);
    int k_hint = edit_np_groups ? read_int_field(edit_np_groups) : 0;
    core::NonParametricResult res;
    std::string note;

    if (np_idx == 0 || np_idx == 1 || np_idx == 3) { // Kruskal-Wallis, Mann-Whitney, Bartlett
        Groups g = build_groups(t, np_idx == 1 ? 2 : k_hint, 0);
        if (!g.error.empty()) { show_input_error(g.error); return; }
        note = g.note;
        if (np_idx == 1) {
            if (g.data.size() != 2) {
                show_input_error("O teste de Mann-Whitney compara exatamente 2 grupos; foram encontrados " + std::to_string(g.data.size()) +
                                 ".\nPara 3 ou mais grupos use Kruskal-Wallis.");
                return;
            }
            res = core::NonParametricEngine::run_mann_whitney(g.data[0], g.data[1], g.names[0], g.names[1]);
        } else {
            if (g.data.size() < 2) { show_input_error("Sao necessarios pelo menos 2 grupos."); return; }
            res = (np_idx == 0) ? core::NonParametricEngine::run_kruskal_wallis(g.data, g.names)
                                : core::NonParametricEngine::run_bartlett(g.data, g.names);
        }
    } else { // Friedman, Cochran Q: treatments x blocks
        TwoWay w = build_two_way(t, k_hint, 0);
        if (!w.error.empty()) { show_input_error(w.error); return; }
        if (w.n_missing > 0) {
            show_input_error("Ha " + fmt_count(w.n_missing, "celula sem valor", "celulas sem valor") +
                             " na tabela tratamentos x blocos. Este teste exige todos os blocos completos.");
            return;
        }
        note = w.note;
        if (np_idx == 2) {
            res = core::NonParametricEngine::run_friedman(w.data, w.trt_names);
        } else {
            std::vector<std::vector<int>> bin(w.data.size(), std::vector<int>(w.data[0].size()));
            for (size_t i = 0; i < w.data.size(); ++i)
                for (size_t j = 0; j < w.data[i].size(); ++j) {
                    double v = w.data[i][j];
                    if (v != 0.0 && v != 1.0) {
                        show_input_error("O teste Q de Cochran exige respostas binarias (0 ou 1). Valor encontrado: " + format_value(v) + ".");
                        return;
                    }
                    bin[i][j] = (int)v;
                }
            res = core::NonParametricEngine::run_cochran(bin, w.trt_names);
        }
    }

    append_report(data_section(note) + res.formatted_report, true);
    set_status(L"Teste concluido: " + string_utils::utf8_to_wide(res.test_name));
}

// =============================================================
// Descriptive statistics and normality (one variable per numeric column)
// =============================================================

void MainWindow::on_run_descriptive_normality(int which) {
    InputTable t = read_input_table(edit_data_input);
    std::vector<int> cols = t.response_cols();
    if (cols.empty()) { show_input_error("Nao ha colunas numericas para analisar."); return; }

    std::string report;
    if (t.is_long() && which != 0) {
        report += "Nota: os testes de normalidade abaixo usam os dados brutos de cada coluna. Para validar uma ANOVA, "
                  "o correto e testar os residuos do modelo (a ANOVA ja mostra o teste de Shapiro-Wilk dos residuos).\n\n";
    }
    for (int c : cols) {
        int missing = 0;
        std::vector<double> v = column_values(t, c, &missing);
        std::string name = t.name(c);
        if (v.size() < 3) { report += "Variavel '" + name + "': menos de 3 valores validos.\n\n"; continue; }
        if (missing > 0) report += "Variavel '" + name + "': " + fmt_count(missing, "valor ausente ignorado", "valores ausentes ignorados") + ".\n";
        if (which == 0) report += core::DescriptiveEngine::compute(v, name).formatted_report + "\n\n";
        if (which == 1) report += "Variavel: " + name + "\n" + core::NormalityEngine::run_shapiro_wilk(v).formatted_report + "\n\n";
        if (which == 2) report += "Variavel: " + name + "\n" + core::NormalityEngine::run_kolmogorov_smirnov(v).formatted_report + "\n\n";
    }
    append_report(report, true);
    set_status(which == 0 ? L"Estatistica descritiva calculada." : (which == 1 ? L"Teste de Shapiro-Wilk concluido." : L"Teste de Lilliefors concluido."));
}

// =============================================================
// PCA
// =============================================================

void MainWindow::on_run_multivariate() {
    InputTable t = read_input_table(edit_data_input);
    NumericBlock nb = numeric_block(t);
    if (nb.cols.size() < 2) {
        show_input_error("A PCA precisa de pelo menos 2 variaveis numericas (uma por coluna, uma observacao por linha).");
        return;
    }
    if (nb.rows.size() < 3) {
        show_input_error("A PCA precisa de pelo menos 3 observacoes completas (linhas sem valores ausentes).");
        return;
    }
    std::string note = fmt_count((int)nb.cols.size(), "variavel", "variaveis") + " (" + join_names(nb.names, 8) + "), " +
                       fmt_count((int)nb.rows.size(), "observacao completa", "observacoes completas") + ".\n";
    if (nb.dropped > 0) note += fmt_count(nb.dropped, "linha com valor ausente foi excluida", "linhas com valores ausentes foram excluidas") + ".\n";

    int pca_type_idx = (int)SendMessageW(cb_pca_type, CB_GETCURSEL, 0, 0);
    last_pca_res = core::MultivariateEngine::run_pca(nb.rows, nb.names, pca_type_idx == 0);

    append_report(data_section(note) + last_pca_res.formatted_report, true);
    active_chart_type = ChartType::PcaScreePlot;
    if (cb_chart_type) SendMessageW(cb_chart_type, CB_SETCURSEL, 2, 0);
    update_chart_info();
    InvalidateRect(hwndChartPanel, NULL, TRUE);
    set_status(L"Analise de componentes principais concluida.");
}

void MainWindow::on_run_correlation_matrix() {
    InputTable t = read_input_table(edit_data_input);
    std::vector<int> cols = t.response_cols();
    if (cols.size() < 2) {
        show_input_error("A matriz de correlacao precisa de pelo menos 2 variaveis numericas (uma por coluna, uma observacao por linha, cabecalho com os nomes).");
        return;
    }
    std::vector<std::vector<double>> data;
    std::vector<std::string> names;
    int missing = 0;
    for (int c : cols) {
        std::vector<double> v;
        for (int r = 0; r < t.rows(); ++r) { double x = t.val(r, c); if (std::isnan(x)) ++missing; v.push_back(x); }
        data.push_back(v);
        names.push_back(t.name(c));
    }
    int method = (int)SendMessageW(cb_corr_method, CB_GETCURSEL, 0, 0);
    int adjust = (int)SendMessageW(cb_corr_adjust, CB_GETCURSEL, 0, 0);
    if (method < 0) method = 0;
    if (adjust < 0) adjust = 0;
    core::corr::Result R = core::corr::run(data, names, method, adjust);
    if (!R.ok) { show_input_error(R.error); return; }
    for (const auto& pr : R.pairs)
        if (pr.n < 3) { show_input_error("O par " + names[pr.i] + " x " + names[pr.j] + " tem menos de 3 observacoes completas."); return; }

    std::string note = fmt_count((int)cols.size(), "variavel", "variaveis") + " (" + join_names(names, 8) + "), " +
                       fmt_count(t.rows(), "linha", "linhas") + ".\n";
    if (missing > 0) note += fmt_count(missing, "valor ausente", "valores ausentes") + ": cada par usa as linhas completas daquele par.\n";
    append_report(data_section(note) + R.report, true);

    HeatmapData hd;
    hd.names = names;
    hd.r = R.r;
    hd.p = R.p_adj;
    hd.title = std::string("Correla\xC3\xA7\xC3\xB5" "es de ") + (method == 1 ? "Spearman" : "Pearson");
    hd.note = std::string("* p < 0,05;  ** p < 0,01") + (adjust ? std::string(" (p ajustado por ") + core::corr::adjust_name(adjust) + ")" : std::string("")) + ".";
    ChartRenderer::set_heatmap(hd);
    active_chart_type = ChartType::CorrelationHeatmap;
    if (cb_chart_type) SendMessageW(cb_chart_type, CB_SETCURSEL, 6, 0);
    update_chart_info();
    InvalidateRect(hwndChartPanel, NULL, TRUE);
    set_status(L"Matriz de correlacao concluida. O mapa de calor esta em Graficos Visuais.");
}

// =============================================================
// Data editor summary (shown under the editor)
// =============================================================

void MainWindow::update_data_summary() {
    if (!lbl_data_summary) return;
    InputTable t = read_input_table(edit_data_input);
    std::string s;
    if (t.rows() == 0) {
        s = "Sem dados. Cole uma tabela (Ctrl+V) ou digite os valores; a primeira linha pode ter os nomes das colunas.";
    } else {
        int missing = 0;
        for (int c : t.response_cols())
            for (int r = 0; r < t.rows(); ++r) if (std::isnan(t.val(r, c))) ++missing;
        s = fmt_count(t.rows(), "linha", "linhas") + " x " + fmt_count(t.cols(), "coluna", "colunas");
        if (t.has_header) {
            std::vector<std::string> names;
            for (int c = 0; c < t.cols(); ++c) names.push_back(t.name(c));
            s += "  |  " + join_names(names, 8);
        }
        if (missing > 0) s += "  |  " + fmt_count(missing, "valor ausente", "valores ausentes");
        s += t.is_long() ? "  |  formato longo (fatores + resposta)" : (t.response_cols().size() >= 2 ? "  |  formato largo" : "  |  coluna unica");
    }
    SetWindowTextW(lbl_data_summary, string_utils::utf8_to_wide(s).c_str());
}

// Shown in the editor whenever a dataset is loaded: header row + tab-separated cells
std::string MainWindow::dataset_to_text(const data::rio::RioDataset& ds) {
    std::ostringstream oss;
    oss << "# Base: " << ds.info.file << " | " << ds.info.format_name << " (" << ds.rows << " x " << ds.cols << ")\r\n";
    for (int c = 0; c < ds.cols; ++c) {
        std::string name = c < (int)ds.col_names.size() ? ds.col_names[c] : ("Col " + std::to_string(c + 1));
        if (name.empty()) name = "Col " + std::to_string(c + 1);
        oss << name << (c + 1 < ds.cols ? "\t" : "\r\n");
    }
    for (int r = 0; r < ds.rows; ++r) {
        for (int c = 0; c < ds.cols; ++c) {
            bool numeric = c < (int)ds.is_numeric_col.size() ? ds.is_numeric_col[c] : true;
            std::string raw = (r < (int)ds.raw_cells.size() && c < (int)ds.raw_cells[r].size()) ? ds.raw_cells[r][c] : "";
            double v = (r < (int)ds.values.size() && c < (int)ds.values[r].size()) ? ds.values[r][c] : kNaN;
            if (numeric) oss << format_value(v);
            else oss << (raw.empty() ? "NA" : raw);
            if (c + 1 < ds.cols) oss << "\t";
        }
        oss << "\r\n";
    }
    return oss.str();
}

// -------------------------------------------------------------
// Rio Engine Integration & Dashboard Synchronization
// -------------------------------------------------------------

// Builds a dataset from the table currently in the editor (what the user sees is what gets saved)
static data::rio::RioDataset editor_dataset(const InputTable& t) {
    data::rio::RioDataset ds;
    ds.info.file = "dados_do_editor.txt";
    ds.info.input = ".txt";
    ds.info.format = "txt";
    ds.info.format_name = "Tabela do editor";
    ds.rows = t.rows();
    ds.cols = t.cols();
    ds.col_names = t.m.col_names;
    ds.values = t.m.values;
    ds.raw_cells = t.m.raw_cells;
    ds.is_numeric_col.assign(t.cols(), false);
    for (int c = 0; c < t.cols(); ++c) ds.is_numeric_col[c] = t.numeric[c];
    // Numeric cells are written from the parsed value (decimal point, NA for missing)
    for (int r = 0; r < ds.rows; ++r)
        for (int c = 0; c < ds.cols; ++c)
            if (t.numeric[c] && r < (int)ds.raw_cells.size() && c < (int)ds.raw_cells[r].size())
                ds.raw_cells[r][c] = format_value(t.val(r, c));
    data::rio::Rio::compute_summaries(ds);     // the report lists the summary of each column
    for (int c = 0; c < t.cols(); ++c) ds.is_numeric_col[c] = t.numeric[c];   // mixed columns stay as typed
    return ds;
}

void MainWindow::load_dataset_into_dashboard(const data::rio::RioDataset& ds) {
    if (ds.rows == 0 && ds.cols == 0) return;

    active_rio_dataset = ds;
    active_dataset = ds.to_data_matrix();

    SetWindowTextW(edit_data_input, string_utils::utf8_to_wide(dataset_to_text(ds)).c_str());
    update_rio_status_ui();
    update_data_summary();

    std::string report = data::rio::Rio::generate_dashboard_report(ds);
    append_report(report, true);

    std::wstring msg = string_utils::utf8_to_wide(ds.info.format_name) + L" lido: " +
                       std::to_wstring(ds.rows) + L" linhas x " + std::to_wstring(ds.cols) +
                       L" colunas. Escolha a analise no menu a esquerda.";
    set_status(msg);
}

void MainWindow::update_rio_status_ui() {
    if (!lbl_rio_status) return;

    if (active_rio_dataset.rows > 0 || active_rio_dataset.cols > 0) {
        std::string fname = active_rio_dataset.info.file;
        size_t last_slash = fname.find_last_of("\\/");
        if (last_slash != std::string::npos) fname = fname.substr(last_slash + 1);

        std::string status_str = "Arquivo: " + fname + " [" + active_rio_dataset.info.input + "] | " +
                                 active_rio_dataset.info.format_name + " | " +
                                 std::to_string(active_rio_dataset.rows) + "L x " +
                                 std::to_string(active_rio_dataset.cols) + "C";
        SetWindowTextW(lbl_rio_status, string_utils::utf8_to_wide(status_str).c_str());
    } else {
        SetWindowTextW(lbl_rio_status, L"Nenhum arquivo importado: dados digitados, colados ou de exemplo.");
    }
}

void MainWindow::on_open_file() {
    // Dynamic buffer to support single or multiple file selections
    const int BUF_SIZE = 16384;
    std::vector<wchar_t> buffer(BUF_SIZE, L'\0');

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.hwndOwner = hwndMain;
    ofn.lpstrTitle = L"Adicionar Banco de Dados (Pacote Rio)";
    ofn.lpstrFilter =
        L"Todos os Formatos Suportados pelo Rio (*.csv;*.tsv;*.txt;*.xlsx;*.xls;*.ods;*.sav;*.por;*.dta;*.sas7bdat;*.xpt;*.rds;*.rdata;*.rda;*.dbf;*.arff;*.json;*.xml;*.html;*.dif;*.yaml)\0"
        L"*.csv;*.tsv;*.tab;*.txt;*.dat;*.psv;*.xlsx;*.xls;*.ods;*.sav;*.por;*.dta;*.sas7bdat;*.xpt;*.rds;*.rdata;*.rda;*.dbf;*.arff;*.json;*.xml;*.html;*.htm;*.dif;*.yaml;*.yml\0"
        L"Planilhas Excel (*.xlsx;*.xls)\0*.xlsx;*.xls\0"
        L"Planilhas Delimitadas e CSV (*.csv;*.tsv;*.tab;*.psv;*.txt;*.dat;*.fwf)\0*.csv;*.tsv;*.tab;*.psv;*.txt;*.dat;*.fwf\0"
        L"Arquivos Estatísticos SPSS (*.sav;*.por)\0*.sav;*.por\0"
        L"Arquivos Estatísticos Stata (*.dta)\0*.dta\0"
        L"Arquivos Estatísticos SAS (*.sas7bdat;*.xpt)\0*.sas7bdat;*.xpt\0"
        L"Objetos R Serializados (*.rds;*.rdata;*.rda)\0*.rds;*.rdata;*.rda\0"
        L"Planilhas OpenDocument (*.ods;*.fods)\0*.ods;*.fods\0"
        L"Bancos de Dados dBASE / XBase (*.dbf)\0*.dbf\0"
        L"Arquivos de Mineração Weka ARFF (*.arff)\0*.arff\0"
        L"Conjuntos de Dados JSON (*.json)\0*.json\0"
        L"Tabelas de Documentos XML e HTML (*.xml;*.html;*.htm)\0*.xml;*.html;*.htm\0"
        L"Documentos YAML (*.yaml;*.yml)\0*.yaml;*.yml\0"
        L"Formato de Intercâmbio DIF (*.dif)\0*.dif\0"
        L"Todos os Arquivos (*.*)\0*.*\0";
    ofn.lpstrFile = buffer.data();
    ofn.nMaxFile = BUF_SIZE;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_ALLOWMULTISELECT | OFN_EXPLORER;

    if (!GetOpenFileNameW(&ofn)) {
        // User cancelled the file dialog - return silently without altering program state
        return;
    }

    // Parse single or multiple files
    std::vector<std::string> selected_files;
    const wchar_t* p = buffer.data();
    std::wstring first_token = p;
    p += first_token.length() + 1;

    if (*p == L'\0') {
        // Single file selected
        selected_files.push_back(string_utils::wide_to_utf8(first_token));
    } else {
        // Multiple files selected (first token is directory)
        std::wstring dir = first_token;
        while (*p) {
            std::wstring fname = p;
            std::wstring full_path = dir + L"\\" + fname;
            selected_files.push_back(string_utils::wide_to_utf8(full_path));
            p += fname.length() + 1;
        }
    }

    if (selected_files.empty()) return;

    // Validate existence and permissions of files
    for (const auto& filepath : selected_files) {
        std::wstring wpath = string_utils::utf8_to_wide(filepath);
        DWORD attrs = GetFileAttributesW(wpath.c_str());
        if (attrs == INVALID_FILE_ATTRIBUTES) {
            std::wstring err = L"Arquivo inexistente ou inacessível:\n\n" + wpath +
                               L"\n\nO arquivo selecionado não foi encontrado ou não está acessível no caminho informado.";
            MessageBoxW(hwndMain, err.c_str(), L"Arquivo Inexistente - Rio", MB_ICONWARNING);
            return;
        }

        // Check read permission / not locked exclusively
        HANDLE hFile = CreateFileW(wpath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (hFile == INVALID_HANDLE_VALUE) {
            std::wstring err = L"Não foi possível acessar o arquivo:\n\n" + wpath +
                               L"\n\nO arquivo pode estar bloqueado para leitura por outro aplicativo (como o Excel) ou requerer permissões administrativas.";
            MessageBoxW(hwndMain, err.c_str(), L"Acesso Negado / Arquivo Bloqueado", MB_ICONWARNING);
            return;
        }
        CloseHandle(hFile);
    }

    // Execute import using existing Rio engine
    data::rio::RioDataset ds;
    if (selected_files.size() == 1) {
        ds = data::rio::Rio::import_data(selected_files[0]);
    } else {
        ds = data::rio::Rio::import_list(selected_files, true, "Arquivo_Origem");
    }

    // Error handling & feedback
    if (!ds.error_message.empty()) {
        std::wstring err = string_utils::utf8_to_wide(ds.error_message);
        MessageBoxW(hwndMain, err.c_str(), L"Falha na Importação - Pacote Rio", MB_ICONWARNING);
        set_status(L"Falha na importação. Dados anteriores preservados.");
        return; // Preserves previously loaded dataset!
    }

    if (ds.rows == 0 && ds.cols == 0) {
        MessageBoxW(hwndMain,
            L"Arquivo vazio ou sem dados utilizáveis.\n\nO arquivo selecionado foi lido com sucesso pelo motor Rio, mas não contém registros ou variáveis estruturadas para processamento estatístico.",
            L"Arquivo Vazio - Rio", MB_ICONWARNING);
        set_status(L"Arquivo sem dados utilizáveis. Dados anteriores preservados.");
        return;
    }

    // Success! Load into dashboard and synchronize with analytical modules
    load_dataset_into_dashboard(ds);

    // Build success confirmation message
    std::wstring success_msg = L"Banco de dados importado com sucesso!\n\n"
                               L"• Arquivo: " + string_utils::utf8_to_wide(ds.name.empty() ? ds.info.file : ds.name) + L"\n"
                               L"• Registros (Linhas): " + std::to_wstring(ds.rows) + L"\n"
                               L"• Variáveis (Colunas): " + std::to_wstring(ds.cols) + L"\n"
                               L"• Formato: " + string_utils::utf8_to_wide(ds.info.format_name) + L"\n"
                               L"• Função Rio: " + string_utils::utf8_to_wide(ds.info.import_function) + L"\n"
                               L"• Data/Hora: " + string_utils::utf8_to_wide(ds.import_timestamp);

    MessageBoxW(hwndMain, success_msg.c_str(), L"Importação Concluída - Rio", MB_ICONINFORMATION);
}

// Lightweight modal dialog for URL input
static std::wstring prompt_url_input(HWND parent, const wchar_t* title, const wchar_t* prompt, const wchar_t* default_val) {
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = GetModuleHandleW(NULL);
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"DataVanceUrlPromptClass";
        RegisterClassExW(&wc);
        registered = true;
    }

    int w = 550, h = 180;
    RECT prc;
    GetWindowRect(parent, &prc);
    int x = prc.left + (prc.right - prc.left - w) / 2;
    int y = prc.top + (prc.bottom - prc.top - h) / 2;

    HWND hDlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, L"DataVanceUrlPromptClass", title,
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        x, y, w, h, parent, NULL, GetModuleHandleW(NULL), NULL
    );

    HFONT hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

    HWND lbl = CreateWindowExW(0, L"STATIC", prompt,
        WS_CHILD | WS_VISIBLE, 20, 16, 500, 36, hDlg, NULL, NULL, NULL);
    SendMessageW(lbl, WM_SETFONT, (WPARAM)hFont, TRUE);

    HWND ed = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", default_val,
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 20, 56, 495, 26, hDlg, (HMENU)101, NULL, NULL);
    SendMessageW(ed, WM_SETFONT, (WPARAM)hFont, TRUE);
    SendMessageW(ed, EM_SETSEL, 0, -1);

    HWND btnOk = CreateWindowExW(0, L"BUTTON", L"Importar Base de Dados",
        WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 235, 98, 175, 30, hDlg, (HMENU)IDOK, NULL, NULL);
    SendMessageW(btnOk, WM_SETFONT, (WPARAM)hFont, TRUE);

    HWND btnCancel = CreateWindowExW(0, L"BUTTON", L"Cancelar",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 420, 98, 95, 30, hDlg, (HMENU)IDCANCEL, NULL, NULL);
    SendMessageW(btnCancel, WM_SETFONT, (WPARAM)hFont, TRUE);

    EnableWindow(parent, FALSE);
    ShowWindow(hDlg, SW_SHOW);
    SetFocus(ed);

    MSG msg;
    bool done = false;
    std::wstring result;

    while (!done && GetMessageW(&msg, NULL, 0, 0)) {
        if (msg.message == WM_KEYDOWN) {
            if (msg.wParam == VK_RETURN) {
                int len = GetWindowTextLengthW(ed);
                result.resize(len);
                GetWindowTextW(ed, &result[0], len + 1);
                done = true;
                break;
            } else if (msg.wParam == VK_ESCAPE) {
                result.clear();
                done = true;
                break;
            }
        }
        if (msg.message == WM_COMMAND) {
            int cmd = LOWORD(msg.wParam);
            if (cmd == IDOK) {
                int len = GetWindowTextLengthW(ed);
                result.resize(len);
                GetWindowTextW(ed, &result[0], len + 1);
                done = true;
                break;
            } else if (cmd == IDCANCEL) {
                result.clear();
                done = true;
                break;
            }
        }
        if (msg.hwnd == hDlg && msg.message == WM_CLOSE) {
            result.clear();
            done = true;
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    EnableWindow(parent, TRUE);
    DestroyWindow(hDlg);
    SetFocus(parent);
    return result;
}

void MainWindow::on_import_url() {
    std::wstring default_url = L"https://";

    // If clipboard contains an http link, use it as default
    if (OpenClipboard(hwndMain)) {
        HANDLE hData = GetClipboardData(CF_UNICODETEXT);
        if (hData) {
            wchar_t* p = (wchar_t*)GlobalLock(hData);
            if (p && (wcsstr(p, L"http://") == p || wcsstr(p, L"https://") == p)) {
                default_url = p;
            }
            GlobalUnlock(hData);
        }
        CloseClipboard();
    }

    std::wstring url = prompt_url_input(
        hwndMain,
        L"Importar Base de Dados via Rio (URL / Google Sheets)",
        L"Digite ou cole o endereço URL do arquivo (HTTP/HTTPS ou link de planilha Google Sheets):",
        default_url.c_str()
    );

    if (url.empty() || url == L"https://" || url == L"http://") return;

    std::string utf8_url = string_utils::wide_to_utf8(url);
    set_status(L"Baixando e analisando dados da web via pacote Rio...");

    auto ds = data::rio::Rio::import_data(utf8_url);
    if (ds.rows > 0 || ds.cols > 0) {
        load_dataset_into_dashboard(ds);
    } else {
        std::wstring err = L"Não foi possível importar os dados da URL:\r\n" + url +
                           L"\r\n\r\nVerifique a conexão e se o link aponta para um arquivo de dados acessível (ex: CSV, TSV, JSON, Google Sheets publicado).";
        MessageBoxW(hwndMain, err.c_str(), L"Rio Web Import", MB_ICONWARNING);
        set_status(L"Falha na importação via URL.");
    }
}

void MainWindow::on_convert_file() {
    wchar_t in_file[MAX_PATH] = L"";
    OPENFILENAMEW ofn_in = {};
    ofn_in.lStructSize = sizeof(OPENFILENAMEW);
    ofn_in.hwndOwner = hwndMain;
    ofn_in.lpstrTitle = L"Rio Convert: Selecione o Arquivo de Origem";
    ofn_in.lpstrFilter =
        L"Todos os Arquivos de Dados Rio (*.csv;*.tsv;*.dbf;*.json;*.xml;*.html;*.arff;*.dif;*.yaml;*.txt)\0*.csv;*.tsv;*.dbf;*.json;*.xml;*.html;*.arff;*.dif;*.yaml;*.txt\0"
        L"Todos os Arquivos (*.*)\0*.*\0";
    ofn_in.lpstrFile = in_file;
    ofn_in.nMaxFile = MAX_PATH;
    ofn_in.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;

    if (!GetOpenFileNameW(&ofn_in)) return;

    wchar_t out_file[MAX_PATH] = L"convertido.csv";
    OPENFILENAMEW ofn_out = {};
    ofn_out.lStructSize = sizeof(OPENFILENAMEW);
    ofn_out.hwndOwner = hwndMain;
    ofn_out.lpstrTitle = L"Rio Convert: Selecione o Arquivo e Formato de Destino";
    ofn_out.lpstrFilter =
        L"Planilha CSV (*.csv)\0*.csv\0"
        L"Arquivo TSV (*.tsv)\0*.tsv\0"
        L"Arquivo JSON (*.json)\0*.json\0"
        L"Tabela HTML (*.html)\0*.html\0"
        L"Documento XML (*.xml)\0*.xml\0"
        L"Arquivo Weka ARFF (*.arff)\0*.arff\0"
        L"Documento YAML (*.yaml)\0*.yaml\0"
        L"Texto Delimitado (*.txt)\0*.txt\0";
    ofn_out.lpstrFile = out_file;
    ofn_out.nMaxFile = MAX_PATH;
    ofn_out.Flags = OFN_OVERWRITEPROMPT;

    if (GetSaveFileNameW(&ofn_out)) {
        char mb_in[MAX_PATH];
        char mb_out[MAX_PATH];
        WideCharToMultiByte(CP_UTF8, 0, in_file, -1, mb_in, MAX_PATH, NULL, NULL);
        WideCharToMultiByte(CP_UTF8, 0, out_file, -1, mb_out, MAX_PATH, NULL, NULL);

        bool ok = data::rio::Rio::convert_data(mb_in, mb_out);
        if (ok) {
            int resp = MessageBoxW(hwndMain,
                L"Conversão realizada com sucesso pelo pacote Rio!\r\n\r\nDeseja carregar a base de dados convertida no Dashboard de Análise?",
                L"Rio Convert - Sucesso", MB_YESNO | MB_ICONINFORMATION);
            if (resp == IDYES) {
                auto ds = data::rio::Rio::import_data(mb_out);
                if (ds.rows > 0 || ds.cols > 0) {
                    load_dataset_into_dashboard(ds);
                }
            }
        } else {
            MessageBoxW(hwndMain, L"Ocorreu um erro durante a conversão do arquivo.", L"Rio Convert", MB_ICONERROR);
        }
    }
}

void MainWindow::on_show_file_info() {
    std::string path;
    if (active_rio_dataset.rows > 0 || active_rio_dataset.cols > 0) {
        path = active_rio_dataset.info.file;
    } else {
        wchar_t filename[MAX_PATH] = L"";
        OPENFILENAMEW ofn = {};
        ofn.lStructSize = sizeof(OPENFILENAMEW);
        ofn.hwndOwner = hwndMain;
        ofn.lpstrTitle = L"Rio get_info: Selecione o Arquivo para Diagnóstico";
        ofn.lpstrFilter = L"Todos os Arquivos (*.*)\0*.*\0";
        ofn.lpstrFile = filename;
        ofn.nMaxFile = MAX_PATH;
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
        if (!GetOpenFileNameW(&ofn)) return;
        char mb_path[MAX_PATH];
        WideCharToMultiByte(CP_UTF8, 0, filename, -1, mb_path, MAX_PATH, NULL, NULL);
        path = mb_path;
    }

    auto info = data::rio::Rio::get_info(path);
    std::wostringstream woss;
    woss << L"DIAGNÓSTICO DO ARQUIVO (rio::get_info)\r\n\r\n"
         << L"• Caminho/URL: " << string_utils::utf8_to_wide(info.file) << L"\r\n"
         << L"• Extensão Identificada: " << string_utils::utf8_to_wide(info.input) << L"\r\n"
         << L"• Código de Formato: " << string_utils::utf8_to_wide(info.format) << L"\r\n"
         << L"• Nome do Formato: " << string_utils::utf8_to_wide(info.format_name) << L"\r\n"
         << L"• Tipo de Suporte: " << string_utils::utf8_to_wide(info.type_str) << L"\r\n"
         << L"• Função de Leitura Rio: " << string_utils::utf8_to_wide(info.import_function) << L"\r\n"
         << L"• Função de Escrita Rio: " << string_utils::utf8_to_wide(info.export_function) << L"\r\n";
    if (info.file_size_bytes > 0) {
        woss << L"• Tamanho do Arquivo: " << string_utils::utf8_to_wide(info.file_size_formatted) << L"\r\n";
    }
    if (!active_rio_dataset.import_timestamp.empty() && active_rio_dataset.info.file == path) {
        woss << L"• Data/Hora da Importação: " << string_utils::utf8_to_wide(active_rio_dataset.import_timestamp) << L"\r\n"
             << L"• Status da Importação: " << string_utils::utf8_to_wide(active_rio_dataset.import_status) << L"\r\n"
             << L"• Dimensões: " << active_rio_dataset.rows << L" Linhas x " << active_rio_dataset.cols << L" Colunas\r\n";
    }

    MessageBoxW(hwndMain, woss.str().c_str(), L"Rio get_info - Metadados", MB_ICONINFORMATION);
}

void MainWindow::on_sync_to_dashboard() {
    // Re-reads the table typed or edited in the editor and shows its data profile
    InputTable t = read_input_table(edit_data_input);
    if (t.rows() == 0) {
        MessageBoxW(hwndMain, L"Nao ha dados no editor para verificar.", L"DataVance", MB_ICONINFORMATION);
        return;
    }
    load_dataset_into_dashboard(editor_dataset(t));
}

void MainWindow::on_save_file() {
    wchar_t filename[MAX_PATH] = L"dados_exportados.csv";
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.hwndOwner = hwndMain;
    ofn.lpstrTitle = L"Exportar Base de Dados (Rio Export)";
    ofn.lpstrFilter =
        L"Planilha CSV (*.csv)\0*.csv\0"
        L"Arquivo TSV (*.tsv)\0*.tsv\0"
        L"Arquivo JSON (*.json)\0*.json\0"
        L"Tabela HTML (*.html)\0*.html\0"
        L"Documento XML (*.xml)\0*.xml\0"
        L"Arquivo Weka ARFF (*.arff)\0*.arff\0"
        L"Documento YAML (*.yaml)\0*.yaml\0"
        L"Texto Delimitado (*.txt)\0*.txt\0";
    ofn.lpstrFile = filename;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_OVERWRITEPROMPT;

    if (GetSaveFileNameW(&ofn)) {
        char mb_path[MAX_PATH];
        WideCharToMultiByte(CP_UTF8, 0, filename, -1, mb_path, MAX_PATH, NULL, NULL);

        // Always save what is in the editor, so edits and transformations are kept
        InputTable t = read_input_table(edit_data_input);
        bool ok = false;
        if (t.rows() > 0) ok = data::rio::Rio::export_data(editor_dataset(t), mb_path);
        if (ok) set_status(L"Dados salvos em " + std::wstring(filename));
        else MessageBoxW(hwndMain, L"Nao foi possivel salvar os dados. Verifique se ha uma tabela no editor e se o arquivo nao esta aberto em outro programa.", L"DataVance", MB_ICONERROR);
    }
}

void MainWindow::on_paste_clipboard() {
    auto ds = data::rio::Rio::import_data("clipboard");
    if (ds.rows > 0 || ds.cols > 0) {
        ds.info.file = "clipboard";
        load_dataset_into_dashboard(ds);
    } else {
        MessageBoxW(hwndMain, L"A área de transferência não contém dados tabulares reconhecíveis.", L"Rio Clipboard Import", MB_ICONWARNING);
    }
}

void MainWindow::on_apply_transform() {
    InputTable t = read_input_table(edit_data_input);
    std::vector<int> cols = t.response_cols();
    if (cols.empty()) { show_input_error("Nao ha colunas numericas para transformar."); return; }

    int t_idx = (int)SendMessageW(cb_transform_type, CB_GETCURSEL, 0, 0);
    data::DataTransformation trans = data::DataTransformation::None;
    switch (t_idx) {
        case 0: trans = data::DataTransformation::Sqrt; break;
        case 1: trans = data::DataTransformation::SqrtPlusHalf; break;
        case 2: trans = data::DataTransformation::Log10; break;
        case 3: trans = data::DataTransformation::Log10PlusOne; break;
        case 4: trans = data::DataTransformation::ArcSinSqrtPerc; break;
        case 5: trans = data::DataTransformation::Inverse; break;
        case 6: trans = data::DataTransformation::Square; break;
        case 7: trans = data::DataTransformation::InverseSqrt; break;
    }

    // Transform only the response columns; factor columns (Trat, Bloco...) are kept as they are
    int invalid = 0;
    std::vector<std::string> names;
    for (int c : cols) {
        std::vector<double> col(t.rows());
        for (int r = 0; r < t.rows(); ++r) col[r] = t.val(r, c);
        std::vector<double> out = data::FileIO::apply_transformation(col, trans);
        for (int r = 0; r < t.rows(); ++r) {
            double v = r < (int)out.size() ? out[r] : kNaN;
            if (std::isnan(v) && !std::isnan(col[r])) ++invalid;
            t.m.values[r][c] = v;
            if (c < (int)t.m.raw_cells[r].size()) t.m.raw_cells[r][c] = format_value(v);
        }
        names.push_back(t.name(c));
    }

    std::string tname = data::FileIO::transformation_name(trans);
    std::ostringstream oss;
    oss << "# Transformacao aplicada: " << tname << " (colunas: " << join_names(names, 8) << ")\r\n";
    if (t.has_header) {
        for (int c = 0; c < t.cols(); ++c) oss << t.name(c) << (c + 1 < t.cols() ? "\t" : "\r\n");
    }
    for (int r = 0; r < t.rows(); ++r) {
        for (int c = 0; c < t.cols(); ++c) {
            if (t.numeric[c]) oss << format_value(t.val(r, c));
            else { std::string s = t.cell(r, c); oss << (s.empty() ? "NA" : s); }
            if (c + 1 < t.cols()) oss << "\t";
        }
        oss << "\r\n";
    }
    SetWindowTextW(edit_data_input, string_utils::utf8_to_wide(oss.str()).c_str());
    update_data_summary();

    if (invalid > 0) {
        show_input_error(fmt_count(invalid, "valor ficou", "valores ficaram") + " como NA porque a transformacao nao e definida para eles "
                         "(ex.: raiz ou log de numero negativo, log de zero, porcentagem fora de 0-100).");
    }
    set_status(L"Transformacao aplicada: " + string_utils::utf8_to_wide(tname) + L". Rode a analise novamente com os dados transformados.");
}

void MainWindow::on_copy_report() {
    int len = GetWindowTextLengthW(hwndReportEdit);
    if (len <= 0) return;

    std::wstring text(len + 1, L'\0');
    GetWindowTextW(hwndReportEdit, &text[0], len + 1);
    text.resize(len);

    if (OpenClipboard(hwndMain)) {
        EmptyClipboard();
        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, (text.size() + 1) * sizeof(wchar_t));
        if (hMem) {
            wchar_t* pMem = (wchar_t*)GlobalLock(hMem);
            memcpy(pMem, text.c_str(), (text.size() + 1) * sizeof(wchar_t));
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        }
        CloseClipboard();
        set_status(L"Relatorio copiado para a area de transferencia.");
    }
}

void MainWindow::on_save_report_txt() {
    wchar_t filename[MAX_PATH] = L"relatorio_datavance.txt";
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.hwndOwner = hwndMain;
    ofn.lpstrFilter = L"Arquivo de Texto (*.txt)\0*.txt\0";
    ofn.lpstrFile = filename;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_OVERWRITEPROMPT;

    if (GetSaveFileNameW(&ofn)) {
        char mb_path[MAX_PATH];
        WideCharToMultiByte(CP_UTF8, 0, filename, -1, mb_path, MAX_PATH, NULL, NULL);
        int len = GetWindowTextLengthW(hwndReportEdit);
        std::wstring wtext(len + 1, L'\0');
        GetWindowTextW(hwndReportEdit, &wtext[0], len + 1);
        wtext.resize(len);
        std::string text = string_utils::wide_to_utf8(wtext);
        data::FileIO::save_text_file(mb_path, text);
        set_status(L"Relatorio salvo como arquivo TXT.");
    }
}

void MainWindow::on_export_report_html() {
    wchar_t filename[MAX_PATH] = L"relatorio_datavance.html";
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.hwndOwner = hwndMain;
    ofn.lpstrFilter = L"Pagina da Web (*.html)\0*.html\0";
    ofn.lpstrFile = filename;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_OVERWRITEPROMPT;

    if (GetSaveFileNameW(&ofn)) {
        char mb_path[MAX_PATH];
        WideCharToMultiByte(CP_UTF8, 0, filename, -1, mb_path, MAX_PATH, NULL, NULL);
        int len = GetWindowTextLengthW(hwndReportEdit);
        std::wstring wtext(len + 1, L'\0');
        GetWindowTextW(hwndReportEdit, &wtext[0], len + 1);
        wtext.resize(len);
        std::string text = string_utils::wide_to_utf8(wtext);
        data::FileIO::export_html_report(mb_path, "Relatorio Estatistico - DataVance", text);
        set_status(L"Relatorio exportado como HTML.");
    }
}

void MainWindow::on_export_report_docx() {
    int len = GetWindowTextLengthW(hwndReportEdit);
    if (len <= 0) {
        MessageBoxW(hwndMain, L"O relatório está vazio. Rode uma análise antes de exportar.", L"DataVance", MB_ICONINFORMATION);
        return;
    }
    wchar_t filename[MAX_PATH] = L"relatorio_datavance.docx";
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.hwndOwner = hwndMain;
    ofn.lpstrFilter = L"Documento do Word (*.docx)\0*.docx\0";
    ofn.lpstrFile = filename;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"docx";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) return;

    std::wstring wtext(len + 1, L'\0');
    GetWindowTextW(hwndReportEdit, &wtext[0], len + 1);
    wtext.resize(len);
    std::string text = string_utils::wide_to_utf8(wtext);

    data::docx::Options opt;
    // The chart chosen in the Graficos section goes at the end, if it has data
    bool has_chart = false;
    std::string caption;
    if (active_chart_type == ChartType::MeansBarChart && !last_anova_res.treatment_means.empty()) {
        has_chart = true;
        sync_bar_options();
        std::string y = ChartRenderer::bar_options().y_label;
        caption = "M\xC3\xA9" "dias" + (y.empty() ? std::string() : " de " + y) + " nos tratamentos.";
    } else if (active_chart_type == ChartType::RegressionCurve && !last_x_data.empty()) {
        has_chart = true; caption = "Curva de regress\xC3\xA3o ajustada (" + last_reg_res.model_name + ").";
    } else if (active_chart_type == ChartType::PcaScreePlot && !last_pca_res.eigenvalues.empty()) {
        has_chart = true; caption = "Autovalores dos componentes principais (scree plot).";
    } else if (active_chart_type == ChartType::ResidualsVsFitted && ChartRenderer::has_residual_diagnostics()) {
        has_chart = true; caption = "Res\xC3\xAD" "duos padronizados em fun\xC3\xA7\xC3\xA3o dos valores ajustados.";
    } else if (active_chart_type == ChartType::TimeProfiles && ChartRenderer::has_scatter_data(active_chart_type)) {
        has_chart = true; caption = "M\xC3\xA9" "dias de cada tratamento ao longo do tempo (\xC2\xB1 erro padr\xC3\xA3o).";
    } else if (active_chart_type == ChartType::CorrelationHeatmap && ChartRenderer::has_heatmap()) {
        has_chart = true; caption = "Mapa de calor da matriz de correla\xC3\xA7\xC3\xA3o.";
    } else if (active_chart_type == ChartType::ResidualsQQ && ChartRenderer::has_residual_diagnostics()) {
        has_chart = true; caption = "Gr\xC3\xA1" "fico quantil-quantil normal dos res\xC3\xAD" "duos padronizados.";
    }
    if (has_chart && MessageBoxW(hwndMain, L"Incluir no final do documento o gráfico escolhido na seção Gráficos?",
                                 L"DataVance - Exportar Word", MB_YESNO | MB_ICONQUESTION) == IDYES) {
        wchar_t tmp_dir[MAX_PATH];
        GetTempPathW(MAX_PATH, tmp_dir);
        std::string png_path = string_utils::wide_to_utf8(std::wstring(tmp_dir) + L"datavance_figura.png");
        if (ChartRenderer::export_png(png_path, active_chart_type, last_anova_res.treatment_means, last_x_data, last_y_data,
                                      last_reg_res, last_pca_res, 1600, 1000)) {
            std::wstring wp = string_utils::utf8_to_wide(png_path);
            FILE* f = _wfopen(wp.c_str(), L"rb");
            if (f) {
                char buf[65536];
                size_t n;
                while ((n = fread(buf, 1, sizeof(buf), f)) > 0) opt.png.append(buf, n);
                fclose(f);
            }
            DeleteFileW(wp.c_str());
            opt.figure_caption = caption;
        }
    }

    std::string path = string_utils::wide_to_utf8(filename);
    if (!data::docx::write_report_docx(path, text, opt)) {
        MessageBoxW(hwndMain, L"Não foi possível salvar o documento. Verifique se a pasta existe e se o arquivo não está aberto no Word.",
                    L"DataVance", MB_ICONERROR);
        return;
    }
    set_status(L"Relatório exportado para o Word: " + std::wstring(filename));
    if (MessageBoxW(hwndMain, L"Documento do Word salvo. Abrir agora?", L"DataVance - Exportar Word", MB_YESNO | MB_ICONINFORMATION) == IDYES) {
        typedef HINSTANCE (WINAPI* ShellExecuteWProc)(HWND, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, INT);
        HMODULE sh = LoadLibraryW(L"shell32.dll");
        if (sh) {
            auto fn = (ShellExecuteWProc)(void*)GetProcAddress(sh, "ShellExecuteW");
            if (fn) fn(hwndMain, L"open", filename, NULL, NULL, SW_SHOWNORMAL);
            FreeLibrary(sh);
        }
    }
}

void MainWindow::sync_bar_options() {
    if (!cb_bar_error) return;
    BarChartOptions o;
    o.error_kind = (int)SendMessageW(cb_bar_error, CB_GETCURSEL, 0, 0);
    o.order = (int)SendMessageW(cb_bar_order, CB_GETCURSEL, 0, 0);
    o.palette = (int)SendMessageW(cb_bar_palette, CB_GETCURSEL, 0, 0);
    int lab = (int)SendMessageW(cb_bar_labels, CB_GETCURSEL, 0, 0);
    o.show_letters = lab == 0 || lab == 1;
    o.show_values = lab == 1 || lab == 2;
    o.y_label = get_edit_utf8(edit_bar_ylabel);
    o.title = get_edit_utf8(edit_bar_title);
    o.df_error = last_anova_res.df_error;
    o.adjusted = last_anova_res.design_name.find("Covariancia") != std::string::npos;
    ChartRenderer::set_bar_options(o);
}

void MainWindow::update_chart_info() {
    if (!lbl_chart_info) return;
    std::wstring info;
    if (active_chart_type == ChartType::MeansBarChart) {
        if (!last_anova_res.treatment_means.empty()) {
            info = L"Grafico de Barras de Medias | " + std::to_wstring(last_anova_res.treatment_means.size()) + L" tratamentos com letras estatisticas.";
        } else {
            info = L"Sem médias calculadas. Rode a ANOVA em Delineamentos e ANOVA.";
        }
    } else if (active_chart_type == ChartType::RegressionCurve) {
        if (!last_x_data.empty()) {
            std::wostringstream oss;
            oss << (last_reg_res.nonlinear ? L"Regressao nao linear (" + string_utils::utf8_to_wide(last_reg_res.model_name) + L")" : std::wstring(L"Regressao Polinomial")) << L" | R2 = " << std::fixed << std::setprecision(4) << last_reg_res.r_squared
                << L" | " << last_x_data.size() << L" pontos observados.";
            info = oss.str();
        } else {
            info = L"Sem curva ajustada. Rode a regressão em Regressão e correlação.";
        }
    } else if (active_chart_type == ChartType::PcaScreePlot) {
        if (!last_pca_res.eigenvalues.empty()) {
            info = L"Scree Plot de Autovalores (PCA) | " + std::to_wstring(last_pca_res.eigenvalues.size()) + L" componentes principais.";
        } else {
            info = L"Sem autovalores. Rode o PCA em Análise multivariada.";
        }
    } else if (active_chart_type == ChartType::CorrelationHeatmap) {
        info = ChartRenderer::has_heatmap()
                   ? L"Mapa de calor | vermelho = correlacao positiva, azul = negativa; * p < 0,05, ** p < 0,01."
                   : L"Sem matriz. Clique em 'Matriz de correlacao' em Analise Multivariada.";
    } else if (active_chart_type == ChartType::TimeProfiles) {
        info = ChartRenderer::has_scatter_data(active_chart_type)
                   ? L"Perfis no tempo | media de cada tratamento em cada tempo, com erro padrao."
                   : L"Sem perfis. Rode as Parcelas Subdivididas no Tempo em Delineamentos e ANOVA.";
    } else if (is_diagnostic_chart(active_chart_type)) {
        if (ChartRenderer::has_residual_diagnostics()) {
            info = L"Diagnostico da ANOVA | " + std::to_wstring(last_anova_res.residuals.size()) +
                   L" residuos padronizados (residuo / raiz do QM do residuo).";
        } else {
            info = L"Sem residuos. Rode a ANOVA em Delineamentos e ANOVA.";
        }
    } else {
        info = L"Selecione um tipo de grafico acima.";
    }
    SetWindowTextW(lbl_chart_info, info.c_str());
}

void MainWindow::on_export_chart_dialog(ChartExportFormat default_format) {
    bool has_data = false;
    if (active_chart_type == ChartType::MeansBarChart && !last_anova_res.treatment_means.empty()) has_data = true;
    else if (active_chart_type == ChartType::RegressionCurve && !last_x_data.empty()) has_data = true;
    else if (active_chart_type == ChartType::PcaScreePlot && !last_pca_res.eigenvalues.empty()) has_data = true;
    else if (is_diagnostic_chart(active_chart_type) && ChartRenderer::has_scatter_data(active_chart_type)) has_data = true;
    else if (active_chart_type == ChartType::CorrelationHeatmap && ChartRenderer::has_heatmap()) has_data = true;

    if (!has_data) {
        MessageBoxW(hwndMain, L"Nao ha dados calculados para o grafico selecionado.\nExecute primeiro a analise correspondente (ANOVA, Regressao ou PCA).", L"Aviso", MB_ICONWARNING);
        return;
    }

    wchar_t filename[MAX_PATH] = L"grafico_datavance";
    const wchar_t* default_ext = L"png";
    DWORD filter_index = 1;

    switch (default_format) {
        case ChartExportFormat::PNG:
            wcscat(filename, L".png");
            default_ext = L"png";
            filter_index = 2;
            break;
        case ChartExportFormat::JPEG:
            wcscat(filename, L".jpg");
            default_ext = L"jpg";
            filter_index = 3;
            break;
        case ChartExportFormat::SVG:
            wcscat(filename, L".svg");
            default_ext = L"svg";
            filter_index = 4;
            break;
        case ChartExportFormat::PDF:
            wcscat(filename, L".pdf");
            default_ext = L"pdf";
            filter_index = 5;
            break;
    }

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.hwndOwner = hwndMain;
    ofn.lpstrFilter =
        L"Todos os Formatos Suportados (*.png;*.jpg;*.jpeg;*.svg;*.pdf)\0*.png;*.jpg;*.jpeg;*.svg;*.pdf\0"
        L"Imagem PNG em Alta Resolucao 300 DPI (*.png)\0*.png\0"
        L"Imagem JPEG Qualidade 95% (*.jpg;*.jpeg)\0*.jpg;*.jpeg\0"
        L"Grafico Vetorial SVG (*.svg)\0*.svg\0"
        L"Documento PDF Vetorial (*.pdf)\0*.pdf\0"
        L"Todos os Arquivos (*.*)\0*.*\0";
    ofn.lpstrFile = filename;
    ofn.nMaxFile = MAX_PATH;
    ofn.nFilterIndex = filter_index;
    ofn.lpstrDefExt = default_ext;
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;

    if (GetSaveFileNameW(&ofn)) {
        char mb_path[MAX_PATH];
        WideCharToMultiByte(CP_UTF8, 0, filename, -1, mb_path, MAX_PATH, NULL, NULL);

        std::string path_str(mb_path);
        ChartExportFormat fmt = ChartRenderer::detect_format_from_path(path_str);

        sync_bar_options();
        bool ok = ChartRenderer::export_chart_to_file(
            path_str, fmt, active_chart_type,
            last_anova_res.treatment_means,
            last_x_data, last_y_data,
            last_reg_res, last_pca_res,
            1600, 1000
        );

        if (ok) {
            std::wstring msg = L"Gráfico salvo em " + std::wstring(filename);
            set_status(msg);
        } else {
            MessageBoxW(hwndMain, L"Não foi possível salvar o gráfico. Verifique se a pasta existe e se o arquivo não está aberto em outro programa.", L"DataVance", MB_ICONERROR);
        }
    }
}

void MainWindow::on_copy_chart_to_clipboard() {
    sync_bar_options();
    bool has_data = false;
    if (active_chart_type == ChartType::MeansBarChart && !last_anova_res.treatment_means.empty()) has_data = true;
    else if (active_chart_type == ChartType::RegressionCurve && !last_x_data.empty()) has_data = true;
    else if (active_chart_type == ChartType::PcaScreePlot && !last_pca_res.eigenvalues.empty()) has_data = true;
    else if (is_diagnostic_chart(active_chart_type) && ChartRenderer::has_scatter_data(active_chart_type)) has_data = true;
    else if (active_chart_type == ChartType::CorrelationHeatmap && ChartRenderer::has_heatmap()) has_data = true;

    if (!has_data) {
        MessageBoxW(hwndMain, L"Nao ha dados para copiar no grafico selecionado.", L"Aviso", MB_ICONWARNING);
        return;
    }

    bool ok = ChartRenderer::copy_chart_to_clipboard(
        hwndMain, active_chart_type,
        last_anova_res.treatment_means,
        last_x_data, last_y_data,
        last_reg_res, last_pca_res,
        1600, 1000
    );

    if (ok) {
        set_status(L"Gráfico copiado. Cole no Word ou PowerPoint com Ctrl+V.");
    } else {
        MessageBoxW(hwndMain, L"Não foi possível copiar o gráfico para a área de transferência. Tente novamente ou use Salvar como.", L"DataVance", MB_ICONERROR);
    }
}

void MainWindow::on_run_ahp_example() {
    std::vector<std::vector<double>> saaty_mat = {
        {1.0, 3.0, 5.0, 7.0},
        {1.0/3.0, 1.0, 3.0, 5.0},
        {1.0/5.0, 1.0/3.0, 1.0, 3.0},
        {1.0/7.0, 1.0/5.0, 1.0/3.0, 1.0}
    };
    auto ahp_res = core::MultivariateEngine::run_ahp(saaty_mat, {"Qualidade", "Preco", "Prazo", "Garantia"});
    append_report("\n" + ahp_res.formatted_report, true);
    set_status(L"Exemplo de AHP calculado (matriz de Saaty 4 × 4).");
}

} // namespace ui
} // namespace datavance

