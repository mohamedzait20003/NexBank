#pragma once

#include <time.h>
#include <mysql.h>
#include <stdint.h>

#include "models/transaction.h"

int db_transaction_insert(MYSQL *conn, const Transaction *t);
int db_transaction_get_by_account(MYSQL *conn, uint32_t account_id, int page, int page_size, Transaction *out_arr, int *out_count);
int db_transaction_get_total_by_type(MYSQL *conn, uint32_t account_id, TransactionType type, time_t from, time_t to, double *out_total);
