#pragma once
// Report -> Word (.docx), header-only.
// The text report of DataVance is read line by line: the banner becomes the title, centered lines between
// dashed rules become headings, and "header / dashed rule / aligned rows / dashed rule" blocks become real
// Word tables (academic style: rules only above, below the header and at the bottom). The rest is kept as
// paragraphs; lines aligned with several spaces stay in a monospaced font. A PNG figure can be appended.
// The package is a plain ZIP (stored, no compression) written here, so no external library is needed.

#include "../core/i18n.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace datavance {
namespace data {
namespace docx {

// ----------------------------------------------------------------------------- ZIP (stored)
inline uint32_t crc32(const std::string& s) {
    static uint32_t table[256];
    static bool init = false;
    if (!init) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        init = true;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (unsigned char ch : s) c = table[(c ^ ch) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

struct ZipEntry { std::string name, data; };

inline std::string build_zip(const std::vector<ZipEntry>& entries) {
    auto u16 = [](std::string& o, uint16_t v) { o += (char)(v & 0xFF); o += (char)(v >> 8); };
    auto u32 = [](std::string& o, uint32_t v) { for (int i = 0; i < 4; ++i) o += (char)((v >> (8 * i)) & 0xFF); };
    std::time_t now = std::time(nullptr);
    std::tm lt{};
#ifdef _WIN32
    localtime_s(&lt, &now);
#else
    localtime_r(&now, &lt);
#endif
    uint16_t dos_time = (uint16_t)((lt.tm_hour << 11) | (lt.tm_min << 5) | (lt.tm_sec / 2));
    uint16_t dos_date = (uint16_t)(((lt.tm_year - 80) << 9) | ((lt.tm_mon + 1) << 5) | lt.tm_mday);
    std::string out, central;
    for (const auto& e : entries) {
        uint32_t crc = crc32(e.data), size = (uint32_t)e.data.size(), offset = (uint32_t)out.size();
        u32(out, 0x04034b50); u16(out, 20); u16(out, 0); u16(out, 0); u16(out, dos_time); u16(out, dos_date);
        u32(out, crc); u32(out, size); u32(out, size); u16(out, (uint16_t)e.name.size()); u16(out, 0);
        out += e.name; out += e.data;
        u32(central, 0x02014b50); u16(central, 20); u16(central, 20); u16(central, 0); u16(central, 0);
        u16(central, dos_time); u16(central, dos_date); u32(central, crc); u32(central, size); u32(central, size);
        u16(central, (uint16_t)e.name.size()); u16(central, 0); u16(central, 0); u16(central, 0); u16(central, 0);
        u32(central, 0); u32(central, offset); central += e.name;
    }
    uint32_t cd_offset = (uint32_t)out.size();
    out += central;
    u32(out, 0x06054b50); u16(out, 0); u16(out, 0); u16(out, (uint16_t)entries.size()); u16(out, (uint16_t)entries.size());
    u32(out, (uint32_t)central.size()); u32(out, cd_offset); u16(out, 0);
    return out;
}

// ----------------------------------------------------------------------------- report parsing
enum class BlockKind { Title, Heading, Table, Paragraph, Blank };

struct Block {
    BlockKind kind = BlockKind::Paragraph;
    std::string text;                              // Title / Heading / Paragraph
    bool mono = false;                             // aligned text kept in a monospaced font
    std::vector<std::string> header;               // Table
    std::vector<std::vector<std::string>> rows;    // Table
    std::vector<int> widths;                       // Table: column width in characters
    std::vector<bool> right;                       // Table: numeric columns are right aligned
};

inline std::string rtrim(const std::string& s) {
    size_t e = s.find_last_not_of(" \t\r\n");
    return e == std::string::npos ? "" : s.substr(0, e + 1);
}
inline std::string trim(const std::string& s) {
    size_t b = s.find_first_not_of(" \t\r\n");
    return b == std::string::npos ? "" : rtrim(s.substr(b));
}
inline bool is_rule(const std::string& line) {
    std::string t = trim(line);
    if (t.size() < 20) return false;
    for (char c : t) if (c != '-' && c != '=') return false;
    return true;
}
inline bool is_numeric_cell(const std::string& s) {
    if (s.empty()) return false;
    std::string t = s;
    if (t[0] == '<' || t[0] == '>') t = trim(t.substr(1));
    if (t.empty()) return false;
    bool digit = false;
    for (size_t i = 0; i < t.size(); ++i) {
        char c = t[i];
        if (c >= '0' && c <= '9') digit = true;
        else if (c == '.' || c == ',' || c == '%' || ((c == '-' || c == '+') && (i == 0 || t[i - 1] == 'e' || t[i - 1] == 'E'))) {}
        else if ((c == 'e' || c == 'E') && digit) {}
        else return false;
    }
    return digit;
}

// Splits an aligned block into columns. Gutters are positions that are blank in every row (at least two wide);
// header words go to the column under which they sit.
inline void split_table(const std::string& header_utf8, const std::vector<std::string>& lines_utf8, Block& b) {
    const std::wstring header_line = i18n::widen(header_utf8);      // positions are characters, not bytes
    std::vector<std::wstring> lines;
    for (const auto& l : lines_utf8) lines.push_back(i18n::widen(l));
    size_t width = 0;
    for (const auto& l : lines) width = std::max(width, l.size());
    std::vector<bool> blank(width, true);
    for (const auto& l : lines)
        for (size_t p = 0; p < l.size(); ++p) if (l[p] != L' ') blank[p] = false;
    std::vector<std::pair<size_t, size_t>> spans;      // [start, end)
    size_t p = 0;
    while (p < width) {
        while (p < width && blank[p]) ++p;
        if (p >= width) break;
        size_t s = p;
        while (p < width) {
            if (!blank[p]) { ++p; continue; }
            size_t q = p;
            while (q < width && blank[q]) ++q;
            if (q - p >= 2 || q >= width) break;        // single blank: still the same column
            p = q;
        }
        spans.push_back({ s, p });
    }
    if (spans.empty()) return;
    size_t nc = spans.size();
    std::vector<double> bound(nc);                       // right limit of column k (midpoint of the gutter)
    for (size_t k = 0; k + 1 < nc; ++k) bound[k] = (spans[k].second + spans[k + 1].first) / 2.0;
    bound[nc - 1] = 1e18;
    auto column_of = [&](double center) { size_t k = 0; while (k + 1 < nc && center >= bound[k]) ++k; return k; };

    for (const auto& l : lines) {
        std::vector<std::string> row(nc);
        for (size_t k = 0; k < nc; ++k)
            if (spans[k].first < l.size()) row[k] = trim(i18n::narrow(l.substr(spans[k].first, spans[k].second - spans[k].first)));
        b.rows.push_back(row);
    }
    b.widths.assign(nc, 0);
    b.right.assign(nc, false);
    for (size_t k = 0; k < nc; ++k) {
        int num = 0, filled = 0;
        for (const auto& r : b.rows) if (!r[k].empty()) { ++filled; if (is_numeric_cell(r[k])) ++num; }
        b.right[k] = k > 0 && filled > 0 && num * 2 >= filled;
    }
    b.header.assign(nc, "");
    size_t i = 0;
    while (i < header_line.size()) {
        while (i < header_line.size() && header_line[i] == ' ') ++i;
        if (i >= header_line.size()) break;
        size_t s = i;
        while (i < header_line.size() && header_line[i] != ' ') ++i;
        // Text columns: the word belongs where it starts; numeric columns are right aligned, so where it ends
        size_t k_end = column_of((double)(i - 1));
        size_t k = b.right[k_end] ? k_end : column_of((double)s);
        b.header[k] += (b.header[k].empty() ? "" : " ") + i18n::narrow(header_line.substr(s, i - s));
    }
    for (size_t k = 0; k < nc; ++k)
        b.widths[k] = (int)std::max(i18n::text_width(b.header[k]), spans[k].second - spans[k].first);
}

inline std::vector<Block> parse_report(const std::string& text) {
    std::vector<std::string> L;
    {
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line)) L.push_back(rtrim(line));
    }
    std::vector<Block> out;
    bool title_done = false;
    size_t i = 0;
    while (i < L.size()) {
        const std::string& line = L[i];
        if (is_rule(line)) {
            // Centered lines enclosed by two rules: title (first "=" banner) or section heading
            size_t j = i + 1;
            std::vector<std::string> inner;
            while (j < L.size() && !is_rule(L[j]) && !L[j].empty() && inner.size() < 4) inner.push_back(L[j++]);
            bool centered = !inner.empty();
            for (const auto& s : inner) if (s.find_first_not_of(' ') < 3) centered = false;
            if (centered && j < L.size() && is_rule(L[j])) {
                bool banner = trim(line)[0] == '=' && !title_done;
                for (size_t k = 0; k < inner.size(); ++k) {
                    Block b;
                    b.kind = banner && k == 0 ? BlockKind::Title : BlockKind::Heading;
                    b.text = trim(inner[k]);
                    out.push_back(b);
                }
                if (banner) title_done = true;
                i = j + 1;
                continue;
            }
            ++i;                                     // isolated rule: dropped
            continue;
        }
        if (line.empty()) { Block b; b.kind = BlockKind::Blank; out.push_back(b); ++i; continue; }
        // Table: header, rule, rows until a rule or a blank line
        if (i + 2 < L.size() && is_rule(L[i + 1]) && !L[i + 2].empty() && !is_rule(L[i + 2])) {
            size_t j = i + 2;
            std::vector<std::string> rows;
            while (j < L.size() && !L[j].empty() && !is_rule(L[j])) rows.push_back(L[j++]);
            Block b;
            b.kind = BlockKind::Table;
            split_table(line, rows, b);
            if (b.header.size() >= 2) {
                out.push_back(b);
                i = (j < L.size() && is_rule(L[j])) ? j + 1 : j;
                continue;
            }
        }
        Block b;
        b.kind = BlockKind::Paragraph;
        b.text = line;
        size_t first = line.find_first_not_of(' ');
        // Aligned columns of text stay monospaced when they fit the page (about 90 characters at 8 pt);
        // longer lines go in the normal font with the wide gaps reduced, so they do not wrap mid-column.
        int gaps = 0;
        for (size_t q = first; first != std::string::npos && (q = line.find("   ", q)) != std::string::npos; ) {
            ++gaps;
            while (q < line.size() && line[q] == ' ') ++q;
        }
        if (gaps >= 1 && i18n::text_width(line) <= 90) b.mono = true;
        else if (gaps >= 1) {
            std::string c = line.substr(0, first);
            for (size_t q = first; q < line.size(); ++q) {
                if (line[q] == ' ' && q + 1 < line.size() && line[q + 1] == ' ') {
                    size_t e = q;
                    while (e < line.size() && line[e] == ' ') ++e;
                    c += "   ";
                    q = e - 1;
                } else c += line[q];
            }
            b.text = c;
        }
        out.push_back(b);
        ++i;
    }
    return out;
}

// ----------------------------------------------------------------------------- XML
inline std::string xml_escape(const std::string& s) {
    std::string r;
    for (unsigned char c : s) {
        if (c == '&') r += "&amp;";
        else if (c == '<') r += "&lt;";
        else if (c == '>') r += "&gt;";
        else if (c == '"') r += "&quot;";
        else if (c < 0x20 && c != '\t') continue;
        else r += (char)c;
    }
    return r;
}

// 823.75 -> 823,75 (only a point between two digits)
inline std::string comma_decimal(const std::string& s) {
    std::string r = s;
    for (size_t i = 1; i + 1 < r.size(); ++i)
        if (r[i] == '.' && r[i - 1] >= '0' && r[i - 1] <= '9' && r[i + 1] >= '0' && r[i + 1] <= '9') r[i] = ',';
    return r;
}

struct Options {
    bool comma = i18n::decimal_comma(); // decimal comma in Portuguese and Spanish, point in English
    std::string png;                   // optional figure (PNG bytes)
    int png_w = 1600, png_h = 1000;
    std::string figure_caption;
};

inline std::string run(const std::string& text, bool bold, bool italic, int half_points, bool mono) {
    std::ostringstream o;
    o << "<w:r><w:rPr>";
    if (mono) o << "<w:rFonts w:ascii=\"Consolas\" w:hAnsi=\"Consolas\" w:cs=\"Consolas\"/>";
    if (bold) o << "<w:b/>";
    if (italic) o << "<w:i/>";
    if (half_points > 0) o << "<w:sz w:val=\"" << half_points << "\"/><w:szCs w:val=\"" << half_points << "\"/>";
    o << "</w:rPr><w:t xml:space=\"preserve\">" << xml_escape(text) << "</w:t></w:r>";
    return o.str();
}

inline std::string document_xml(const std::vector<Block>& blocks, const Options& opt) {
    auto num = [&](const std::string& s) { return opt.comma ? comma_decimal(s) : s; };
    std::ostringstream o;
    o << "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
      << "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" "
      << "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
      << "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" "
      << "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
      << "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><w:body>";
    const int text_width = 11906 - 1701 - 1134;      // A4, margins 3 cm / 2 cm (ABNT)
    int last_blank = 1;
    for (const auto& b : blocks) {
        switch (b.kind) {
            case BlockKind::Title:
                o << "<w:p><w:pPr><w:jc w:val=\"center\"/><w:spacing w:after=\"120\"/></w:pPr>" << run(b.text, true, false, 32, false) << "</w:p>";
                break;
            case BlockKind::Heading:
                o << "<w:p><w:pPr><w:keepNext/><w:spacing w:before=\"240\" w:after=\"120\"/></w:pPr>" << run(b.text, true, false, 24, false) << "</w:p>";
                break;
            case BlockKind::Blank:
                if (!last_blank) o << "<w:p><w:pPr><w:spacing w:after=\"0\"/></w:pPr></w:p>";
                break;
            case BlockKind::Paragraph:
                o << "<w:p><w:pPr><w:spacing w:after=\"0\"/></w:pPr>" << run(num(b.text), false, false, b.mono ? 16 : 0, b.mono) << "</w:p>";
                break;
            case BlockKind::Table: {
                int total = 0;
                for (int w : b.widths) total += std::max(w, 3);
                std::vector<int> tw;
                for (int w : b.widths) tw.push_back(text_width * std::max(w, 3) / std::max(1, total));
                auto cell = [&](const std::string& t, int k, bool head, bool head_rule) {
                    std::ostringstream c;
                    c << "<w:tc><w:tcPr><w:tcW w:w=\"" << tw[k] << "\" w:type=\"dxa\"/>";
                    if (head_rule) c << "<w:tcBorders><w:bottom w:val=\"single\" w:sz=\"6\" w:space=\"0\" w:color=\"000000\"/></w:tcBorders>";
                    c << "</w:tcPr><w:p><w:pPr><w:spacing w:before=\"20\" w:after=\"20\"/>";
                    if (b.right[k]) c << "<w:jc w:val=\"right\"/>";
                    c << "</w:pPr>" << run(num(t), head, false, 20, false) << "</w:p></w:tc>";
                    return c.str();
                };
                o << "<w:tbl><w:tblPr><w:tblW w:w=\"" << text_width << "\" w:type=\"dxa\"/>"
                  << "<w:tblBorders><w:top w:val=\"single\" w:sz=\"8\" w:space=\"0\" w:color=\"000000\"/>"
                  << "<w:bottom w:val=\"single\" w:sz=\"8\" w:space=\"0\" w:color=\"000000\"/></w:tblBorders>"
                  << "<w:tblLayout w:type=\"fixed\"/><w:tblCellMar><w:left w:w=\"70\" w:type=\"dxa\"/><w:right w:w=\"70\" w:type=\"dxa\"/></w:tblCellMar>"
                  << "<w:tblLook w:val=\"0000\"/></w:tblPr><w:tblGrid>";
                for (int w : tw) o << "<w:gridCol w:w=\"" << w << "\"/>";
                o << "</w:tblGrid><w:tr><w:trPr><w:tblHeader/></w:trPr>";
                for (size_t k = 0; k < b.header.size(); ++k) o << cell(b.header[k], (int)k, true, true);
                o << "</w:tr>";
                for (const auto& r : b.rows) {
                    o << "<w:tr><w:trPr><w:cantSplit/></w:trPr>";
                    for (size_t k = 0; k < r.size(); ++k) o << cell(r[k], (int)k, false, false);
                    o << "</w:tr>";
                }
                o << "</w:tbl><w:p><w:pPr><w:spacing w:after=\"0\"/></w:pPr></w:p>";
                break;
            }
        }
        last_blank = b.kind == BlockKind::Blank || b.kind == BlockKind::Table;
    }
    if (!opt.png.empty()) {
        long long cx = 5486400;                                       // 15.24 cm
        long long cy = cx * opt.png_h / std::max(1, opt.png_w);
        o << "<w:p><w:pPr><w:keepNext/><w:jc w:val=\"center\"/><w:spacing w:before=\"240\" w:after=\"60\"/></w:pPr><w:r><w:drawing>"
          << "<wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"" << cx << "\" cy=\"" << cy << "\"/>"
          << "<wp:docPr id=\"1\" name=\"Figura 1\"/><wp:cNvGraphicFramePr><a:graphicFrameLocks noChangeAspect=\"1\"/></wp:cNvGraphicFramePr>"
          << "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><pic:pic>"
          << "<pic:nvPicPr><pic:cNvPr id=\"1\" name=\"grafico.png\"/><pic:cNvPicPr/></pic:nvPicPr>"
          << "<pic:blipFill><a:blip r:embed=\"rIdImg1\"/><a:stretch><a:fillRect/></a:stretch></pic:blipFill>"
          << "<pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" << cx << "\" cy=\"" << cy << "\"/></a:xfrm>"
          << "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic></wp:inline></w:drawing></w:r></w:p>";
        if (!opt.figure_caption.empty())
            o << "<w:p><w:pPr><w:jc w:val=\"center\"/></w:pPr>" << run(tr("dat.figura_1"), true, false, 20, false)
              << run(num(opt.figure_caption), false, false, 20, false) << "</w:p>";
    }
    o << "<w:sectPr><w:pgSz w:w=\"11906\" w:h=\"16838\"/>"
      << "<w:pgMar w:top=\"1701\" w:right=\"1134\" w:bottom=\"1134\" w:left=\"1701\" w:header=\"708\" w:footer=\"708\" w:gutter=\"0\"/>"
      << "</w:sectPr></w:body></w:document>";
    return o.str();
}

inline std::string build_docx(const std::string& report_text, const Options& opt) {
    std::vector<Block> blocks = parse_report(report_text);
    bool img = !opt.png.empty();
    std::vector<ZipEntry> e;
    e.push_back({ "[Content_Types].xml",
        std::string("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>") +
        (img ? "<Default Extension=\"png\" ContentType=\"image/png\"/>" : "") +
        "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
        "<Override PartName=\"/word/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml\"/>"
        "</Types>" });
    e.push_back({ "_rels/.rels",
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
        "</Relationships>" });
    e.push_back({ "word/_rels/document.xml.rels",
        std::string("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>") +
        (img ? "<Relationship Id=\"rIdImg1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"media/grafico.png\"/>" : "") +
        "</Relationships>" });
    e.push_back({ "word/styles.xml",
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<w:styles xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
        "<w:docDefaults><w:rPrDefault><w:rPr><w:rFonts w:ascii=\"Calibri\" w:hAnsi=\"Calibri\" w:cs=\"Calibri\" w:eastAsia=\"Calibri\"/>"
        "<w:sz w:val=\"22\"/><w:szCs w:val=\"22\"/><w:lang w:val=\"" + std::string(i18n::get_language() == i18n::Language::EN ? "en-US" : i18n::get_language() == i18n::Language::ES ? "es-ES" : "pt-BR") + "\"/></w:rPr></w:rPrDefault>"
        "<w:pPrDefault><w:pPr><w:spacing w:after=\"0\" w:line=\"240\" w:lineRule=\"auto\"/></w:pPr></w:pPrDefault></w:docDefaults>"
        "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/><w:qFormat/></w:style>"
        "<w:style w:type=\"table\" w:default=\"1\" w:styleId=\"TableNormal\"><w:name w:val=\"Normal Table\"/><w:tblPr><w:tblInd w:w=\"0\" w:type=\"dxa\"/>"
        "<w:tblCellMar><w:top w:w=\"0\" w:type=\"dxa\"/><w:left w:w=\"108\" w:type=\"dxa\"/><w:bottom w:w=\"0\" w:type=\"dxa\"/><w:right w:w=\"108\" w:type=\"dxa\"/></w:tblCellMar></w:tblPr></w:style>"
        "</w:styles>" });
    e.push_back({ "word/document.xml", document_xml(blocks, opt) });
    if (img) e.push_back({ "word/media/grafico.png", opt.png });
    return build_zip(e);
}

inline bool write_report_docx(const std::string& path_utf8, const std::string& report_text, const Options& opt) {
    std::string bytes = build_docx(report_text, opt);
#ifdef _WIN32
    int wlen = MultiByteToWideChar(CP_UTF8, 0, path_utf8.c_str(), -1, NULL, 0);
    std::wstring wpath(wlen > 0 ? wlen : 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, path_utf8.c_str(), -1, &wpath[0], wlen);
    FILE* f = _wfopen(wpath.c_str(), L"wb");
#else
    FILE* f = std::fopen(path_utf8.c_str(), "wb");
#endif
    if (!f) return false;
    bool ok = std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    ok = (std::fclose(f) == 0) && ok;
    return ok;
}

} // namespace docx
} // namespace data
} // namespace datavance
