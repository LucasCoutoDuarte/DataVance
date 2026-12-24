#pragma once

#include <string>
#include <vector>
#include <map>
#include <memory>
#include "file_io.h"

namespace datavance {
namespace data {
namespace rio {

// Format categorization matching R package 'rio'
enum class FormatType {
    Import,     // Supported directly by Rio native engine
    Suggest,    // Supported via suggested converter/package
    Enhance,    // Advanced/binary format
    Unsupported
};

// Variable / Column statistical summary
struct ColumnSummary {
    std::string name;
    std::string type_name; // "Numeric", "Integer", "Factor/Character", "Date"
    bool is_numeric = true;
    int valid_count = 0;
    int missing_count = 0;
    double min_val = 0.0;
    double max_val = 0.0;
    double mean_val = 0.0;
    double median_val = 0.0;
    double sd_val = 0.0;
    std::vector<std::string> unique_categories; // For factors/character columns
};

// Information returned by rio::get_info()
struct RioFileInfo {
    std::string input;              // Extension or source specification (e.g. ".csv", "clipboard", "http")
    std::string format;             // Format code (e.g. "csv", "tsv", "psv", "json", "dbf", "arff")
    FormatType  type = FormatType::Import; // Support type ("import", "suggest", "enhance")
    std::string type_str;           // "import", "suggest", "enhance"
    std::string format_name;        // Name or translation key: show it with tr()
    std::string import_function;    // R/Rio equivalent import function (e.g. "data.table::fread", "foreign::read.dbf")
    std::string export_function;    // R/Rio equivalent export function (e.g. "data.table::fwrite", "foreign::write.dbf")
    std::string file;               // Normalized file path, URL, or identifier
    size_t      file_size_bytes = 0;
    std::string file_size_formatted;
    bool        is_url = false;
    bool        is_clipboard = false;
    bool        is_compressed = false;
    std::string compression_type;
};

// In-memory dataset representing a Rio DataFrame
struct RioDataset {
    std::string name;
    int rows = 0;
    int cols = 0;
    std::vector<std::string> col_names;
    std::vector<std::string> row_names;
    std::vector<std::vector<double>> values;                  // Numeric values [row][col]
    std::vector<std::vector<std::string>> raw_cells;          // Original string representations [row][col]
    std::vector<bool> is_numeric_col;                         // True if column is predominantly numeric
    std::vector<ColumnSummary> summaries;                     // Summary for each column
    std::map<std::string, std::string> attributes;            // Variable & dataset-level attributes (gather_attrs)
    RioFileInfo info;                                         // Detected file & format metadata

    // Dataset Management & Tracking Metadata
    std::string source_path;                                  // Full origin file path or URL
    std::string import_timestamp;                             // Date and time of successful import
    std::string import_status;                                // translation key of the status
    std::string error_message;                                // Informative error or missing dependency message

    // Conversion helper to DataMatrix
    DataMatrix to_data_matrix() const;

    // Flatten all numeric values (useful for single-vector ANOVA/descriptive)
    std::vector<double> flatten_numeric() const;

    // Get specific column as numeric vector
    std::vector<double> get_numeric_column(int col_idx) const;

    // Get 2D matrix of numeric columns only (for PCA / multivariate)
    std::vector<std::vector<double>> get_numeric_matrix() const;
};

// Import options mirroring R rio::import()
struct RioImportOptions {
    std::string format;           // Format override (e.g. "csv", "tsv", "json", "dbf")
    std::string which;            // For multi-object/sheet files (sheet name or index)
    char delimiter = 0;           // Explicit delimiter (0 = auto-detect: , ; \t | space)
    bool header = true;           // Whether first row contains variable names (auto if true)
    bool strings_as_factors = false;
    int max_rows = -1;            // -1 for all rows
    bool trust = true;            // Security affirmation for serialization formats
    bool prefer_r = false;        // Prefer R execution when R is available
};

// Export options mirroring R rio::export()
struct RioExportOptions {
    std::string format;           // Format override
    char delimiter = ';';         // Default delimiter for text/csv
    bool include_header = true;
    bool quote_strings = true;
    int precision = 4;
};

// Core Rio Swiss-Army Knife Engine
class Rio {
public:
    // -------------------------------------------------------------
    // 0. R Environment & Rio Package Integration
    // -------------------------------------------------------------
    static bool has_r_environment();
    static bool has_r_package(const std::string& pkg_name);
    static std::string get_rscript_path();
    // Folders of a PATH value, in order. Only absolute ones count: never the current folder
    static std::string find_in_path(const std::string& path_value, const std::string& exe_name);
    // R data files (.rds, .rda, .rdata) can run code when they are loaded: ask the user before importing one
    static bool may_run_code(const std::string& file_path);
    static RioDataset import_via_r(const std::string& filepath, const RioImportOptions& opts = {});

