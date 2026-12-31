#include "utils/Date.h"
#include "utils/Errors.h"
#include <cctype>
#include <cstdio>
#include <ctime>

namespace {
// Day number since 1970-01-01 (Howard Hinnant's well known civil-date formulas).
long toDays(int y, int m, int d) {
    y -= m <= 2;
    const long era = y / 400;
    const long yoe = y - era * 400;
    const long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
std::string fromDays(long z) {
    z += 719468;
    const long era = z / 146097;
    const long doe = z - era * 146097;
    const long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const long mp = (5 * doy + 2) / 153;
    const int d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    const int m = static_cast<int>(mp + (mp < 10 ? 3 : -9));
    const int y = static_cast<int>(yoe + era * 400 + (m <= 2));
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%04d-%02d-%02d", y, m, d);
    return buffer;
}
long dayNumber(const std::string& iso) {
    date::require(iso);
    return toDays(std::stoi(iso.substr(0, 4)), std::stoi(iso.substr(5, 2)), std::stoi(iso.substr(8, 2)));
}
}  // namespace

namespace date {

std::string today() {
    const std::time_t now = std::time(nullptr);
    char buffer[16];
    std::strftime(buffer, sizeof buffer, "%Y-%m-%d", std::localtime(&now));
    return buffer;
}

bool isValid(const std::string& iso) {
    if (iso.size() != 10 || iso[4] != '-' || iso[7] != '-') return false;
    for (int i : {0, 1, 2, 3, 5, 6, 8, 9})
        if (!std::isdigit(static_cast<unsigned char>(iso[i]))) return false;
    const int y = std::stoi(iso.substr(0, 4));
    const int m = std::stoi(iso.substr(5, 2));
    const int d = std::stoi(iso.substr(8, 2));
    // Converting there and back only returns the same text for real dates.
    return y >= 2000 && y <= 2100 && m >= 1 && m <= 12 && d >= 1 && d <= 31 && fromDays(toDays(y, m, d)) == iso;
}

void require(const std::string& iso) {
    if (!isValid(iso)) throw ValidationError("'" + iso + "' is not a valid date. Use YYYY-MM-DD.");
}

std::string addDays(const std::string& iso, int days) { return fromDays(dayNumber(iso) + days); }
int daysBetween(const std::string& from, const std::string& to) { return static_cast<int>(dayNumber(to) - dayNumber(from)); }
std::string month(const std::string& iso) { return iso.substr(0, 7); }

std::string addMonths(const std::string& ym, int months) {
    require(ym + "-01");
    int total = std::stoi(ym.substr(0, 4)) * 12 + std::stoi(ym.substr(5, 2)) - 1 + months;
    char buffer[24];
    std::snprintf(buffer, sizeof buffer, "%04d-%02d", total / 12, total % 12 + 1);
    return buffer;
}

}  // namespace date
