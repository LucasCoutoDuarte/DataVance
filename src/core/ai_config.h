#pragma once
// AI assistant: provider presets, address rules, encrypted key and preferences in %APPDATA%\DataVance\ai_config.ini.
// Nothing here opens a connection.

#include <string>
#include <vector>
#include "i18n.h"

namespace datavance {
namespace ai {

enum class Provider { LM_STUDIO, OLLAMA, LLAMA_CPP, OPENAI, GEMINI, GROQ, DEEPSEEK, OPENROUTER, CUSTOM };
struct ProviderInfo { Provider id; const char* code; const char* name; const char* url; };
const std::vector<ProviderInfo>& providers();                 // in the order of the enum
const ProviderInfo& preset_of(Provider p);

struct AIConfig {
    Provider provider = Provider::LM_STUDIO;
    std::string base_url = "http://localhost:1234/v1";
    std::string api_key;                    // plain only in memory
    std::string model;
    double temperature = 0.2;
    int max_tokens = 1500;
    int timeout_sec = 180;
    int context_chars = 16000;              // largest report sent to the model
    bool use_streaming = true;
    bool strict_local_only = false;
};

struct UrlParts {
    bool valid = false, https = false;
    std::string host;                       // lower case; IPv6 without brackets
    int port = 0;
    std::string path;                       // "" or "/..."
    bool explicit_port = false;
};
// Only http and https. User names in the address, spaces, backslashes and control characters are refused
UrlParts parse_url(const std::string& url);
bool is_loopback_host(const std::string& host);               // localhost, 127.x.x.x, ::1
bool is_localhost_url(const std::string& url);

// Trims, adds the scheme and "/v1" when missing, removes the final "/" and a pasted "/chat/completions" or "/models"
std::string normalize_base_url(const std::string& url);
std::string endpoint(const AIConfig& c, const char* what);    // "chat/completions" or "models"

enum class UrlCheck { Ok, Invalid, BlockedByLocalMode, KeyOverPlainHttp };
UrlCheck check_address(const AIConfig& c);                    // to be called before any connection

// Windows DPAPI, current user; hexadecimal text. Empty in, empty out
bool encrypt_secret(const std::string& plain, std::string& hex);
bool decrypt_secret(const std::string& hex, std::string& plain);

// Address, model and key are kept per provider, so a key never goes along to another one
AIConfig load_config(const std::wstring& dir = i18n::config_dir());
AIConfig load_provider(const AIConfig& general, Provider p, const std::wstring& dir = i18n::config_dir());
bool save_config(const AIConfig& c, const std::wstring& dir = i18n::config_dir());
bool is_configured(const std::wstring& dir = i18n::config_dir());

// Cloud consent: asked once for each server, with its protocol ("https://host"): https does not cover http.
// A host alone, as saved by the first version, means https
std::string consent_server(const UrlParts& u);
bool has_consent(const std::string& server, const std::wstring& dir = i18n::config_dir());
bool add_consent(const std::string& server, const std::wstring& dir = i18n::config_dir());

} // namespace ai
} // namespace datavance
