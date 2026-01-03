#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "instrumentation.h"

#define MAX_TXNS 600
#define MAX_ACCOUNTS 100
#define LINE_LEN 128

typedef struct {
    int account_id;
    char type[12];     // "DEPOSIT" or "WITHDRAW"
    float amount;
    int valid;

    int suspicious;    // flagged if amount >= threshold
    int applied;       // transaction successfully applied
} Transaction;

typedef struct {
    int account_id;
    float balance;
    int exists;
} Account;

/* ---- declarations ---- */
int load_transactions(const char *filename, Transaction txns[], int max);
int parse_transaction(const char *line, Transaction *t);
int validate_transaction(Transaction *t);

int is_suspicious(float amount);
int is_account_id_valid(int id);
int is_amount_valid(float amount);
int is_type_valid(const char *type);

Account* find_or_create_account(Account accounts[], int *num_accounts, int account_id);

int apply_transaction(Account *acc, Transaction *t);

void compute_stats(Transaction txns[], int n,
                   int *valid_count, int *applied_count, int *rejected_count, int *suspicious_count);
void write_report(const char *filename,
                  Transaction txns[], int n,
                  Account accounts[], int num_accounts);

float total_balance(Account accounts[], int num_accounts);

/* ---- parsing & validation ---- */

int parse_transaction(const char *line, Transaction *t) {
    INSTR_ENTER();

    // expected format: account_id,type,amount
    // example: 1001,DEPOSIT,250.5
    if (sscanf(line, "%d,%11[^,],%f", &t->account_id, t->type, &t->amount) != 3) {
        INSTR_EXIT();
        return 0;
    }

    INSTR_EXIT();
    return 1;
}

int is_account_id_valid(int id) {
    INSTR_ENTER();
    int ok = (id > 0 && id < 1000000);
    INSTR_EXIT();
    return ok;
}

int is_amount_valid(float amount) {
    INSTR_ENTER();
    int ok = (amount > 0.0f && amount <= 1000000.0f);
    INSTR_EXIT();
    return ok;
}

int is_type_valid(const char *type) {
    INSTR_ENTER();
    int ok = (strcmp(type, "DEPOSIT") == 0 || strcmp(type, "WITHDRAW") == 0);
    INSTR_EXIT();
    return ok;
}

int validate_transaction(Transaction *t) {
    INSTR_ENTER();

    int ok = 1;

    if (!is_account_id_valid(t->account_id)) ok = 0;
    if (!is_type_valid(t->type)) ok = 0;
    if (!is_amount_valid(t->amount)) ok = 0;

    t->valid = ok;

    INSTR_EXIT();
    return ok;
}

/* ---- rules ---- */

int is_suspicious(float amount) {
    INSTR_ENTER();

    // flag large transactions
    int suspicious = (amount >= 50000.0f);

    INSTR_EXIT();
    return suspicious;
}

/* ---- account handling ---- */

Account* find_or_create_account(Account accounts[], int *num_accounts, int account_id) {
    INSTR_ENTER();

    for (int i = 0; i < *num_accounts; i++) {
        if (accounts[i].exists && accounts[i].account_id == account_id) {
            INSTR_EXIT();
            return &accounts[i];
        }
    }

    if (*num_accounts >= MAX_ACCOUNTS) {
        INSTR_EXIT();
        return NULL;
    }

    accounts[*num_accounts].account_id = account_id;
    accounts[*num_accounts].balance = 0.0f;
    accounts[*num_accounts].exists = 1;

    (*num_accounts)++;

    INSTR_EXIT();
    return &accounts[(*num_accounts) - 1];
}

/* ---- transaction execution ---- */

int apply_transaction(Account *acc, Transaction *t) {
    INSTR_ENTER();

    if (!acc || !t->valid) {
        INSTR_EXIT();
        return 0;
    }

    if (strcmp(t->type, "DEPOSIT") == 0) {
        acc->balance += t->amount;
        t->applied = 1;
        INSTR_EXIT();
        return 1;
    }

    // WITHDRAW case
    if (strcmp(t->type, "WITHDRAW") == 0) {
        if (acc->balance >= t->amount) {
            acc->balance -= t->amount;
            t->applied = 1;
            INSTR_EXIT();
            return 1;
        } else {
            // reject withdrawal (insufficient funds)
            t->applied = 0;
            INSTR_EXIT();
            return 0;
        }
    }

    // unknown type (should not happen if validated)
    t->applied = 0;

    INSTR_EXIT();
    return 0;
}

/* ---- loading txns ---- */

