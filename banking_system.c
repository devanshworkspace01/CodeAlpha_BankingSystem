/*
 * CodeAlpha Internship - Task 4 (High): Banking System (Mini Project)
 * File: banking_system.c
 * Standard: ISO C11 (portable across GCC, Clang, and MSVC)
 *
 * Features (menu-driven, persistent binary file storage in "accounts.dat"):
 *   1. Create Account   - Auto-generates unique account ID (starting at 1001)
 *                         Time: O(n) scan + O(1) append | Space: O(1)
 *   2. Deposit          - Exact integer-cent arithmetic + in-place fseek update
 *                         Time: O(n) scan + O(1) write  | Space: O(1)
 *   3. Withdraw         - Insufficient-balance guard + in-place fseek update
 *                         Time: O(n) scan + O(1) write  | Space: O(1)
 *   4. Balance Enquiry  - Exact formatted balance lookup
 *                         Time: O(n) early-exit scan    | Space: O(1)
 *   5. List Accounts    - Streams all accounts cleanly
 *                         Time: O(n)                    | Space: O(1)
 *   6. Exit
 *
 * Key Engineering Choice:
 *   Money is stored as integer minor units (long long balance_cents) rather than
 *   double to eliminate IEEE-754 floating-point rounding drift (e.g. 0.1 + 0.2).
 */

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DATA_FILE           "accounts.dat"
#define FIRST_ACCOUNT_NO    1001
#define HOLDER_NAME_LEN     64
#define LINE_BUF            128

/* Maximum single transaction: 1,000,000,000.00 (10^11 cents) */
#define MAX_SINGLE_TX_CENTS 100000000000LL
/* Maximum stored account balance: 9,000,000,000,000.00 (well below LLONG_MAX) */
#define MAX_BALANCE_CENTS   900000000000000LL

typedef struct {
    int account_number;
    char holder_name[HOLDER_NAME_LEN];
    long long balance_cents;
} Account;

/* Discard remaining characters on the current input line. */
static void clear_input_buffer(void) {
    int ch;
    while ((ch = getchar()) != '\n' && ch != EOF) {
        /* Discard character */
    }
}

/* Read one full line safely into buf and strip trailing '\n'. */
static int read_line(char *buf, size_t size) {
    char *newline;

    if (fgets(buf, (int)size, stdin) == NULL) {
        return 0;
    }

    newline = strchr(buf, '\n');
    if (newline != NULL) {
        *newline = '\0';
        return 1;
    }

    if (feof(stdin)) {
        return 1;
    }

    clear_input_buffer();
    return -1;
}

/* Trim leading and trailing whitespace in place. */
static char *trim_whitespace(char *s) {
    size_t len;

    while (isspace((unsigned char)*s)) {
        s++;
    }
    len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) {
        s[len - 1] = '\0';
        len--;
    }
    return s;
}

/* Read a non-empty trimmed string within max_len (including '\0'). */
static int read_name(const char *prompt, char *dst, size_t max_len) {
    char buf[LINE_BUF];

    for (;;) {
        char *trimmed;
        size_t len;
        int status;

        printf("%s", prompt);
        status = read_line(buf, sizeof(buf));
        if (status == 0) {
            return 0;
        }
        if (status < 0) {
            printf("Input too long. Maximum length is %lu characters.\n",
                   (unsigned long)(max_len - 1));
            continue;
        }

        trimmed = trim_whitespace(buf);
        len = strlen(trimmed);
        if (len == 0) {
            printf("Name cannot be empty. Please try again.\n");
            continue;
        }
        if (len >= max_len) {
            printf("Name too long. Maximum length is %lu characters.\n",
                   (unsigned long)(max_len - 1));
            continue;
        }

        memset(dst, 0, max_len);
        memcpy(dst, trimmed, len + 1);
        return 1;
    }
}

/* Read a validated integer inside [min_val, max_val]. */
static int read_int_range(const char *prompt, int min_val, int max_val, int *out) {
    char buf[LINE_BUF];

    for (;;) {
        char *start;
        char *end;
        long val;
        int status;

        printf("%s", prompt);
        status = read_line(buf, sizeof(buf));
        if (status == 0) {
            return 0;
        }
        if (status < 0) {
            printf("Input too long. Try again.\n");
            continue;
        }

        start = trim_whitespace(buf);
        if (*start == '\0') {
            printf("Please enter an integer between %d and %d.\n", min_val, max_val);
            continue;
        }

        errno = 0;
        val = strtol(start, &end, 10);
        if (end == start || *end != '\0' || errno == ERANGE ||
            val < (long)min_val || val > (long)max_val) {
            printf("Invalid input. Enter an integer between %d and %d.\n", min_val, max_val);
            continue;
        }

        *out = (int)val;
        return 1;
    }
}

