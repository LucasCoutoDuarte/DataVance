#pragma once
// Manual do DataVance: busca, RTF e Markdown. Os textos ficam em src/core/i18n_manual_{pt,en,es}.cpp;
// docs/manual.md sai do texto em portugues.
//
// Marcacao do corpo (subconjunto de Markdown), uma linha por paragrafo:
//   ## subtitulo     - item     1. passo     > nota     **negrito**     linhas com 4 espacos = tabela de dados
// Para atualizar docs/manual.md depois de mudar o texto:  bin\test_runner.exe --manual docs\manual.md

#include "../core/i18n.h"
#include <cstdlib>
#include <string>
#include <vector>

namespace datavance {
namespace manual {

// O que faz o botao do topico
enum class Action {
    None,
    Design,      // carrega o exemplo do delineamento `option` e abre a ANOVA
    Data,        // carrega `example` e abre a secao `tab` com a opcao `option` do combo principal
    AfterAnova,  // carrega o exemplo do DBC, roda a ANOVA e abre a secao `tab`
    Go           // so abre a secao `tab`
};

struct Topic {
    const char* id;
    const char* group;
    const char* title;
    const char* keywords;   // sinonimos para a busca
    Action action;
    int tab;                // secao do menu a que o topico pertence (-1 = nenhuma)
    int option;             // delineamento ou item do combo principal (-1 = nenhum)
    const char* example;    // tabela de exemplo (Action::Data)
    const char* body;
};

const std::vector<Topic>& topics_pt();      // core/i18n_manual_pt.cpp
const std::vector<Topic>& topics_en();      // core/i18n_manual_en.cpp
const std::vector<Topic>& topics_es();      // core/i18n_manual_es.cpp

// Topics in the current language; ids, order and actions are the same in all of them
inline const std::vector<Topic>& topics() {
    switch (i18n::get_language()) {
        case i18n::Language::EN: return topics_en();
        case i18n::Language::ES: return topics_es();
        default: return topics_pt();
    }
}

inline int find_topic(const std::string& id) {
    const auto& T = topics();
    for (size_t i = 0; i < T.size(); ++i) if (id == T[i].id) return (int)i;
    return -1;
}

// Topico para a tecla F1: secao do menu + item do combo principal
inline int topic_for_screen(int tab, int option) {
    static const char* design[16] = { "dic", "dbc", "dql", "fatorial", "fatorial", "subdividida", "triplo", "triplo", "adicional", "adicional",
                                      "tempo", "tempo", "conjunta", "conjunta", "ancova", "ancova" };
    switch (tab) {
        case 0: return find_topic(option >= 0 && option < 16 ? design[option] : "escolher");
        case 1: return find_topic("medias");
        case 2: return find_topic(option >= 4 ? "naolinear" : "regressao");
        case 3: return find_topic("naoparam");
        case 4: return find_topic("descritiva");
        case 5: return find_topic(option == 6 ? "correlacao" : "pca");
        case 6: return find_topic("dados");
        case 7: return find_topic("graficos");
        case 8: return find_topic("croqui");
        case 10: return find_topic("assistente");
        default: return find_topic("inicio");
    }
}

// Minuscula sem acento, um caractere para um caractere (a posicao no texto nao muda)
inline wchar_t fold(wchar_t c) {
    if (c >= L'A' && c <= L'Z') return (wchar_t)(c + 32);
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) c = (wchar_t)(c + 32);
    if (c >= 0xE0 && c <= 0xE5) return L'a';
    if (c == 0xE7) return L'c';
    if (c >= 0xE8 && c <= 0xEB) return L'e';
    if (c >= 0xEC && c <= 0xEF) return L'i';
    if (c == 0xF1) return L'n';
    if (c >= 0xF2 && c <= 0xF6) return L'o';
    if (c >= 0xF9 && c <= 0xFC) return L'u';
    return c;
}
inline std::wstring fold(std::wstring s) { for (auto& c : s) c = fold(c); return s; }

inline std::wstring widen(const std::string& s) {      // UTF-8 (BMP)
    std::wstring o;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) { o += (wchar_t)c; i += 1; }
        else if (c < 0xE0 && i + 1 < s.size()) { o += (wchar_t)(((c & 0x1F) << 6) | (s[i + 1] & 0x3F)); i += 2; }
        else if (i + 2 < s.size()) { o += (wchar_t)(((c & 0x0F) << 12) | ((s[i + 1] & 0x3F) << 6) | (s[i + 2] & 0x3F)); i += 3; }
        else ++i;
    }
    return o;
}

