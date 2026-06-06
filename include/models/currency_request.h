#pragma once

#include <time.h>
#include <stdint.h>

typedef enum {
    CREQ_PENDING = 0,
    CREQ_APPROVED,
    CREQ_REJECTED
} CurrencyRequestStatus;

typedef struct {
    uint32_t request_id;
    uint32_t user_id;
    uint32_t account_id;
    uint32_t processed_by;

    char from_currency[4];
    char to_currency[4];
    char admin_notes[513];
    char username[65];

    double amount;
    double exchange_rate;
    double converted_amount;
    CurrencyRequestStatus status;
    
    time_t created_at;
    time_t processed_at;
} CurrencyRequest;
