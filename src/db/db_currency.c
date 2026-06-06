#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utils/logger.h"
#include "db/db_currency.h"
#include "utils/error_codes.h"


static const char *creq_stat_str(CurrencyRequestStatus s) {
    if (s == CREQ_APPROVED) 
        return "approved";

    if (s == CREQ_REJECTED)
        return "rejected";

    return "pending";
}
static CurrencyRequestStatus parse_creq_stat(const char *s) {
    if (!s) 
        return CREQ_PENDING;

    if (strcmp(s,"approved")==0)
        return CREQ_APPROVED;

    if (strcmp(s,"rejected")==0)
        return CREQ_REJECTED;

    return CREQ_PENDING;
}

int db_currency_request(MYSQL *conn, const CurrencyRequest *r) {
    const char *sql = "INSERT INTO currency_requests (user_id,account_id,from_currency,to_currency,amount) VALUES (?,?,?,?,?)";
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND b[5];
    memset(b, 0, sizeof(b));

    unsigned long uid = r->user_id, aid = r->account_id;

    b[0].buffer_type = MYSQL_TYPE_LONG;
    b[0].buffer = &uid;
    b[0].is_unsigned = 1;

    b[1].buffer_type = MYSQL_TYPE_LONG;
    b[1].buffer = &aid;
    b[1].is_unsigned = 1;

    unsigned long fl = strlen(r->from_currency), tl = strlen(r->to_currency);

    b[2].buffer_type = MYSQL_TYPE_STRING;
    b[2].buffer = (void*)r->from_currency;
    b[2].length = &fl;

    b[3].buffer_type = MYSQL_TYPE_STRING;
    b[3].buffer = (void*)r->to_currency;
    b[3].length = &tl;

    double amt = r->amount;
    b[4].buffer_type = MYSQL_TYPE_DOUBLE;
    b[4].buffer = &amt;

    mysql_stmt_bind_param(stmt, b);
    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;
    mysql_stmt_close(stmt);
    return rc;
}

static int fetch_currency(MYSQL *conn, const char *where, uint32_t uid, CurrencyRequest *out, int *count) {
    char sql[512];

    snprintf(sql, sizeof(sql), "SELECT r.request_id,r.user_id,r.account_id,r.from_currency,r.to_currency,"
        "r.amount,r.exchange_rate,r.converted_amount,r.status,r.admin_notes,"
        "r.processed_by,r.created_at,u.username"
        " FROM currency_requests r LEFT JOIN users u ON r.user_id=u.user_id"
        " %s ORDER BY r.created_at DESC LIMIT 200", where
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

    char col[13][513];
    my_bool isn[13];
    unsigned long cl[13];

    MYSQL_BIND ob[13];
    memset(ob, 0, sizeof(ob));

    for (int i = 0; i < 13; i++) {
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
        CurrencyRequest *req = &out[n++]; 
        memset(req, 0, sizeof(*req));

        if (!isn[0])
            req->request_id = (uint32_t)atoi(col[0]);

        if (!isn[1])
            req->user_id = (uint32_t)atoi(col[1]);

        if (!isn[2]) 
            req->account_id = (uint32_t)atoi(col[2]);

        if (!isn[3]) 
            strncpy(req->from_currency, col[3], 3);

        if (!isn[4]) 
            strncpy(req->to_currency, col[4], 3);

        if (!isn[5]) 
            req->amount = atof(col[5]);

        if (!isn[6]) 
            req->exchange_rate = atof(col[6]);
            
        if (!isn[7]) 
            req->converted_amount = atof(col[7]);

        if (!isn[8]) 
            req->status = parse_creq_stat(col[8]);

        if (!isn[9]) 
            strncpy(req->admin_notes, col[9], 512);

        if (!isn[10])
            req->processed_by = (uint32_t)atoi(col[10]);

        if (!isn[12])
            strncpy(req->username, col[12], 64);
    }

    *count = n;
    mysql_stmt_close(stmt);
    return BANK_OK;
}

int db_currency_get_by_user(MYSQL *conn, uint32_t uid, CurrencyRequest *out, int *count) {
    return fetch_currency(conn, "WHERE r.user_id=?", uid, out, count);
}
int db_currency_get_pending(MYSQL *conn, CurrencyRequest *out, int *count) {
    return fetch_currency(conn, "WHERE r.status='pending'", 0, out, count);
}

int db_currency_update_status(MYSQL *conn, uint32_t request_id, CurrencyRequestStatus status, uint32_t admin_id, double exchange_rate, const char *notes) {
    const char *sql = "UPDATE currency_requests SET status=?,processed_by=?,admin_notes=?, exchange_rate=?,converted_amount=IF(?='approved',amount*?,NULL), processed_at=NOW() WHERE request_id=?";
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND b[7];
    memset(b, 0, sizeof(b));

    const char *ss = creq_stat_str(status);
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

    b[3].buffer_type = MYSQL_TYPE_DOUBLE;
    b[3].buffer = &exchange_rate;

    b[4].buffer_type = MYSQL_TYPE_STRING;
    b[4].buffer = (void*)ss;
    b[4].length = &slen;

    b[5].buffer_type = MYSQL_TYPE_DOUBLE;
    b[5].buffer = &exchange_rate;

    unsigned long rid = request_id;

    b[6].buffer_type = MYSQL_TYPE_LONG;
    b[6].buffer = &rid;
    b[6].is_unsigned = 1;
    
    mysql_stmt_bind_param(stmt, b);
    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;
    mysql_stmt_close(stmt);
    return rc;
}
