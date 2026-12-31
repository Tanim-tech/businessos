#pragma once
#include <string>
#include <vector>

namespace csv {
using Row = std::vector<std::string>;
std::vector<Row> read(const std::string& path);                    // throws if unreadable
std::vector<Row> parse(const std::string& text);
void write(const std::string& path, const std::vector<Row>& rows);
}
