#include "ai_client.h"
#include <windows.h>
#include <wininet.h>
#include <algorithm>
#include <chrono>

namespace datavance {
namespace ai {

using i18n::widen;
using i18n::narrow;

// -------------------------------------------------------------
// Cancelling
// -------------------------------------------------------------

void CancelToken::cancel() {
    std::vector<void*> h;
    {
        std::lock_guard<std::mutex> g(lock);
        flag = true;
        h.swap(open);
    }
    for (auto i = h.rbegin(); i != h.rend(); ++i) InternetCloseHandle((HINTERNET)*i);
}

bool CancelToken::add(void* handle) {
    if (!handle) return false;
    {
        std::lock_guard<std::mutex> g(lock);
        if (!flag) { open.push_back(handle); return true; }
    }
    InternetCloseHandle((HINTERNET)handle);
    return false;
}

void CancelToken::close(void* handle) {
    {
        std::lock_guard<std::mutex> g(lock);
        auto i = std::find(open.begin(), open.end(), handle);
        if (i == open.end()) return;                 // cancel() already closed it
        open.erase(i);
    }
    InternetCloseHandle((HINTERNET)handle);
}

// -------------------------------------------------------------
// Answer
// -------------------------------------------------------------

void AnswerReader::feed(const char* data, size_t n) {
    buffer.append(data, n);
    if (!decided) {
        size_t p = buffer.find_first_not_of(" \t\r\n");
        if (p == std::string::npos) return;
        decided = true;
        as_events = buffer[p] != '{' && buffer[p] != '[' && buffer[p] != '<' && (unsigned char)buffer[p] != 0xEF;
    }
    if (!as_events) return;                          // one JSON: read at the end
    size_t b = 0, e;
    while ((e = buffer.find('\n', b)) != std::string::npos) {
        line(buffer.substr(b, e - b));
        b = e + 1;
    }
    buffer.erase(0, b);
}

void AnswerReader::finish() {
    if (as_events) line(buffer);
    else if (!buffer.empty()) piece(read_chat(buffer));
    buffer.clear();
    if (think == Think::Start && !pending.empty()) { std::string s; s.swap(pending); think = Think::Answer; show(s); }
    pending.clear();
    size_t close = text.find("</think>");            // some servers leave out the opening mark
    if (close != std::string::npos) { text.erase(0, close + 8); had_reasoning = true; }
    size_t b = text.find_first_not_of(" \t\r\n"), e = text.find_last_not_of(" \t\r\n");
    text = b == std::string::npos ? "" : text.substr(b, e - b + 1);
}

void AnswerReader::line(std::string s) {
    if (!s.empty() && s.back() == '\r') s.pop_back();
    if (s.compare(0, 5, "data:") != 0) return;       // comments, "event:", blank lines
    size_t p = s.find_first_not_of(' ', 5);
    if (p == std::string::npos) return;
    s.erase(0, p);
    if (s == "[DONE]") { saw_done = true; return; }
    if (!saw_done) piece(read_chat(s));
}

void AnswerReader::piece(const ChatPiece& c) {
    if (!c.valid) return;
    any_json = true;
    if (!c.error.empty()) error = c.error;
    const bool knew = had_reasoning;
    if (!c.reasoning.empty()) had_reasoning = true;
    if (!c.finish_reason.empty()) finish_reason = c.finish_reason;
    if (c.prompt_tokens >= 0) prompt_tokens = c.prompt_tokens;
    if (!c.content.empty()) content(c.content);
    if (had_reasoning && !knew && text.empty() && on_text) on_text("");
}

// Models that write "<think>...</think>" before the answer. A loop, not recursion: the server decides how many blocks come
void AnswerReader::content(const std::string& s) {
    if (think == Think::Answer) { show(s); return; }
    pending += s;
    static const std::string open = "<think>", close = "</think>";
    size_t at = 0;                                   // start of what was not consumed yet
    while (at < pending.size()) {
        if (think == Think::Start) {
            const size_t p = pending.find_first_not_of(" \t\r\n", at);      // skips the blanks before and between blocks
            if (p == std::string::npos) break;
            if (pending.compare(p, open.size(), open) == 0) { think = Think::Inside; had_reasoning = true; at = p + open.size(); }
            else if (pending.size() - p < open.size() && open.compare(0, pending.size() - p, pending, p, std::string::npos) == 0) break;
            else { const std::string t = pending.substr(p); pending.clear(); think = Think::Answer; show(t); return; }
        }
        const size_t end = pending.find(close, at);
        if (end == std::string::npos) break;
        at = end + close.size();
        think = Think::Start;
    }
    pending.erase(0, at);
}

void AnswerReader::show(const std::string& s) {
    text += s;
    if (on_text) on_text(s);
}

// -------------------------------------------------------------
// Request
// -------------------------------------------------------------

std::string chat_body(const AIConfig& c, const std::string& system, const std::string& user, const ChatFormat& f) {
    std::string b = "{";
    if (!c.model.empty()) b += "\"model\":" + json_quote(c.model) + ",";
    b += "\"messages\":[{\"role\":\"system\",\"content\":" + json_quote(system) + "},{\"role\":\"user\",\"content\":" + json_quote(user) + "}]";
    if (f.temperature) b += ",\"temperature\":" + json_number(c.temperature);
    b += std::string(f.completion_tokens ? ",\"max_completion_tokens\":" : ",\"max_tokens\":") + std::to_string(c.max_tokens);
    b += f.stream ? ",\"stream\":true" : ",\"stream\":false";
    if (f.stream && f.usage) b += ",\"stream_options\":{\"include_usage\":true}";
    return b + "}";
}

bool adapt_format(const std::string& message, ChatFormat& f) {
    std::string m = message;
    for (char& ch : m) if (ch >= 'A' && ch <= 'Z') ch = (char)(ch + 32);
    auto says = [&](const char* w) { return m.find(w) != std::string::npos; };
    if (f.usage && f.stream && (says("stream_options") || says("include_usage"))) { f.usage = false; return true; }
    if (!f.completion_tokens && (says("max_completion_tokens") || (says("max_tokens") && says("support")))) { f.completion_tokens = true; return true; }
    if (f.temperature && says("temperature")) { f.temperature = false; return true; }
    if (f.stream && says("stream")) { f.stream = false; return true; }
    return false;
}

bool is_certificate_error(unsigned long wininet_code) {
    switch (wininet_code) {
        case ERROR_INTERNET_SEC_CERT_DATE_INVALID:
        case ERROR_INTERNET_SEC_CERT_CN_INVALID:
        case ERROR_INTERNET_INVALID_CA:
        case ERROR_INTERNET_SEC_CERT_ERRORS:
        case ERROR_INTERNET_SEC_CERT_NO_REV:
        case ERROR_INTERNET_SEC_CERT_REV_FAILED:
        case ERROR_INTERNET_SEC_CERT_REVOKED:
        case ERROR_INTERNET_SEC_INVALID_CERT:
        case ERROR_INTERNET_SECURITY_CHANNEL_ERROR:
        case ERROR_INTERNET_CLIENT_AUTH_CERT_NEEDED: return true;
        default: return false;
    }
}

namespace {

const size_t MAX_BODY = 16u << 20;

ErrorKind kind_of(DWORD e) {
    switch (e) {
        case ERROR_INTERNET_TIMEOUT: return ErrorKind::Timeout;
        case ERROR_INTERNET_OPERATION_CANCELLED: return ErrorKind::Cancelled;
        case ERROR_HTTP_INVALID_SERVER_RESPONSE: return ErrorKind::BadAnswer;
        default: return is_certificate_error(e) ? ErrorKind::Certificate : ErrorKind::Offline;
    }
}

ErrorKind kind_of_status(int s) {
    if (s >= 200 && s < 300) return ErrorKind::None;
    if (s >= 300 && s < 400) return ErrorKind::Redirect;
    if (s == 401 || s == 403) return ErrorKind::Auth;
    if (s == 404) return ErrorKind::NotFound;
    if (s == 408 || s == 504) return ErrorKind::Timeout;
    if (s == 429) return ErrorKind::RateLimit;
    if (s >= 500) return ErrorKind::Server;
    return ErrorKind::Http;
}

// Message of the server: one line, short and without the key
std::string clean(std::string m, const std::string& key) {
    if (!key.empty()) for (size_t p = m.find(key); p != std::string::npos; p = m.find(key, p + 3)) m.replace(p, key.size(), "***");
    for (char& ch : m) if ((unsigned char)ch < ' ') ch = ' ';
    return i18n::clip(m, 300, "...");
}

// One exchange. Every byte of the body goes to on_data; returning false stops the reading
void exchange(AIResult& r, const AIConfig& c, const char* what, const std::string* body, int timeout_ms,
              const std::function<bool(const char*, size_t)>& on_data, CancelToken& cancel) {
    r.error = ErrorKind::None;
    r.http_status = 0;
    r.system_code = 0;
    const std::string url = endpoint(c, what);
    const UrlParts u = parse_url(url);
    r.address = u.host + ":" + std::to_string(u.port);
    switch (check_address(c)) {
        case UrlCheck::Invalid: r.error = ErrorKind::InvalidAddress; return;
        case UrlCheck::BlockedByLocalMode: r.error = ErrorKind::BlockedByLocalMode; return;
        case UrlCheck::KeyOverPlainHttp: r.error = ErrorKind::KeyOverPlainHttp; return;
        case UrlCheck::Ok: break;
    }
    // Windows has to read the same host in the address
    wchar_t host[512] = {};
    URL_COMPONENTSW uc = {};
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host;
    uc.dwHostNameLength = 512;
    if (!InternetCrackUrlW(widen(url).c_str(), 0, 0, &uc)) { r.error = ErrorKind::InvalidAddress; return; }
    std::string seen = narrow(host);
    for (char& ch : seen) if (ch >= 'A' && ch <= 'Z') ch = (char)(ch + 32);
    if (seen.size() > 2 && seen[0] == '[') seen = seen.substr(1, seen.size() - 2);
    if (seen != u.host || uc.nPort != u.port) { r.error = ErrorKind::InvalidAddress; return; }

    auto failed = [&] {
        r.system_code = GetLastError();
        r.error = cancel.cancelled() ? ErrorKind::Cancelled : kind_of(r.system_code);
    };
    const bool local = is_loopback_host(u.host);
    void* net = InternetOpenW(L"DataVance", local ? INTERNET_OPEN_TYPE_DIRECT : INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
    if (!cancel.add(net)) { failed(); return; }
    auto option = [](void* h, DWORD id, DWORD v) { InternetSetOptionW((HINTERNET)h, id, &v, sizeof(v)); };
    option(net, INTERNET_OPTION_CONNECT_TIMEOUT, 15000);
    option(net, INTERNET_OPTION_CONNECT_RETRIES, 1);
    option(net, INTERNET_OPTION_SEND_TIMEOUT, 30000);
    option(net, INTERNET_OPTION_RECEIVE_TIMEOUT, (DWORD)timeout_ms);

    // "localhost" may be IPv4 or IPv6, and WinINet gives up on the first one: LM Studio and Ollama answer on 127.0.0.1
    std::vector<std::wstring> hosts = { u.host.find(':') != std::string::npos ? L"[" + widen(u.host) + L"]" : widen(u.host) };
    if (u.host == "localhost" && !u.https) hosts = { L"127.0.0.1", L"[::1]" };
    void *con = NULL, *req = NULL;
    for (const std::wstring& h : hosts) {
        cancel.close(req);
        cancel.close(con);
        con = req = NULL;
        con = InternetConnectW((HINTERNET)net, h.c_str(), (INTERNET_PORT)u.port, NULL, NULL, INTERNET_SERVICE_HTTP, 0, 0);
        if (!cancel.add(con)) { failed(); break; }
        // No redirect: the report and the key only go to the address that was checked
        DWORD flags = INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_PRAGMA_NOCACHE | INTERNET_FLAG_NO_AUTO_REDIRECT |
                      INTERNET_FLAG_NO_COOKIES | INTERNET_FLAG_NO_AUTH | INTERNET_FLAG_NO_UI | (u.https ? INTERNET_FLAG_SECURE : 0);
        req = HttpOpenRequestW((HINTERNET)con, body ? L"POST" : L"GET", widen(u.path).c_str(), NULL, NULL, NULL, flags, 0);
        if (!cancel.add(req)) { failed(); break; }
        option(req, INTERNET_OPTION_RECEIVE_TIMEOUT, (DWORD)timeout_ms);
        std::wstring head = L"Accept: application/json, text/event-stream\r\n";
        if (body) head += L"Content-Type: application/json; charset=utf-8\r\n";
        if (!c.api_key.empty()) {
            std::string key;
            for (unsigned char ch : c.api_key) if (ch > ' ') key += (char)ch;
            head += L"Authorization: Bearer " + widen(key) + L"\r\n";
        }
        BOOL sent = HttpSendRequestW((HINTERNET)req, head.c_str(), (DWORD)head.size(), body ? (LPVOID)body->data() : NULL, body ? (DWORD)body->size() : 0);
        DWORD code = GetLastError();
        SecureZeroMemory(&head[0], head.size() * sizeof(wchar_t));
        SetLastError(code);
        if (!sent && code == ERROR_INTERNET_CANNOT_CONNECT && &h != &hosts.back() && !cancel.cancelled()) continue;
        if (!sent || cancel.cancelled()) { failed(); break; }

        DWORD status = 0, size = sizeof(status);
        if (!HttpQueryInfoW((HINTERNET)req, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &status, &size, NULL)) { failed(); break; }
        r.http_status = (int)status;
        r.error = kind_of_status(r.http_status);

        std::string refusal;
        std::vector<char> buf(16384);
        size_t total = 0;
        while (true) {
            DWORD ready = 0, got = 0;
            if (!InternetQueryDataAvailable((HINTERNET)req, &ready, 0, 0)) { ErrorKind was = r.error; failed(); if (was != ErrorKind::None && r.error != ErrorKind::Cancelled) r.error = was; break; }
            if (ready == 0) break;
            if (!InternetReadFile((HINTERNET)req, buf.data(), std::min<DWORD>(ready, (DWORD)buf.size()), &got)) { ErrorKind was = r.error; failed(); if (was != ErrorKind::None && r.error != ErrorKind::Cancelled) r.error = was; break; }
            if (got == 0) break;
            if (cancel.cancelled()) { r.error = ErrorKind::Cancelled; break; }
            if ((total += got) > MAX_BODY) { r.error = ErrorKind::BadAnswer; break; }
            if (r.error != ErrorKind::None) refusal.append(buf.data(), got);
            else if (!on_data(buf.data(), got)) break;
        }
        if (cancel.cancelled()) r.error = ErrorKind::Cancelled;
        if (!refusal.empty()) {
            Json j;
            if (json_parse(refusal, j)) r.server_message = read_error(j);
        }
        break;
    }
    cancel.close(req);
    cancel.close(con);
    cancel.close(net);
    r.server_message = clean(r.server_message, c.api_key);
}

struct Clock {
    std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
    double seconds() const { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); }
};

// Characters without counting again the runs of spaces and dashes of the tables
size_t dense_size(const std::string& s) {
    size_t n = 0;
    for (size_t i = 0; i < s.size(); ++i) if (((unsigned char)s[i] & 0xC0) != 0x80 && (i == 0 || s[i] != s[i - 1])) ++n;
    return n;
}

} // namespace

AIResult fetch_models(const AIConfig& c, CancelToken& cancel) {
    AIResult r;
    Clock clock;
    std::string body;
    exchange(r, c, "models", nullptr, std::min(c.timeout_sec, 30) * 1000, [&](const char* d, size_t n) { body.append(d, n); return true; }, cancel);
    if (r.ok() && !read_models(body, r.models)) {
        Json j;
        if (json_parse(body, j)) r.server_message = clean(read_error(j), c.api_key);
        r.error = ErrorKind::BadAnswer;
    }
    r.seconds = clock.seconds();
    return r;
}

AIResult send_chat_completion(const AIConfig& c, const std::string& system, const std::string& user,
                              const AnswerReader::OnText& on_text, CancelToken& cancel) {
    AIResult r;
    Clock clock;
    ChatFormat f;
    f.stream = c.use_streaming;
    for (int attempt = 0; attempt < 5; ++attempt) {
        r = AIResult();
        AnswerReader a(on_text);
        const std::string body = chat_body(c, system, user, f);
        exchange(r, c, "chat/completions", &body, c.timeout_sec * 1000,
                 [&](const char* d, size_t n) { a.feed(d, n); return !a.done(); }, cancel);
        if ((r.http_status == 400 || r.http_status == 422) && r.error == ErrorKind::Http && adapt_format(r.server_message, f)) continue;
        a.finish();
        r.text = a.text;
        r.finish_reason = a.finish_reason;
        r.had_reasoning = a.had_reasoning;
        r.prompt_tokens = a.prompt_tokens;
        if (!r.ok()) {
            // Connection lost in the middle: what already came is kept, marked as incomplete
            if (r.http_status == 200 && !r.text.empty()) r.incomplete = true;
            break;
        }
        if (!a.error.empty()) {
            r.error = ErrorKind::Server;
            r.server_message = clean(a.error, c.api_key);
            r.incomplete = !r.text.empty();
            break;
        }
        if (!a.any_json) { r.error = ErrorKind::BadAnswer; break; }
        if (r.text.empty()) { r.error = ErrorKind::EmptyAnswer; break; }
        if (a.as_events && !a.saw_done && a.finish_reason.empty()) r.incomplete = true;
        if (r.prompt_tokens > 0) r.maybe_cut = (size_t)r.prompt_tokens < (dense_size(system) + dense_size(user)) / 7;
        break;
    }
    r.seconds = clock.seconds();
    return r;
}

std::string describe(const AIResult& r, const AIConfig& c) {
    std::string m;
    const bool local = is_localhost_url(normalize_base_url(c.base_url));
    switch (r.error) {
        case ErrorKind::None: return "";
        case ErrorKind::InvalidAddress: m = tr("ai.err_address"); break;
        case ErrorKind::BlockedByLocalMode: m = trf("ai.err_local_only", { r.address }); break;
        case ErrorKind::KeyOverPlainHttp: m = trf("ai.err_plain_http", { r.address }); break;
        case ErrorKind::Offline: m = trf(local ? "ai.err_offline_local" : "ai.err_offline", { r.address }); break;
        case ErrorKind::Timeout: m = trf(local ? "ai.err_timeout_local" : "ai.err_timeout", { std::to_string(c.timeout_sec) }); break;
        case ErrorKind::Cancelled: return tr("ai.err_cancelled");
        case ErrorKind::Certificate: m = trf("ai.err_certificate", { r.address }); break;
        case ErrorKind::Auth: m = trf("ai.err_auth", { std::to_string(r.http_status) }); break;
        case ErrorKind::NotFound: m = tr("ai.err_not_found"); break;
        case ErrorKind::RateLimit: m = tr("ai.err_rate"); break;
        case ErrorKind::Server: m = trf("ai.err_server", { r.http_status == 200 ? "-" : std::to_string(r.http_status) }); break;
        case ErrorKind::Http: m = trf("ai.err_http", { std::to_string(r.http_status) }); break;
        case ErrorKind::Redirect: m = trf("ai.err_redirect", { r.address }); break;
        case ErrorKind::BadAnswer: m = tr("ai.err_answer"); break;
        case ErrorKind::EmptyAnswer: m = tr(r.had_reasoning || r.finish_reason == "length" ? "ai.err_only_reasoning" : "ai.err_empty"); break;
    }
    if (!r.server_message.empty()) m += "\n" + trf("ai.server_said", { r.server_message });
    return m;
}

} // namespace ai
} // namespace datavance
