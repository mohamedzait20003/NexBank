#pragma once

#include <mysql.h>
#include <stdint.h>

#include "models/loan.h"

int db_loan_request(MYSQL *conn, const Loan *l);
int db_loan_get_total_active(MYSQL *conn, double *out);
int db_loan_get_active(MYSQL *conn, Loan *out_arr, int *out_count);
int db_loan_get_pending(MYSQL *conn, Loan *out_arr, int *out_count);
int db_loan_get_by_user(MYSQL *conn, uint32_t user_id, Loan *out_arr, int *out_count);
int db_loan_update_status(MYSQL *conn, uint32_t loan_id, LoanStatus status, uint32_t admin_id, const char *notes, double amount_approved, double interest_rate, int term_months);