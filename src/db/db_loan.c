#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "db/db_loan.h"
#include "utils/logger.h"
#include "utils/error_codes.h"


static const char *loan_status_str(LoanStatus s) {
    static const char *names[] = {
        "pending",
        "approved",
        "rejected",
        "active",
        "paid_off",
        "defaulted"
    };

    if (s < 0 || s > LOAN_DEFAULTED)
        return "pending";
    
    return names[s];
}

static LoanStatus parse_loan_status(const char *s) {
    if (!s)
        return LOAN_PENDING;

    if (strcmp(s,"approved") ==0)
        return LOAN_APPROVED;

    if (strcmp(s,"rejected") ==0)
        return LOAN_REJECTED;

    if (strcmp(s,"active") ==0)
        return LOAN_ACTIVE;

    if (strcmp(s,"paid_off") ==0)
        return LOAN_PAID_OFF;

    if (strcmp(s,"defaulted")==0)
        return LOAN_DEFAULTED;

    return LOAN_PENDING;
}

int db_loan_request(MYSQL *conn, const Loan *l) {
    const char *sql = "INSERT INTO loans (user_id,account_id,amount_requested,term_months,purpose) VALUES (?,?,?,?,?)";
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND b[5];
    memset(b, 0, sizeof(b));

    unsigned long uid = l->user_id, aid = l->account_id;

    b[0].buffer_type = MYSQL_TYPE_LONG;
    b[0].buffer = &uid;
    b[0].is_unsigned = 1;

    b[1].buffer_type = MYSQL_TYPE_LONG;
    b[1].buffer = &aid;
    b[1].is_unsigned = 1;

    double amt = l->amount_requested;
    
    b[2].buffer_type = MYSQL_TYPE_DOUBLE;
    b[2].buffer = &amt;

    int term = l->term_months;

    b[3].buffer_type = MYSQL_TYPE_LONG;
    b[3].buffer = &term;

    unsigned long plen = (unsigned long)strlen(l->purpose);

    b[4].buffer_type = MYSQL_TYPE_STRING;
    b[4].buffer = (void*)l->purpose;
    b[4].length = &plen;

    mysql_stmt_bind_param(stmt, b);
    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;

    if (rc)
        LOG_ERROR("db_loan_request: %s", mysql_stmt_error(stmt));

    mysql_stmt_close(stmt);
    return rc;
}

static int fetch_loans(MYSQL *conn, const char *where_clause, uint32_t user_id, Loan *out, int *count) {
    char sql[512];
    
    snprintf(sql, sizeof(sql), "SELECT loan_id,user_id,account_id,amount_requested,amount_approved,"
        "interest_rate,term_months,monthly_payment,purpose,status,"
        "admin_notes,approved_by,created_at FROM loans %s"
        " ORDER BY created_at DESC LIMIT 200", where_clause
    );

    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    if (user_id > 0) {
        MYSQL_BIND ib;
        memset(&ib, 0, sizeof(ib));

        unsigned long uid = user_id;
        ib.buffer_type = MYSQL_TYPE_LONG;
        ib.buffer = &uid;
        ib.is_unsigned = 1;
        mysql_stmt_bind_param(stmt, &ib);
    }

    if (mysql_stmt_execute(stmt)) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_RES *meta = mysql_stmt_result_metadata(stmt);
    int ncols = meta ? (int)mysql_num_fields(meta) : 0;

    if (meta)
        mysql_free_result(meta);

    if (ncols == 0) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    char col[13][513];
    my_bool isnull[13];
    unsigned long clen[13];

    MYSQL_BIND ob[13];
    memset(ob, 0, sizeof(ob));

    for (int i = 0; i < 13; i++) {
        ob[i].buffer_type = MYSQL_TYPE_STRING;
        ob[i].buffer = col[i];

        ob[i].buffer_length = 513;
        ob[i].is_null = &isnull[i];
        ob[i].length = &clen[i];
    }

    mysql_stmt_bind_result(stmt, ob);
    mysql_stmt_store_result(stmt);

    int n = 0;
    
    while (mysql_stmt_fetch(stmt) == 0) {
        Loan *lo = &out[n++];
        memset(lo, 0, sizeof(*lo));
        
        if (!isnull[0])
            lo->loan_id = (uint32_t)atoi(col[0]);

        if (!isnull[1])
            lo->user_id = (uint32_t)atoi(col[1]);

        if (!isnull[2])
            lo->account_id = (uint32_t)atoi(col[2]);

        if (!isnull[3])
            lo->amount_requested = atof(col[3]);
        
        if (!isnull[4])
            lo->amount_approved = atof(col[4]);

        if (!isnull[5])
            lo->interest_rate = atof(col[5]);

        if (!isnull[6])
            lo->term_months = atoi(col[6]);

        if (!isnull[7])
            lo->monthly_payment = atof(col[7]);

        if (!isnull[8])
            strncpy(lo->purpose, col[8], 512);

        if (!isnull[9])
            lo->status = parse_loan_status(col[9]);

        if (!isnull[10])
            strncpy(lo->admin_notes, col[10], 1023);

        if (!isnull[11])
            lo->approved_by = (uint32_t)atoi(col[11]);
    }

    *count = n;
    mysql_stmt_close(stmt);
    return BANK_OK;
}

