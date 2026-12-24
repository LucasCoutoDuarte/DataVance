#include "ai_json.h"
#include <charconv>
#include <cmath>

namespace datavance {
namespace ai {

namespace {

const int MAX_DEPTH = 100;

void put_utf8(std::string& o, unsigned cp) {
    if (cp < 0x80) o += (char)cp;
    else if (cp < 0x800) { o += (char)(0xC0 | (cp >> 6)); o += (char)(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { o += (char)(0xE0 | (cp >> 12)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
    else { o += (char)(0xF0 | (cp >> 18)); o += (char)(0x80 | ((cp >> 12) & 0x3F)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
}

// Length of the valid UTF-8 character at s[i], 0 when the bytes are not valid
size_t utf8_length(const std::string& s, size_t i) {
    unsigned char c = (unsigned char)s[i];
    if (c < 0x80) return 1;
    size_t n = c >= 0xC2 && c <= 0xDF ? 2 : (c & 0xF0) == 0xE0 ? 3 : c >= 0xF0 && c <= 0xF4 ? 4 : 0;
    if (n == 0 || i + n > s.size()) return 0;
    for (size_t k = 1; k < n; ++k) if (((unsigned char)s[i + k] & 0xC0) != 0x80) return 0;
    unsigned char d = (unsigned char)s[i + 1];
    if ((c == 0xE0 && d < 0xA0) || (c == 0xED && d > 0x9F) || (c == 0xF0 && d < 0x90) || (c == 0xF4 && d > 0x8F)) return 0;
    return n;
}

class Parser {
public:
    explicit Parser(const std::string& text) : s(text) {}
    bool run(Json& out) {
        if (s.compare(0, 3, "\xEF\xBB\xBF") == 0) p = 3;
        if (!value(out, 0)) return false;
        blanks();
        return p == s.size();
    }

private:
    const std::string& s;
    size_t p = 0;

    void blanks() { while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r')) ++p; }
    bool word(const char* w) {
        size_t n = std::char_traits<char>::length(w);
        if (s.compare(p, n, w) != 0) return false;
        p += n;
        return true;
    }
    bool take(char c) { blanks(); if (p >= s.size() || s[p] != c) return false; ++p; return true; }

    bool value(Json& o, int depth) {
        if (depth > MAX_DEPTH) return false;
        blanks();
        if (p >= s.size()) return false;
        switch (s[p]) {
            case '{': return object(o, depth);
            case '[': return array(o, depth);
            case '"': o.type = Json::Type::String; return string(o.text);
            case 't': o.type = Json::Type::Bool; o.boolean = true; return word("true");
            case 'f': o.type = Json::Type::Bool; return word("false");
            case 'n': return word("null");
            default:  return number(o);
        }
    }

    bool object(Json& o, int depth) {
        o.type = Json::Type::Object;
        ++p;
        if (take('}')) return true;
        do {
            blanks();
            std::pair<std::string, Json> m;
            if (p >= s.size() || s[p] != '"' || !string(m.first) || !take(':') || !value(m.second, depth + 1)) return false;
            o.members.push_back(std::move(m));
        } while (take(','));
        return take('}');
    }

    bool array(Json& o, int depth) {
        o.type = Json::Type::Array;
        ++p;
        if (take(']')) return true;
        do {
            Json v;
            if (!value(v, depth + 1)) return false;
            o.items.push_back(std::move(v));
        } while (take(','));
        return take(']');
    }

    bool digits() {
        size_t b = p;
        while (p < s.size() && s[p] >= '0' && s[p] <= '9') ++p;
        return p > b;
    }

    bool number(Json& o) {
        size_t b = p;
        if (s[p] == '-') ++p;
        if (p < s.size() && s[p] == '0') ++p;
        else if (!digits()) return false;
        if (p < s.size() && s[p] == '.') { ++p; if (!digits()) return false; }
        if (p < s.size() && (s[p] == 'e' || s[p] == 'E')) {
            ++p;
            if (p < s.size() && (s[p] == '+' || s[p] == '-')) ++p;
            if (!digits()) return false;
        }
        o.type = Json::Type::Number;
        std::from_chars(s.data() + b, s.data() + p, o.number);      // out of range keeps 0
        return true;
    }

    bool hex4(unsigned& v) {
        if (p + 4 > s.size()) return false;
        v = 0;
        for (int i = 0; i < 4; ++i, ++p) {
            char c = s[p];
            int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (d < 0) return false;
            v = v * 16 + (unsigned)d;
        }
        return true;
    }

    bool string(std::string& o) {
        o.clear();
        ++p;
        while (p < s.size()) {
            char c = s[p];
            if (c == '"') { ++p; return true; }
            if ((unsigned char)c < 0x20) return false;
            if (c != '\\') {
                size_t n = utf8_length(s, p);
                if (n == 0) { put_utf8(o, 0xFFFD); ++p; }
                else { o.append(s, p, n); p += n; }
                continue;
            }
            if (++p >= s.size()) return false;
            c = s[p++];
            switch (c) {
                case '"': case '\\': case '/': o += c; break;
                case 'b': o += '\b'; break;
                case 'f': o += '\f'; break;
                case 'n': o += '\n'; break;
                case 'r': o += '\r'; break;
                case 't': o += '\t'; break;
                case 'u': {
                    unsigned cp, low;
                    if (!hex4(cp)) return false;
                    if (cp >= 0xD800 && cp <= 0xDBFF) {              // surrogate pair
                        size_t back = p;
                        if (s.compare(p, 2, "\\u") == 0) {
                            p += 2;
                            if (!hex4(low)) return false;
                            if (low >= 0xDC00 && low <= 0xDFFF) cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                            else { p = back; cp = 0xFFFD; }
                        } else cp = 0xFFFD;
                    } else if (cp >= 0xDC00 && cp <= 0xDFFF) cp = 0xFFFD;
                    put_utf8(o, cp);
                    break;
                }
                default: return false;
            }
        }
        return false;
    }
};

// Text of a "content" field: a string, or a list of {"type":"text","text":"..."}
std::string content_text(const Json* c) {
    if (!c) return "";
    if (c->is_string()) return c->text;
    std::string o;
    for (const Json& part : c->items) {
        const Json* t = part.get("text");
        if (t && t->is_string()) o += t->text;
    }
    return o;
}

} // namespace

const Json* Json::get(const char* key) const {
    for (const auto& m : members) if (m.first == key) return &m.second;
    return nullptr;
}

const Json* Json::at(size_t i) const { return i < items.size() ? &items[i] : nullptr; }

bool json_parse(const std::string& text, Json& out) {
    out = Json();
    if (Parser(text).run(out)) return true;
    out = Json();
    return false;
}

std::string json_quote(const std::string& s) {
    static const char* H = "0123456789abcdef";
    std::string o = "\"";
    for (size_t i = 0; i < s.size();) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20 || c == 0x7F || c == '"' || c == '\\') {
            switch (c) {
                case '"': o += "\\\""; break;
                case '\\': o += "\\\\"; break;
                case '\b': o += "\\b"; break;
                case '\f': o += "\\f"; break;
                case '\n': o += "\\n"; break;
                case '\r': o += "\\r"; break;
                case '\t': o += "\\t"; break;
                default: o += "\\u00"; o += H[c >> 4]; o += H[c & 15];
            }
            ++i;
            continue;
        }
        size_t n = utf8_length(s, i);
        if (n == 0) { o += "\xEF\xBF\xBD"; ++i; }
        else { o.append(s, i, n); i += n; }
    }
    return o + "\"";
}

std::string json_number(double v) {
    if (!std::isfinite(v)) return "0";
    char b[64];
    auto r = std::to_chars(b, b + sizeof(b), v);
    return std::string(b, r.ptr);
}

std::string read_error(const Json& root) {
    const Json* r = root.type == Json::Type::Array ? root.at(0) : &root;      // Gemini wraps the error in a list
    if (!r) return "";
    const Json* e = r->get("error");
    if (!e || e->type == Json::Type::Null) return "";
    if (e->is_string()) return e->text;
    const Json* m = e->get("message");
    if (m && m->is_string() && !m->text.empty()) return m->text;
    return e->type == Json::Type::Object ? "error" : "";
}

ChatPiece read_chat(const std::string& body) {
    ChatPiece c;
    Json root;
    if (!json_parse(body, root)) return c;
    c.valid = true;
    c.error = read_error(root);
    const Json* list = root.get("choices");
    const Json* first = list ? list->at(0) : nullptr;
    if (first) {
        const Json* m = first->get("message");
        if (!m) m = first->get("delta");
        if (m) {
            c.content = content_text(m->get("content"));
            const Json* r = m->get("reasoning_content");
            if (!r) r = m->get("reasoning");
            if (r && r->is_string()) c.reasoning = r->text;
        }
        const Json* f = first->get("finish_reason");
        if (f && f->is_string()) c.finish_reason = f->text;
    }
    const Json* u = root.get("usage");
    const Json* pt = u ? u->get("prompt_tokens") : nullptr;
    if (pt && pt->type == Json::Type::Number && pt->number >= 0 && pt->number < 1e9) c.prompt_tokens = (int)pt->number;
    return c;
}

bool read_models(const std::string& body, std::vector<std::string>& ids) {
    ids.clear();
    Json root;
    if (!json_parse(body, root)) return false;
    const Json* data = root.get("data");
    if (!data || data->type != Json::Type::Array) return false;
    for (const Json& m : data->items) {
        const Json* id = m.get("id");
        if (id && id->is_string() && !id->text.empty()) ids.push_back(id->text);
    }
    return true;
}

} // namespace ai
} // namespace datavance
