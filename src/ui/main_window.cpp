// Analysis handlers, data I/O and exports for the DataVance main window.
// The window shell (layout, theme, painting, message routing) lives in main_shell.cpp.
#include "main_window.h"
#include "../data/demo_data.h"
#include "../data/docx_writer.h"
#include "../core/nonlinear.h"
#include "../core/effect_size.h"
#include "../data/manual.h"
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

// Texts for structures that keep the pointer (file dialogs): stable for the whole run
static const wchar_t* text_ptr(const char* key) {
    static std::map<std::pair<int, std::string>, std::wstring> kept;
    std::wstring& s = kept[{ (int)i18n::get_language(), key }];
    if (s.empty()) s = trw(key);
    return s.c_str();
}

// File dialog filter: the table writes '|' where the dialog expects a NUL
static const wchar_t* file_filter(const char* key) {
    static std::map<std::pair<int, std::string>, std::wstring> kept;
    std::wstring& s = kept[{ (int)i18n::get_language(), key }];
    if (s.empty()) {
        s = trw(key);
        std::replace(s.begin(), s.end(), L'|', L'\0');
    }
    return s.c_str();
}

// =============================================================
// Reading the data editor as a table
// =============================================================
namespace {

const double kNaN = std::numeric_limits<double>::quiet_NaN();

// Role of a column, inferred from its header name
enum class Role { None, Trt, Blk, Rep, Row, Col, A, B, C, Loc };

// Lower case letters and digits, without accents ("Época" -> "epoca", "Año" -> "ano")
std::string normalize_name(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char ch = s[i];
        if (ch == 0xC3 && i + 1 < s.size()) {     // U+00C0 to U+00FF
            static const char plain[] = "aaaaaaaceeeeiiiidnooooo ouuuuy saaaaaaaceeeeiiiidnooooo ouuuuy y";
            unsigned char c2 = s[++i];
            if (c2 >= 0x80 && c2 <= 0xBF && plain[c2 - 0x80] != ' ') out += plain[c2 - 0x80];
            continue;
        }
        if (ch >= 0x80) continue;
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
    if (n == "a" || n == "fa" || n == "fatora" || n == "fator1" || n == "factora" || n == "factor1") return Role::A;
    if (n == "b" || n == "fb" || n == "fatorb" || n == "fator2" || n == "factorb" || n == "factor2") return Role::B;
    if (n == "c" || n == "fc" || n == "fatorc" || n == "fator3" || n == "factorc" || n == "factor3") return Role::C;
    // Names with digits are treatment columns of a wide table ("Trat1", "T2")
    for (char ch : n) if (std::isdigit((unsigned char)ch)) return Role::None;
    if (starts_with(n, "subp")) return Role::B;
    // Experiment of a joint analysis: Local, Ano, Safra, Ambiente, Experimento...
    if (starts_with(n, "local") || starts_with(n, "ambiente") || n == "amb" || n == "ano" || n == "anos" || starts_with(n, "safra") ||
        starts_with(n, "experimento") || n == "exp" || n == "site" || starts_with(n, "municip") || n == "cidade" || n == "fazenda" ||
        n == "env" || n == "environment" || n == "location" || n == "locations" || n == "year" || n == "years" || starts_with(n, "season") ||
        starts_with(n, "campana") || starts_with(n, "zafra") || n == "sitio" || n == "lugar" || n == "trial" || n == "experiment" || n == "farm") return Role::Loc;
    // Time of evaluation (split plot in time): Tempo, Dia(s), Epoca, Avaliacao, Semana, Mes, DAS/DAP/DAE/DAT
    if (starts_with(n, "tempo") || n == "dia" || n == "dias" || starts_with(n, "epoca") || starts_with(n, "avalia") ||
        starts_with(n, "semana") || n == "mes" || n == "meses" || n == "das" || n == "dap" || n == "dae" || n == "dat" ||
        n == "time" || n == "times" || n == "day" || n == "days" || n == "week" || n == "weeks" || n == "month" || n == "months" ||
        starts_with(n, "tiempo") || starts_with(n, "evalua")) return Role::B;
    if (starts_with(n, "parc") || n == "plot" || n == "mainplot" || n == "wholeplot") return Role::A;
    if (starts_with(n, "trat") || n == "trt" || starts_with(n, "treat")) return Role::Trt;
    if (starts_with(n, "dose") || starts_with(n, "dosag") || starts_with(n, "nivel") || starts_with(n, "niveis") || starts_with(n, "dosis") || n == "level" || n == "levels") return Role::Trt;
    if (starts_with(n, "bloc") || starts_with(n, "bloq") || n == "bl" || n == "block") return Role::Blk;
    if (starts_with(n, "rep")) return Role::Rep;
    if (starts_with(n, "lin") || n == "row" || n == "rows" || n == "fila" || n == "filas") return Role::Row;
    if (starts_with(n, "colun") || n == "col" || starts_with(n, "column")) return Role::Col;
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

std::string fmt_count(int n, const std::string& singular, const std::string& plural) {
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
                L.note += tr("ui.a_coluna") + t.name(c) + tr("ui.foi_usada_como_blocos");
            }
        }
    }
    for (Role r : needed) {
        if (!L.col.count(r)) {
            std::string what = tr("ui.fator");
            switch (r) {
                case Role::Trt: what = tr("ui.trat_tratamentos"); break;
                case Role::Blk: what = tr("ui.bloco"); break;
                case Role::Row: what = tr("ui.linha"); break;
                case Role::Col: what = tr("ui.coluna"); break;
                case Role::A: what = tr("ui.a_fator_a_parcela"); break;
                case Role::B: what = tr("ui.b_fator_b_subparcela"); break;
                case Role::C: what = tr("ui.c_fator_c"); break;
                case Role::Loc: what = tr("ui.local_ou_ano_safra_ambiente"); break;
                default: break;
            }
            L.error = std::string(tr("ui.falta_a_coluna")) + what + tr("ui.nomeie_as_colunas_na_primeira_linha_ex");
            return L;
        }
    }
    std::vector<int> resp;
    for (int c : t.response_cols()) if (!used[c]) resp.push_back(c);
    if (resp.empty()) {
        L.error = tr("ui.nenhuma_coluna_numerica_de_resposta_foi");
        return L;
    }
    L.response = resp[0];
    if (resp.size() > 1) {
        std::vector<std::string> others;
        for (size_t i = 1; i < resp.size(); ++i) others.push_back(t.name(resp[i]));
        L.note += tr("ui.variavel_resposta_analisada") + t.name(L.response) + tr("ui.outras_colunas_numericas_ignoradas") +
                  join_names(others) + tr("ui.para_analisa_las_deixe_a_coluna_desejada");
    }
    return L;
}

// Groups of observations (one per treatment), for DIC, Kruskal-Wallis, Bartlett, Mann-Whitney
struct Groups {
    std::string response;       // name of the response column (long format)
    std::vector<std::vector<double>> data;
    std::vector<std::string> names;
    std::string note;
    std::string error;
};

// Treatments x blocks matrix, for DBC, Friedman, Cochran
struct TwoWay {
    std::string response;       // name of the response column (long format)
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
    if (t.rows() == 0) { g.error = tr("ui.nao_ha_dados_cole_ou_digite_os_valores_na"); return g; }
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
        g.note = L.note + tr("ui.formato_longo_grupos_na_coluna") + t.name(L.col[Role::Trt]) + tr("ui.resposta_em") + t.name(L.response) + "'.\n"; g.response = t.name(L.response);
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
            g.note = tr("ui.formato_largo_cada_coluna_e_um_tratamento");
        } else if (num.size() == 1) {
            std::vector<double> vals;
            for (int r = 0; r < t.rows(); ++r) {
                double v = t.val(r, num[0]);
                if (!std::isnan(v)) vals.push_back(v); else ++missing;
            }
            int k = groups_hint;
            if (k < 2) { g.error = tr("ui.informe_o_numero_de_tratamentos_grupos_ou"); return g; }
            int n = (int)vals.size();
            int r = reps_hint > 0 ? reps_hint : (n % k == 0 ? n / k : 0);
            if (r <= 0 || r * k != n) {
                g.error = tr("ui.coluna_unica_com") + std::to_string(n) + tr("ui.valores_nao_se_divide_em") + std::to_string(k) +
                          tr("ui.grupos") + (reps_hint > 0 ? tr("ui.de") + std::to_string(reps_hint) + tr("ui.repeticoes_2") : tr("ui.iguais")) +
                          tr("ui.confira_os_campos_ou_use_o_formato_longo");
                return g;
            }
            for (int i = 0; i < k; ++i) {
                g.data.emplace_back(vals.begin() + i * r, vals.begin() + (i + 1) * r);
                g.names.push_back("T" + std::to_string(i + 1));
            }
            g.note = tr("ui.coluna_unica_valores_lidos_em_sequencia") + fmt_count(k, tr("ui.grupo"), tr("ui.grupos_2")) + tr("ui.de") +
                     fmt_count(r, tr("ui.valor"), tr("ui.valores")) + tr("ui.t1_primeiro");
        } else {
            g.error = tr("ui.nenhuma_coluna_numerica_foi_encontrada");
            return g;
        }
    }
    // Drop empty groups (levels whose values are all missing)
    for (size_t i = g.data.size(); i-- > 0;) {
        if (g.data[i].empty()) {
            g.note += tr("ui.grupo_2") + g.names[i] + tr("ui.sem_valores_validos_foi_ignorado");
            g.data.erase(g.data.begin() + i);
            g.names.erase(g.names.begin() + i);
        }
    }
    if (missing > 0) g.note += fmt_count(missing, tr("ui.valor_ausente_na_ou_vazio_foi_ignorado"), tr("ui.valores_ausentes_na_ou_vazios_foram")) + ".\n";
    return g;
}

TwoWay build_two_way(const InputTable& t, int groups_hint, int blocks_hint) {
    TwoWay w;
    if (t.rows() == 0) { w.error = tr("ui.nao_ha_dados_cole_ou_digite_os_valores_na"); return w; }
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
                w.error = tr("ui.ha_mais_de_uma_observacao_para_o") + ft.levels[ft.idx[r]] + tr("ui.no_bloco") +
                          fb.levels[fb.idx[r]] + tr("ui.em_blocos_cada_tratamento_aparece_uma_vez");
                return w;
            }
            cellv = t.val(r, L.response);
        }
        w.note = L.note + tr("ui.formato_longo_tratamentos_em") + t.name(L.col[Role::Trt]) + tr("ui.blocos_em") +
                 t.name(L.col[Role::Blk]) + tr("ui.resposta_em") + t.name(L.response) + "'.\n"; w.response = t.name(L.response);
    } else {
        std::vector<int> num = t.response_cols();
        if (num.size() >= 2) {
            w.data.assign(num.size(), std::vector<double>(t.rows(), kNaN));
            for (size_t i = 0; i < num.size(); ++i) {
                w.trt_names.push_back(t.has_header ? t.name(num[i]) : "T" + std::to_string(i + 1));
                for (int r = 0; r < t.rows(); ++r) w.data[i][r] = t.val(r, num[i]);
            }
            w.blk_names = default_names("B", t.rows());
            w.note = tr("ui.formato_largo_cada_coluna_e_um_tratamento_2");
        } else if (num.size() == 1) {
            std::vector<double> vals;
            for (int r = 0; r < t.rows(); ++r) vals.push_back(t.val(r, num[0]));
            int k = groups_hint;
            int n = (int)vals.size();
            int b = blocks_hint > 0 ? blocks_hint : (k > 0 && n % k == 0 ? n / k : 0);
            if (k < 2 || b < 2 || k * b != n) {
                w.error = tr("ui.coluna_unica_com") + std::to_string(n) + tr("ui.valores_mas_sao_necessarios_tratamentos_x") +
                          std::to_string(std::max(k, 0)) + " x " + std::to_string(std::max(b, 0)) + tr("ui.confira_os_campos_ou_use_o_formato_longo_2");
                return w;
            }
            w.data.assign(k, std::vector<double>(b, kNaN));
            for (int i = 0; i < k; ++i)
                for (int j = 0; j < b; ++j) w.data[i][j] = vals[i * b + j];
            w.trt_names = default_names("T", k);
            w.blk_names = default_names("B", b);
            w.note = tr("ui.coluna_unica_valores_do_tratamento_1_em");
        } else {
            w.error = tr("ui.nenhuma_coluna_numerica_foi_encontrada");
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
    std::string response;       // name of the response column (long format)
    std::vector<std::vector<std::vector<double>>> data;
    std::vector<std::string> a_names, b_names;
    std::string a_label = tr("ui.fator_a"), b_label = tr("ui.fator_b_2");
    std::string note;
    std::string error;
    int n_missing = 0;          // plots without a value (DBC) or absent replicates (DIC)
};

ThreeWay build_crossed(const InputTable& t, bool by_block, int a_hint, int b_hint, int r_hint,
                       const std::string& a_default, const std::string& b_default) {
    ThreeWay w;
    w.a_label = a_default;
    w.b_label = b_default;
    if (t.rows() == 0) { w.error = tr("ui.nao_ha_dados_cole_ou_digite_os_valores_na"); return w; }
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
                    w.error = tr("ui.ha_mais_de_uma_observacao_para") + fa.levels[fa.idx[r]] + " x " + fb.levels[fb.idx[r]] +
                              tr("ui.no_bloco_2") + fk.levels[fk.idx[r]] + "'.";
                    return w;
                }
                cellv = t.val(r, L.response);
            }
            for (int i = 0; i < na; ++i)
                for (int j = 0; j < nb; ++j)
                    for (int k = 0; k < nk; ++k)
                        if (std::isnan(w.data[i][j][k])) ++w.n_missing;
            w.note = L.note + tr("ui.formato_longo") + w.a_label + " (" + std::to_string(na) + tr("ui.niveis_x") + w.b_label + " (" +
                     std::to_string(nb) + tr("ui.niveis_blocos_em") + t.name(L.col[Role::Blk]) + "' (" + std::to_string(nk) +
                     tr("ui.resposta_em_2") + t.name(L.response) + "'.\n"; w.response = t.name(L.response);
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
                        w.error = tr("ui.a_combinacao") + fa.levels[i] + " x " + fb.levels[j] + tr("ui.nao_tem_nenhuma_observacao_todas_as");
                        return w;
                    }
                    w.n_missing += (int)(reps - cells[i][j].size());
                    cells[i][j].resize(reps, kNaN);
                }
            w.data = cells;
            w.note = L.note + tr("ui.formato_longo") + w.a_label + " (" + std::to_string(na) + tr("ui.niveis_x") + w.b_label + " (" +
                     std::to_string(nb) + tr("ui.niveis") + fmt_count((int)reps, tr("ui.repeticao"), tr("ui.repeticoes_3")) + tr("ui.resposta_em_3") +
                     t.name(L.response) + "'.\n"; w.response = t.name(L.response);
            if (missing > 0) w.note += fmt_count(missing, tr("ui.valor_ausente_ignorado"), tr("ui.valores_ausentes_ignorados")) + ".\n";
        }
    } else {
        std::vector<int> num = t.response_cols();
        if (num.size() != 1) {
            w.error = tr("ui.para_fatorial_e_parcelas_subdivididas_use");
            return w;
        }
        std::vector<double> vals;
        for (int r = 0; r < t.rows(); ++r) vals.push_back(t.val(r, num[0]));
        int a = a_hint, b = b_hint, r = r_hint;
        int n = (int)vals.size();
        if (a < 2 || b < 2 || r < 2 || a * b * r != n) {
            w.error = tr("ui.coluna_unica_com") + std::to_string(n) + tr("ui.valores_mas_os_campos_indicam") + std::to_string(std::max(a, 0)) +
                      " x " + std::to_string(std::max(b, 0)) + " x " + std::to_string(std::max(r, 0)) + " = " +
                      std::to_string(std::max(a, 0) * std::max(b, 0) * std::max(r, 0)) + tr("ui.valores_confira_os_campos_ou_use_o");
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
        w.note = tr("ui.coluna_unica_valores_lidos_na_ordem_a1_b1");
    }
    return w;
}

