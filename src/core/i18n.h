#pragma once
// Internationalization: every text shown to the user is looked up by key in Portuguese (base), English or Spanish.
// The tables are compiled into the executable. The numeric locale is never touched.

#include <initializer_list>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace datavance {
namespace i18n {

enum class Language { PT_BR = 0, EN = 1, ES = 2 };

struct Entry { const char* key; const char* pt; const char* en; const char* es; };
struct Table { const Entry* items; size_t count; };

void set_language(Language lang);
Language get_language();

const std::string& tr(const char* key);                                     // UTF-8
std::wstring trw(const char* key);                                          // UTF-16 (Win32, GDI+)
std::string trf(const char* key, std::initializer_list<std::string> args);  // replaces {0}, {1}...
std::wstring trfw(const char* key, std::initializer_list<std::string> args);

// Text of a key in one language, without fallback (nullptr when absent)
const char* lookup(const char* key, Language lang);
std::vector<Table> tables();

const char* language_code(Language lang);                                   // "pt-BR", "en", "es"
Language language_from_code(const std::string& code);                       // unknown -> PT_BR
bool decimal_comma();                                                       // charts and Word: comma in PT and ES

// Preference in <dir>\config.ini; the default directory is %APPDATA%\DataVance
std::wstring config_dir();
Language load_language(const std::wstring& dir = config_dir());
bool save_language(Language lang, const std::wstring& dir = config_dir());

std::wstring widen(const std::string& utf8);
std::string narrow(const std::wstring& w);
size_t text_width(std::string_view utf8);                                   // characters, not bytes
std::string clip(const std::string& utf8, size_t max_chars, const char* tail = "");      // cuts by character; tail ends a cut text

// ostringstream whose setw() counts characters, so accented text keeps the columns aligned
class Out : public std::ostringstream {
public:
    template <class T> Out& operator<<(const T& v) {
        if constexpr (std::is_convertible_v<const T&, std::string_view>) {
            std::string_view s(v);
            if (width() > 0) width(width() + (std::streamsize)(s.size() - text_width(s)));
            static_cast<std::ostream&>(*this) << s;
        } else {
            static_cast<std::ostream&>(*this) << v;
        }
        return *this;
    }
    Out& operator<<(std::ostream& (*f)(std::ostream&)) { f(*this); return *this; }
    Out& operator<<(std::ios_base& (*f)(std::ios_base&)) { f(*this); return *this; }
};

} // namespace i18n
using i18n::tr;
using i18n::trw;
using i18n::trf;
using i18n::trfw;
} // namespace datavance
