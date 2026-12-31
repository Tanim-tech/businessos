# Test cases
Automated: `tests/core_tests.cpp` (104 checks) and `tests/gui_tests.cpp` (19 checks).

| # | Case | Expected |
|---|---|---|
| 1 | Amounts "abc", "-5", "1.234" | Rejected |
| 2 | 29 February in a non-leap year | Rejected |
| 3 | Duplicate product name (any capital letters) | Rejected |
| 4 | Search text containing SQL | Treated as plain text |
| 5 | Sell more than is in stock | Rejected, nothing saved |
| 6 | 10% discount on two products | Line amounts add up to the invoice total |
| 7 | CSV with one bad row | Nothing imported, line number shown |
| 8 | Purchase at a new cost | Weighted average cost updated |
| 9 | Pay a supplier more than is due | Rejected |
| 10 | Pay the same salary month twice | Rejected |
| 11 | Monthly profits added together | Equal all-time profit |
| 12 | Close and reopen the database | Same data |
| 13 | Invalid cost in the Add product window | Message shown, window stays open |

## Manual checks still to do
- Build and run on Windows.
- Save an invoice and export each CSV through the file dialogs, then open them in Excel.
- Try Bangla names and a smaller screen.