// Factorial A x B plus an additional treatment: rows whose A (or B) is "Testemunha", "Adicional",
// "Controle"... or empty belong to the additional treatment
struct AdditionalLayout {
    std::string response;       // name of the response column (long format)
    std::vector<std::vector<std::vector<double>>> data;   // data[a][b][rep or block]
    std::vector<double> additional;
    std::vector<std::string> a_names, b_names;
    std::string a_label = tr("ui.fator_a"), b_label = tr("ui.fator_b_2"), add_label = tr("ui.adicional");
    std::string note, error;
};

bool is_additional_label(const std::string& raw) {
    std::string n = normalize_name(raw);
    if (n.empty() || raw == "-") return true;
    for (const char* k : { "adicional", "testemunha", "controle", "control", "padrao", "ad", "test", "check" })
        if (n == k) return true;
    return starts_with(n, "testem") || starts_with(n, "adicion") || starts_with(n, "testig") || starts_with(n, "addition");
}

AdditionalLayout build_additional(const InputTable& t, bool by_block) {
    AdditionalLayout w;
    if (t.rows() == 0) { w.error = tr("ui.nao_ha_dados_cole_ou_digite_os_valores_na"); return w; }
    if (!t.is_long()) {
        w.error = tr("ui.use_o_formato_longo_por_exemplo_fonte");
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
                                : (!sb.empty() && is_additional_label(sb) && normalize_name(sb).size() > 0 ? sb : tr("ui.adicional"));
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
        w.error = tr("ui.nao_encontrei_o_tratamento_adicional_nas") + t.name(ca) + tr("ui.ou_deixe_essa_celula_vazia");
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
                w.error = std::string(tr("ui.ha_mais_de_uma_observacao_para")) + (is_add[r] ? w.add_label : w.a_names[ia[r]] + " x " + w.b_names[ib[r]]) +
                          tr("ui.no_bloco_2") + blk_levels[ik[r]] + "'.";
                return w;
            }
            *cellv = v;
        }
        w.note = L.note + tr("ui.formato_longo") + w.a_label + " (" + std::to_string(na) + ") x " + w.b_label + " (" + std::to_string(nb) +
                 tr("ui.niveis_tratamento_adicional") + w.add_label + "', " + std::to_string(nk) + tr("ui.blocos_resposta_em") + t.name(L.response) + "'.\n"; w.response = t.name(L.response);
    } else {
        w.data.assign(na, std::vector<std::vector<double>>(nb));
        for (int r = 0; r < t.rows(); ++r) {
            double v = t.val(r, L.response);
            if (is_add[r]) w.additional.push_back(v);
            else if (ia[r] >= 0) w.data[ia[r]][ib[r]].push_back(v);
        }
        w.note = L.note + tr("ui.formato_longo") + w.a_label + " (" + std::to_string(na) + ") x " + w.b_label + " (" + std::to_string(nb) +
                 tr("ui.niveis_tratamento_adicional") + w.add_label + "' (" + fmt_count((int)w.additional.size(), tr("ui.repeticao"), tr("ui.repeticoes_3")) +
                 tr("ui.resposta_em_2") + t.name(L.response) + "'.\n"; w.response = t.name(L.response);
    }
    return w;
}

// Joint analysis: data[local][trat][bloco ou rep] from the long format Local, Trat, [Bloco], Valor
struct JointLayout {
    std::string response;       // name of the response column (long format)
    std::vector<std::vector<std::vector<double>>> data;
    std::vector<std::string> loc_names, trt_names;
    std::string loc_label = tr("ui.locais"), trt_label = tr("ui.tratamentos_2"), note, error;
};

JointLayout build_joint(const InputTable& t, bool by_block) {
    JointLayout w;
    if (t.rows() == 0) { w.error = tr("ui.nao_ha_dados_cole_ou_digite_os_valores_na"); return w; }
    if (!t.is_long()) {
        w.error = tr("ui.use_o_formato_longo_por_exemplo_local");
        return w;
    }
    std::vector<Role> need = { Role::Loc, Role::Trt };
    if (by_block) need.push_back(Role::Blk);
    LongLayout L = map_long_layout(t, need);
    if (!L.error.empty()) { w.error = L.error; return w; }
    int cl = L.col[Role::Loc], ct = L.col[Role::Trt];
    if (t.has_header) { w.loc_label = t.name(cl); w.trt_label = tr("ui.tratamentos_2"); }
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
                w.error = tr("ui.ha_mais_de_uma_observacao_para_o") + w.trt_names[o.i] + tr("ui.no_bloco") + blk[o.k] +
                          tr("ui.de_2") + w.loc_names[o.l] + "'.";
                return w;
            }
            w.data[o.l][o.i][o.k] = o.v;
        }
        for (int l = 0; l < nl; ++l)
            for (int i = 0; i < nt; ++i)
                for (int k = 0; k < nk; ++k)
                    if (!seen[l][i][k]) {
                        w.error = tr("ui.falta_o_tratamento") + w.trt_names[i] + tr("ui.no_bloco") + blk[k] + tr("ui.de_2") + w.loc_names[l] +
                                  tr("ui.todos_os_locais_precisam_dos_mesmos");
                        return w;
                    }
        w.note = L.note + tr("ui.formato_longo") + std::to_string(nl) + tr("ui.locais_coluna") + w.loc_label + "') x " + std::to_string(nt) + tr("ui.tratamentos_3") +
                 t.name(ct) + "') x " + std::to_string(nk) + tr("ui.blocos_resposta_em") + t.name(L.response) + "'.\n"; w.response = t.name(L.response);
    } else {
        w.data.assign(nl, std::vector<std::vector<double>>(nt));
        for (const auto& o : obs) w.data[o.l][o.i].push_back(o.v);
        size_t r0 = w.data[0][0].size();
        for (int l = 0; l < nl; ++l)
            for (int i = 0; i < nt; ++i)
                if (w.data[l][i].size() != r0) {
                    w.error = tr("ui.o_tratamento") + w.trt_names[i] + tr("ui.em") + w.loc_names[l] + tr("ui.tem") + std::to_string(w.data[l][i].size()) +
                              tr("ui.repeticoes_a_analise_conjunta_precisa_do") + std::to_string(r0) + tr("ui.em_todos");
                    return w;
                }
        w.note = L.note + tr("ui.formato_longo") + std::to_string(nl) + tr("ui.locais_coluna") + w.loc_label + "') x " + std::to_string(nt) + tr("ui.tratamentos_3") +
                 t.name(ct) + "') x " + std::to_string(r0) + tr("ui.repeticoes_resposta_em") + t.name(L.response) + "'.\n"; w.response = t.name(L.response);
    }
    return w;
}

// Three crossed factors with replicates or blocks: data[a][b][c][r] (long format only)
struct FourWay {
    std::string response;       // name of the response column (long format)
    std::vector<std::vector<std::vector<std::vector<double>>>> data;
    std::vector<std::string> a_names, b_names, c_names;
    std::string a_label = tr("ui.fator_a"), b_label = tr("ui.fator_b_2"), c_label = tr("ui.fator_c");
    std::string note;
    std::string error;
};

FourWay build_triple(const InputTable& t, bool by_block) {
    FourWay w;
    if (t.rows() == 0) { w.error = tr("ui.nao_ha_dados_cole_ou_digite_os_valores_na"); return w; }
    if (!t.is_long()) {
        w.error = tr("ui.para_o_fatorial_triplo_use_o_formato");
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
                w.error = tr("ui.ha_mais_de_uma_observacao_para") + combo(fa.idx[r], fb.idx[r], fc.idx[r]) + tr("ui.no_bloco_2") + fk.levels[fk.idx[r]] + "'.";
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
                            w.error = tr("ui.falta_o_valor_de") + combo(i, j, k) + tr("ui.no_bloco_2") + fk.levels[l] + tr("ui.o_fatorial_triplo_precisa_estar_completo");
                            return w;
                        }
        w.note = L.note + tr("ui.formato_longo") + w.a_label + " (" + std::to_string(na) + ") x " + w.b_label + " (" + std::to_string(nb) +
                 ") x " + w.c_label + " (" + std::to_string(nc) + tr("ui.niveis_blocos_em") + t.name(L.col[Role::Blk]) + "' (" +
                 std::to_string(nk) + tr("ui.resposta_em_2") + t.name(L.response) + "'.\n"; w.response = t.name(L.response);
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
                        w.error = tr("ui.o_fatorial_triplo_esta_desbalanceado") + combo(i, j, k) + tr("ui.tem_2") + std::to_string(w.data[i][j][k].size()) +
                                  tr("ui.repeticoes_e") + combo(0, 0, 0) + tr("ui.tem_2") + std::to_string(reps) +
                                  tr("ui.no_fatorial_triplo_todas_as_combinacoes");
                        return w;
                    }
        w.note = L.note + tr("ui.formato_longo") + w.a_label + " (" + std::to_string(na) + ") x " + w.b_label + " (" + std::to_string(nb) +
                 ") x " + w.c_label + " (" + std::to_string(nc) + tr("ui.niveis") + fmt_count((int)reps, tr("ui.repeticao"), tr("ui.repeticoes_3")) +
                 tr("ui.resposta_em_3") + t.name(L.response) + "'.\n"; w.response = t.name(L.response);
        if (missing > 0) w.note += fmt_count(missing, tr("ui.valor_ausente_ignorado"), tr("ui.valores_ausentes_ignorados")) + ".\n";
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
    return tr("ui.leitura_dos_dados") + note + "\n";
}