/*
 * Parse a decimal money string (e.g. "250", "250.5", "250.75") directly into
 * exact integer minor units (cents/paise) without using floating point.
 * Returns: 1 if valid, 0 if invalid.
 * Time: O(L) where L = string length | Space: O(1)
 */
static int parse_amount_to_cents(const char *raw, int allow_zero, long long *out_cents) {
    const char *p = raw;
    const long long max_whole = MAX_SINGLE_TX_CENTS / 100LL;
    long long whole = 0;
    long long frac = 0;
    int whole_digits = 0;

    if (*p == '\0') {
        return 0;
    }

    while (isdigit((unsigned char)*p)) {
        int digit = *p - '0';
        if (whole > (max_whole - digit) / 10LL) {
            return 0; /* Overflow guard */
        }
        whole = whole * 10LL + digit;
        whole_digits++;
        p++;
    }

    if (whole_digits == 0) {
        return 0;
    }

    if (*p == '.') {
        int frac_digits = 0;
        p++;
        while (isdigit((unsigned char)*p)) {
            if (frac_digits == 2) {
                return 0; /* More than 2 decimal places */
            }
            frac = frac * 10LL + (*p - '0');
            frac_digits++;
            p++;
        }
        if (frac_digits == 0) {
            return 0; /* Trailing dot like "100." */
        }
        if (frac_digits == 1) {
            frac *= 10LL; /* "100.5" -> 50 cents */
        }
    }

    if (*p != '\0') {
        return 0; /* Unexpected character */
    }

    if (whole > MAX_SINGLE_TX_CENTS / 100LL ||
        (whole == MAX_SINGLE_TX_CENTS / 100LL && frac > MAX_SINGLE_TX_CENTS % 100LL)) {
        return 0;
    }

    *out_cents = whole * 100LL + frac;
    if (!allow_zero && *out_cents == 0) {
        return 0;
    }
    return 1;
}

/* Prompt the user until a valid monetary amount is entered. */
static int read_amount_cents(const char *prompt, int allow_zero, long long *out_cents) {
    char buf[LINE_BUF];

    for (;;) {
        char *trimmed;
        int status;

        printf("%s", prompt);
        status = read_line(buf, sizeof(buf));
        if (status == 0) {
            return 0;
        }
        if (status < 0) {
            printf("Input too long. Enter a valid amount (e.g. 500 or 500.50).\n");
            continue;
        }

        trimmed = trim_whitespace(buf);
        if (parse_amount_to_cents(trimmed, allow_zero, out_cents)) {
            return 1;
        }

        if (allow_zero) {
            printf("Invalid amount. Enter 0.00 up to 1000000000.00 (max 2 decimals).\n");
        } else {
            printf("Invalid amount. Enter 0.01 up to 1000000000.00 (max 2 decimals).\n");
        }
    }
}

/* Print exact minor units as X.YY (e.g. 125050 -> "1250.50"). */
static void print_money(long long cents) {
    printf("%lld.%02lld", cents / 100LL, cents % 100LL);
}

/*
 * Scan an open binary file for account_number.
 * Returns: 1 if found (sets *out and *out_pos), 0 if not found, -1 on I/O error.
 * Time: O(n) | Auxiliary Space: O(1)
 */
static int find_account_record(FILE *fp, int account_number, Account *out, long *out_pos) {
    Account acc;
    long pos;

    for (;;) {
        pos = ftell(fp);
        if (pos < 0) {
            return -1;
        }
        if (fread(&acc, sizeof(Account), 1, fp) != 1) {
            break;
        }
        if (acc.account_number == account_number) {
            *out = acc;
            if (out_pos != NULL) {
                *out_pos = pos;
            }
            return 1;
        }
    }

    if (ferror(fp)) {
        return -1;
    }
    return 0;
}

/*
 * Compute the next unique account number (max existing ID + 1, starting at 1001).
 * Returns: 1 on success, 0 on error or ID exhaustion.
 * Time: O(n) | Auxiliary Space: O(1)
 */
static int get_next_account_number(int *out_number) {
    FILE *fp;
    Account acc;
    int max_id = FIRST_ACCOUNT_NO - 1;

    errno = 0;
    fp = fopen(DATA_FILE, "rb");
    if (fp == NULL) {
        if (errno == ENOENT) {
            *out_number = FIRST_ACCOUNT_NO;
            return 1;
        }
        return 0;
    }

    while (fread(&acc, sizeof(Account), 1, fp) == 1) {
        if (acc.account_number > max_id) {
            max_id = acc.account_number;
        }
    }

    if (ferror(fp)) {
        fclose(fp);
        return 0;
    }

    fclose(fp);
    if (max_id == INT_MAX) {
        return 0;
    }
    *out_number = max_id + 1;
    return 1;
}

