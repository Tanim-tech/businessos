# Learning guide
Read the code in this order. After each step, explain it aloud without looking. Only then mark it
"learned" in your portfolio (`js/cpp.js`).

| Step | Read | Question to answer | Try changing |
|---|---|---|---|
| 1 | `utils/Money.cpp` | Why not use `double` for money? | Show "Tk" before amounts in the invoice |
| 2 | `models/Models.h` | What does `virtual ... = 0` mean? | Add a `notes` field to `Customer` (the table needs a column too) |
| 3 | `database/Database.h` | What does a destructor do for `Transaction`? | Print a message when a rollback happens |
| 4 | `services/InventoryService.cpp` | What happens on a duplicate name? | Limit names to 80 characters and add a test |
| 5 | `services/SalesService.cpp` | Why is a `std::map` used in `create`? | Add a maximum discount of 50% and a test |
| 6 | `logic/Rules.cpp` | How does `runRules` call different rules? | Write a new rule for products with no sales |
| 7 | `ui/TradePages.cpp` | What is a lambda, and what does `[this]` capture? | Add a column to the product table |

Rebuild and run the tests after every change. If an old database lacks a new column,
delete it or add the column with `ALTER TABLE`.

## Interview questions to practise
- What did you do yourself, and what did AI help with? Answer honestly, then show a change you made.
- How do you stop stock going negative?
- What is the difference between profit and cash flow here?
- What would you improve next?