const core::AnovaRow* find_interaction_row(const core::AnovaResult& res) {
    for (const auto& row : res.table) {
        if (row.has_f && row.kind == core::RowKind::Interaction) return &row;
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
    if (!r.ok) return tr("ui.regressao_nos_niveis_de") + title + tr("ui.nao_calculada") + r.error_message + "\n";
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
    std::string head = bar + tr("ui.transformacao_de_box_cox_sugestao") + bar + "\n";
    for (double v : y) if (!(v > 0.0)) return head + tr("ui.nao_calculada_a_box_cox_exige_todos_os");
    auto sse = [&](double l) {
        ValueMap f = l == 0.0 ? ValueMap([](double v) { return std::log(v); }) : ValueMap([l](double v) { return std::pow(v, l); });
        core::AnovaResult r = runner(f);
        return r.error_message.empty() ? r.ms_error * r.df_error : std::numeric_limits<double>::quiet_NaN();
    };
    auto bc = core::AnovaEngine::box_cox(y, sse);
    if (!bc.ok) return head + tr("ui.nao_calculada_2") + bc.error + ".\n\n";
    std::ostringstream o;
    o << head << std::fixed << std::setprecision(3);
    o << tr("ui.lambda_estimado") << bc.lambda << tr("ui.ic_95") << (bc.ci_low_open ? "<= " : "") << bc.ci_low << " ; "
      << (bc.ci_high_open ? ">= " : "") << bc.ci_high << "]\n";
    if (!bc.transform_needed) {
        o << tr("ui.o_ic_contem_lambda_1_os_dados_nao");
        return o.str();
    }
    o << tr("ui.o_ic_nao_contem_lambda_1_uma");
    o << tr("ui.transformacao_sugerida_lambda") << std::setprecision(1) << bc.suggested << "): " << bc.suggested_name;
    if (!bc.suggested_in_ci) o << tr("ui.nenhum_lambda_usual_cai_no_ic_esta_e_a");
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
        o << tr("ui.dados_originais_transformados");
        o << tr("ui.shapiro_wilk_p") << std::left << std::setw(19) << pf(sw0.p_value) << pf(sw1.p_value) << "\n";
        if (lv0.ok && lv1.ok) o << tr("ui.levene_p") << std::setw(19) << pf(lv0.p) << pf(lv1.p) << "\n";
        o << std::right;
    }
    std::string where;
    if (l == 0.5) where = tr("ui.raiz_quadrada_sqrt_x_2");
    else if (l == 0.0) where = tr("ui.logaritmo_log10_x_2");
    else if (l == -1.0) where = tr("ui.inversa_1_x_2");
    else if (l == 2.0) where = tr("ui.quadrado_x_2_2");
    else if (l == -0.5) where = tr("ui.inversa_da_raiz_1_sqrt_x_2");
    if (!where.empty()) o << tr("ui.para_aplicar_secao_dados_transformacao") << where << tr("ui.aplicar_e_rode_a_anova_de_novo");
    o << tr("ui.ao_publicar_apresente_as_medias_na_escala");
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
    for (const auto& row : res.table) if (row.has_f && row.kind != core::RowKind::Block) rows.push_back(&row);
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
            if (!t.empty()) t += tr("ui.e");
            t += fn[f] + " = " + (*names[f])[fix[f]];
        }
        return t;
    };

    std::string out = tr("ui.comparacao_de_medias_dos_fatores");
    if (s3) out += tr("ui.a_interacao_tripla_foi_significativa_p") + pfmt(rows[6]->p_value) +
                   tr("ui.interprete_os_fatores_dentro_de_cada");
    for (int x = 0; x < 3; ++x)
        out += run_means_on(mt, res, *main[x], res.ms_error, res.df_error, alpha,
                            tr("ui.medias_de") + fn[x] + (involved(x) ? tr("ui.fator_envolvido_em_interacao") : ""));

    std::string unf;
    if (s3) {
        unf += tr("ui.desdobramento_da_interacao_tripla") + rows[6]->source + "\n";
        for (int x = 0; x < 3; ++x) {
            int y = (x + 1) % 3, z = (x + 2) % 3;
            for (int ly = 0; ly < lv[y]; ++ly)
                for (int lz = 0; lz < lv[z]; ++lz) {
                    int fix[3] = { -1, -1, -1 };
                    fix[y] = ly; fix[z] = lz;
                    unf += run_means_on(mt, res, slice(x, fix), res.ms_error, res.df_error, alpha,
                                        fn[x] + tr("ui.dentro_de") + fixed_text(fix, x));
                }
        }
    } else {
        for (int x = 0; x < 3; ++x)
            for (int y = x + 1; y < 3; ++y) {
                int pr = pair_row(x, y);
                if (!sig(pr)) continue;
                int z = 3 - x - y;
                unf += tr("ui.desdobramento_da_interacao") + rows[pr]->source + " (p = " + pfmt(rows[pr]->p_value) +
                       tr("ui.medias_sobre_os_niveis_de") + fn[z] + ")\n";
                for (int pass = 0; pass < 2; ++pass) {
                    int u = pass == 0 ? x : y, v = pass == 0 ? y : x;
                    for (int lvv = 0; lvv < lv[v]; ++lvv) {
                        int fix[3] = { -1, -1, -1 };
                        fix[v] = lvv;
                        unf += run_means_on(mt, res, slice(u, fix), res.ms_error, res.df_error, alpha,
                                            fn[u] + tr("ui.dentro_de") + fixed_text(fix, u));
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
                        rs += regression_on_levels(slice(x, fix), res.ms_error, res.df_error, alpha, fn[x] + tr("ui.dentro_de") + fixed_text(fix, x));
                    }
            } else {
                for (int y = 0; y < 3; ++y) {
                    if (y == x || !sig(pair_row(x, y))) continue;
                    for (int ly = 0; ly < lv[y]; ++ly) {
                        int fix[3] = { -1, -1, -1 };
                        fix[y] = ly;
                        rs += regression_on_levels(slice(x, fix), res.ms_error, res.df_error, alpha, fn[x] + tr("ui.dentro_de") + fixed_text(fix, x));
                    }
                }
            }
        }
        if (!rs.empty()) out += tr("ui.regressao_nos_fatores_quantitativos") + rs;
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
    if (replaying) return;
    MessageBoxW(hwndMain, string_utils::utf8_to_wide(msg).c_str(), trw("ui.datavance_verifique_os_dados").c_str(), MB_ICONWARNING);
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

const std::string& layout_design_name(Design d) {
    switch (d) {
        case Design::DIC: return tr("ui.delineamento_inteiramente_casualizado_dic");
        case Design::DBC: return tr("ui.delineamento_em_blocos_casualizados_dbc");
        case Design::DQL: return tr("ui.delineamento_em_quadrado_latino_dql");
        case Design::FactorialDIC: return tr("ui.fatorial_a_x_b_inteiramente_casualizado");
        case Design::FactorialDBC: return tr("ui.fatorial_a_x_b_em_blocos_casualizados");
        default: return tr("ui.parcelas_subdivididas_em_blocos");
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
    for (const auto& row : cell) for (const auto& c : row) for (const auto& t : c) w = std::max(w, i18n::text_width(t));
    w += 2;
    if (L.design == Design::DQL) w = std::max(w, i18n::text_width(tr("ui.coluna_2") + std::to_string(L.cols)) - 1);
    auto fit = [](std::string s, size_t n) { return s + std::string(n - std::min(n, i18n::text_width(s)), ' '); };
    bool row_labels = L.design != Design::DIC && L.design != Design::FactorialDIC;
    std::string side = L.design == Design::DQL ? tr("ui.linha_2") : tr("ui.bloco_2");
    size_t lab_w = row_labels ? i18n::text_width(side) + 4 : 2;
    std::string sep = std::string(lab_w, ' ') + "+";
    for (int j = 0; j < L.cols; ++j) sep += std::string(w, '-') + "+";
    std::ostringstream o;
    if (L.design == Design::DQL) {
        o << std::string(lab_w, ' ');
        for (int j = 0; j < L.cols; ++j) o << fit(tr("ui.coluna_2") + std::to_string(j + 1), w + 1);
        o << "\n";
    }
    o << sep << "\n";
    for (int i = 0; i < L.rows; ++i) {
        for (int k = 0; k < lines; ++k) {
            std::string lab = (row_labels && k == 0) ? side + std::to_string(i + 1) : "";
            o << fit(lab, lab_w) << "|";
            for (int j = 0; j < L.cols; ++j) {
                std::string t = k < (int)cell[i][j].size() ? " " + cell[i][j][k] : "";
                o << fit(t, w) << "|";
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
    std::wstring fa = d == 5 ? trw("ui.parcelas_a") : (two ? trw("ui.fator_a_2") : trw("ui.tratamentos"));
    std::wstring fb = d == 5 ? trw("ui.subparcelas_b") : trw("ui.fator_b");
    std::wstring fr = (d == 0 || d == 3) ? trw("ui.repeticoes") : trw("ui.blocos");
    SetWindowTextW(lbl_layout_a, fa.c_str());
    SetWindowTextW(lbl_layout_b, fb.c_str());
    SetWindowTextW(lbl_layout_reps, (d == 2 ? trw("ui.trat") : fr).c_str());
    EnableWindow(edit_layout_b, two);
    EnableWindow(lbl_layout_b, two);
    EnableWindow(edit_layout_reps, d != 2);
    EnableWindow(edit_layout_cols, d == 0 || d == 3);
    SetWindowTextW(lbl_layout_hint,
        trw("ui.niveis_separados_por_ponto_e_virgula_o").c_str());
}

void MainWindow::on_generate_layout(bool new_seed) {
    StepScope step(*this, StepKind::Layout, [this] { on_generate_layout(false); });
    int d = (int)SendMessageW(cb_layout_design, CB_GETCURSEL, 0, 0);
    Design design = (Design)d;
    bool two = d >= 3;
    auto fa = core::layout::parse_factor(get_edit_utf8(edit_layout_a), two ? (d == 5 ? tr("ui.parcela") : "A") : tr("ui.trat_2"), two ? "A" : "T");
    core::layout::Factor fb;
    if (two) fb = core::layout::parse_factor(get_edit_utf8(edit_layout_b), d == 5 ? tr("ui.subparcela") : "B", "B");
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
    o << bar << tr("ui.datavance_croqui_e_sorteio_do_experimento") << bar << "\n\n";
    o << tr("ui.delineamento_2") << layout_design_name(design) << "\n";
    o << (two ? tr("ui.fator_a") : tr("ui.tratamentos_2")) << " (" << L.fa.name << "): ";
    for (int i = 0; i < na; ++i) o << (i ? "; " : "") << L.fa.levels[i];
    o << "\n";
    if (two) {
        o << tr("ui.fator_b_3") << L.fb.name << "): ";
        for (int i = 0; i < nb; ++i) o << (i ? "; " : "") << L.fb.levels[i];
        o << "\n";
    }
    o << (design == Design::DQL ? tr("ui.linhas_e_colunas") : (d == 0 || d == 3 ? tr("ui.repeticoes_4") : tr("ui.blocos_2"))) << L.reps
      << tr("ui.parcelas") << (design == Design::SplitPlot ? std::to_string(L.plots.size() / nb) + " (" + std::to_string(L.plots.size()) + tr("ui.subparcelas")
                                                      : std::to_string(L.plots.size())) << "\n";
    o << tr("ui.semente_do_sorteio") << L.seed << tr("ui.guarde_a_a_mesma_semente_gera_o_mesmo");

    o << tr("ui.croqui_da_area");
    if (design == Design::DIC || design == Design::FactorialDIC) o << tr("ui.parcelas_numeradas_da_esquerda_para_a");
    else if (design == Design::SplitPlot) o << tr("ui.cada_caixa_e_uma_parcela_com_o_nivel_de_a");
    else if (design != Design::DQL) o << tr("ui.cada_linha_e_um_bloco_parcelas_101_102_no");
    o << "\n\n" << draw_croqui(L) << "\n";

    // Field book
    o << tr("ui.caderno_de_campo_copie_para_a_planilha_ou");
    std::string hdr = tr("ui.parcela");
    if (design == Design::DBC || design == Design::FactorialDBC || design == Design::SplitPlot) hdr += tr("ui.bloco_3");
    if (design == Design::DQL) hdr += tr("ui.linha_coluna");
    hdr += "\t" + L.fa.name;
    if (two) hdr += "\t" + L.fb.name;
    o << hdr << tr("ui.valor_2");
    for (const auto& p : L.plots) {
        o << p.number;
        if (design == Design::DBC || design == Design::FactorialDBC || design == Design::SplitPlot) o << "\t" << p.block + 1;
        if (design == Design::DQL) o << "\t" << p.row + 1 << "\t" << p.col + 1;
        o << "\t" << L.fa.levels[p.a];
        if (two) o << "\t" << L.fb.levels[p.b];
        o << "\t\n";
    }
    std::string sd = r_seed_text(L.seed);
    o << tr("ui.para_conferir_no_r_gera_a_mesma_ordem_de");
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
    if (two) o << tr("ui.o_numero_da_combinacao_k_corresponde_a_a") << nb << " + 1 e B = (k - 1) %% " << nb << " + 1)\n";
    append_report(o.str(), true);
    set_status(trw("ui.croqui_sorteado_semente") + std::to_wstring(L.seed) + trw("ui.use_enviar_caderno_para_dados_para"));
}

void MainWindow::on_layout_to_data() {
    if (last_layout.plots.empty()) on_generate_layout(false);
    const FieldLayout& L = last_layout;
    if (L.plots.empty()) return;
    bool two = L.design == Design::FactorialDIC || L.design == Design::FactorialDBC || L.design == Design::SplitPlot;
    std::ostringstream o;
    o << tr("ui.caderno_de_campo_do_croqui_sorteado") << L.seed << tr("ui.linhas_na_ordem_das_parcelas");
    o << tr("ui.digite_os_valores_colhidos_na_ultima");
    int anova_design = 0;
    std::map<int, int> rep_count;
    switch (L.design) {
        case Design::DIC: o << tr("ui.trat_valor"); anova_design = 0; break;
        case Design::DBC: o << tr("ui.trat_bloco_valor"); anova_design = 1; break;
        case Design::DQL: o << tr("ui.linha_coluna_trat_valor"); anova_design = 2; break;
        case Design::FactorialDIC: o << "# A = " << L.fa.name << ", B = " << L.fb.name << tr("ui.a_b_rep_valor"); anova_design = 3; break;
        case Design::FactorialDBC: o << "# A = " << L.fa.name << ", B = " << L.fb.name << tr("ui.a_b_bloco_valor"); anova_design = 4; break;
        default: o << tr("ui.parcela_2") << L.fa.name << tr("ui.subparcela_2") << L.fb.name << tr("ui.parcela_subparcela_bloco_valor"); anova_design = 5; break;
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
    set_status(trw("ui.caderno_de_campo_enviado_para_dados_na"));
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
                if (k < 0) { err = tr("ui.tratamento") + x + tr("ui.nao_encontrado"); return false; }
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
        if (g1.empty() || g2.empty()) { err = tr("ui.cada_lado_do_vs_precisa_de_pelo_menos_um"); return false; }
        for (int a : g1) for (int b : g2) if (a == b) { err = tr("ui.o_tratamento_2") + tm[a].label + tr("ui.aparece_nos_dois_lados"); return false; }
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
        } catch (...) { err = tr("ui.nao_entendi") + x + tr("ui.use_t1_vs_t2_t3_ou_coeficientes_como_3_1"); return false; }
    };
    for (char c : body) {
        if (c == ' ' || c == '\t' || c == ';' || c == ',') { if (!flush()) return false; }
        else cur += c;
    }
    return flush();
}
} // namespace

void MainWindow::on_plan_replications() {
    StepScope step(*this, StepKind::Plan, [this] { on_plan_replications(); });
    if (last_anova_res.treatment_means.empty()) {
        MessageBoxW(hwndMain, trw("ui.execute_primeiro_a_anova_de_um_ensaio").c_str(), L"DataVance", MB_ICONINFORMATION);
        return;
    }
    wchar_t buf[64] = {0};
    GetWindowTextW(edit_plan_delta, buf, 63);
    std::wstring w(buf);
    for (auto& c : w) if (c == L',') c = L'.';
    double delta = _wtof(w.c_str());
    if (!(delta > 0.0) || delta > 1000.0) { show_input_error(tr("ui.informe_a_diferenca_a_detectar_em_da")); return; }
    int pi = (int)SendMessageW(cb_plan_power, CB_GETCURSEL, 0, 0);
    double target = pi == 1 ? 0.90 : (pi == 2 ? 0.95 : 0.80);
    int alpha_idx = (int)SendMessageW(cb_mean_test_alpha, CB_GETCURSEL, 0, 0);
    double alpha = (alpha_idx == 1) ? 0.01 : 0.05;
    auto plan = core::es::plan_replications(last_anova_res, delta, target, alpha);
    if (!plan.ok) { show_input_error(plan.error); return; }
    append_report(plan.report, true);
    set_status(plan.r_needed > 0 ? trw("ui.planejamento") + std::to_wstring(plan.r_needed) + trw("ui.repeticoes_por_tratamento")
                                 : std::wstring(trw("ui.planejamento_mais_de_20_repeticoes_seriam")));
}

void MainWindow::on_run_contrasts() {
    StepScope step(*this, StepKind::Contrasts, [this] { on_run_contrasts(); });
    const auto& res = last_anova_res;
    if (res.treatment_means.size() < 2 || res.df_error <= 0) {
        show_input_error(tr("ui.rode_a_anova_primeiro_os_contrastes_usam"));
        return;
    }
    if (res.design == core::DesignKind::Ancova) {
        MessageBoxW(hwndMain, trw("ui.a_ultima_analise_foi_uma_ancova_as_medias").c_str(),
                    L"DataVance", MB_ICONINFORMATION);
        return;
    }
    if (res.cv_percent_b > 0.0) {
        show_input_error(tr("ui.em_parcelas_subdivididas_as_combinacoes_a"));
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
        if (!parse_contrast_line(line, res.treatment_means, name, coef, err)) errors += tr("ui.linha_2") + std::to_string(n) + " ('" + trim_copy(line) + "'): " + err + ".\n";
        else list.push_back({ name, coef });
    }
    if (list.empty()) {
        show_input_error(errors.empty() ? std::string(tr("ui.escreva_pelo_menos_um_contraste_por")) : errors);
        return;
    }
    int alpha_idx = (int)SendMessageW(cb_mean_test_alpha, CB_GETCURSEL, 0, 0);
    auto cs = core::AnovaEngine::run_contrasts(res, list, alpha_idx == 1 ? 0.01 : 0.05);
    std::string out = tr("ui.analise_de_origem") + res.design_name + "\n\n" + cs.report;
    if (!errors.empty()) out += tr("ui.linhas_ignoradas") + errors;
    append_report(out, true);
    set_status(trw("ui.contrastes_calculados_com_o_residuo_da"));
}

// Table of each example, in the current language
static std::string demo_table(int demo_index) {
    if (demo_index == 9 || demo_index == 10) {
        // 5 hibridos de milho em 4 blocos; covariavel = estande inicial (plantas por parcela, contado antes dos tratamentos agirem)
        static const int x[20] = { 46, 54, 55, 52, 44, 44, 44, 53, 46, 52, 51, 55, 44, 56, 54, 48, 44, 55, 45, 51 };
        static const int y[20] = { 7778, 9117, 8721, 8196, 8564, 8269, 8634, 9258, 7712, 8221, 8568, 8316, 8987, 9899, 9281, 9240, 7996, 8762, 7557, 8556 };
        const char* hib[5] = { "AG 8088", "DKB 390", "P 30F53", "BM 3066", "2B 688" };
        bool blocks = demo_index == 10;
        std::ostringstream oss;
        oss << tr("ui.demo_ancova_5_hibridos_de_milho") << (blocks ? tr("ui.em_4_blocos") : tr("ui.4_repeticoes")) << "\r\n"
            << tr("ui.covariavel_estande_inicial_plantas")
            << (blocks ? tr("ui.hibrido_bloco_estande_produtividade") : tr("ui.hibrido_estande_produtividade"));
        for (int i = 0; i < 20; ++i) {
            oss << hib[i / 4] << "\t";
            if (blocks) oss << (i % 4 + 1) << "\t";
            oss << x[i] << "\t" << y[i] << "\r\n";
        }
        return oss.str();
    }
    if (demo_index == 8) {
        // 5 cultivares de soja em 3 locais, blocos ao acaso com 4 blocos em cada local
        static const double v[60] = { 54.5, 56.7, 53.3, 54.5, 61.5, 56.5, 57.5, 56.4, 60.3, 59.7, 62.3, 58.1, 56.1, 56.2, 55.6, 56.2, 58.8, 55, 59.7, 58, 51.2, 50, 51.6, 49.5, 57.1, 54, 57.6, 56.8, 49.7, 48.1, 50.8, 51.2, 60.3, 57.4, 58.7, 56.9, 51.2, 48.3, 49.5, 51.2, 62.3, 57.2, 59.2, 61.4, 61.1, 61.4, 59.9, 59.7, 62.6, 62.4, 65.6, 62.7, 62.4, 58.6, 60.1, 57.9, 67, 64.3, 65.2, 64.8 };
        const char* loc[3] = { "Rio Verde", "Jatai", "Montividiu" };
        const char* cult[5] = { "BRS 7280", "M 8372", "TMG 2381", "NS 7901", "Olimpo" };
        std::ostringstream oss;
        oss << tr("ui.demo_analise_conjunta_5_cultivares_em_3")
            << tr("ui.produtividade_de_soja_sc_ha_mesmos")
            << tr("ui.local_cultivar_bloco_produtividade");
        int idx = 0;
        for (int l = 0; l < 3; ++l)
            for (int i = 0; i < 5; ++i)
                for (int k = 0; k < 4; ++k)
                    oss << loc[l] << "\t" << cult[i] << "\t" << (k + 1) << "\t" << format_value(v[idx++]) << "\r\n";
        return oss.str();
    }
    if (demo_index == 7) {
        // Altura de plantas (cm) em 3 adubacoes, medida nas mesmas parcelas aos 0, 15, 30, 45 e 60 dias; 4 blocos
        static const double v[60] = { 9.6, 9.7, 7.1, 12.2, 15.2, 13, 13.8, 17.9, 22.3, 17.4, 18.6, 24, 25.4, 23.2, 24.4, 27.7, 33.1, 28.8, 30.6, 32.1, 9.1, 10.1, 7.6, 10.5, 16.8, 18.1, 15.3, 20.5, 22.4, 23.4, 22.7, 27, 27.1, 28.7, 30.2, 34.3, 32.3, 33.2, 37.3, 40.5, 8.7, 9.4, 9.1, 11.6, 15.7, 18.9, 20.2, 20.2, 23.9, 28.7, 27.6, 26.9, 31, 35.6, 34, 35.1, 40, 39.7, 40.8, 42.5 };
        const std::string trt[3] = { tr("ui.controle"), tr("ui.organico"), tr("ui.mineral") };
        const char* dias[5] = { "0", "15", "30", "45", "60" };
        std::ostringstream oss;
        oss << tr("ui.demo_parcelas_subdivididas_no_tempo_em")
            << tr("ui.altura_de_plantas_cm_em_3_adubacoes")
            << tr("ui.adubacao_dias_bloco_altura");
        int idx = 0;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 5; ++j)
                for (int l = 0; l < 4; ++l)
                    oss << trt[i] << "\t" << dias[j] << "\t" << (l + 1) << "\t" << format_value(v[idx++]) << "\r\n";
        return oss.str();
    }
    if (demo_index == 6) {
        // Fonte de N (2) x Dose (3) + testemunha sem adubo, 4 blocos
        static const double v[24] = { 36.7, 37.3, 38.4, 35.9, 42.8, 41.1, 43.9, 43.6, 46.5, 45.0, 45.1, 45.1, 38.4, 40.0, 37.5, 39.2, 46.2, 46.1, 44.6, 48.2, 48.7, 48.6, 48.5, 48.4 };
        static const double ad[4] = { 25.6, 26.2, 27.9, 26.4 };
        const std::string fonte[2] = { tr("ui.ureia"), tr("ui.sulfato") };
        const char* dose[3] = { "50", "100", "150" };
        std::ostringstream oss;
        oss << tr("ui.demo_fatorial_2_x_3_tratamento_adicional")
            << tr("ui.fonte_de_n_ureia_sulfato_x_dose_50_100")
            << tr("ui.fonte_dose_bloco_valor");
        int idx = 0;
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 3; ++j)
                for (int l = 0; l < 4; ++l)
                    oss << fonte[i] << "\t" << dose[j] << "\t" << (l + 1) << "\t" << format_value(v[idx++]) << "\r\n";
        for (int l = 0; l < 4; ++l) oss << tr("ui.testemunha_0") << (l + 1) << "\t" << format_value(ad[l]) << "\r\n";
        return oss.str();
    }
    if (demo_index == 5) {
        // Fatorial triplo em blocos: Adubo (2) x Dose (3, numerica) x Cultivar (2), 3 blocos
        static const double v[36] = {
            20.9, 23.1, 23.2, 23.0, 23.1, 23.7, 27.4, 28.8, 26.2, 27.3, 29.9, 29.2, 30.4, 30.7, 29.2, 30.3, 33.6, 30.5,
            24.3, 24.8, 25.4, 26.6, 27.0, 26.7, 32.2, 33.4, 33.3, 33.7, 32.7, 34.4, 34.7, 36.6, 35.0, 37.5, 37.6, 38.0 };
        const std::string adubo[2] = { tr("ui.sem"), tr("ui.com") };
        const char* dose[3] = { "0", "50", "100" };
        const char* cult[2] = { "C1", "C2" };
        std::ostringstream oss;
        oss << tr("ui.demo_fatorial_triplo_2_x_3_x_2_em_blocos")
            << tr("ui.adubo_organico_sem_com_x_dose_de_n_0_50")
            << tr("ui.adubo_dose_cultivar_bloco_valor");
        int idx = 0;
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 3; ++j)
                for (int k = 0; k < 2; ++k)
                    for (int l = 0; l < 3; ++l)
                        oss << adubo[i] << "\t" << dose[j] << "\t" << cult[k] << "\t" << (l + 1) << "\t" << format_value(v[idx++]) << "\r\n";
        return oss.str();
    }
    auto demos = data::DemoDataRepo::get_all_demos();
    if (demo_index < 0 || demo_index >= (int)demos.size()) return "";
    const auto& d = demos[demo_index];

    std::ostringstream oss;
    oss << "# " << d.title << "\r\n# " << d.description << "\r\n";
    const auto& v = d.values;
    if (d.design_type == "DIC") {
        oss << tr("ui.trat_valor");
        for (int i = 0; i < d.k_treatments; ++i)
            for (int r = 0; r < d.r_replicates; ++r)
                oss << "T" << (i + 1) << "\t" << format_value(v[i * d.r_replicates + r]) << "\r\n";
    } else if (d.design_type == "DBC") {
        oss << tr("ui.trat_bloco_valor");
        for (int i = 0; i < d.k_treatments; ++i)
            for (int b = 0; b < d.b_blocks; ++b)
                oss << "T" << (i + 1) << "\t" << (b + 1) << "\t" << format_value(v[i * d.b_blocks + b]) << "\r\n";
    } else if (d.design_type == "DQL") {
        int t = d.k_treatments;
        oss << tr("ui.linha_coluna_trat_valor");
        for (int r = 0; r < t; ++r)
            for (int c = 0; c < t; ++c)
                oss << (r + 1) << "\t" << (c + 1) << "\tT" << ((r + c) % t + 1) << "\t" << format_value(v[r * t + c]) << "\r\n";
    } else if (d.design_type == "FATORIAL") {
        int a = d.levels_a, b = d.levels_b, r = d.r_replicates;
        oss << tr("ui.a_b_rep_valor_2");
        int idx = 0;
        for (int i = 0; i < a; ++i)
            for (int j = 0; j < b; ++j)
                for (int k = 0; k < r; ++k)
                    oss << "A" << (i + 1) << "\tB" << (j + 1) << "\t" << (k + 1) << "\t" << format_value(v[idx++]) << "\r\n";
    } else { // PARCELAS
        int a = d.levels_a, b = d.levels_b, r = d.b_blocks;
        oss << tr("ui.parcela_subparcela_bloco_valor_2");
        int idx = 0;
        for (int i = 0; i < a; ++i)
            for (int j = 0; j < b; ++j)
                for (int k = 0; k < r; ++k)
                    oss << "A" << (i + 1) << "\tB" << (j + 1) << "\t" << (k + 1) << "\t" << format_value(v[idx++]) << "\r\n";
    }
    return oss.str();
}

