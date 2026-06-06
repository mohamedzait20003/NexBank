#pragma once

#include <mysql.h>
#include <stdint.h>

#include "models/investment.h"

int db_investment_request(MYSQL *conn, const Investment *inv);
int db_investment_get_pending(MYSQL *conn, Investment *out, int *count);
int db_investment_get_by_user(MYSQL *conn, uint32_t user_id, Investment *out, int *count);
int db_investment_update_status(MYSQL *conn, uint32_t investment_id, InvestmentStatus status, uint32_t admin_id, const char *notes);
