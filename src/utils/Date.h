#pragma once
#include <string>

// Dates are text in the form YYYY-MM-DD, which also sorts correctly.
namespace date {
std::string today();
bool isValid(const std::string& iso);
void require(const std::string& iso);                  // throws if invalid
std::string addDays(const std::string& iso, int days);
int daysBetween(const std::string& from, const std::string& to);
std::string month(const std::string& iso);             // "2026-12"
std::string addMonths(const std::string& yearMonth, int months);
}