std::wstring MainWindow::sample_text(SampleKind kind, int index) const {
    if (kind == SampleKind::Demo) return string_utils::utf8_to_wide(demo_table(index));
    const auto& T = manual::topics();
    if (kind != SampleKind::Manual || index < 0 || index >= (int)T.size()) return L"";
    std::wstring text;
    for (wchar_t ch : manual::widen(T[index].example)) { if (ch == L'\n') text += L'\r'; text += ch; }
    return text;
}

void MainWindow::on_load_demo(int demo_index) {
    auto demos = data::DemoDataRepo::get_all_demos();
    if (demo_index < 0 || demo_index > 10) return;
    load_sample(SampleKind::Demo, demo_index);

    int design_sel = 0;
    std::wstring status;
    if (demo_index >= (int)demos.size()) {       // larger examples: the design is given by the columns
        switch (demo_index) {
            case 5: design_sel = 7; status = trw("ui.exemplo_carregado_fatorial_triplo_2_x_3_x"); break;
            case 6: design_sel = 9; status = trw("ui.exemplo_carregado_fatorial_2_x_3"); break;
            case 7: design_sel = 11; status = trw("ui.exemplo_carregado_parcelas_subdivididas"); break;
            case 8: design_sel = 13; status = trw("ui.exemplo_carregado_analise_conjunta_de_3"); break;
            default: design_sel = demo_index == 10 ? 15 : 14; status = trw("ui.exemplo_carregado_ancova_com_estande_como"); break;
        }
    } else {
        const auto& d = demos[demo_index];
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

        if (d.design_type == "DBC") design_sel = 1;
        else if (d.design_type == "DQL") design_sel = 2;
        else if (d.design_type == "FATORIAL") design_sel = 3;
        else if (d.design_type == "PARCELAS") design_sel = 5;
        status = trw("ui.exemplo_carregado") + string_utils::utf8_to_wide(d.title) + L" (" + std::to_wstring(d.values.size()) + trw("ui.valores_2");
    }
    SendMessageW(cb_design_type, CB_SETCURSEL, design_sel, 0);
    update_design_labels();

    active_rio_dataset = data::rio::RioDataset();
    active_dataset = data::DataMatrix();
    update_rio_status_ui();
    update_data_summary();

    set_status(status);
}

// =============================================================
// ANOVA
// =============================================================