int db_loan_get_by_user(MYSQL *conn, uint32_t user_id, Loan *out, int *count) {
    return fetch_loans(conn, "WHERE user_id=?", user_id, out, count);
}
int db_loan_get_pending(MYSQL *conn, Loan *out, int *count) {
    return fetch_loans(conn, "WHERE status='pending'", 0, out, count);
}
int db_loan_get_active(MYSQL *conn, Loan *out, int *count) {
    return fetch_loans(conn, "WHERE status='active'", 0, out, count);
}

int db_loan_update_status(MYSQL *conn, uint32_t loan_id, LoanStatus status, uint32_t admin_id, const char *notes, double amount_approved, double interest_rate, int term_months) {
    const char *sql = "UPDATE loans SET status=?,approved_by=?,admin_notes=?, amount_approved=?,interest_rate=?,term_months=?, disbursed_at=IF(?='active',NOW(),NULL), due_date=IF(?='active',DATE_ADD(NOW(),INTERVAL ? MONTH),NULL) WHERE loan_id=?";
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND b[10];
    memset(b, 0, sizeof(b));

    const char *stat_s = loan_status_str(status);
    unsigned long slen = strlen(stat_s), nlen = notes ? strlen(notes) : 0;

    const char *empty = "";
    if (!notes)
        notes = empty;

    b[0].buffer_type = MYSQL_TYPE_STRING;
    b[0].buffer = (void*)stat_s;
    b[0].length = &slen;

    unsigned long aid = admin_id;

    b[1].buffer_type = MYSQL_TYPE_LONG;
    b[1].buffer = &aid;
    b[1].is_unsigned = 1;

    b[2].buffer_type = MYSQL_TYPE_STRING;
    b[2].buffer = (void*)notes;
    b[2].length = &nlen;

    b[3].buffer_type = MYSQL_TYPE_DOUBLE;
    b[3].buffer = &amount_approved;

    b[4].buffer_type = MYSQL_TYPE_DOUBLE;
    b[4].buffer = &interest_rate;

    b[5].buffer_type = MYSQL_TYPE_LONG;
    b[5].buffer = &term_months;

    b[6].buffer_type = MYSQL_TYPE_STRING;
    b[6].buffer = (void*)stat_s;
    b[6].length = &slen;

    b[7].buffer_type = MYSQL_TYPE_STRING;
    b[7].buffer = (void*)stat_s;
    b[7].length = &slen;

    b[8].buffer_type = MYSQL_TYPE_LONG;
    b[8].buffer = &term_months;

    unsigned long lid = loan_id;

    b[9].buffer_type = MYSQL_TYPE_LONG;
    b[9].buffer = &lid;
    b[9].is_unsigned = 1;

    mysql_stmt_bind_param(stmt, b);
    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;

    if (rc)
        LOG_ERROR("db_loan_update_status: %s", mysql_stmt_error(stmt));

    mysql_stmt_close(stmt);
    return rc;
}

int db_loan_get_total_active(MYSQL *conn, double *out) {
    MYSQL_RES *res = mysql_query(conn, "SELECT COALESCE(SUM(amount_approved),0) FROM loans WHERE status='active'") ? NULL : mysql_store_result(conn);
    
    if (!res)
        return BANK_ERR_DB;

    MYSQL_ROW row = mysql_fetch_row(res);
    if (row && row[0])
        *out = atof(row[0]);
    
    mysql_free_result(res);
    return BANK_OK;
}
