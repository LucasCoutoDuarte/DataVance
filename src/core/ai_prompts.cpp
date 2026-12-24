#include "ai_prompts.h"
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>

namespace datavance {
namespace ai {

namespace {

// One pass: a "{0}" typed by the user inside the argument is not replaced again
std::string text(const char* key, i18n::Language lang, const std::string& arg = "") {
    const char* t = i18n::lookup(key, lang);
    std::string s = t ? t : tr(key);
    size_t p = s.find("{0}");
    return p == std::string::npos ? s : s.substr(0, p) + arg + s.substr(p + 3);
}

std::string one_line(const std::string& s) {
    std::string o;
    for (unsigned char c : s) {
        if (c > ' ') o += (char)c;
        else if (!o.empty() && o.back() != ' ') o += ' ';
    }
    while (!o.empty() && o.back() == ' ') o.pop_back();
    return o;
}

} // namespace

std::string fit_report(const std::string& report, size_t max_chars, i18n::Language lang, int& omitted) {
    omitted = 0;
    if (i18n::text_width(report) <= max_chars) return report;
    std::vector<std::string> L;
    for (size_t p = 0; p < report.size();) {
        size_t e = report.find('\n', p);
        e = e == std::string::npos ? report.size() : e + 1;
        L.push_back(report.substr(p, e - p));
        p = e;
    }
    // Room for the mark; one third for the beginning, two thirds for the end
    size_t room = max_chars > 160 ? max_chars - 80 : max_chars / 2;
    size_t head = 0, tail = L.size(), used = 0;
    while (head < L.size() && used + i18n::text_width(L[head]) <= room / 3) used += i18n::text_width(L[head++]);
    while (tail > head && used + i18n::text_width(L[tail - 1]) <= room) used += i18n::text_width(L[--tail]);
    omitted = (int)(tail - head);
    std::string o;
    for (size_t i = 0; i < head; ++i) o += L[i];
    o += text("ai.omitted", lang, std::to_string(omitted)) + "\n";
    for (size_t i = tail; i < L.size(); ++i) o += L[i];
    return o;
}

Prompt build_prompt(const PromptInput& in, i18n::Language lang) {
    Prompt p;
    p.system = text("ai.system", lang);
    std::string rep = in.report;
    rep.erase(std::remove(rep.begin(), rep.end(), '\r'), rep.end());
    // The report cannot close its own frame
    for (const char* k : { "ai.report_begin", "ai.report_end" })
        for (auto l : { i18n::Language::PT_BR, i18n::Language::EN, i18n::Language::ES }) {
            const std::string mark = text(k, l);
            for (size_t i = rep.find(mark); i != std::string::npos; i = rep.find(mark, i)) rep.erase(i, mark.size());
        }
    rep = fit_report(rep, in.max_chars, lang, p.omitted_lines);
    p.truncated = p.omitted_lines > 0;
    p.report_chars = i18n::text_width(rep);

    const std::string context = one_line(in.context);
    if (!context.empty()) p.user += text("ai.prompt_context", lang, context) + "\n\n";
    p.user += text("ai.report_begin", lang) + "\n" + rep;
    if (rep.empty() || rep.back() != '\n') p.user += "\n";
    p.user += text("ai.report_end", lang) + "\n\n";
    if (p.truncated) p.user += text("ai.truncated_note", lang) + "\n\n";
    switch (in.mode) {
        case PromptMode::Interpret:   p.user += text("ai.task_interpret", lang); break;
        case PromptMode::Article:     p.user += text("ai.task_article", lang); break;
        case PromptMode::Assumptions: p.user += text("ai.task_assumptions", lang); break;
        case PromptMode::Question:    p.user += text("ai.task_question", lang, in.question); break;
    }
    return p;
}

// -------------------------------------------------------------
// Numbers of the answer
// -------------------------------------------------------------

namespace {

struct Reading { double value; int decimals; };
struct Token { std::string written; std::vector<Reading> readings; bool percent = false; };

double to_number(const std::string& s) {
    double v = 0;
    std::from_chars(s.data(), s.data() + s.size(), v);
    return v;
}

bool digit(const std::string& s, size_t i) { return i < s.size() && s[i] >= '0' && s[i] <= '9'; }

// Unsigned numbers; those glued to a letter before them (T1, H2O) are names
std::vector<Token> scan(const std::string& s) {
    std::vector<Token> out;
    for (size_t i = 0; i < s.size();) {
        if (!digit(s, i)) { ++i; continue; }
        size_t b = i;
        std::vector<size_t> seps;
        while (digit(s, i) || ((s[i] == '.' || s[i] == ',') && digit(s, i + 1))) {
            if (!digit(s, i)) seps.push_back(i - b);
            if (++i >= s.size()) break;
        }
        std::string w = s.substr(b, i - b);
        int exponent = 0;
        size_t x = i;
        if (x < s.size() && (s[x] == 'e' || s[x] == 'E')) {
            size_t d = x + 1;
            bool neg = d < s.size() && s[d] == '-';
            if (d < s.size() && (s[d] == '-' || s[d] == '+')) ++d;
            if (digit(s, d)) {
                size_t e = d;
                while (digit(s, e) && e - d < 4) ++e;
                std::from_chars(s.data() + d, s.data() + e, exponent);
                if (neg) exponent = -exponent;
                i = e;
            }
        }
        unsigned char before = b ? (unsigned char)s[b - 1] : ' ';
        if (std::isalpha(before) || before == '_' || before >= 0xC0) continue;

        Token t;
        t.written = s.substr(b, i - b);
        size_t n = i;
        while (n < s.size() && s[n] == ' ') ++n;
        t.percent = n < s.size() && s[n] == '%';
        auto add = [&](const std::string& plain, int decimals) {
            t.readings.push_back({ to_number(plain) * std::pow(10.0, exponent), decimals - exponent });
            if (exponent) t.readings.push_back({ to_number(plain), decimals });        // 1.2 x 10^-5
        };
        std::string digits;
        for (char c : w) if (c != '.' && c != ',') digits += c;
        if (seps.empty()) add(digits, 0);
        else {
            size_t last = seps.back();
            bool same = std::all_of(seps.begin(), seps.end(), [&](size_t k) { return w[k] == w[seps[0]]; });
            if (seps.size() == 1 || !same) {               // the last separator is the decimal one
                std::string whole;
                for (size_t k = 0; k < last; ++k) if (w[k] != '.' && w[k] != ',') whole += w[k];
                add(whole + "." + w.substr(last + 1), (int)(w.size() - last - 1));
            }
            if (same && w.size() - last - 1 == 3) add(digits, 0);      // thousands
        }
        out.push_back(std::move(t));
    }
    return out;
}

} // namespace

std::vector<std::string> unknown_numbers(const std::string& answer, const std::string& sources) {
    std::vector<double> known;
    for (const Token& t : scan(sources)) for (const Reading& r : t.readings) known.push_back(r.value);
    std::sort(known.begin(), known.end());
    auto near_to = [&](double v, double tol) {
        auto it = std::lower_bound(known.begin(), known.end(), v - tol);
        return it != known.end() && *it <= v + tol;
    };
    std::vector<std::string> out;
    for (const Token& t : scan(answer)) {
        bool ok = false;
        for (const Reading& r : t.readings) {
            double v = r.value;
            if (r.decimals <= 0 && v <= 10) ok = true;
            for (double usual : { 0.05, 0.01, 0.001 }) if (std::fabs(v - usual) < 1e-12) ok = true;
            if (t.percent) for (double usual : { 95.0, 99.0, 100.0 }) if (v == usual) ok = true;
            double half = 0.5 * std::pow(10.0, -r.decimals);
            double tol = half * (1 + 1e-6) + std::fabs(v) * 1e-12;
            if (near_to(v, tol)) ok = true;                                      // same or rounded
            if (t.percent && near_to(v / 100, tol / 100)) ok = true;             // R2 = 0.6912 -> 69.12%
            if (ok) break;
        }
        if (!ok && std::find(out.begin(), out.end(), t.written) == out.end()) out.push_back(t.written);
    }
    return out;
}

} // namespace ai
} // namespace datavance
