#pragma once

#include <string>
#include <vector>

namespace datavance {
namespace data {

enum class DataTransformation {
    None,
    Sqrt,           // sqrt(x)
    SqrtPlusHalf,   // sqrt(x + 0.5)
    Log10,          // log10(x)
    Log10PlusOne,   // log10(x + 1)
    NaturalLog,     // ln(x)
    ArcSinSqrtPerc, // arcsin(sqrt(x/100)) em radianos ou graus
    Inverse,        // 1 / x
    Square,         // x^2
    InverseSqrt     // 1 / sqrt(x)
};

struct DataMatrix {
    int rows = 0;
    int cols = 0;
    std::vector<std::string> col_names;
    std::vector<std::string> row_names;
    std::vector<std::vector<double>> values;
    std::vector<std::vector<std::string>> raw_cells;
    std::string source_path;
    std::string detected_format;
    std::string detected_extension;
};

class FileIO {
public:
    // Load single-column data TXT file
    static std::vector<double> load_txt_data(const std::string& filepath);

    // Load table using automatic format detection (Rio engine)
    static DataMatrix load_table_file(const std::string& filepath, char delimiter = 0);

    // Parse text from clipboard (tab/comma separated)
    static DataMatrix parse_clipboard_text(const std::string& text);

    // Parse a text table (tab, ';', ',' or whitespace separated; '#' lines are comments).
    // Decimal comma is accepted; empty cells and NA become NaN (missing).
    static DataMatrix parse_table_text(const std::string& text);

    // Parse one number ("12,5", "1.234,56", "1e-3"); returns NaN when missing/invalid.
    static double parse_number(const std::string& token, bool* ok = nullptr);

    // Save text file
    static bool save_text_file(const std::string& filepath, const std::string& content);

    // Save DataMatrix as CSV
    static bool save_csv(const std::string& filepath, const DataMatrix& matrix, char delimiter = ';');

    // Export HTML report
    static bool export_html_report(const std::string& filepath, const std::string& title, const std::string& text_content);

    // Apply transformation
    static std::vector<double> apply_transformation(const std::vector<double>& input, DataTransformation transform);
    static std::string transformation_name(DataTransformation transform);
};

} // namespace data
} // namespace datavance
