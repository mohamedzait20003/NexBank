#pragma once

#include <time.h>
#include <stdint.h>

typedef enum {
    TXN_DEPOSIT = 0,
    TXN_WITHDRAWAL,
    TXN_PAYMENT,
    TXN_TRANSFER_IN,
    TXN_TRANSFER_OUT,
    TXN_INTEREST,
    TXN_LOAN_DISBURSEMENT,
    TXN_LOAN_REPAYMENT,
    TXN_FEE
} TransactionType;

static inline const char *txn_type_str(TransactionType t) {
    static const char *names[] = {
        "deposit",
        "withdrawal",
        "payment",
        "transfer_in",
        "transfer_out",
        "interest",
        "loan_disbursement",
        "loan_repayment",
        "fee"
    };

    if (t < 0 || t > TXN_FEE) 
    {
        return "unknown";
    }

    return names[t];
}

typedef struct {
    uint32_t transaction_id;
    uint32_t account_id;
    uint32_t reference_id;

    TransactionType type;

    double amount;
    double balance_after;

    char description[513];
    char reference_type[33];
    time_t created_at;
} Transaction;
