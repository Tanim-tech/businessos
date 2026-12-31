# Architecture

    src/ui        Qt screens. Reads input, shows results. No business rules.
    src/services  Inventory, sales, finance, customers, suppliers, employees
    src/logic     Analytics and recommendation rules
    src/reports   Invoice and monthly report text, CSV exports, sample data
    src/database  SQLite wrapper (statements, transactions, tables)
    src/models    Product, Person, Customer, Supplier, Employee, SaleLine
    src/utils     Money, dates, CSV, errors
    src/Business.h  Owns the database and all services
    tests         Logic tests and interface tests

`ui -> services/logic -> database -> SQLite`. Arrows only point downward.

## Why these decisions
- **Money as integers:** `0.1 + 0.2` is not exactly `0.3` with decimals in a computer.
- **Prepared statements:** typed text can never become part of an SQL command.
- **Transactions:** a sale, its items and the stock change are saved together or not at all.
- **Hiding instead of deleting:** old invoices keep their product and customer names.
- **Logic separate from screens:** it can be tested automatically, and another interface could reuse it.
- **Own bar chart:** about 50 lines of drawing code avoids an extra library.