inline std::vector<std::wstring> search_words(const std::wstring& query) {
    std::vector<std::wstring> w;
    std::wstring cur;
    for (wchar_t c : fold(query)) {
        if (c == L' ' || c == L'\t') { if (!cur.empty()) w.push_back(cur); cur.clear(); }
        else cur += c;
    }
    if (!cur.empty()) w.push_back(cur);
    return w;
}

// Topicos que contem todas as palavras. `best` recebe o melhor (palavra no titulo > nas palavras-chave > no texto)
inline std::vector<int> search(const std::wstring& query, int* best = nullptr) {
    std::vector<int> out;
    auto words = search_words(query);
    int best_score = -1;
    if (best) *best = -1;
    const auto& T = topics();
    for (size_t i = 0; i < T.size(); ++i) {
        std::wstring title = fold(widen(T[i].title)), keys = fold(widen(T[i].keywords)), body = fold(widen(T[i].body));
        int score = 0;
        bool all = true;
        for (const auto& w : words) {
            if (title.find(w) != std::wstring::npos) score += 100;
            else if (keys.find(w) != std::wstring::npos) score += 10;
            else if (body.find(w) != std::wstring::npos) score += 1;
            else { all = false; break; }
        }
        if (!all) continue;
        out.push_back((int)i);
        if (score > best_score) { best_score = score; if (best) *best = (int)i; }
    }
    return out;
}

inline std::vector<std::string> lines(const std::string& s) {
    std::vector<std::string> v;
    size_t a = 0;
    while (a <= s.size()) {
        size_t b = s.find('\n', a);
        if (b == std::string::npos) b = s.size();
        std::string l = s.substr(a, b - a);
        if (!l.empty() && l.back() == '\r') l.pop_back();
        v.push_back(l);
        a = b + 1;
    }
    while (!v.empty() && v.back().empty()) v.pop_back();
    return v;
}

struct RtfColors { int text[3], muted[3], accent[3]; };