int load_transactions(const char *filename, Transaction txns[], int max) {
    INSTR_ENTER();

    FILE *fp = fopen(filename, "r");
    if (!fp) {
        printf("ERROR: cannot open %s\n", filename);
        INSTR_EXIT();
        return -1;
    }

    char line[LINE_LEN];
    int count = 0;

    while (fgets(line, sizeof(line), fp) && count < max) {
        Transaction t;
        memset(&t, 0, sizeof(Transaction));

        if (!parse_transaction(line, &t)) continue;

        if (!validate_transaction(&t)) {
            txns[count++] = t;  // keep invalid too
            continue;
        }

        t.suspicious = is_suspicious(t.amount);
        txns[count++] = t;
    }

    fclose(fp);

    INSTR_EXIT();
    return count;
}

/* ---- stats & report ---- */

void compute_stats(Transaction txns[], int n,
                   int *valid_count, int *applied_count, int *rejected_count, int *suspicious_count) {
    INSTR_ENTER();

    *valid_count = 0;
    *applied_count = 0;
    *rejected_count = 0;
    *suspicious_count = 0;

    for (int i = 0; i < n; i++) {
        if (txns[i].valid) (*valid_count)++;
        if (txns[i].valid && txns[i].suspicious) (*suspicious_count)++;

        if (txns[i].valid && txns[i].applied) (*applied_count)++;

        // Count rejected withdrawals (valid withdrawal but not applied)
        if (txns[i].valid && !txns[i].applied && strcmp(txns[i].type, "WITHDRAW") == 0)
            (*rejected_count)++;
    }

    INSTR_EXIT();
}

float total_balance(Account accounts[], int num_accounts) {
    INSTR_ENTER();

    float sum = 0.0f;
    for (int i = 0; i < num_accounts; i++) {
        if (accounts[i].exists) sum += accounts[i].balance;
    }

    INSTR_EXIT();
    return sum;
}

void write_report(const char *filename,
                  Transaction txns[], int n,
                  Account accounts[], int num_accounts) {
    INSTR_ENTER();

    FILE *fp = fopen(filename, "w");
    if (!fp) {
        printf("ERROR: cannot open %s\n", filename);
        INSTR_EXIT();
        return;
    }

    int valid_count, applied_count, rejected_count, suspicious_count;
    compute_stats(txns, n, &valid_count, &applied_count, &rejected_count, &suspicious_count);

    fprintf(fp, "==== BANK TRANSACTION REPORT ====\n\n");
    fprintf(fp, "Total transactions: %d\n", n);
    fprintf(fp, "Valid transactions: %d\n", valid_count);
    fprintf(fp, "Applied transactions: %d\n", applied_count);
    fprintf(fp, "Rejected withdrawals: %d\n", rejected_count);
    fprintf(fp, "Suspicious transactions (>= 50000): %d\n\n", suspicious_count);

    fprintf(fp, "Accounts summary:\n");
    fprintf(fp, "Number of accounts: %d\n", num_accounts);
    fprintf(fp, "Total balance across accounts: %.2f\n\n", total_balance(accounts, num_accounts));

    fprintf(fp, "account_id,balance\n");
    for (int i = 0; i < num_accounts; i++) {
        fprintf(fp, "%d,%.2f\n", accounts[i].account_id, accounts[i].balance);
    }

    fprintf(fp, "\nTransactions detail:\n");
    fprintf(fp, "account_id,type,amount,valid,suspicious,applied\n");
    for (int i = 0; i < n; i++) {
        fprintf(fp, "%d,%s,%.2f,%s,%s,%s\n",
                txns[i].account_id,
                txns[i].type,
                txns[i].amount,
                txns[i].valid ? "YES" : "NO",
                (txns[i].valid && txns[i].suspicious) ? "YES" : "NO",
                (txns[i].valid && txns[i].applied) ? "YES" : "NO");
    }

    fclose(fp);

    INSTR_EXIT();
}

/* ---- main ---- */

int main() {
    instr_init("event_log.txt", "path_profiles.txt");
    INSTR_ENTER();

    static Transaction txns[MAX_TXNS];
    static Account accounts[MAX_ACCOUNTS];
    memset(accounts, 0, sizeof(accounts));
    int num_accounts = 0;

    int n = load_transactions("transactions_input.txt", txns, MAX_TXNS);
    if (n < 0) {
        INSTR_EXIT();
        instr_shutdown();
        return 1;
    }

    // Apply valid transactions
    for (int i = 0; i < n; i++) {
        if (!txns[i].valid) continue;

        Account *acc = find_or_create_account(accounts, &num_accounts, txns[i].account_id);
        apply_transaction(acc, &txns[i]);
    }

    write_report("bank_report.txt", txns, n, accounts, num_accounts);

    printf("Done! Generated bank_report.txt + profiling logs.\n");

    INSTR_EXIT();
    instr_shutdown();
    return 0;
}