/*
 * Persist an updated Account record at byte offset pos inside an "r+b" stream.
 * ISO C requires fseek before switching from read to write.
 * Time: O(1) | Space: O(1)
 */
static int write_account_at(FILE *fp, long pos, const Account *acc) {
    if (fseek(fp, pos, SEEK_SET) != 0) {
        return 0;
    }
    if (fwrite(acc, sizeof(Account), 1, fp) != 1) {
        return 0;
    }
    return (fflush(fp) == 0);
}

/*
 * Create a new bank account and append it to DATA_FILE.
 * Time: O(n) ID scan + O(1) append | Auxiliary Space: O(1)
 */
static void create_account(void) {
    Account acc;
    FILE *fp;

    printf("\n--- Create Account ---\n");
    memset(&acc, 0, sizeof(acc)); /* Clear padding bytes before writing */

    if (!get_next_account_number(&acc.account_number)) {
        printf("Error: Could not generate a new account number.\n\n");
        return;
    }

    if (!read_name("Enter Account Holder Name: ", acc.holder_name, sizeof(acc.holder_name)) ||
        !read_amount_cents("Enter Initial Deposit (0.00 or more): ", 1, &acc.balance_cents)) {
        return;
    }

    fp = fopen(DATA_FILE, "ab");
    if (fp == NULL) {
        printf("Error: Could not open '%s' for writing.\n\n", DATA_FILE);
        return;
    }

    if (fwrite(&acc, sizeof(Account), 1, fp) != 1 || fclose(fp) != 0) {
        printf("Error: Failed to save new account.\n\n");
        return;
    }

    printf("Success: Account created!\n");
    printf("  Account Number : %d\n", acc.account_number);
    printf("  Account Holder : %s\n", acc.holder_name);
    printf("  Opening Balance: ");
    print_money(acc.balance_cents);
    printf("\n\n");
}

/*
 * Deposit funds into an existing account in place.
 * Time: O(n) scan + O(1) write | Auxiliary Space: O(1)
 */
static void deposit_money(void) {
    FILE *fp;
    Account acc;
    long pos;
    int acc_no;
    long long amount_cents;
    int status;

    printf("\n--- Deposit Money ---\n");
    if (!read_int_range("Enter Account Number: ", 1, INT_MAX, &acc_no)) {
        return;
    }

    errno = 0;
    fp = fopen(DATA_FILE, "r+b");
    if (fp == NULL) {
        if (errno == ENOENT) {
            printf("No accounts found yet. Create an account first.\n\n");
        } else {
            printf("Error: Could not open '%s'.\n\n", DATA_FILE);
        }
        return;
    }

    status = find_account_record(fp, acc_no, &acc, &pos);
    if (status < 0) {
        fclose(fp);
        printf("Error: File read error.\n\n");
        return;
    }
    if (status == 0) {
        fclose(fp);
        printf("Account %d was not found.\n\n", acc_no);
        return;
    }

    if (!read_amount_cents("Enter deposit amount: ", 0, &amount_cents)) {
        fclose(fp);
        return;
    }

    if (amount_cents > MAX_BALANCE_CENTS - acc.balance_cents) {
        fclose(fp);
        printf("Error: Deposit exceeds maximum allowed account balance.\n\n");
        return;
    }

    acc.balance_cents += amount_cents;
    if (!write_account_at(fp, pos, &acc)) {
        fclose(fp);
        printf("Error: Failed to update account balance.\n\n");
        return;
    }

    fclose(fp);
    printf("Success: Deposited ");
    print_money(amount_cents);
    printf(" into Account %d.\n", acc.account_number);
    printf("Updated Balance: ");
    print_money(acc.balance_cents);
    printf("\n\n");
}

/*
 * Withdraw funds from an existing account in place (with balance check).
 * Time: O(n) scan + O(1) write | Auxiliary Space: O(1)
 */
