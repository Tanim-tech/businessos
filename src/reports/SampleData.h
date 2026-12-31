#pragma once
#include "Business.h"

// Fills an EMPTY database with made-up records for trying the program out.
void loadSampleData(Business& business, const std::string& today);
bool isEmpty(Business& business);
