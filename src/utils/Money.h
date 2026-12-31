#pragma once
#include <cstdint>
#include <string>

// Money is stored as a whole number of paisa (1 taka = 100 paisa).
// Why: a double cannot hold 0.10 exactly, so totals would slowly drift.
using Money = std::int64_t;

namespace money {
constexpr Money MAX = 100000000000LL;            // 1 billion taka per entry
Money parse(const std::string& text);            // "1250.5" -> 125050
std::string format(Money paisa);                 // 125050  -> "1,250.50"
Money percentOf(Money amount, int basisPoints);  // 1000 basis points = 10%
}
