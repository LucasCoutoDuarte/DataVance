#pragma once
// Small strict JSON reader/writer for the AI assistant (OpenAI-compatible servers). No window, no network, no locale.

#include <string>
#include <utility>
#include <vector>

namespace datavance {
namespace ai {

struct Json {
    enum class Type { Null, Bool, Number, String, Array, Object };
    Type type = Type::Null;
    bool boolean = false;
    double number = 0.0;
    std::string text;
    std::vector<Json> items;
    std::vector<std::pair<std::string, Json>> members;

    const Json* get(const char* key) const;      // nullptr when absent or when this is not an object
    const Json* at(size_t i) const;              // nullptr when out of range or when this is not an array
    bool is_string() const { return type == Type::String; }
};

// Whole-text parse: malformed text, trailing characters or more than 100 levels return false
bool json_parse(const std::string& text, Json& out);

std::string json_quote(const std::string& utf8);     // "..." with everything escaped; invalid UTF-8 becomes U+FFFD
std::string json_number(double v);                   // always with a decimal point, never a comma

// What a chat answer, a streamed piece or an error body says
struct ChatPiece {
    bool valid = false;              // the text was JSON
    std::string content;             // message.content or delta.content
    std::string reasoning;           // reasoning_content / reasoning: never mixed with the answer
    std::string finish_reason;       // "stop", "length"...
    std::string error;               // error.message
    int prompt_tokens = -1;          // usage, when the server tells it
};
ChatPiece read_chat(const std::string& body);
std::string read_error(const Json& root);
bool read_models(const std::string& body, std::vector<std::string>& ids);      // data[].id

} // namespace ai
} // namespace datavance