    // -------------------------------------------------------------
    // 1. Format Detection and Information (rio::get_info, rio::get_ext)
    // -------------------------------------------------------------
    static std::string get_ext(const std::string& file_path_or_url);
    static RioFileInfo get_info(const std::string& file_path_or_url);

    // -------------------------------------------------------------
    // 2. Data Import (rio::import, rio::import_list)
    // -------------------------------------------------------------
    // Automatically determines format from file extension or URL,
    // downloads if URL, reads clipboard if "clipboard", and parses into RioDataset.
    static RioDataset import_data(const std::string& source, const RioImportOptions& opts = {});

    // Import multiple files or sheets and bind rows (rbind = true)
    static RioDataset import_list(const std::vector<std::string>& sources,
                                  bool rbind = true,
                                  const std::string& rbind_label = "_file",
                                  const RioImportOptions& opts = {});

    // -------------------------------------------------------------
    // 3. Data Export (rio::export, rio::export_list)
    // -------------------------------------------------------------
    // Automatically determines format from file extension and writes to disk.
    static bool export_data(const RioDataset& dataset,
                            const std::string& destination,
                            const std::string& format = "",
                            const RioExportOptions& opts = {});

    // -------------------------------------------------------------
    // 4. File Conversion (rio::convert)
    // -------------------------------------------------------------
    // Converts from one file format to another seamlessly
    static bool convert_data(const std::string& in_file,
                             const std::string& out_file,
                             const RioImportOptions& in_opts = {},
                             const RioExportOptions& out_opts = {});

    // -------------------------------------------------------------
    // 5. Data Attributes and Characterization (characterize, factorize)
    // -------------------------------------------------------------
    static RioDataset characterize(const RioDataset& ds);
    static RioDataset factorize(const RioDataset& ds);

    // -------------------------------------------------------------
    // 6. Inspection & Dashboard Reporting
    // -------------------------------------------------------------
    // Generates complete formatted report detailing imported database structure,
    // variables, summary statistics, missing values, and head preview.
    static std::string generate_dashboard_report(const RioDataset& ds);

    // Web download helper using native Windows WinINet
    static bool download_url_to_string(const std::string& url, std::string& out_content, std::string& error_msg);

private:
    // Parser implementations for specific formats
    static RioDataset parse_delimited(const std::string& content, char explicit_delim, bool auto_header);
    static RioDataset parse_json(const std::string& content);
    static RioDataset parse_xml(const std::string& content);
    static RioDataset parse_html(const std::string& content);
    static RioDataset parse_yaml(const std::string& content);
    static RioDataset parse_dbf(const std::string& filepath);
    static RioDataset parse_arff(const std::string& content);
    static RioDataset parse_dif(const std::string& content);

    // Format-specific exporters
    static bool export_csv(const RioDataset& ds, const std::string& filepath, char delim);
    static bool export_json(const RioDataset& ds, const std::string& filepath);
    static bool export_xml(const RioDataset& ds, const std::string& filepath);
    static bool export_html(const RioDataset& ds, const std::string& filepath);
    static bool export_arff(const RioDataset& ds, const std::string& filepath);
    static bool export_yaml(const RioDataset& ds, const std::string& filepath);

public:
    static void compute_summaries(RioDataset& ds);

private:
    // Helpers
    static double parse_numeric(const std::string& str, bool* is_num = nullptr);
    static char detect_best_delimiter(const std::string& content);
};

} // namespace rio
} // namespace data
} // namespace datavance
