#pragma once
#include "Business.h"
#include "ui/Widgets.h"

Page* makeDashboard(Business& business);
Page* makeInventory(Business& business);
Page* makeSales(Business& business);
Page* makeFinance(Business& business);
Page* makeCustomers(Business& business);
Page* makeSuppliers(Business& business);
Page* makeEmployees(Business& business);
Page* makeAnalytics(Business& business);
