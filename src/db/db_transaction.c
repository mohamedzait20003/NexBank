#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utils/logger.h"
#include "db/db_transaction.h"
#include "utils/error_codes.h"


int db_transaction_insert(MYSQL *conn, const Transaction *t) {
    const char *sql = "INSERT INTO transactions (account_id,type,amount,balance_after,description,reference_id,reference_type) VALUES (?,?,?,?,?,?,?)";
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND bind[7];
    memset(bind, 0, sizeof(bind));

    unsigned long aid = t->account_id;
    bind[0].buffer_type = MYSQL_TYPE_LONG;
    bind[0].buffer = &aid;
    bind[0].is_unsigned = 1;

    const char *type_s = txn_type_str(t->type);
    unsigned long tlen = (unsigned long)strlen(type_s);

    bind[1].buffer_type = MYSQL_TYPE_STRING;
    bind[1].buffer = (void*)type_s;
    bind[1].length = &tlen;

    double amt = t->amount, bal = t->balance_after;

    bind[2].buffer_type = MYSQL_TYPE_DOUBLE;
    bind[2].buffer = &amt;

    bind[3].buffer_type = MYSQL_TYPE_DOUBLE;
    bind[3].buffer = &bal;

    unsigned long dlen = (unsigned long)strlen(t->description);

    bind[4].buffer_type = MYSQL_TYPE_STRING;
    bind[4].buffer = (void*)t->description;
    bind[4].length = &dlen;

    unsigned long ref_id = t->reference_id;
    my_bool ref_null = (t->reference_id == 0) ? 1 : 0;

    bind[5].buffer_type = MYSQL_TYPE_LONG;
    bind[5].buffer = &ref_id;
    bind[5].is_unsigned = 1;
    bind[5].is_null = &ref_null;

    unsigned long rtlen = (unsigned long)strlen(t->reference_type);
    my_bool rt_null = (rtlen == 0) ? 1 : 0;

    bind[6].buffer_type = MYSQL_TYPE_STRING;
    bind[6].buffer = (void*)t->reference_type;
    bind[6].length = &rtlen; bind[6].is_null = &rt_null;

    mysql_stmt_bind_param(stmt, bind);
    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;
    
    if (rc)
        LOG_ERROR("db_transaction_insert: %s", mysql_stmt_error(stmt));
    
    mysql_stmt_close(stmt);
    return rc;
}

int db_transaction_get_by_account(MYSQL *conn, uint32_t account_id, int page, int page_size, Transaction *out_arr, int *out_count) {
    
    if (page < 1)
        page = 1;
    
    if (page_size < 1)
        page_size = 50;

    int offset = (page - 1) * page_size;

    const char *sql = "SELECT transaction_id,account_id,type,amount,balance_after, description,reference_id,reference_type,created_at FROM transactions WHERE account_id=? ORDER BY created_at DESC LIMIT ? OFFSET ?";
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND in_bind[3];
    memset(in_bind, 0, sizeof(in_bind));

    unsigned long aid = account_id;

    in_bind[0].buffer_type = MYSQL_TYPE_LONG;
    in_bind[0].buffer = &aid;
    in_bind[0].is_unsigned = 1;

    in_bind[1].buffer_type = MYSQL_TYPE_LONG;
    in_bind[1].buffer = &page_size;

    in_bind[2].buffer_type = MYSQL_TYPE_LONG;
    in_bind[2].buffer = &offset;

    mysql_stmt_bind_param(stmt, in_bind);

    if (mysql_stmt_execute(stmt)) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    mysql_stmt_store_result(stmt);

    char col[9][64];
    my_bool isnull[9];
    unsigned long clen[9];

    MYSQL_BIND ob[9];
    memset(ob, 0, sizeof(ob));

    for (int i = 0; i < 9; i++) {
        ob[i].buffer_type = MYSQL_TYPE_STRING;
        ob[i].buffer = col[i];
        ob[i].buffer_length = 64;
        ob[i].is_null = &isnull[i];
        ob[i].length = &clen[i];
    }

    char desc_buf[513];
    ob[5].buffer = desc_buf;
    ob[5].buffer_length = 513;

    mysql_stmt_bind_result(stmt, ob);

    int count = 0;
    while (mysql_stmt_fetch(stmt) == 0 && count < page_size) {
        Transaction *tx = &out_arr[count++];
        memset(tx, 0, sizeof(*tx));

        if (!isnull[0])
            tx->transaction_id = (uint32_t)atoi(col[0]);

        if (!isnull[1])
            tx->account_id = (uint32_t)atoi(col[1]);

        if (!isnull[2]) {
            const char *types[] = {
                "deposit",
                "withdrawal",
                "payment",
                "transfer_in",
                "transfer_out",
                "interest",
                "loan_disbursement",
                "loan_repayment",
                "fee"
            };

            for (int i = 0; i <= TXN_FEE; i++) {
                if (strcmp(col[2], types[i]) == 0) {
                    tx->type = (TransactionType)i;
                    break;
                }
            }
        }

        if (!isnull[3])
            tx->amount = atof(col[3]);

        if (!isnull[4])
            tx->balance_after = atof(col[4]);

        if (!isnull[5])
            strncpy(tx->description, desc_buf, 512);

        if (!isnull[6])
            tx->reference_id = (uint32_t)atoi(col[6]);

        if (!isnull[7])
            strncpy(tx->reference_type, col[7], 32);

        if (!isnull[8]) {
            struct tm tm = {0};
            
            sscanf(col[8], "%d-%d-%d %d:%d:%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec);
            
            tm.tm_year -= 1900;
            tm.tm_mon -= 1;
            tx->created_at = mktime(&tm);
        }
    }

    *out_count = count;
    mysql_stmt_close(stmt);
    return BANK_OK;
}

int db_transaction_get_total_by_type(MYSQL *conn, uint32_t account_id, TransactionType type, time_t from, time_t to, double *out_total) {
    const char *sql = "SELECT COALESCE(SUM(amount),0) FROM transactions WHERE account_id=? AND type=? AND created_at BETWEEN FROM_UNIXTIME(?) AND FROM_UNIXTIME(?)";
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND bind[4];
    memset(bind, 0, sizeof(bind));

    unsigned long aid = account_id;
    const char *type_s = txn_type_str(type);

    unsigned long tlen = (unsigned long)strlen(type_s);
    long long ts_from = (long long)from, ts_to = (long long)to;

    bind[0].buffer_type = MYSQL_TYPE_LONG;
    bind[0].buffer = &aid;
    bind[0].is_unsigned = 1;

    bind[1].buffer_type = MYSQL_TYPE_STRING;
    bind[1].buffer = (void*)type_s;
    bind[1].length = &tlen;

    bind[2].buffer_type = MYSQL_TYPE_LONGLONG;
    bind[2].buffer = &ts_from;

    bind[3].buffer_type = MYSQL_TYPE_LONGLONG;
    bind[3].buffer = &ts_to;

    mysql_stmt_bind_param(stmt, bind);
    if (mysql_stmt_execute(stmt)) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    double total = 0.0;
    my_bool isnull;
    unsigned long rlen;

    MYSQL_BIND rb;
    memset(&rb, 0, sizeof(rb));

    rb.buffer_type = MYSQL_TYPE_DOUBLE;
    rb.buffer = &total;

    rb.is_null = &isnull;
    rb.length = &rlen;

    mysql_stmt_bind_result(stmt, &rb);
    mysql_stmt_store_result(stmt);

    if (mysql_stmt_fetch(stmt) == 0 && !isnull) {
        *out_total = total;
    }

    mysql_stmt_close(stmt);
    return BANK_OK;
}
