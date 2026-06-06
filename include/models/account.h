#pragma once

#include <time.h>
#include <stdint.h>


typedef enum { 
    ACCT_CHECKING = 0, 
    ACCT_SAVINGS 
} AccountType;

typedef struct {
    uint32_t account_id;
    uint32_t user_id;
    char account_number[21];
    double balance;
    char currency[4];
    AccountType account_type;
    int is_frozen;
    time_t created_at;
} Account;
