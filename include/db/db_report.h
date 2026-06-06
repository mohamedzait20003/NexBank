#pragma once

#include <time.h>
#include <mysql.h>
#include <stdint.h>

typedef struct {
    double total_deposits;
    double total_withdrawals;
    double total_active_loans;
    double total_investments;
    int user_count;
    int open_tickets;
    int pending_loans;
    time_t generated_at;
} BankReport;

int db_report_user_count(MYSQL *conn, int *out);
int db_report_open_tickets(MYSQL *conn, int *out);
int db_report_pending_loans(MYSQL *conn, int *out);
int db_report_total_active_loans(MYSQL *conn, double *out);
int db_report_generate(MYSQL *conn, time_t from, time_t to, BankReport *out);
int db_report_total_deposits(MYSQL *conn, time_t from, time_t to, double *out);
int db_report_total_withdrawals(MYSQL *conn, time_t from, time_t to, double *out);