#include "utils/Money.h"
#include "utils/Errors.h"
#include <cctype>

namespace money {

Money parse(const std::string& text) {
    std::string digits;
    int decimals = -1;                 // -1 means no decimal point seen yet
    for (char c : text) {
        if (c == ' ' || c == ',') continue;
        if (c == '.' && decimals < 0) { decimals = 0; continue; }
        if (!std::isdigit(static_cast<unsigned char>(c)))
            throw ValidationError("'" + text + "' is not a valid amount.");
        if (decimals >= 0 && ++decimals > 2)
            throw ValidationError("Use at most two decimal places.");
        digits += c;
    }
    if (digits.empty()) throw ValidationError("Please enter an amount.");
    if (digits.size() > 13) throw ValidationError("That amount is too large.");

    Money value = std::stoll(digits);
    for (int i = decimals < 0 ? 0 : decimals; i < 2; ++i) value *= 10;
    if (value > MAX) throw ValidationError("That amount is too large.");
    return value;
}

std::string format(Money paisa) {
    const bool negative = paisa < 0;
    if (negative) paisa = -paisa;
    std::string whole = std::to_string(paisa / 100);
    for (int i = static_cast<int>(whole.size()) - 3; i > 0; i -= 3) whole.insert(i, ",");
    const Money rest = paisa % 100;
    return (negative ? "-" : "") + whole + "." + (rest < 10 ? "0" : "") + std::to_string(rest);
}

Money percentOf(Money amount, int basisPoints) {
    return (amount * basisPoints + 5000) / 10000;   // +5000 rounds to nearest
}

}  // namespace money
