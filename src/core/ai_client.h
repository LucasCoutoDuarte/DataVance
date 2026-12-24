#pragma once
// AI assistant: HTTP client (WinINet) for OpenAI-compatible servers, in the cloud or on this computer.
// The calls block: they are made from a worker thread. No window and no translated text is touched while they run.

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <vector>
#include "ai_config.h"
#include "ai_json.h"

namespace datavance {
namespace ai {

enum class ErrorKind {
    None, InvalidAddress, BlockedByLocalMode, KeyOverPlainHttp, Offline, Timeout, Cancelled, Certificate,
    Auth, NotFound, RateLimit, Server, Http, Redirect, BadAnswer, EmptyAnswer
};

struct AIResult {
    ErrorKind error = ErrorKind::None;
    int http_status = 0;
    unsigned long system_code = 0;          // WinINet
    std::string server_message;             // as sent by the server, without the key
    std::string address;                    // host:port
    std::string text;                       // answer, without the reasoning of the model
    std::string finish_reason;
    bool had_reasoning = false;
    bool incomplete = false;                // the connection ended before the answer did
    bool maybe_cut = false;                 // the server read far fewer tokens than were sent
    int prompt_tokens = -1;
    std::vector<std::string> models;
    double seconds = 0;
    bool ok() const { return error == ErrorKind::None; }
};
bool is_certificate_error(unsigned long wininet_code);
std::string describe(const AIResult& r, const AIConfig& c);        // message for the user, in the current language

// Cancelling closes the open handles, which wakes the thread that is waiting on them
class CancelToken {
public:
    void cancel();
    bool cancelled() const { return flag; }
    bool add(void* handle);                  // false (and closes it) when already cancelled
    void close(void* handle);
private:
    std::atomic<bool> flag{ false };
    std::mutex lock;
    std::vector<void*> open;
};

// Joins the pieces of an answer: server-sent events or a single JSON, cut at any byte
class AnswerReader {
public:
    using OnText = std::function<void(const std::string&)>;        // new visible text; empty: the model is reasoning
    explicit AnswerReader(OnText f = nullptr) : on_text(std::move(f)) {}
    void feed(const char* data, size_t n);
    void finish();
    bool done() const { return saw_done; }

    std::string text, error, finish_reason;
    bool had_reasoning = false, any_json = false, saw_done = false, as_events = false;
    int prompt_tokens = -1;
private:
    enum class Think { Start, Inside, Answer };
    void line(std::string s);
    void piece(const ChatPiece& c);
    void content(const std::string& s);
    void show(const std::string& s);
    OnText on_text;
    std::string buffer, pending;
    bool decided = false;
    Think think = Think::Start;
};

struct ChatFormat { bool stream = true, temperature = true, completion_tokens = false, usage = true; };
std::string chat_body(const AIConfig& c, const std::string& system, const std::string& user, const ChatFormat& f);
bool adapt_format(const std::string& server_message, ChatFormat& f);     // true when another format is worth one more try

AIResult fetch_models(const AIConfig& c, CancelToken& cancel);
AIResult send_chat_completion(const AIConfig& c, const std::string& system, const std::string& user,
                              const AnswerReader::OnText& on_text, CancelToken& cancel);

} // namespace ai
} // namespace datavance