void MainWindow::on_run_anova() {
    StepScope step(*this, StepKind::Anova, [this] { on_run_anova(); });
    InputTable t = read_input_table(edit_data_input);
    if (t.rows() == 0) {
        show_input_error(tr("ui.nao_ha_dados_para_analisar_cole_ou_digite"));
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
    std::string note, response, joint_header, joint_tail, rm_section;
    std::function<core::AnovaResult(const ValueMap&)> runner;   // same design on a transformed response
    const ValueMap identity = [](double v) { return v; };

    if (design_idx >= 14) { // ANCOVA DIC (14) / DBC (15)
        bool blocks = design_idx == 15;
        if (!t.is_long()) {
            show_input_error(std::string(tr("ui.para_a_ancova_informe_as_colunas_trat")) + (blocks ? tr("ui.bloco_4") : "") +
                             tr("ui.covariavel_e_resposta_formato_longo_com"));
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
            show_input_error(tr("ui.a_ancova_precisa_de_duas_colunas"));
            return;
        }
        int cx = nums[0];
        for (int c : nums) {
            std::string nm = normalize_name(t.name(c));
            if (nm.rfind("cov", 0) == 0 || nm.find("estande") != std::string::npos || nm.find("inicial") != std::string::npos || nm.find("initial") != std::string::npos ||
                nm.find("densidad") != std::string::npos || (nm.find("stand") != std::string::npos && nm.find("standard") == std::string::npos) || nm == "x") { cx = c; break; }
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
        std::string report = tr("ui.leitura_dos_dados_tratamentos_em") + t.name(L.col[Role::Trt]) + "'" +
                             (blocks ? tr("ui.blocos_em_2") + t.name(L.col[Role::Blk]) + "'" : std::string()) + tr("ui.covariavel") + t.name(cx) +
                             tr("ui.resposta") + t.name(cy) + "'.\n";
        if (nums.size() > 2) report += tr("ui.outras_colunas_numericas_ignoradas_a");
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
        set_status(trw("ui.ancova_concluida_medias_ajustadas_para") + string_utils::utf8_to_wide(t.name(cx)) + L".");
        return;
    }

    if (design_idx == 0) { // DIC
        Groups g = build_groups(t, f_trats, f_reps);
        if (!g.error.empty()) { show_input_error(g.error); return; }
        if (g.data.size() < 2) { show_input_error(tr("ui.o_dic_precisa_de_pelo_menos_2_tratamentos")); return; }
        size_t n_total = 0;
        bool balanced = true;
        for (const auto& grp : g.data) { n_total += grp.size(); if (grp.size() != g.data[0].size()) balanced = false; }
        if (n_total <= g.data.size()) { show_input_error(tr("ui.sao_necessarias_repeticoes_o_numero_de")); return; }
        response = g.response;
        note = g.note + fmt_count((int)g.data.size(), "tratamento", tr("ui.tratamentos_4")) + ", " + std::to_string(n_total) + tr("ui.observacoes") +
               (balanced ? " (" + fmt_count((int)g.data[0].size(), tr("ui.repeticao"), tr("ui.repeticoes_3")) + tr("ui.cada") : tr("ui.numero_de_repeticoes_diferente_entre"));
        runner = [g](const ValueMap& f) { auto d = g.data; map_values(d, f); return core::AnovaEngine::run_crd(d, g.names); };
        res = runner(identity);
        set_int_field(edit_anova_trats, (int)g.data.size());
        if (balanced) set_int_field(edit_anova_reps, (int)g.data[0].size());
    } else if (design_idx == 1) { // DBC
        TwoWay w = build_two_way(t, f_trats, f_blocks > 0 ? f_blocks : f_reps);
        if (!w.error.empty()) { show_input_error(w.error); return; }
        if (w.data.size() < 2 || w.data[0].size() < 2) { show_input_error(tr("ui.o_dbc_precisa_de_pelo_menos_2_tratamentos")); return; }
        response = w.response;
        note = w.note + fmt_count((int)w.data.size(), "tratamento", tr("ui.tratamentos_4")) + tr("ui.em_2") + fmt_count((int)w.data[0].size(), tr("ui.bloco_5"), tr("ui.blocos_3")) + ".\n";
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
                show_input_error(tr("ui.no_quadrado_latino_o_numero_de_linhas") + std::to_string(fr.levels.size()) + tr("ui.linhas") + std::to_string(fc.levels.size()) +
                                 tr("ui.colunas") + std::to_string(n) + tr("ui.tratamentos_5"));
                return;
            }
            dql.assign(n, std::vector<double>(n, kNaN));
            latin.assign(n, std::vector<int>(n, -1));
            for (int r = 0; r < t.rows(); ++r) {
                if (fr.idx[r] < 0 || fc.idx[r] < 0 || ft.idx[r] < 0) continue;
                if (latin[fr.idx[r]][fc.idx[r]] >= 0) {
                    show_input_error(tr("ui.a_celula_linha") + fr.levels[fr.idx[r]] + tr("ui.coluna_3") + fc.levels[fc.idx[r]] + tr("ui.aparece_mais_de_uma_vez"));
                    return;
                }
                dql[fr.idx[r]][fc.idx[r]] = t.val(r, L.response);
                latin[fr.idx[r]][fc.idx[r]] = ft.idx[r];
            }
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j)
                    if (latin[i][j] < 0) {
                        show_input_error(tr("ui.falta_a_linha") + fr.levels[i] + tr("ui.coluna_3") + fc.levels[j] + tr("ui.na_tabela_mesmo_para_uma_parcela_perdida"));
                        return;
                    }
            trt_names = ft.levels;
            note = L.note + tr("ui.formato_longo_linhas_em") + t.name(L.col[Role::Row]) + tr("ui.colunas_em") + t.name(L.col[Role::Col]) +
                   tr("ui.tratamentos_em") + t.name(L.col[Role::Trt]) + tr("ui.quadrado") + std::to_string(n) + " x " + std::to_string(n) + ".\n";
        } else {
            std::vector<int> num = t.response_cols();
            std::vector<double> vals;
            if (num.size() == 1) for (int r = 0; r < t.rows(); ++r) vals.push_back(t.val(r, num[0]));
            else for (int r = 0; r < t.rows(); ++r) for (int c : num) vals.push_back(t.val(r, c));
            int n = (int)std::lround(std::sqrt((double)vals.size()));
            if (n < 3 || n * n != (int)vals.size()) {
                show_input_error(tr("ui.para_o_quadrado_latino_informe_as_colunas") + std::to_string(vals.size()) + tr("ui.valores_sem_a_identificacao_dos"));
                return;
            }
            dql.assign(n, std::vector<double>(n));
            latin.assign(n, std::vector<int>(n));
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j) { dql[i][j] = vals[i * n + j]; latin[i][j] = (i + j) % n; }
            note = tr("ui.atencao_os_dados_nao_identificam_os");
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
        auto ja = core::AnovaEngine::run_joint(w.data, by_block, w.loc_names, w.trt_names);
        if (!ja.error.empty()) { show_input_error(ja.error); return; }
        response = w.response;
        note = w.note;
        joint_header = ja.header_report;
        std::ostringstream o;
        o << tr("ui.locais_aleatorios_amostra_de_ambientes_f")
          << std::fixed << std::setprecision(4) << ja.f_trt_random << ", p = "
          << (ja.p_trt_random < 0.0001 ? std::string("< 0.0001") : format_value(ja.p_trt_random)) << ".\n"
          << tr("ui.o_quadro_acima_trata_os_locais_como_fixos");
        joint_tail = o.str();
        res = ja.joint;
    } else if (design_idx >= 10) { // Parcelas subdivididas no tempo DIC (10) / DBC (11)
        bool by_block = design_idx == 11;
        ThreeWay w = build_crossed(t, by_block, f_trats, f_blocks, f_reps, tr("ui.tratamento_2"), tr("ui.tempo"));
        if (!w.error.empty()) { show_input_error(w.error); return; }
        int a = (int)w.data.size(), b = (int)w.data[0].size(), r = (int)w.data[0][0].size();
        if (a < 2 || b < 2 || r < 2) {
            show_input_error(tr("ui.sao_necessarios_pelo_menos_2_tratamentos") + std::string(by_block ? tr("ui.blocos_4") : tr("ui.repeticoes_5")));
            return;
        }
        if (w.n_missing > 0) {
            show_input_error(tr("ui.ha") + fmt_count(w.n_missing, tr("ui.valor_faltando"), tr("ui.valores_faltando")) +
                             tr("ui.parcelas_subdivididas_no_tempo_exigem"));
            return;
        }
        response = w.response;
        note = w.note;
        res = core::AnovaEngine::run_split_plot_time(w.data, by_block, w.a_label, w.b_label, w.a_names, w.b_names);
        // Multivariate tests, polynomial contrasts in time and the profile chart
        auto rmr = core::rm::analyze(w.data, by_block, w.a_names, w.b_names, w.a_label, w.b_label, alpha);
        if (rmr.ok) {
            rm_section = rmr.report;
            ScatterSpec ps;
            const std::string& resp = w.response;
            ps.title = tr("ui.perfis_no_tempo") + (resp.empty() ? std::string(tr("ui.medias")) : resp) + tr("ui.por") + w.a_label;
            ps.x_label = w.b_label;
            ps.y_label = (resp.empty() ? std::string(tr("ui.default_ylabel")) : resp) + tr("ui.erro_padrao");
            ps.note = tr("ui.barras_erro_padrao_da_media_das") + std::string(by_block ? tr("ui.parcelas_blocos") : tr("ui.repeticoes_6")) + tr("ui.em_cada_tempo");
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
        response = w.response;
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
            show_input_error(tr("ui.o_fatorial_triplo_precisa_de_pelo_menos_2"));
            return;
        }
        response = w.response;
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
                                   split ? tr("ui.parcela_a") : tr("ui.fator_a"), split ? tr("ui.subparcela_b") : tr("ui.fator_b_2"));
        if (!w.error.empty()) { show_input_error(w.error); return; }
        int a = (int)w.data.size(), b = (int)w.data[0].size(), r = (int)w.data[0][0].size();
        if (a < 2 || b < 2 || r < 2) {
            show_input_error(tr("ui.sao_necessarios_pelo_menos_2_niveis_de"));
            return;
        }
        response = w.response;
        note = w.note;
        if (split && w.n_missing > 0) {
            show_input_error(tr("ui.ha") + fmt_count(w.n_missing, tr("ui.parcela_sem_valor"), tr("ui.parcelas_sem_valor")) +
                             tr("ui.a_estimacao_de_parcelas_perdidas_ainda"));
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
        show_input_error(tr("ui.nao_foi_possivel_calcular_a_anova_com"));
        return;
    }

    std::string report = data_section(note) + joint_header + core::AnovaEngine::format_datavance_report(res, rm_section) + joint_tail;
    // Bar chart: the Y axis takes the name of the response column (unless the user typed another label)
    {
        if (!response.empty() && edit_bar_ylabel) {
            std::wstring resp = string_utils::utf8_to_wide(response);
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
            std::string rs = regression_on_levels(res.treatment_means, res.ms_error, res.df_error, alpha, tr("ui.tratamentos_2"), &chart_reg);
            if (!rs.empty()) {
                report += "\n" + rs;
                if (res.n_missing > 0) report += tr("ui.com_parcelas_perdidas_a_regressao_usa_as");
                report += tr("ui.nota_com_tratamentos_quantitativos_doses");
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

        report += tr("ui.comparacao_de_medias_dos_fatores");
        if (inter_sig) {
            std::ostringstream pq;
            if (inter->p_value < 0.0001) pq << "< 0.0001"; else pq << std::fixed << std::setprecision(4) << inter->p_value;
            report += tr("ui.a_interacao_foi_significativa_p") + std::string(inter->p_value < 0.0001 ? "" : "= ") + pq.str() + tr("ui.as_medias_dos_fatores_isolados_devem_ser");
        }
        // Factor names as shown in the ANOVA table
        std::string fa = tr("ui.fator_a"), fb = tr("ui.fator_b_2");
        int n_factor = 0;
        for (const auto& row : res.table) {
            if (!row.has_f || row.kind != core::RowKind::Factor) continue;
            if (n_factor == 0) fa = row.source; else if (n_factor == 1) fb = row.source;
            ++n_factor;
        }
        report += run_means_on(mt, res, res.factor_a_means, ms_a, df_a, alpha,
                               tr("ui.medias_de") + fa + (split ? tr("ui.testadas_com_o_erro_a") : ""));
        report += run_means_on(mt, res, res.factor_b_means, res.ms_error, res.df_error, alpha,
                               tr("ui.medias_de") + fb + (split ? tr("ui.testadas_com_o_erro_b") : ""));

        if (inter_sig && res.levels_a > 0 && res.levels_b > 0 &&
            (int)res.treatment_means.size() == res.levels_a * res.levels_b) {
            // Desdobramento: B within each level of A, and A within each level of B (same residual)
            for (int i = 0; i < res.levels_a; ++i) {
                std::vector<core::TreatmentMean> cells;
                for (int j = 0; j < res.levels_b; ++j) cells.push_back(res.treatment_means[i * res.levels_b + j]);
                std::string lvl = i < (int)res.names_a.size() ? res.names_a[i] : ("A" + std::to_string(i + 1));
                report += run_means_on(mt, res, cells, res.ms_error, res.df_error, alpha, tr("ui.desdobramento") + fb + tr("ui.dentro_de") + lvl);
            }
            for (int j = 0; j < res.levels_b; ++j) {
                std::vector<core::TreatmentMean> cells;
                for (int i = 0; i < res.levels_a; ++i) cells.push_back(res.treatment_means[i * res.levels_b + j]);
                std::string lvl = j < (int)res.names_b.size() ? res.names_b[j] : ("B" + std::to_string(j + 1));
                report += run_means_on(mt, res, cells, ms_comb, df_comb, alpha, tr("ui.desdobramento") + fa + tr("ui.dentro_de") + lvl +
                                       (split ? tr("ui.erro_combinado_gl_de_satterthwaite") + std::to_string(df_comb) + ")" : ""));
            }
            if (split) {
                std::ostringstream o;
                o << std::fixed << std::setprecision(4) << ms_comb;
                report += "\n" + fb + tr("ui.dentro_de_cada") + fa + tr("ui.usa_o_erro_b") + fa + tr("ui.dentro_de_cada") + fb + tr("ui.usa_o_erro_combinado_qm_qm_erro_a") + std::to_string(res.levels_b) + tr("ui.1_qm_erro_b") +
                          std::to_string(res.levels_b) + " = " + o.str() + tr("ui.com_gl_de_satterthwaite") + std::to_string(df_comb) + ".\n";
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
                                                      fa + (split ? tr("ui.erro_a") : ""), &chart_reg);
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
                        rs += regression_on_levels(cells, res.ms_error, res.df_error, alpha, fb + tr("ui.dentro_de") + lvl);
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
                        rs += regression_on_levels(cells, ms_comb, df_comb, alpha, fa + tr("ui.dentro_de") + lvl + (split ? tr("ui.erro_combinado") : ""));
                    }
                }
            }
            if (!rs.empty()) report += tr("ui.regressao_nos_fatores_quantitativos") + rs;
            if (!rs.empty() && res.n_missing > 0)
                report += tr("ui.com_parcelas_perdidas_a_regressao_usa_as");
        }
    }

    if (res.has_additional) {
        const core::AnovaRow* cr = nullptr;
        for (const auto& row : res.table) if (row.kind == core::RowKind::Contrast) cr = &row;
        double mf = 0.0;
        int nf = 0;
        for (const auto& tm : res.treatment_means) { mf += tm.sum; nf += tm.n; }
        mf = nf > 0 ? mf / nf : 0.0;
        std::ostringstream o;
        o << tr("ui.contraste_fatorial_vs_tratamento");
        o << tr("ui.media_do_fatorial") << std::fixed << std::setprecision(4) << mf << tr("ui.media_de") << res.additional_mean.label
          << "' = " << res.additional_mean.mean << tr("ui.diferenca") << (mf - res.additional_mean.mean) << "\n";
        if (cr) {
            o << "F = " << std::setprecision(4) << cr->f_calc << "   p = " << (cr->p_value < 0.0001 ? std::string("< 0.0001") : format_value(cr->p_value))
              << (cr->p_value < alpha ? tr("ui.o_fatorial_difere_do_tratamento_adicional")
                                      : tr("ui.o_fatorial_nao_difere_do_tratamento"));
        }
        report += o.str();
        // Each factorial combination against the additional treatment (Dunnett)
        core::AnovaResult tmp = res;
        tmp.treatment_means.push_back(res.additional_mean);
        auto dn = core::MeanTestEngine::run_test(core::MeanTestType::Dunnett, tmp, alpha, (int)tmp.treatment_means.size() - 1);
        std::string bar(64, '-');
        report += "\n" + bar + tr("ui.cada_combinacao_do_fatorial_vs") + res.additional_mean.label + tr("ui.teste_de_dunnett") + bar + "\n" +
                  dn.formatted_output;
    }

    // The regression chart shows the treatment means and the suggested model
    if (chart_reg.ok && chart_reg.suggested_degree > 0) {
        bool balanced = std::all_of(chart_reg.n.begin(), chart_reg.n.end(), [&](int v) { return v == chart_reg.n[0]; });
        if (balanced) {
            last_x_data = chart_reg.levels;
            last_y_data = chart_reg.means;
            last_reg_res = core::RegressionEngine::fit_polynomial(chart_reg.levels, chart_reg.means, chart_reg.suggested_degree);
            report += tr("ui.o_grafico_curva_de_regressao_secao") + chart_reg.title +
                      tr("ui.e_o_modelo_indicado");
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
    set_status(trw("ui.anova_concluida") + string_utils::utf8_to_wide(res.design_name));
}

void MainWindow::on_run_mean_test() {
    StepScope step(*this, StepKind::MeanTest, [this] { on_run_mean_test(); });
    if (last_anova_res.treatment_means.empty()) {
        MessageBoxW(hwndMain, trw("ui.execute_primeiro_a_anova_secao").c_str(), L"DataVance", MB_ICONINFORMATION);
        return;
    }
    if (last_anova_res.design == core::DesignKind::Ancova) {
        MessageBoxW(hwndMain, trw("ui.a_ultima_analise_foi_uma_ancova_as_medias").c_str(),
                    L"DataVance", MB_ICONINFORMATION);
        return;
    }

    int test_idx = (int)SendMessageW(cb_mean_test_type, CB_GETCURSEL, 0, 0);
    int alpha_idx = (int)SendMessageW(cb_mean_test_alpha, CB_GETCURSEL, 0, 0);
    double alpha = (alpha_idx == 1) ? 0.01 : 0.05;

    int k = (int)last_anova_res.treatment_means.size();
    int control_idx = read_int_field(edit_control_index) - 1;
    if (mean_test_from_combo(test_idx) == core::MeanTestType::Dunnett && (control_idx < 0 || control_idx >= k)) {
        MessageBoxW(hwndMain, (trw("ui.o_tratamento_controle_deve_ser_um_numero") + std::to_wstring(k) + L".").c_str(), L"DataVance", MB_ICONWARNING);
        return;
    }
    if (control_idx < 0) control_idx = 0;

    auto test_res = core::MeanTestEngine::run_test(mean_test_from_combo(test_idx), last_anova_res, alpha, control_idx);
    std::string warn;
    if (test_res.test_type == core::MeanTestType::GamesHowell && (last_anova_res.blocks || last_anova_res.design == core::DesignKind::LatinSquare))
        warn = tr("ui.atencao_o_games_howell_usa_a_variancia_de") + last_anova_res.design_name + tr("ui.nao_e_dic");
    append_report("\n" + warn + test_res.formatted_output, false);

    active_chart_type = ChartType::MeansBarChart;
    if (cb_chart_type) SendMessageW(cb_chart_type, CB_SETCURSEL, 0, 0);
    update_chart_info();
    InvalidateRect(hwndChartPanel, NULL, TRUE);
    set_status(trw("ui.comparacao_de_medias_concluida"));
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
        if (num.size() > 2) note += tr("ui.outras_colunas_numericas_foram_ignoradas");
        note += "\n";
    } else if (num.size() == 1) {
        xname = tr("ui.ordem_2"); yname = t.name(num[0]);
        int i = 0;
        for (int r = 0; r < t.rows(); ++r) {
            ++i;
            double vy = t.val(r, num[0]);
            if (std::isnan(vy)) { ++dropped; continue; }
            x.push_back((double)i); y.push_back(vy);
        }
        note = tr("ui.apenas_uma_coluna_numerica_x_ordem_das");
    } else {
        return false;
    }
    if (dropped > 0) note += fmt_count(dropped, tr("ui.linha_com_valor_ausente_foi_ignorada"), tr("ui.linhas_com_valor_ausente_foram_ignoradas")) + ".\n";
    return true;
}

