#pragma once

#include <mysql.h>
#include <stdint.h>

#include "models/currency_request.h"

int db_currency_request(MYSQL *conn, const CurrencyRequest *r);
int db_currency_get_pending(MYSQL *conn, CurrencyRequest *out, int *count);
int db_currency_get_by_user(MYSQL *conn, uint32_t user_id, CurrencyRequest *out, int *count);
int db_currency_update_status(MYSQL *conn, uint32_t request_id, CurrencyRequestStatus status, uint32_t admin_id, double exchange_rate, const char *notes);