// Texto do topico em RTF para o controle RichEdit
inline std::string to_rtf(const Topic& t, const RtfColors& c) {
    auto esc = [](const std::string& s) {
        std::string o;
        for (wchar_t ch : widen(s)) {
            if (ch == L'\\' || ch == L'{' || ch == L'}') { o += '\\'; o += (char)ch; }
            else if (ch < 0x80) o += (char)ch;
            else o += "\\u" + std::to_string((int)(short)ch) + "?";
        }
        return o;
    };
    // **negrito** e *italico*; asteriscos soltos (simbolos de significancia) ficam como estao
    auto inl = [&](const std::string& s) {
        std::string o;
        for (size_t i = 0; i < s.size();) {
            bool two = s.compare(i, 2, "**") == 0;
            if (s[i] == '*') {
                std::string mark = two ? "**" : "*";
                size_t a = i + mark.size(), e = s.find(mark, a);
                if (a < s.size() && s[a] != ' ' && e != std::string::npos && e > a && s[e - 1] != ' ') {
                    o += (two ? "{\\b " : "{\\i ") + esc(s.substr(a, e - a)) + "}";
                    i = e + mark.size();
                    continue;
                }
                o += mark;
                i += mark.size();
                continue;
            }
            size_t n = s.find('*', i);
            if (n == std::string::npos) n = s.size();
            o += esc(s.substr(i, n - i));
            i = n;
        }
        return o;
    };
    auto col = [](const int* v) { return "\\red" + std::to_string(v[0]) + "\\green" + std::to_string(v[1]) + "\\blue" + std::to_string(v[2]) + ";"; };
    std::string r = "{\\rtf1\\ansi\\ansicpg1252\\deff0{\\fonttbl{\\f0\\fnil Segoe UI;}{\\f1\\fmodern Consolas;}}{\\colortbl ;" +
                    col(c.text) + col(c.muted) + col(c.accent) + "}\n";
    r += "\\pard\\sb80\\sa40\\f0\\fs18\\cf2 " + esc(t.group) + "\\par\n";
    r += "\\pard\\sa160\\b\\fs34\\cf3 " + esc(t.title) + "\\b0\\par\n";
    auto L = lines(t.body);
    for (size_t i = 0; i < L.size(); ++i) {
        const std::string& s = L[i];
        if (s.empty()) continue;
        if (s.rfind("## ", 0) == 0) {
            r += "\\pard\\keepn\\sb200\\sa80\\b\\fs24\\cf3 " + esc(s.substr(3)) + "\\b0\\par\n";
        } else if (s.rfind("    ", 0) == 0) {
            bool last = i + 1 >= L.size() || L[i + 1].rfind("    ", 0) != 0;
            r += std::string("\\pard\\li240\\ri240\\sa") + (last ? "140" : "0") + "\\f1\\fs19\\cf1 " + esc(s.substr(4)) + "\\f0\\par\n";
        } else if (s.rfind("- ", 0) == 0) {
            r += "\\pard\\fi-220\\li440\\ri120\\sa70\\tx440\\fs21\\cf1 \\u8226?\\tab " + inl(s.substr(2)) + "\\par\n";
        } else if (s.size() > 2 && s[0] >= '1' && s[0] <= '9' && s[1] == '.') {
            r += "\\pard\\fi-300\\li520\\ri120\\sa70\\tx520\\fs21\\cf1 " + s.substr(0, 2) + "\\tab " + inl(s.substr(3)) + "\\par\n";
        } else if (s.rfind("> ", 0) == 0) {
            r += "\\pard\\li240\\ri120\\sb100\\sa120\\fs21\\cf3 " + inl(s.substr(2)) + "\\par\n";
        } else {
            r += "\\pard\\ri120\\sa110\\fs21\\cf1 " + inl(s) + "\\par\n";
        }
    }
    return r + "}";
}

// Manual inteiro em Markdown (docs/manual.md)
inline std::string to_markdown() {
    const auto& T = topics();
    std::string o = "# " + tr("man.title") + "\n\n" + tr("man.intro") + "\n\n<!-- " + tr("man.generated") + " -->\n\n## " + tr("man.index") + "\n";
    std::string g;
    for (const auto& t : T) {
        if (g != t.group) { g = t.group; o += "\n**" + g + "**\n\n"; }
        o += std::string("- [") + t.title + "](#" + t.id + ")\n";
    }
    g.clear();
    for (const auto& t : T) {
        if (g != t.group) { g = t.group; o += "\n---\n\n## " + g + "\n"; }
        o += std::string("\n<a id=\"") + t.id + "\"></a>\n\n### " + t.title + "\n\n";
        auto L = lines(t.body);
        bool code = false;
        for (size_t i = 0; i < L.size(); ++i) {
            std::string s = L[i];
            bool is_code = s.rfind("    ", 0) == 0;
            if (is_code != code) {                                    // bloco cercado: nao depende da indentacao da lista
                if (is_code && !o.empty() && o.substr(o.size() - 2) != "\n\n") o += "\n";
                o += "```\n";
                code = is_code;
                if (!is_code && !s.empty()) o += "\n";
            }
            if (is_code) { o += s.substr(4) + "\n"; continue; }
            if (s.rfind("## ", 0) == 0) { o += "#### " + s.substr(3) + "\n\n"; continue; }
            if (s.rfind("- ** : ", 0) == 0) s = "- `**`: " + s.substr(7);
            if (s.rfind("- * : ", 0) == 0) s = "- `*`: " + s.substr(6);
            o += s + "\n";
        }
        if (code) o += "```\n";
    }
    return o;
}

} // namespace manual
} // namespace datavance
