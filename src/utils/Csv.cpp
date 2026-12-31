#include "utils/Csv.h"
#include "utils/Errors.h"
#include <filesystem>
#include <fstream>
#include <sstream>

namespace csv {

// Reads one character at a time, because a quoted field may contain
// commas, quotes ("") and even line breaks.
std::vector<Row> parse(const std::string& text) {
    std::vector<Row> rows;
    Row row;
    std::string field;
    bool quoted = false;
    std::size_t start = text.rfind("\xEF\xBB\xBF", 0) == 0 ? 3 : 0;   // skip Excel's marker

    for (std::size_t i = start; i < text.size(); ++i) {
        const char c = text[i];
        if (quoted) {
            if (c == '"' && i + 1 < text.size() && text[i + 1] == '"') { field += '"'; ++i; }
            else if (c == '"') quoted = false;
            else field += c;
        } else if (c == '"') {
            quoted = true;
        } else if (c == ',') {
            row.push_back(field); field.clear();
        } else if (c == '\n') {
            row.push_back(field); field.clear();
            rows.push_back(row); row.clear();
        } else if (c != '\r') {
            field += c;
        }
    }
    if (quoted) throw ValidationError("The CSV file has an unclosed quote.");
    if (!field.empty() || !row.empty()) { row.push_back(field); rows.push_back(row); }
    return rows;
}

std::vector<Row> read(const std::string& path) {
    std::ifstream file(std::filesystem::u8path(path), std::ios::binary);
    if (!file) throw AppError("Could not open " + path);
    std::ostringstream content;
    content << file.rdbuf();
    return parse(content.str());
}

void write(const std::string& path, const std::vector<Row>& rows) {
    std::ofstream file(std::filesystem::u8path(path), std::ios::binary);
    if (!file) throw AppError("Could not write " + path);
    file << "\xEF\xBB\xBF";
    for (const Row& row : rows) {
        for (std::size_t i = 0; i < row.size(); ++i) {
            std::string value = row[i];
            // Stop spreadsheet programs from running text as a formula.
            if (!value.empty() && std::string("=+@\t\r").find(value[0]) != std::string::npos) value.insert(0, "'");
            std::string escaped;
            for (char c : value) { if (c == '"') escaped += '"'; escaped += c; }
            file << (i ? "," : "") << '"' << escaped << '"';
        }
        file << "\r\n";
    }
    if (!file) throw AppError("Writing " + path + " failed.");
}

}  // namespace csv