void MainWindow::on_run_regression() {
    StepScope step(*this, StepKind::Regression, [this] { on_run_regression(); });
    InputTable t = read_input_table(edit_data_input);
    std::vector<double> x, y;
    std::string note, xname, yname;
    if (!read_xy(t, x, y, note, xname, yname)) {
        show_input_error(tr("ui.nao_ha_colunas_numericas_para_a_regressao"));
        return;
    }
    int model_idx = (int)SendMessageW(cb_reg_degree, CB_GETCURSEL, 0, 0);
    if (model_idx >= 4) {                                  // nonlinear models / comparison
        core::RegressionResult reg;
        std::string report;
        if (model_idx == 9) {
            auto cmp = core::nl::compare_all(x, y);
            if (cmp.best < 0) { show_input_error(tr("ui.nenhum_modelo_pode_ser_ajustado_a_estes") + cmp.report); return; }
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
        set_status(trw("ui.modelo") + string_utils::utf8_to_wide(reg.model_name) + trw("ui.ajustado"));
        return;
    }
    int deg = model_idx + 1;
    if ((int)x.size() < deg + 2) {
        show_input_error(tr("ui.observacoes_insuficientes_um_polinomio_de") + std::to_string(deg) + tr("ui.precisa_de_pelo_menos") +
                         std::to_string(deg + 2) + tr("ui.pares_x_y_completos"));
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
    set_status(trw("ui.regressao_polinomial_de_grau") + std::to_wstring(deg) + trw("ui.ajustada"));
}

void MainWindow::on_run_correlation() {
    StepScope step(*this, StepKind::Correlation, [this] { on_run_correlation(); });
    InputTable t = read_input_table(edit_data_input);
    std::vector<double> x, y;
    std::string note, xname, yname;
    if (!read_xy(t, x, y, note, xname, yname)) {
        show_input_error(tr("ui.nao_ha_colunas_numericas_para_a"));
        return;
    }
    if (x.size() < 3) { show_input_error(tr("ui.a_correlacao_precisa_de_pelo_menos_3")); return; }

    double r, tc, p, r5, r1;
    core::RegressionEngine::compute_correlation(x, y, r, tc, p, r5, r1);
    std::ostringstream oss;
    std::string bar(64, '-');
    oss << bar << "\n" << tr("ui.correlacao_linear_de_pearson") << bar << "\n";
    oss << tr("ui.variaveis") << xname << tr("ui.e") << yname << "   (n = " << x.size() << tr("ui.pares");
    oss << tr("ui.r_de_pearson") << std::fixed << std::setprecision(4) << r << "\n";
    oss << "r2             = " << std::fixed << std::setprecision(4) << r * r << "\n";
    oss << tr("ui.t_calculado") << std::fixed << std::setprecision(4) << tc << tr("ui.gl") << (x.size() - 2) << ")\n";
    oss << tr("ui.p_valor") << (p < 0.0001 ? std::string("< 0.0001") : format_value(std::round(p * 1e5) / 1e5)) << "\n";
    oss << tr("ui.r_critico_5") << std::fixed << std::setprecision(4) << r5 << "\n";
    oss << tr("ui.r_critico_1") << std::fixed << std::setprecision(4) << r1 << "\n\n";
    oss << tr("ui.conclusao") << (p < 0.05 ? tr("ui.a_correlacao_e_significativa_p_0_05_h0")
                                       : tr("ui.nao_ha_evidencia_de_correlacao_linear_p_0"));
    oss << tr("ui.nota_r_mede_apenas_associacao_linear_e");
    append_report(data_section(note) + oss.str(), true);
    set_status(trw("ui.correlacao_de_pearson_calculada"));
}

// =============================================================
// Nonparametric tests
// =============================================================

void MainWindow::on_run_nonparametric() {
    StepScope step(*this, StepKind::NonParametric, [this] { on_run_nonparametric(); });
    InputTable t = read_input_table(edit_data_input);
    if (t.rows() == 0) { show_input_error(tr("ui.nao_ha_dados_para_analisar")); return; }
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
                show_input_error(tr("ui.o_teste_de_mann_whitney_compara") + std::to_string(g.data.size()) +
                                 tr("ui.para_3_ou_mais_grupos_use_kruskal_wallis"));
                return;
            }
            res = core::NonParametricEngine::run_mann_whitney(g.data[0], g.data[1], g.names[0], g.names[1]);
        } else {
            if (g.data.size() < 2) { show_input_error(tr("ui.sao_necessarios_pelo_menos_2_grupos")); return; }
            res = (np_idx == 0) ? core::NonParametricEngine::run_kruskal_wallis(g.data, g.names)
                                : core::NonParametricEngine::run_bartlett(g.data, g.names);
        }
    } else { // Friedman, Cochran Q: treatments x blocks
        TwoWay w = build_two_way(t, k_hint, 0);
        if (!w.error.empty()) { show_input_error(w.error); return; }
        if (w.n_missing > 0) {
            show_input_error(tr("ui.ha") + fmt_count(w.n_missing, tr("ui.celula_sem_valor"), tr("ui.celulas_sem_valor")) +
                             tr("ui.na_tabela_tratamentos_x_blocos_este_teste"));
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
                        show_input_error(tr("ui.o_teste_q_de_cochran_exige_respostas") + format_value(v) + ".");
                        return;
                    }
                    bin[i][j] = (int)v;
                }
            res = core::NonParametricEngine::run_cochran(bin, w.trt_names);
        }
    }

    append_report(data_section(note) + res.formatted_report, true);
    set_status(trw("ui.teste_concluido") + string_utils::utf8_to_wide(res.test_name));
}

// =============================================================
// Descriptive statistics and normality (one variable per numeric column)
// =============================================================

void MainWindow::on_run_descriptive_normality(int which) {
    StepScope step(*this, StepKind::Descriptive, [this, which] { on_run_descriptive_normality(which); });
    InputTable t = read_input_table(edit_data_input);
    std::vector<int> cols = t.response_cols();
    if (cols.empty()) { show_input_error(tr("ui.nao_ha_colunas_numericas_para_analisar")); return; }

    std::string report;
    if (t.is_long() && which != 0) {
        report += tr("ui.nota_os_testes_de_normalidade_abaixo_usam");
    }
    for (int c : cols) {
        int missing = 0;
        std::vector<double> v = column_values(t, c, &missing);
        std::string name = t.name(c);
        if (v.size() < 3) { report += tr("ui.variavel") + name + tr("ui.menos_de_3_valores_validos"); continue; }
        if (missing > 0) report += tr("ui.variavel") + name + "': " + fmt_count(missing, tr("ui.valor_ausente_ignorado"), tr("ui.valores_ausentes_ignorados")) + ".\n";
        if (which == 0) report += core::DescriptiveEngine::compute(v, name).formatted_report + "\n\n";
        if (which == 1) report += tr("ui.variavel_2") + name + "\n" + core::NormalityEngine::run_shapiro_wilk(v).formatted_report + "\n\n";
        if (which == 2) report += tr("ui.variavel_2") + name + "\n" + core::NormalityEngine::run_kolmogorov_smirnov(v).formatted_report + "\n\n";
    }
    append_report(report, true);
    set_status(which == 0 ? trw("ui.estatistica_descritiva_calculada") : (which == 1 ? trw("ui.teste_de_shapiro_wilk_concluido") : trw("ui.teste_de_lilliefors_concluido")));
}

// =============================================================
// PCA
// =============================================================