static void withdraw_money(void) {
    FILE *fp;
    Account acc;
    long pos;
    int acc_no;
    long long amount_cents;
    int status;

    printf("\n--- Withdraw Money ---\n");
    if (!read_int_range("Enter Account Number: ", 1, INT_MAX, &acc_no)) {
        return;
    }

    errno = 0;
    fp = fopen(DATA_FILE, "r+b");
    if (fp == NULL) {
        if (errno == ENOENT) {
            printf("No accounts found yet. Create an account first.\n\n");
        } else {
            printf("Error: Could not open '%s'.\n\n", DATA_FILE);
        }
        return;
    }

    status = find_account_record(fp, acc_no, &acc, &pos);
    if (status < 0) {
        fclose(fp);
        printf("Error: File read error.\n\n");
        return;
    }
    if (status == 0) {
        fclose(fp);
        printf("Account %d was not found.\n\n", acc_no);
        return;
    }

    printf("Available Balance: ");
    print_money(acc.balance_cents);
    printf("\n");

    if (!read_amount_cents("Enter withdrawal amount: ", 0, &amount_cents)) {
        fclose(fp);
        return;
    }

    if (amount_cents > acc.balance_cents) {
        fclose(fp);
        printf("Error: Insufficient balance. Withdrawal cancelled.\n\n");
        return;
    }

    acc.balance_cents -= amount_cents;
    if (!write_account_at(fp, pos, &acc)) {
        fclose(fp);
        printf("Error: Failed to update account balance.\n\n");
        return;
    }

    fclose(fp);
    printf("Success: Withdrew ");
    print_money(amount_cents);
    printf(" from Account %d.\n", acc.account_number);
    printf("Remaining Balance: ");
    print_money(acc.balance_cents);
    printf("\n\n");
}

/*
 * Display the current balance and details for a given account number.
 * Time: O(n) early-exit scan | Auxiliary Space: O(1)
 */
static void balance_enquiry(void) {
    FILE *fp;
    Account acc;
    int acc_no;
    int status;

    printf("\n--- Balance Enquiry ---\n");
    if (!read_int_range("Enter Account Number: ", 1, INT_MAX, &acc_no)) {
        return;
    }

    errno = 0;
    fp = fopen(DATA_FILE, "rb");
    if (fp == NULL) {
        if (errno == ENOENT) {
            printf("No accounts found yet. Create an account first.\n\n");
        } else {
            printf("Error: Could not open '%s'.\n\n", DATA_FILE);
        }
        return;
    }

    status = find_account_record(fp, acc_no, &acc, NULL);
    fclose(fp);

    if (status < 0) {
        printf("Error: File read error.\n\n");
        return;
    }
    if (status == 0) {
        printf("Account %d was not found.\n\n", acc_no);
        return;
    }

    printf("\nAccount Details:\n");
    printf("  Account Number : %d\n", acc.account_number);
    printf("  Account Holder : %s\n", acc.holder_name);
    printf("  Current Balance: ");
    print_money(acc.balance_cents);
    printf("\n\n");
}

/*
 * Display all accounts stored in DATA_FILE.
 * Time: O(n) | Auxiliary Space: O(1)
 */
static void list_accounts(void) {
    FILE *fp;
    Account acc;
    unsigned long count = 0;

    printf("\n--- All Bank Accounts ---\n");
    errno = 0;
    fp = fopen(DATA_FILE, "rb");
    if (fp == NULL) {
        if (errno == ENOENT) {
            printf("No accounts found yet. Create an account first.\n\n");
        } else {
            printf("Error: Could not open '%s'.\n\n", DATA_FILE);
        }
        return;
    }

    while (fread(&acc, sizeof(Account), 1, fp) == 1) {
        if (count == 0) {
            printf("----------------------------------------------------------\n");
            printf("%-12s %-28s %16s\n", "Account No.", "Account Holder", "Balance");
            printf("----------------------------------------------------------\n");
        }
        printf("%-12d %-28s %13lld.%02lld\n",
               acc.account_number,
               acc.holder_name,
               acc.balance_cents / 100LL,
               acc.balance_cents % 100LL);
        count++;
    }

    if (ferror(fp)) {
        fclose(fp);
        printf("Error: File read error while listing accounts.\n\n");
        return;
    }

    fclose(fp);
    if (count == 0) {
        printf("No accounts found.\n\n");
    } else {
        printf("----------------------------------------------------------\n");
        printf("Total accounts: %lu\n\n", count);
    }
}

int main(void) {
    int choice;

    printf("==========================================================\n");
    printf("           CodeAlpha - Banking Management System          \n");
    printf("==========================================================\n");

    for (;;) {
        printf("Menu:\n");
        printf("  1. Create Account\n");
        printf("  2. Deposit\n");
        printf("  3. Withdraw\n");
        printf("  4. Balance Enquiry\n");
        printf("  5. View All Accounts\n");
        printf("  6. Exit\n");

        if (!read_int_range("Select an option (1-6): ", 1, 6, &choice)) {
            break;
        }

        switch (choice) {
            case 1:
                create_account();
                break;
            case 2:
                deposit_money();
                break;
            case 3:
                withdraw_money();
                break;
            case 4:
                balance_enquiry();
                break;
            case 5:
                list_accounts();
                break;
            case 6:
                printf("Exiting Banking System. Goodbye!\n");
                return 0;
            default:
                printf("Invalid option.\n\n");
                break;
        }
    }

    printf("\nExiting Banking System. Goodbye!\n");
    return 0;
}
