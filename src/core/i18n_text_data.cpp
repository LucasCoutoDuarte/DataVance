// Translations: data import, export and conversion texts.
// Columns: key, Portuguese (base), English, Spanish. Placeholders {0}, {1}... must be the same in the three languages.
#include "i18n.h"

namespace datavance {
namespace i18n {

static const Entry items[] = {
    { "data.reserved",
      "-",
      "-",
      "-" },
};

Table table_data() { return { items, sizeof(items) / sizeof(items[0]) }; }

} // namespace i18n
} // namespace datavance
