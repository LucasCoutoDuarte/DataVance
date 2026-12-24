#include "i18n.h"
#include <windows.h>
#include <array>
#include <set>
#include <unordered_map>

namespace datavance {
namespace i18n {

// One table per area of the program (i18n_text_*.cpp)
Table table_ui();
Table table_reports();
Table table_data();
Table table_charts();
Table table_ai();

std::vector<Table> tables() { return { table_ui(), table_reports(), table_data(), table_charts(), table_ai() }; }

namespace {
Language g_lang = Language::PT_BR;

using Row = std::array<std::string, 3>;
const std::unordered_map<std::string, Row>& index() {
    static const std::unordered_map<std::string, Row> m = [] {
        std::unordered_map<std::string, Row> t;
        for (const Table& tb : tables())
            for (size_t i = 0; i < tb.count; ++i) {
                const Entry& e = tb.items[i];
                t[e.key] = { e.pt ? e.pt : "", e.en ? e.en : "", e.es ? e.es : "" };
            }
        return t;
    }();
    return m;
}
} // namespace

void set_language(Language lang) { g_lang = lang; }
Language get_language() { return g_lang; }

const std::string& tr(const char* key) {
    if (!key) key = "";
    auto it = index().find(key);
    if (it != index().end()) {
        const std::string& s = it->second[(int)g_lang];
        if (!s.empty()) return s;
        if (!it->second[0].empty()) return it->second[0];
    }
    static std::set<std::string> missing;      // stable references for unknown keys
    return *missing.insert(key).first;
}

std::wstring trw(const char* key) { return widen(tr(key)); }

std::string trf(const char* key, std::initializer_list<std::string> args) {
    const std::string& t = tr(key);
    std::string out;
    for (size_t i = 0; i < t.size(); ++i) {
        if (t[i] == '{') {
            size_t j = i + 1, n = 0;
            while (j < t.size() && t[j] >= '0' && t[j] <= '9') n = n * 10 + (size_t)(t[j++] - '0');
            if (j > i + 1 && j < t.size() && t[j] == '}' && n < args.size()) {
                out += *(args.begin() + n);
                i = j;
                continue;
            }
        }
        out += t[i];
    }
    return out;
}

std::wstring trfw(const char* key, std::initializer_list<std::string> args) { return widen(trf(key, args)); }

const char* lookup(const char* key, Language lang) {
    auto it = index().find(key ? key : "");
    if (it == index().end() || it->second[(int)lang].empty()) return nullptr;
    return it->second[(int)lang].c_str();
}

const char* language_code(Language lang) {
    return lang == Language::EN ? "en" : lang == Language::ES ? "es" : "pt-BR";
}

Language language_from_code(const std::string& code) {
    return code == "en" ? Language::EN : code == "es" ? Language::ES : Language::PT_BR;
}

bool decimal_comma() { return g_lang != Language::EN; }

std::wstring config_dir() {
    wchar_t buf[MAX_PATH] = {};
    DWORD n = GetEnvironmentVariableW(L"APPDATA", buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return L"";
    return std::wstring(buf) + L"\\DataVance";
}

Language load_language(const std::wstring& dir) {
    if (dir.empty()) return Language::PT_BR;
    wchar_t buf[16] = {};
    GetPrivateProfileStringW(L"interface", L"language", L"pt-BR", buf, 16, (dir + L"\\config.ini").c_str());
    return language_from_code(narrow(buf));
}

bool save_language(Language lang, const std::wstring& dir) {
    if (dir.empty()) return false;
    CreateDirectoryW(dir.c_str(), NULL);       // already there: nothing to do
    return WritePrivateProfileStringW(L"interface", L"language", widen(language_code(lang)).c_str(),
                                      (dir + L"\\config.ini").c_str()) != 0;
}

std::wstring widen(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), NULL, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}

std::string narrow(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), NULL, 0, NULL, NULL);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, NULL, NULL);
    return s;
}

std::string clip(const std::string& s, size_t max_chars, const char* tail) {
    if (text_width(s) <= max_chars) return s;
    size_t keep = max_chars - std::min(max_chars, text_width(tail)), p = 0;
    for (size_t n = 0; p < s.size(); ++p)
        if (((unsigned char)s[p] & 0xC0) != 0x80 && n++ == keep) break;
    return s.substr(0, p) + tail;
}

size_t text_width(std::string_view s) {
    size_t n = 0;
    for (unsigned char c : s) if ((c & 0xC0) != 0x80) ++n;
    return n;
}

} // namespace i18n
} // namespace datavance
