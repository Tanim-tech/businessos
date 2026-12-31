# Features

| Screen | What you can do |
|---|---|
| Dashboard | Revenue, expenses, net profit, products, low stock, customers, 14-day sales, recent transactions |
| Inventory | Add, update, delete, search, categories, stock in/out, low-stock alert, valuation, CSV import/export |
| Sales | Multi-item sale, discount in taka or percent, invoice (save as text), history, product report, CSV export |
| Finance | Income, expenses, profit and loss, cash flow, by month |
| Customers | Add, update, delete, search, purchase history, segments |
| Suppliers | Add, update, delete, purchases, payments, amount due |
| Employees | Records, roles, salary payments, daily attendance |
| Analytics | Daily and monthly trends, expense analysis, growth, most profitable, least selling, recommendations, monthly report |

## How figures are calculated
- **Revenue** = sales after discount + other income.
- **Net profit** = revenue - cost of goods sold - expenses - salaries paid - stock adjustment losses.
- **Cost** of a product is the weighted average of what was paid for it.
- **Cash flow** counts money actually moving: sales and income in; supplier payments, expenses and salaries out.
- Money is stored in paisa (whole numbers).

## Recommendation rules (not AI)
| Rule | Shows when |
|---|---|
| Restock | Stock is at or below the reorder level, or lasts under 7 days. Order = max(14 days of sales, 2 x reorder level) - stock |
| Falling sales | 30-day units are 30% or more below the previous 30 days (which had at least 5) |
| Thin margin | A product's 30-day margin is under 10% |
| Largest cost | One category is 40% or more of 30-day spending |
| Loss / growth | This month is losing money, or revenue moved 10% or more against the same days last month |

## Limits
One user, no login. Sales are paid immediately (no credit sales or returns).
Purchases and sales cannot be edited or deleted after saving.