void MainWindow::on_run_multivariate() {
    StepScope step(*this, StepKind::Multivariate, [this] { on_run_multivariate(); });
    InputTable t = read_input_table(edit_data_input);
    NumericBlock nb = numeric_block(t);
    if (nb.cols.size() < 2) {
        show_input_error(tr("ui.a_pca_precisa_de_pelo_menos_2_variaveis"));
        return;
    }
    if (nb.rows.size() < 3) {
        show_input_error(tr("ui.a_pca_precisa_de_pelo_menos_3_observacoes"));
        return;
    }
    std::string note = fmt_count((int)nb.cols.size(), tr("ui.variavel_3"), tr("ui.variaveis_2")) + " (" + join_names(nb.names, 8) + "), " +
                       fmt_count((int)nb.rows.size(), tr("ui.observacao_completa"), tr("ui.observacoes_completas")) + ".\n";
    if (nb.dropped > 0) note += fmt_count(nb.dropped, tr("ui.linha_com_valor_ausente_foi_excluida"), tr("ui.linhas_com_valores_ausentes_foram")) + ".\n";

    int pca_type_idx = (int)SendMessageW(cb_pca_type, CB_GETCURSEL, 0, 0);
    last_pca_res = core::MultivariateEngine::run_pca(nb.rows, nb.names, pca_type_idx == 0);

    append_report(data_section(note) + last_pca_res.formatted_report, true);
    active_chart_type = ChartType::PcaScreePlot;
    if (cb_chart_type) SendMessageW(cb_chart_type, CB_SETCURSEL, 2, 0);
    update_chart_info();
    InvalidateRect(hwndChartPanel, NULL, TRUE);
    set_status(trw("ui.analise_de_componentes_principais"));
}

void MainWindow::on_run_correlation_matrix() {
    StepScope step(*this, StepKind::CorrMatrix, [this] { on_run_correlation_matrix(); });
    InputTable t = read_input_table(edit_data_input);
    std::vector<int> cols = t.response_cols();
    if (cols.size() < 2) {
        show_input_error(tr("ui.a_matriz_de_correlacao_precisa_de_pelo"));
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
        if (pr.n < 3) { show_input_error(tr("ui.o_par") + names[pr.i] + " x " + names[pr.j] + tr("ui.tem_menos_de_3_observacoes_completas")); return; }

    std::string note = fmt_count((int)cols.size(), tr("ui.variavel_3"), tr("ui.variaveis_2")) + " (" + join_names(names, 8) + "), " +
                       fmt_count(t.rows(), tr("ui.linha_3"), tr("ui.linhas_2")) + ".\n";
    if (missing > 0) note += fmt_count(missing, tr("ui.valor_ausente"), tr("ui.valores_ausentes")) + tr("ui.cada_par_usa_as_linhas_completas_daquele");
    append_report(data_section(note) + R.report, true);

    HeatmapData hd;
    hd.names = names;
    hd.r = R.r;
    hd.p = R.p_adj;
    hd.title = std::string(tr("ui.correlacoes_de")) + (method == 1 ? "Spearman" : "Pearson");
    hd.note = std::string("* p < 0,05;  ** p < 0,01") + (adjust ? std::string(tr("ui.p_ajustado_por")) + core::corr::adjust_name(adjust) + ")" : std::string("")) + ".";
    ChartRenderer::set_heatmap(hd);
    active_chart_type = ChartType::CorrelationHeatmap;
    if (cb_chart_type) SendMessageW(cb_chart_type, CB_SETCURSEL, 6, 0);
    update_chart_info();
    InvalidateRect(hwndChartPanel, NULL, TRUE);
    set_status(trw("ui.matriz_de_correlacao_concluida_o_mapa_de"));
}

// =============================================================
// Data editor summary (shown under the editor)
// =============================================================

void MainWindow::update_data_summary() {
    if (!lbl_data_summary) return;
    InputTable t = read_input_table(edit_data_input);
    std::string s;
    if (t.rows() == 0) {
        s = tr("ui.sem_dados_cole_uma_tabela_ctrl_v_ou");
    } else {
        int missing = 0;
        for (int c : t.response_cols())
            for (int r = 0; r < t.rows(); ++r) if (std::isnan(t.val(r, c))) ++missing;
        s = fmt_count(t.rows(), tr("ui.linha_3"), tr("ui.linhas_2")) + " x " + fmt_count(t.cols(), tr("ui.coluna_4"), tr("ui.colunas_2"));
        if (t.has_header) {
            std::vector<std::string> names;
            for (int c = 0; c < t.cols(); ++c) names.push_back(t.name(c));
            s += "  |  " + join_names(names, 8);
        }
        if (missing > 0) s += "  |  " + fmt_count(missing, tr("ui.valor_ausente"), tr("ui.valores_ausentes"));
        s += t.is_long() ? tr("ui.formato_longo_fatores_resposta") : (t.response_cols().size() >= 2 ? tr("ui.formato_largo") : tr("ui.coluna_unica"));
    }
    SetWindowTextW(lbl_data_summary, string_utils::utf8_to_wide(s).c_str());
}

// Shown in the editor whenever a dataset is loaded: header row + tab-separated cells
std::string MainWindow::dataset_to_text(const data::rio::RioDataset& ds) {
    std::ostringstream oss;
    oss << tr("ui.base") << ds.info.file << " | " << tr(ds.info.format_name.c_str()) << " (" << ds.rows << " x " << ds.cols << ")\r\n";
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
    ds.info.file = tr("ui.dados_do_editor_txt");
    ds.info.input = ".txt";
    ds.info.format = "txt";
    ds.info.format_name = "ui.tabela_do_editor";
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
    StepScope step(*this, StepKind::Data, [this, ds] { load_dataset_into_dashboard(ds); });

    active_rio_dataset = ds;
    active_dataset = ds.to_data_matrix();

    SetWindowTextW(edit_data_input, string_utils::utf8_to_wide(dataset_to_text(ds)).c_str());
    update_rio_status_ui();
    update_data_summary();

    std::string report = data::rio::Rio::generate_dashboard_report(ds);
    append_report(report, true);

    std::wstring msg = string_utils::utf8_to_wide(tr(ds.info.format_name.c_str())) + trw("ui.lido") +
                       std::to_wstring(ds.rows) + trw("ui.linhas_x") + std::to_wstring(ds.cols) +
                       trw("ui.colunas_escolha_a_analise_no_menu_a");
    set_status(msg);
}

void MainWindow::update_rio_status_ui() {
    if (!lbl_rio_status) return;

    if (active_rio_dataset.rows > 0 || active_rio_dataset.cols > 0) {
        std::string fname = active_rio_dataset.info.file;
        size_t last_slash = fname.find_last_of("\\/");
        if (last_slash != std::string::npos) fname = fname.substr(last_slash + 1);

        std::string status_str = tr("ui.arquivo") + fname + " [" + active_rio_dataset.info.input + "] | " +
                                 tr(active_rio_dataset.info.format_name.c_str()) + " | " +
                                 std::to_string(active_rio_dataset.rows) + "L x " +
                                 std::to_string(active_rio_dataset.cols) + "C";
        SetWindowTextW(lbl_rio_status, string_utils::utf8_to_wide(status_str).c_str());
    } else {
        SetWindowTextW(lbl_rio_status, trw("ui.nenhum_arquivo_importado_dados_digitados").c_str());
    }
}

bool MainWindow::confirm_r_files(const std::vector<std::string>& files) {
    std::string names;
    for (const auto& path : files)
        if (data::rio::Rio::may_run_code(path)) names += "\r\n" + path.substr(path.find_last_of("\\/") + 1);
    if (names.empty()) return true;
    return MessageBoxW(hwndMain, trfw("ui.confirmar_arquivo_r", { names }).c_str(), trw("ui.confirmar_arquivo_r_titulo").c_str(),
                       MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES;
}

void MainWindow::on_open_file() {
    // Dynamic buffer to support single or multiple file selections
    const int BUF_SIZE = 16384;
    std::vector<wchar_t> buffer(BUF_SIZE, L'\0');

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.hwndOwner = hwndMain;
    ofn.lpstrTitle = text_ptr("ui.adicionar_banco_de_dados_pacote_rio");
    ofn.lpstrFilter =
        file_filter("ui.todos_os_formatos_suportados_pelo_rio_csv");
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
            std::wstring err = trw("ui.arquivo_inexistente_ou_inacessivel") + wpath +
                               trw("ui.o_arquivo_selecionado_nao_foi_encontrado");
            MessageBoxW(hwndMain, err.c_str(), trw("ui.arquivo_inexistente_rio").c_str(), MB_ICONWARNING);
            return;
        }

        // Check read permission / not locked exclusively
        HANDLE hFile = CreateFileW(wpath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (hFile == INVALID_HANDLE_VALUE) {
            std::wstring err = trw("ui.nao_foi_possivel_acessar_o_arquivo") + wpath +
                               trw("ui.o_arquivo_pode_estar_bloqueado_para");
            MessageBoxW(hwndMain, err.c_str(), trw("ui.acesso_negado_arquivo_bloqueado").c_str(), MB_ICONWARNING);
            return;
        }
        CloseHandle(hFile);
    }

    if (!confirm_r_files(selected_files)) return;

    // Execute import using existing Rio engine
    data::rio::RioDataset ds;
    if (selected_files.size() == 1) {
        ds = data::rio::Rio::import_data(selected_files[0]);
    } else {
        ds = data::rio::Rio::import_list(selected_files, true, tr("ui.arquivo_origem"));
    }

    // Error handling & feedback
    if (!ds.error_message.empty()) {
        std::wstring err = string_utils::utf8_to_wide(ds.error_message);
        MessageBoxW(hwndMain, err.c_str(), trw("ui.falha_na_importacao_pacote_rio").c_str(), MB_ICONWARNING);
        set_status(trw("ui.falha_na_importacao_dados_anteriores"));
        return; // Preserves previously loaded dataset!
    }

    if (ds.rows == 0 && ds.cols == 0) {
        MessageBoxW(hwndMain,
            trw("ui.arquivo_vazio_ou_sem_dados_utilizaveis_o").c_str(),
            trw("ui.arquivo_vazio_rio").c_str(), MB_ICONWARNING);
        set_status(trw("ui.arquivo_sem_dados_utilizaveis_dados"));
        return;
    }

    // Success! Load into dashboard and synchronize with analytical modules
    load_dataset_into_dashboard(ds);

    // Build success confirmation message
    std::wstring success_msg = trw("ui.banco_de_dados_importado_com_sucesso") + string_utils::utf8_to_wide(ds.name.empty() ? ds.info.file : ds.name) + trw("ui.registros_linhas") + std::to_wstring(ds.rows) + trw("ui.variaveis_colunas") + std::to_wstring(ds.cols) + trw("ui.formato") + string_utils::utf8_to_wide(tr(ds.info.format_name.c_str())) + trw("ui.funcao_rio") + string_utils::utf8_to_wide(ds.info.import_function) + trw("ui.data_hora") + string_utils::utf8_to_wide(ds.import_timestamp);

    MessageBoxW(hwndMain, success_msg.c_str(), trw("ui.importacao_concluida_rio").c_str(), MB_ICONINFORMATION);
}

// Lightweight modal dialog for URL input
static std::wstring prompt_url_input(HWND parent, const std::wstring& title, const std::wstring& prompt, const wchar_t* default_val) {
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
        WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, L"DataVanceUrlPromptClass", title.c_str(),
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        x, y, w, h, parent, NULL, GetModuleHandleW(NULL), NULL
    );

    HFONT hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

    HWND lbl = CreateWindowExW(0, L"STATIC", prompt.c_str(),
        WS_CHILD | WS_VISIBLE, 20, 16, 500, 36, hDlg, NULL, NULL, NULL);
    SendMessageW(lbl, WM_SETFONT, (WPARAM)hFont, TRUE);

    HWND ed = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", default_val,
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 20, 56, 495, 26, hDlg, (HMENU)101, NULL, NULL);
    SendMessageW(ed, WM_SETFONT, (WPARAM)hFont, TRUE);
    SendMessageW(ed, EM_SETSEL, 0, -1);

    HWND btnOk = CreateWindowExW(0, L"BUTTON", trw("ui.importar_base_de_dados").c_str(),
        WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 235, 98, 175, 30, hDlg, (HMENU)IDOK, NULL, NULL);
    SendMessageW(btnOk, WM_SETFONT, (WPARAM)hFont, TRUE);

    HWND btnCancel = CreateWindowExW(0, L"BUTTON", trw("ui.cancelar").c_str(),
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
        trw("ui.importar_base_de_dados_via_rio_url_google"),
        trw("ui.digite_ou_cole_o_endereco_url_do_arquivo"),
        default_url.c_str()
    );

    if (url.empty() || url == L"https://" || url == L"http://") return;

    std::string utf8_url = string_utils::wide_to_utf8(url);
    set_status(trw("ui.baixando_e_analisando_dados_da_web_via"));

    auto ds = data::rio::Rio::import_data(utf8_url);
    if (ds.rows > 0 || ds.cols > 0) {
        load_dataset_into_dashboard(ds);
    } else {
        std::wstring err = trw("ui.nao_foi_possivel_importar_os_dados_da_url") + url +
                           (ds.error_message.empty() ? L"" : L"\r\n\r\n" + string_utils::utf8_to_wide(ds.error_message)) +
                           trw("ui.verifique_a_conexao_e_se_o_link_aponta");
        MessageBoxW(hwndMain, err.c_str(), trw("ui.rio_web_import").c_str(), MB_ICONWARNING);
        set_status(trw("ui.falha_na_importacao_via_url"));
    }
}

