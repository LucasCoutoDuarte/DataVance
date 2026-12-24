#include "ai_config.h"
#include <windows.h>
#include <wincrypt.h>
#include <algorithm>
#include <charconv>
#include "ai_json.h"

namespace datavance {
namespace ai {

using i18n::narrow;
using i18n::widen;

const std::vector<ProviderInfo>& providers() {
    static const std::vector<ProviderInfo> P = {
        { Provider::LM_STUDIO,  "lmstudio",   "LM Studio",      "http://localhost:1234/v1" },
        { Provider::OLLAMA,     "ollama",     "Ollama",         "http://localhost:11434/v1" },
        { Provider::LLAMA_CPP,  "llamacpp",   "llama.cpp",      "http://localhost:8080/v1" },
        { Provider::OPENAI,     "openai",     "OpenAI",         "https://api.openai.com/v1" },
        { Provider::GEMINI,     "gemini",     "Google Gemini",  "https://generativelanguage.googleapis.com/v1beta/openai" },
        { Provider::GROQ,       "groq",       "Groq",           "https://api.groq.com/openai/v1" },
        { Provider::DEEPSEEK,   "deepseek",   "DeepSeek",       "https://api.deepseek.com/v1" },
        { Provider::OPENROUTER, "openrouter", "OpenRouter",     "https://openrouter.ai/api/v1" },
        { Provider::CUSTOM,     "custom",     "ai.custom",      "http://localhost:8000/v1" },
    };
    return P;
}

const ProviderInfo& preset_of(Provider p) {
    size_t i = (size_t)p;
    return providers()[i < providers().size() ? i : 0];
}

// -------------------------------------------------------------
// Addresses
// -------------------------------------------------------------

namespace {

std::string lower(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
    return s;
}

std::string trimmed(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && (unsigned char)s[b] <= ' ') ++b;
    while (e > b && (unsigned char)s[e - 1] <= ' ') --e;
    return s.substr(b, e - b);
}

bool ends_with(const std::string& s, const std::string& t) {
    return s.size() >= t.size() && s.compare(s.size() - t.size(), t.size(), t) == 0;
}

bool to_int(const std::string& s, int& v) {
    auto r = std::from_chars(s.data(), s.data() + s.size(), v);
    return !s.empty() && r.ec == std::errc() && r.ptr == s.data() + s.size();
}

} // namespace

UrlParts parse_url(const std::string& url) {
    UrlParts u;
    for (unsigned char c : url) if (c <= ' ' || c == 0x7F || c == '\\') return u;
    std::string low = lower(url.substr(0, 8));
    size_t p;
    if (low.compare(0, 7, "http://") == 0) p = 7;
    else if (low == "https://") { p = 8; u.https = true; }
    else return u;
    size_t end = url.find_first_of("/?#", p);
    std::string auth = url.substr(p, end == std::string::npos ? std::string::npos : end - p);
    if (end != std::string::npos) u.path = url.substr(end, url.find_first_of("?#", end) - end);
    if (auth.empty() || auth.find('@') != std::string::npos) return u;

    std::string port;
    if (auth[0] == '[') {
        size_t close = auth.find(']');
        if (close == std::string::npos || close == 1) return u;
        u.host = lower(auth.substr(1, close - 1));
        if (u.host.find_first_not_of("0123456789abcdef:.") != std::string::npos) return u;
        std::string rest = auth.substr(close + 1);
        if (!rest.empty()) {
            if (rest[0] != ':') return u;
            port = rest.substr(1);
            u.explicit_port = true;
        }
    } else {
        size_t colon = auth.find(':');
        u.host = lower(auth.substr(0, colon));
        if (colon != std::string::npos) { port = auth.substr(colon + 1); u.explicit_port = true; }
        if (u.host.empty() || u.host.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-_") != std::string::npos) return u;
    }
    u.port = u.https ? 443 : 80;
    if (u.explicit_port && (!to_int(port, u.port) || u.port < 1 || u.port > 65535)) return u;
    u.valid = true;
    return u;
}

bool is_loopback_host(const std::string& host) {
    if (host == "localhost" || host == "::1") return true;
    // 127.0.0.0/8 written as exactly four decimal numbers
    int parts = 0;
    size_t p = 0;
    while (true) {
        size_t dot = host.find('.', p);
        std::string n = host.substr(p, dot == std::string::npos ? std::string::npos : dot - p);
        int v = -1;
        if (n.size() > 3 || (n.size() > 1 && n[0] == '0') || !to_int(n, v) || v < 0 || v > 255) return false;
        if (parts == 0 && v != 127) return false;
        ++parts;
        if (dot == std::string::npos) break;
        p = dot + 1;
    }
    return parts == 4;
}

bool is_localhost_url(const std::string& url) {
    UrlParts u = parse_url(url);
    return u.valid && is_loopback_host(u.host);
}

std::string normalize_base_url(const std::string& raw) {
    std::string s = trimmed(raw);
    if (s.empty()) return "";
    if (s.find("://") == std::string::npos) {
        UrlParts u = parse_url("http://" + s);
        s = (u.valid && is_loopback_host(u.host) ? "http://" : "https://") + s;
    }
    s = s.substr(0, s.find_first_of("?#"));
    size_t host = s.find("://") + 3;
    auto strip = [&] { while (s.size() > host && s.back() == '/') s.pop_back(); };
    strip();
    for (const char* tail : { "/chat/completions", "/completions", "/models" })
        if (ends_with(lower(s), tail)) { s.resize(s.size() - std::char_traits<char>::length(tail)); strip(); break; }
    if (s.find('/', host) == std::string::npos) s += "/v1";
    return s;
}

std::string endpoint(const AIConfig& c, const char* what) { return normalize_base_url(c.base_url) + "/" + what; }

UrlCheck check_address(const AIConfig& c) {
    UrlParts u = parse_url(normalize_base_url(c.base_url));
    if (!u.valid) return UrlCheck::Invalid;
    bool local = is_loopback_host(u.host);
    if (c.strict_local_only && !local) return UrlCheck::BlockedByLocalMode;
    if (!local && !u.https && !c.api_key.empty()) return UrlCheck::KeyOverPlainHttp;
    return UrlCheck::Ok;
}

// -------------------------------------------------------------
// Key
// -------------------------------------------------------------

bool encrypt_secret(const std::string& plain, std::string& hex) {
    hex.clear();
    if (plain.empty()) return true;
    DATA_BLOB in = { (DWORD)plain.size(), (BYTE*)plain.data() }, out = {};
    if (!CryptProtectData(&in, NULL, NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out)) return false;
    static const char* H = "0123456789abcdef";
    for (DWORD i = 0; i < out.cbData; ++i) { hex += H[out.pbData[i] >> 4]; hex += H[out.pbData[i] & 15]; }
    LocalFree(out.pbData);
    return true;
}

bool decrypt_secret(const std::string& hex, std::string& plain) {
    plain.clear();
    if (hex.empty()) return true;
    if (hex.size() % 2) return false;
    std::string raw;
    for (size_t i = 0; i < hex.size(); i += 2) {
        unsigned v = 0;
        auto r = std::from_chars(hex.data() + i, hex.data() + i + 2, v, 16);
        if (r.ec != std::errc() || r.ptr != hex.data() + i + 2) return false;
        raw += (char)v;
    }
    DATA_BLOB in = { (DWORD)raw.size(), (BYTE*)raw.data() }, out = {};
    if (!CryptUnprotectData(&in, NULL, NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out)) return false;
    plain.assign((const char*)out.pbData, out.cbData);
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    return true;
}

// -------------------------------------------------------------
// ai_config.ini
// -------------------------------------------------------------

namespace {

std::wstring file_of(const std::wstring& dir) { return dir + L"\\ai_config.ini"; }

std::string read(const std::wstring& dir, const char* section, const char* key, const std::string& def = "") {
    std::vector<wchar_t> buf(16384);
    GetPrivateProfileStringW(widen(section).c_str(), widen(key).c_str(), widen(def).c_str(), buf.data(), (DWORD)buf.size(), file_of(dir).c_str());
    return narrow(buf.data());
}

bool write(const std::wstring& dir, const char* section, const char* key, std::string v) {
    v.erase(std::remove_if(v.begin(), v.end(), [](unsigned char c) { return c < ' '; }), v.end());      // one line each
    return WritePrivateProfileStringW(widen(section).c_str(), widen(key).c_str(), widen(v).c_str(), file_of(dir).c_str()) != 0;
}

// The profile functions only keep every character when the file starts as UTF-16
bool prepare(const std::wstring& dir) {
    if (dir.empty()) return false;
    CreateDirectoryW(dir.c_str(), NULL);
    HANDLE h = CreateFileW(file_of(dir).c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_EXISTS;
    DWORD n = 0;
    BOOL ok = WriteFile(h, L"\xFEFF", 2, &n, NULL);
    CloseHandle(h);
    return ok && n == 2;
}

int read_int(const std::wstring& dir, const char* key, int def, int lo, int hi) {
    int v = def;
    if (!to_int(read(dir, "general", key), v)) return def;
    return v < lo || v > hi ? def : v;
}

} // namespace

bool is_configured(const std::wstring& dir) { return !dir.empty() && !read(dir, "general", "provider").empty(); }

AIConfig load_provider(const AIConfig& general, Provider p, const std::wstring& dir) {
    AIConfig c = general;
    const ProviderInfo& info = preset_of(p);
    c.provider = info.id;
    c.base_url = info.url;
    c.model.clear();
    c.api_key.clear();
    if (dir.empty()) return c;
    c.base_url = read(dir, info.code, "url", info.url);
    c.model = read(dir, info.code, "model");
    if (!decrypt_secret(read(dir, info.code, "key"), c.api_key)) c.api_key.clear();       // another user or computer
    return c;
}

AIConfig load_config(const std::wstring& dir) {
    AIConfig c;
    if (dir.empty()) return c;
    std::string code = read(dir, "general", "provider");
    Provider p = Provider::LM_STUDIO;
    for (const auto& i : providers()) if (code == i.code) p = i.id;
    std::string t = read(dir, "general", "temperature");
    double v = 0;
    auto r = std::from_chars(t.data(), t.data() + t.size(), v);
    if (!t.empty() && r.ec == std::errc() && v >= 0 && v <= 2) c.temperature = v;
    c.max_tokens = read_int(dir, "max_tokens", c.max_tokens, 16, 200000);
    c.timeout_sec = read_int(dir, "timeout_sec", c.timeout_sec, 5, 3600);
    c.context_chars = read_int(dir, "context_chars", c.context_chars, 2000, 1000000);
    c.use_streaming = read_int(dir, "streaming", 1, 0, 1) != 0;
    c.strict_local_only = read_int(dir, "strict_local_only", 0, 0, 1) != 0;
    return load_provider(c, p, dir);
}

bool save_config(const AIConfig& c, const std::wstring& dir) {
    std::string hex;
    if (!encrypt_secret(c.api_key, hex) || !prepare(dir)) return false;
    const char* s = preset_of(c.provider).code;
    return write(dir, "general", "provider", s)
        && write(dir, "general", "temperature", json_number(c.temperature))
        && write(dir, "general", "max_tokens", std::to_string(c.max_tokens))
        && write(dir, "general", "timeout_sec", std::to_string(c.timeout_sec))
        && write(dir, "general", "context_chars", std::to_string(c.context_chars))
        && write(dir, "general", "streaming", c.use_streaming ? "1" : "0")
        && write(dir, "general", "strict_local_only", c.strict_local_only ? "1" : "0")
        && write(dir, s, "url", normalize_base_url(c.base_url))
        && write(dir, s, "model", trimmed(c.model))
        && write(dir, s, "key", hex);
}

std::string consent_server(const UrlParts& u) { return (u.https ? "https://" : "http://") + u.host; }

bool has_consent(const std::string& server, const std::wstring& dir) {
    if (dir.empty() || server.empty()) return false;
    const std::string host = server.compare(0, 8, "https://") == 0 ? server.substr(8) : server;
    if (host.find("://") != std::string::npos) return read(dir, "cloud_consent", host.c_str()) == "1";       // http
    return read(dir, "cloud_consent", ("https://" + host).c_str()) == "1" || read(dir, "cloud_consent", host.c_str()) == "1";
}

bool add_consent(const std::string& server, const std::wstring& dir) {
    if (server.empty() || !prepare(dir)) return false;
    const std::string key = server.find("://") == std::string::npos ? "https://" + server : server;
    return write(dir, "cloud_consent", key.c_str(), "1");
}

} // namespace ai
} // namespace datavance
