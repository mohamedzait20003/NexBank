#include <time.h>
#include <stdio.h>
#include <mysql.h>
#include <stdlib.h>
#include <string.h>

#include "db/db_loan.h"
#include "db/db_report.h"
#include "utils/logger.h"
#include "utils/error_codes.h"


static double simple_double_query(MYSQL *conn, const char *sql) {
    if (mysql_query(conn, sql)) 
        return 0.0;

    MYSQL_RES *res = mysql_store_result(conn);
    if (!res) 
        return 0.0;

    MYSQL_ROW row = mysql_fetch_row(res);
    double val = (row && row[0]) ? atof(row[0]) : 0.0;
    mysql_free_result(res);
    return val;
}

static int simple_int_query(MYSQL *conn, const char *sql) {
    if (mysql_query(conn, sql))
        return 0;

    MYSQL_RES *res = mysql_store_result(conn);
    if (!res)
        return 0;

    MYSQL_ROW row = mysql_fetch_row(res);
    int val = (row && row[0]) ? atoi(row[0]) : 0;
    mysql_free_result(res);
    return val;
}

int db_report_user_count(MYSQL *conn, int *out) {
    *out = simple_int_query(conn, "SELECT COUNT(*) FROM users WHERE is_active=1 AND role='user'");
    return BANK_OK;
}

int db_report_open_tickets(MYSQL *conn, int *out) {
    *out = simple_int_query(conn, "SELECT COUNT(*) FROM support_tickets WHERE status IN ('open','in_progress')");
    return BANK_OK;
}

int db_report_pending_loans(MYSQL *conn, int *out) {
    *out = simple_int_query(conn, "SELECT COUNT(*) FROM loans WHERE status='pending'");
    return BANK_OK;
}

int db_report_total_deposits(MYSQL *conn, time_t from, time_t to, double *out) {
    char sql[256];

    snprintf(sql, sizeof(sql), "SELECT COALESCE(SUM(amount),0) FROM transactions"
        " WHERE type='deposit' AND created_at BETWEEN FROM_UNIXTIME(%lld) AND FROM_UNIXTIME(%lld)",
        (long long)from, (long long)to
    );

    *out = simple_double_query(conn, sql);
    return BANK_OK;
}

int db_report_total_withdrawals(MYSQL *conn, time_t from, time_t to, double *out) {
    char sql[256];

    snprintf(sql, sizeof(sql), "SELECT COALESCE(SUM(amount),0) FROM transactions"
        " WHERE type='withdrawal' AND created_at BETWEEN FROM_UNIXTIME(%lld) AND FROM_UNIXTIME(%lld)",
        (long long)from, (long long)to
    );

    *out = simple_double_query(conn, sql);
    return BANK_OK;
}

int db_report_total_active_loans(MYSQL *conn, double *out) {
    *out = simple_double_query(conn, "SELECT COALESCE(SUM(amount_approved),0) FROM loans WHERE status='active'");
    return BANK_OK;
}

int db_report_generate(MYSQL *conn, time_t from, time_t to, BankReport *out) {
    memset(out, 0, sizeof(*out));
    out->generated_at = time(NULL);

    db_report_total_deposits(conn, from, to, &out->total_deposits);
    db_report_total_withdrawals(conn, from, to, &out->total_withdrawals);
    db_report_total_active_loans(conn, &out->total_active_loans);

    out->total_investments = simple_double_query(conn, "SELECT COALESCE(SUM(amount),0) FROM investments WHERE status='active'");
    db_report_user_count(conn, &out->user_count);
    db_report_open_tickets(conn, &out->open_tickets);
    db_report_pending_loans(conn, &out->pending_loans);

    LOG_INFO("Report generated: deposits=%.2f withdrawals=%.2f loans=%.2f users=%d", out->total_deposits, out->total_withdrawals, out->total_active_loans, out->user_count);
    return BANK_OK;
}