void MainWindow::on_convert_file() {
    wchar_t in_file[MAX_PATH] = L"";
    OPENFILENAMEW ofn_in = {};
    ofn_in.lStructSize = sizeof(OPENFILENAMEW);
    ofn_in.hwndOwner = hwndMain;
    ofn_in.lpstrTitle = text_ptr("ui.rio_convert_selecione_o_arquivo_de_origem");
    ofn_in.lpstrFilter =
        file_filter("ui.todos_os_arquivos_de_dados_rio_csv_tsv");
    ofn_in.lpstrFile = in_file;
    ofn_in.nMaxFile = MAX_PATH;
    ofn_in.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;

    if (!GetOpenFileNameW(&ofn_in)) return;
    if (!confirm_r_files({ string_utils::wide_to_utf8(in_file) })) return;

    wchar_t out_file[MAX_PATH] = L"";
    lstrcpynW(out_file, trw("ui.convertido_csv").c_str(), MAX_PATH);
    OPENFILENAMEW ofn_out = {};
    ofn_out.lStructSize = sizeof(OPENFILENAMEW);
    ofn_out.hwndOwner = hwndMain;
    ofn_out.lpstrTitle = text_ptr("ui.rio_convert_selecione_o_arquivo_e_formato");
    ofn_out.lpstrFilter =
        file_filter("ui.planilha_csv_csv_csv_arquivo_tsv_tsv_tsv");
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
                trw("ui.conversao_realizada_com_sucesso_pelo").c_str(),
                trw("ui.rio_convert_sucesso").c_str(), MB_YESNO | MB_ICONINFORMATION);
            if (resp == IDYES) {
                auto ds = data::rio::Rio::import_data(mb_out);
                if (ds.rows > 0 || ds.cols > 0) {
                    load_dataset_into_dashboard(ds);
                }
            }
        } else {
            MessageBoxW(hwndMain, trw("ui.ocorreu_um_erro_durante_a_conversao_do").c_str(), trw("ui.rio_convert").c_str(), MB_ICONERROR);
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
        ofn.lpstrTitle = text_ptr("ui.rio_get_info_selecione_o_arquivo_para");
        ofn.lpstrFilter = file_filter("ui.todos_os_arquivos");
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
    woss << trw("ui.diagnostico_do_arquivo_rio_get_info")
         << trw("ui.caminho_url") << string_utils::utf8_to_wide(info.file) << L"\r\n"
         << trw("ui.extensao_identificada") << string_utils::utf8_to_wide(info.input) << L"\r\n"
         << trw("ui.codigo_de_formato") << string_utils::utf8_to_wide(info.format) << L"\r\n"
         << trw("ui.nome_do_formato") << string_utils::utf8_to_wide(tr(info.format_name.c_str())) << L"\r\n"
         << trw("ui.tipo_de_suporte") << string_utils::utf8_to_wide(info.type_str) << L"\r\n"
         << trw("ui.funcao_de_leitura_rio") << string_utils::utf8_to_wide(info.import_function) << L"\r\n"
         << trw("ui.funcao_de_escrita_rio") << string_utils::utf8_to_wide(info.export_function) << L"\r\n";
    if (info.file_size_bytes > 0) {
        woss << trw("ui.tamanho_do_arquivo") << string_utils::utf8_to_wide(info.file_size_formatted) << L"\r\n";
    }
    if (!active_rio_dataset.import_timestamp.empty() && active_rio_dataset.info.file == path) {
        woss << trw("ui.data_hora_da_importacao") << string_utils::utf8_to_wide(active_rio_dataset.import_timestamp) << L"\r\n"
             << trw("ui.status_da_importacao") << string_utils::utf8_to_wide(tr(active_rio_dataset.import_status.c_str())) << L"\r\n"
             << trw("ui.dimensoes") << active_rio_dataset.rows << trw("ui.linhas_x_2") << active_rio_dataset.cols << trw("ui.colunas_3");
    }

    MessageBoxW(hwndMain, woss.str().c_str(), trw("ui.rio_get_info_metadados").c_str(), MB_ICONINFORMATION);
}

void MainWindow::on_sync_to_dashboard() {
    // Re-reads the table typed or edited in the editor and shows its data profile
    InputTable t = read_input_table(edit_data_input);
    if (t.rows() == 0) {
        MessageBoxW(hwndMain, trw("ui.nao_ha_dados_no_editor_para_verificar").c_str(), L"DataVance", MB_ICONINFORMATION);
        return;
    }
    load_dataset_into_dashboard(editor_dataset(t));
}

void MainWindow::on_save_file() {
    wchar_t filename[MAX_PATH] = L"";
    lstrcpynW(filename, trw("ui.dados_exportados_csv").c_str(), MAX_PATH);
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.hwndOwner = hwndMain;
    ofn.lpstrTitle = text_ptr("ui.exportar_base_de_dados_rio_export");
    ofn.lpstrFilter =
        file_filter("ui.planilha_csv_csv_csv_arquivo_tsv_tsv_tsv");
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
        if (ok) set_status(trw("ui.dados_salvos_em") + std::wstring(filename));
        else MessageBoxW(hwndMain, trw("ui.nao_foi_possivel_salvar_os_dados").c_str(), L"DataVance", MB_ICONERROR);
    }
}

void MainWindow::on_paste_clipboard() {
    auto ds = data::rio::Rio::import_data("clipboard");
    if (ds.rows > 0 || ds.cols > 0) {
        ds.info.file = "clipboard";
        load_dataset_into_dashboard(ds);
    } else {
        MessageBoxW(hwndMain, trw("ui.a_area_de_transferencia_nao_contem_dados").c_str(), trw("ui.rio_clipboard_import").c_str(), MB_ICONWARNING);
    }
}

void MainWindow::on_apply_transform() {
    InputTable t = read_input_table(edit_data_input);
    std::vector<int> cols = t.response_cols();
    if (cols.empty()) { show_input_error(tr("ui.nao_ha_colunas_numericas_para_transformar")); return; }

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
    oss << tr("ui.transformacao_aplicada") << tname << tr("ui.colunas_4") << join_names(names, 8) << ")\r\n";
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
        show_input_error(fmt_count(invalid, tr("ui.valor_ficou"), tr("ui.valores_ficaram")) + tr("ui.como_na_porque_a_transformacao_nao_e"));
    }
    set_status(trw("ui.transformacao_aplicada_2") + string_utils::utf8_to_wide(tname) + trw("ui.rode_a_analise_novamente_com_os_dados"));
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
        set_status(trw("ui.relatorio_copiado_para_a_area_de"));
    }
}

void MainWindow::on_save_report_txt() {
    wchar_t filename[MAX_PATH] = L"";
    lstrcpynW(filename, trw("ui.relatorio_datavance_txt").c_str(), MAX_PATH);
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.hwndOwner = hwndMain;
    ofn.lpstrFilter = file_filter("ui.arquivo_de_texto_txt_txt");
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
        set_status(trw("ui.relatorio_salvo_como_arquivo_txt"));
    }
}

void MainWindow::on_export_report_html() {
    wchar_t filename[MAX_PATH] = L"";
    lstrcpynW(filename, trw("ui.relatorio_datavance_html").c_str(), MAX_PATH);
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.hwndOwner = hwndMain;
    ofn.lpstrFilter = file_filter("ui.pagina_da_web_html_html");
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
        data::FileIO::export_html_report(mb_path, tr("ui.relatorio_estatistico_datavance"), text);
        set_status(trw("ui.relatorio_exportado_como_html"));
    }
}

void MainWindow::on_export_report_docx() {
    int len = GetWindowTextLengthW(hwndReportEdit);
    if (len <= 0) {
        MessageBoxW(hwndMain, trw("ui.o_relatorio_esta_vazio_rode_uma_analise").c_str(), L"DataVance", MB_ICONINFORMATION);
        return;
    }
    wchar_t filename[MAX_PATH] = L"";
    lstrcpynW(filename, trw("ui.relatorio_datavance_docx").c_str(), MAX_PATH);
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.hwndOwner = hwndMain;
    ofn.lpstrFilter = file_filter("ui.documento_do_word_docx_docx");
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
        caption = tr("ui.medias_2") + (y.empty() ? std::string() : tr("ui.de") + y) + tr("ui.nos_tratamentos");
    } else if (active_chart_type == ChartType::RegressionCurve && !last_x_data.empty()) {
        has_chart = true; caption = tr("ui.curva_de_regressao_ajustada") + last_reg_res.model_name + ").";
    } else if (active_chart_type == ChartType::PcaScreePlot && !last_pca_res.eigenvalues.empty()) {
        has_chart = true; caption = tr("ui.autovalores_dos_componentes_principais");
    } else if (active_chart_type == ChartType::ResidualsVsFitted && ChartRenderer::has_residual_diagnostics()) {
        has_chart = true; caption = tr("ui.residuos_padronizados_em_funcao_dos");
    } else if (active_chart_type == ChartType::TimeProfiles && ChartRenderer::has_scatter_data(active_chart_type)) {
        has_chart = true; caption = tr("ui.medias_de_cada_tratamento_ao_longo_do");
    } else if (active_chart_type == ChartType::CorrelationHeatmap && ChartRenderer::has_heatmap()) {
        has_chart = true; caption = tr("ui.mapa_de_calor_da_matriz_de_correlacao");
    } else if (active_chart_type == ChartType::ResidualsQQ && ChartRenderer::has_residual_diagnostics()) {
        has_chart = true; caption = tr("ui.grafico_quantil_quantil_normal_dos");
    }
    if (has_chart && MessageBoxW(hwndMain, trw("ui.incluir_no_final_do_documento_o_grafico").c_str(),
                                 trw("ui.datavance_exportar_word").c_str(), MB_YESNO | MB_ICONQUESTION) == IDYES) {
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
        MessageBoxW(hwndMain, trw("ui.nao_foi_possivel_salvar_o_documento").c_str(),
                    L"DataVance", MB_ICONERROR);
        return;
    }
    set_status(trw("ui.relatorio_exportado_para_o_word") + std::wstring(filename));
    if (MessageBoxW(hwndMain, trw("ui.documento_do_word_salvo_abrir_agora").c_str(), trw("ui.datavance_exportar_word").c_str(), MB_YESNO | MB_ICONINFORMATION) == IDYES) {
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
    o.adjusted = last_anova_res.design == core::DesignKind::Ancova;
    ChartRenderer::set_bar_options(o);
}

void MainWindow::update_chart_info() {
    if (!lbl_chart_info) return;
    std::wstring info;
    if (active_chart_type == ChartType::MeansBarChart) {
        if (!last_anova_res.treatment_means.empty()) {
            info = trw("ui.grafico_de_barras_de_medias") + std::to_wstring(last_anova_res.treatment_means.size()) + trw("ui.tratamentos_com_letras_estatisticas");
        } else {
            info = trw("ui.sem_medias_calculadas_rode_a_anova_em");
        }
    } else if (active_chart_type == ChartType::RegressionCurve) {
        if (!last_x_data.empty()) {
            std::wostringstream oss;
            oss << (last_reg_res.nonlinear ? trw("ui.regressao_nao_linear") + string_utils::utf8_to_wide(last_reg_res.model_name) + L")" : std::wstring(trw("ui.regressao_polinomial"))) << L" | R2 = " << std::fixed << std::setprecision(4) << last_reg_res.r_squared
                << L" | " << last_x_data.size() << trw("ui.pontos_observados");
            info = oss.str();
        } else {
            info = trw("ui.sem_curva_ajustada_rode_a_regressao_em");
        }
    } else if (active_chart_type == ChartType::PcaScreePlot) {
        if (!last_pca_res.eigenvalues.empty()) {
            info = trw("ui.scree_plot_de_autovalores_pca_2") + std::to_wstring(last_pca_res.eigenvalues.size()) + trw("ui.componentes_principais");
        } else {
            info = trw("ui.sem_autovalores_rode_o_pca_em_analise");
        }
    } else if (active_chart_type == ChartType::CorrelationHeatmap) {
        info = ChartRenderer::has_heatmap()
                   ? trw("ui.mapa_de_calor_vermelho_correlacao")
                   : trw("ui.sem_matriz_clique_em_matriz_de_correlacao");
    } else if (active_chart_type == ChartType::TimeProfiles) {
        info = ChartRenderer::has_scatter_data(active_chart_type)
                   ? trw("ui.perfis_no_tempo_media_de_cada_tratamento")
                   : trw("ui.sem_perfis_rode_as_parcelas_subdivididas");
    } else if (is_diagnostic_chart(active_chart_type)) {
        if (ChartRenderer::has_residual_diagnostics()) {
            info = trw("ui.diagnostico_da_anova") + std::to_wstring(last_anova_res.residuals.size()) +
                   trw("ui.residuos_padronizados_residuo_raiz_do_qm");
        } else {
            info = trw("ui.sem_residuos_rode_a_anova_em");
        }
    } else {
        info = trw("ui.selecione_um_tipo_de_grafico_acima");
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
        MessageBoxW(hwndMain, trw("ui.nao_ha_dados_calculados_para_o_grafico").c_str(), trw("ui.aviso").c_str(), MB_ICONWARNING);
        return;
    }

    wchar_t filename[MAX_PATH] = L"";
    lstrcpynW(filename, trw("ui.grafico_datavance").c_str(), MAX_PATH);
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
        file_filter("ui.todos_os_formatos_suportados_png_jpg_jpeg");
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
            std::wstring msg = trw("ui.grafico_salvo_em") + std::wstring(filename);
            set_status(msg);
        } else {
            MessageBoxW(hwndMain, trw("ui.nao_foi_possivel_salvar_o_grafico").c_str(), L"DataVance", MB_ICONERROR);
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
        MessageBoxW(hwndMain, trw("ui.nao_ha_dados_para_copiar_no_grafico").c_str(), trw("ui.aviso").c_str(), MB_ICONWARNING);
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
        set_status(trw("ui.grafico_copiado_cole_no_word_ou"));
    } else {
        MessageBoxW(hwndMain, trw("ui.nao_foi_possivel_copiar_o_grafico_para_a").c_str(), L"DataVance", MB_ICONERROR);
    }
}

void MainWindow::on_run_ahp_example() {
    StepScope step(*this, StepKind::Ahp, [this] { on_run_ahp_example(); });
    std::vector<std::vector<double>> saaty_mat = {
        {1.0, 3.0, 5.0, 7.0},
        {1.0/3.0, 1.0, 3.0, 5.0},
        {1.0/5.0, 1.0/3.0, 1.0, 3.0},
        {1.0/7.0, 1.0/5.0, 1.0/3.0, 1.0}
    };
    auto ahp_res = core::MultivariateEngine::run_ahp(saaty_mat, {tr("ui.qualidade"), tr("ui.preco"), tr("ui.prazo"), tr("ui.garantia")});
    append_report("\n" + ahp_res.formatted_report, true);
    set_status(trw("ui.exemplo_de_ahp_calculado_matriz_de_saaty"));
}

} // namespace ui
} // namespace datavance

