#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utils/logger.h"
#include "db/db_investment.h"
#include "utils/error_codes.h"


static const char *inv_type_str(InvestmentType t) {
    if (t == INV_MUTUAL_FUND) 
        return "mutual_fund";

    if (t == INV_BONDS)
        return "bonds";
    
    return "fixed_deposit";
}
static const char *inv_stat_str(InvestmentStatus s) {
    if (s == INV_ACTIVE)
        return "active";

    if (s == INV_MATURED)
        return "matured";

    if (s == INV_CANCELLED)
        return "cancelled";

    return "pending";
}
static InvestmentStatus parse_inv_status(const char *s) {
    if (!s)
        return INV_PENDING;

    if (strcmp(s,"active") ==0)
        return INV_ACTIVE;

    if (strcmp(s,"matured") ==0)
        return INV_MATURED;

    if (strcmp(s,"cancelled")==0)
        return INV_CANCELLED;

    return INV_PENDING;
}

int db_investment_request(MYSQL *conn, const Investment *inv) {
    const char *sql = "INSERT INTO investments (user_id,account_id,investment_type,amount,expected_return,duration_months) VALUES (?,?,?,?,?,?)";
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND b[6];
    memset(b, 0, sizeof(b));

    unsigned long uid = inv->user_id, aid = inv->account_id;

    b[0].buffer_type = MYSQL_TYPE_LONG;
    b[0].buffer = &uid;
    b[0].is_unsigned = 1;

    b[1].buffer_type = MYSQL_TYPE_LONG;
    b[1].buffer = &aid;
    b[1].is_unsigned = 1;

    const char *ts = inv_type_str(inv->investment_type);
    unsigned long tlen = strlen(ts);

    b[2].buffer_type = MYSQL_TYPE_STRING;
    b[2].buffer = (void*)ts;
    b[2].length = &tlen;

    double amt = inv->amount, ret = inv->expected_return;

    b[3].buffer_type = MYSQL_TYPE_DOUBLE;
    b[3].buffer = &amt;

    b[4].buffer_type = MYSQL_TYPE_DOUBLE;
    b[4].buffer = &ret;

    int dur = inv->duration_months;
    b[5].buffer_type = MYSQL_TYPE_LONG;
    b[5].buffer = &dur;

    mysql_stmt_bind_param(stmt, b);
    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;
    mysql_stmt_close(stmt);
    return rc;
}

static int fetch_investments(MYSQL *conn, const char *where, uint32_t uid, Investment *out, int *count) {
    char sql[512];
    snprintf(sql, sizeof(sql), "SELECT investment_id,user_id,account_id,investment_type,amount,"
        "expected_return,duration_months,status,admin_notes,approved_by,created_at"
        " FROM investments %s ORDER BY created_at DESC LIMIT 200", where
    );

    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    if (uid > 0) {
        MYSQL_BIND ib;
        memset(&ib, 0, sizeof(ib));

        unsigned long v = uid;
        ib.buffer_type = MYSQL_TYPE_LONG;
        ib.buffer = &v;
        ib.is_unsigned = 1;

        mysql_stmt_bind_param(stmt, &ib);
    }

    if (mysql_stmt_execute(stmt)) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    char col[11][513];
    my_bool isn[11];
    unsigned long cl[11];

    MYSQL_BIND ob[11];
    memset(ob, 0, sizeof(ob));

    for (int i = 0; i < 11; i++) {
        ob[i].buffer_type = MYSQL_TYPE_STRING;
        ob[i].buffer = col[i];
        ob[i].buffer_length = 513;
        ob[i].is_null = &isn[i];
        ob[i].length = &cl[i];
    }

    mysql_stmt_bind_result(stmt, ob);
    mysql_stmt_store_result(stmt);

    int n = 0;
    while (mysql_stmt_fetch(stmt) == 0) {
        Investment *inv = &out[n++];
        memset(inv, 0, sizeof(*inv));

        if (!isn[0]) 
            inv->investment_id = (uint32_t)atoi(col[0]);

        if (!isn[1]) 
            inv->user_id = (uint32_t)atoi(col[1]);

        if (!isn[2]) 
            inv->account_id = (uint32_t)atoi(col[2]);

        if (!isn[3]) {
            if (strcmp(col[3],"mutual_fund")==0)
                inv->investment_type = INV_MUTUAL_FUND;
            else if (strcmp(col[3],"bonds")==0)
                inv->investment_type = INV_BONDS;
            else
                inv->investment_type = INV_FIXED_DEPOSIT;
        }

        if (!isn[4])
            inv->amount = atof(col[4]);

        if (!isn[5])
            inv->expected_return = atof(col[5]);

        if (!isn[6])
            inv->duration_months = atoi(col[6]);

        if (!isn[7])
            inv->status = parse_inv_status(col[7]);

        if (!isn[8])
            strncpy(inv->admin_notes, col[8], 1023);

        if (!isn[9])
            inv->approved_by = (uint32_t)atoi(col[9]);
    }

    *count = n;
    mysql_stmt_close(stmt);
    return BANK_OK;
}

int db_investment_get_by_user(MYSQL *conn, uint32_t user_id, Investment *out, int *count) {
    return fetch_investments(conn, "WHERE user_id=?", user_id, out, count);
}
int db_investment_get_pending(MYSQL *conn, Investment *out, int *count) {
    return fetch_investments(conn, "WHERE status='pending'", 0, out, count);
}

int db_investment_update_status(MYSQL *conn, uint32_t investment_id, InvestmentStatus status, uint32_t admin_id, const char *notes) {
    const char *sql = "UPDATE investments SET status=?,approved_by=?,admin_notes=?, maturity_date=IF(?='active',DATE_ADD(NOW(),INTERVAL duration_months MONTH),NULL) WHERE investment_id=?";
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND b[5];
    memset(b, 0, sizeof(b));

    const char *ss = inv_stat_str(status);
    unsigned long slen = strlen(ss);

    b[0].buffer_type = MYSQL_TYPE_STRING;
    b[0].buffer = (void*)ss;
    b[0].length = &slen;

    unsigned long aid = admin_id;
    b[1].buffer_type = MYSQL_TYPE_LONG;
    b[1].buffer = &aid;
    b[1].is_unsigned = 1;
    
    unsigned long nlen = notes ? strlen(notes) : 0;
    const char *empty = "";
    
    if (!notes)
        notes = empty;

    b[2].buffer_type = MYSQL_TYPE_STRING;
    b[2].buffer = (void*)notes;
    b[2].length = &nlen;

    b[3].buffer_type = MYSQL_TYPE_STRING;
    b[3].buffer = (void*)ss;
    b[3].length = &slen;

    unsigned long iid = investment_id;

    b[4].buffer_type = MYSQL_TYPE_LONG;
    b[4].buffer = &iid;
    b[4].is_unsigned = 1;
    
    mysql_stmt_bind_param(stmt, b);
    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;
    mysql_stmt_close(stmt);
    return rc;
}
