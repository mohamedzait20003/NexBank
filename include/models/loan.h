#pragma once

#include <time.h>
#include <stdint.h>

typedef enum {
    LOAN_PENDING = 0,
    LOAN_APPROVED,
    LOAN_REJECTED,
    LOAN_ACTIVE,
    LOAN_PAID_OFF,
    LOAN_DEFAULTED
} LoanStatus;

typedef struct {
    uint32_t loan_id;
    uint32_t user_id;
    uint32_t account_id;

    double amount_requested;
    double amount_approved;
    double interest_rate;

    int term_months;
    double monthly_payment;
    char purpose[513];

    LoanStatus status;
    char admin_notes[1024];
    uint32_t approved_by;

    time_t disbursed_at;
    time_t due_date;
    time_t created_at;
} Loan;
