#pragma once

#include <time.h>
#include <stdint.h>

typedef enum {
    INV_FIXED_DEPOSIT = 0,
    INV_MUTUAL_FUND,
    INV_BONDS
} InvestmentType;

typedef enum {
    INV_PENDING = 0,
    INV_ACTIVE,
    INV_MATURED,
    INV_CANCELLED
} InvestmentStatus;

typedef struct {
    uint32_t investment_id;
    uint32_t user_id;
    uint32_t account_id;

    InvestmentType investment_type;

    double amount;
    double expected_return;

    int duration_months;
    InvestmentStatus status;

    char admin_notes[1024];
    uint32_t approved_by;
    time_t maturity_date;
    time_t created_at;
} Investment;
