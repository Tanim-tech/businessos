#pragma once
#include "utils/Errors.h"
#include "utils/Money.h"
#include <string>

// Small input checks shared by the services.
namespace check {
inline std::string text(const std::string& value, const std::string& field, bool required = true) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        if (required) throw ValidationError(field + " is required.");
        return "";
    }
    const std::string trimmed = value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);
    if (trimmed.size() > 300) throw ValidationError(field + " is too long.");
    return trimmed;
}
inline void positive(Money amount, const std::string& field) {
    if (amount <= 0 || amount > money::MAX) throw ValidationError(field + " must be more than zero.");
}
inline void quantity(int q) {
    if (q <= 0 || q > 1000000) throw ValidationError("Quantity must be between 1 and 1,000,000.");
}
}
