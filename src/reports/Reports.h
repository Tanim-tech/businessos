#pragma once
#include "Business.h"

namespace reports {
std::string invoice(const Sale& sale);
std::string monthly(Business& business, const std::string& yearMonth);
void salesCsv(Business& business, const std::string& path);
void productSalesCsv(Business& business, const std::string& today, const std::string& path);
void stockCsv(Business& business, const std::string& path);
}
