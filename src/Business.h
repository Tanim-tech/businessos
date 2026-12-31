#pragma once
#include "logic/Rules.h"
#include "services/PeopleService.h"
#include "services/SalesService.h"

// One object that owns the database and all services. The interface and
// the tests both use it, so business logic never lives in the interface.
struct Business {
    Database db;
    InventoryService inventory{db};
    SalesService sales{db, inventory};
    FinanceService finance{db};
    CustomerService customers{db};
    SupplierService suppliers{db, inventory};
    EmployeeService employees{db};
    Analytics analytics{db, finance};
    explicit Business(const std::string& path) : db(path) {}
};
