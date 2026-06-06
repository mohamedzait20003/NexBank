#pragma once

#include <mysql.h>
#include <stdint.h>

#include "models/account.h"

int db_account_create(MYSQL *conn, uint32_t user_id);
int db_account_get_by_user(MYSQL *conn, uint32_t user_id, Account *out);
int db_account_set_frozen(MYSQL *conn, uint32_t account_id, int frozen);
int db_account_get_by_id(MYSQL *conn, uint32_t account_id, Account *out);
int db_account_get_by_number(MYSQL *conn, const char *account_number, Account *out);
int db_account_update_currency(MYSQL *conn, uint32_t account_id, const char *currency);
int db_account_update_balance(MYSQL *conn, uint32_t account_id, double delta, double *new_balance_out);