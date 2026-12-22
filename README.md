# CodeAlpha - Banking System (C)

Task 4 (High — Mini Project) for the **CodeAlpha C Programming Internship**.

A menu-driven Bank Account Management System in ISO C11 using **functions**, **structures**, and **binary file handling** (`accounts.dat`).

## Features
- **Create Account** — Auto-generates unique account numbers starting at `1001`.
- **Deposit** — Validates positive amount, checks maximum balance overflow, and updates in place via `fseek`.
- **Withdraw** — Guards against overdrafts / insufficient balance and updates in place via `fseek`.
- **Balance Enquiry** — Displays account details and exact formatted balance.
- **View All Accounts** — Lists all stored accounts cleanly for verification.
- **Exact Money Math** — Stores balances as integer minor units (`long long balance_cents`) and parses decimal strings without floating point, avoiding binary rounding errors (`0.1 + 0.2 != 0.3`).

## Complexity Analysis (`n` = number of stored accounts)
| Operation | Time Complexity | Auxiliary Space |
| --- | --- | --- |
| Create Account | `O(n)` (next ID scan) + `O(1)` append | `O(1)` |
| Deposit | `O(n)` scan + `O(1)` in-place write | `O(1)` |
| Withdraw | `O(n)` scan + `O(1)` in-place write | `O(1)` |
| Balance Enquiry | `O(n)` (early exit) | `O(1)` |
| View All Accounts | `O(n)` | `O(1)` |

## Build & Run
```bash
gcc -std=c11 -Wall -Wextra -Wpedantic -Werror banking_system.c -o banking_system
./banking_system
```
On Windows:
```powershell
gcc -std=c11 -Wall -Wextra -Wpedantic -Werror banking_system.c -o banking_system.exe
.\banking_system.exe
```
