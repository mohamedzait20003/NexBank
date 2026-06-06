#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utils/logger.h"
#include "db/db_account.h"
#include "utils/error_codes.h"

static void row_to_account(MYSQL_ROW row, Account *a) {
    a->account_id = row[0] ? (uint32_t)atoi(row[0]) : 0;
    a->user_id = row[1] ? (uint32_t)atoi(row[1]) : 0;

    strncpy(a->account_number, row[2] ? row[2] : "", 20);
    a->balance = row[3] ? atof(row[3]) : 0.0;

    strncpy(a->currency, row[4] ? row[4] : "USD", 3);
    a->account_type = (row[5] && strcmp(row[5],"savings")==0) ? ACCT_SAVINGS : ACCT_CHECKING;
    a->is_frozen = row[6] ? atoi(row[6]) : 0;
}

int db_account_create(MYSQL *conn, uint32_t user_id) {
    char acct_num[21];
    snprintf(acct_num, sizeof(acct_num), "ACC%010u", user_id);

    const char *sql = "INSERT INTO accounts (user_id,account_number,balance,currency,account_type) VALUES (?,?,'0.00','USD','checking')";
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);

    if (!stmt) 
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt); return BANK_ERR_DB;
    }

    MYSQL_BIND bind[2]; 
    memset(bind, 0, sizeof(bind));

    unsigned long uid = user_id, alen = strlen(acct_num);
    bind[0].buffer_type = MYSQL_TYPE_LONG; bind[0].buffer = &uid; bind[0].is_unsigned = 1;
    bind[1].buffer_type = MYSQL_TYPE_STRING; bind[1].buffer = acct_num; bind[1].length = &alen;
    
    mysql_stmt_bind_param(stmt, bind);
    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;
    
    if (rc) 
        LOG_ERROR("db_account_create: %s", mysql_stmt_error(stmt));

    mysql_stmt_close(stmt);
    return rc;
}

static int get_account_by_field(MYSQL *conn, const char *field, uint32_t val, Account *out) {
    char sql[512];
    snprintf(sql, sizeof(sql), "SELECT account_id,user_id,account_number,balance,currency,account_type,is_frozen FROM accounts WHERE %s=? LIMIT 1", field);
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt) 
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt); 
        return BANK_ERR_DB;
    }

    MYSQL_BIND in_bind; 
    memset(&in_bind, 0, sizeof(in_bind));

    unsigned long v = val;
    in_bind.buffer_type = MYSQL_TYPE_LONG; 

    in_bind.buffer = &v; 
    in_bind.is_unsigned = 1;

    mysql_stmt_bind_param(stmt, &in_bind);
    
    if (mysql_stmt_execute(stmt)) { 
        mysql_stmt_close(stmt); 
        return BANK_ERR_DB; 
    }

    MYSQL_RES *meta = mysql_stmt_result_metadata(stmt);
    if (!meta) { 
        mysql_stmt_close(stmt); 
        return BANK_ERR_DB; 
    }

    char col[7][64]; my_bool isnull[7]; unsigned long clen[7];
    MYSQL_BIND ob[7]; memset(ob, 0, sizeof(ob));
    for (int i = 0; i < 7; i++) {
        ob[i].buffer_type = MYSQL_TYPE_STRING;
        ob[i].buffer = col[i];
        ob[i].buffer_length = 64;
        ob[i].is_null = &isnull[i];
        ob[i].length = &clen[i];
    }

    mysql_stmt_bind_result(stmt, ob);
    mysql_stmt_store_result(stmt);
    
    int found = 0;
    if (mysql_stmt_fetch(stmt) == 0) {
        char *row[7];

        for (int i = 0; i < 7; i++) 
            row[i] = isnull[i] ? NULL : col[i];

        row_to_account(row, out);
        found = 1;
    }

    mysql_free_result(meta);
    mysql_stmt_close(stmt);
    return found ? BANK_OK : BANK_ERR_NOT_FOUND;
}

int db_account_get_by_user(MYSQL *conn, uint32_t user_id, Account *out) {
    return get_account_by_field(conn, "user_id", user_id, out);
}

int db_account_get_by_id(MYSQL *conn, uint32_t account_id, Account *out) {
    return get_account_by_field(conn, "account_id", account_id, out);
}

int db_account_get_by_number(MYSQL *conn, const char *account_number, Account *out) {
    if (!account_number || !account_number[0])
        return BANK_ERR_NOT_FOUND;

    const char *sql = "SELECT account_id,user_id,account_number,balance,currency,account_type,is_frozen FROM accounts WHERE account_number=? LIMIT 1";

    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND in_bind;
    memset(&in_bind, 0, sizeof(in_bind));

    unsigned long nlen = (unsigned long)strlen(account_number);
    in_bind.buffer_type = MYSQL_TYPE_STRING;
    in_bind.buffer = (void *)account_number;
    in_bind.length = &nlen;

    mysql_stmt_bind_param(stmt, &in_bind);

    if (mysql_stmt_execute(stmt)) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_RES *meta = mysql_stmt_result_metadata(stmt);
    if (!meta) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    char col[7][64];
    my_bool isnull[7];
    unsigned long clen[7];
    
    MYSQL_BIND ob[7];
    memset(ob, 0, sizeof(ob));

    for (int i = 0; i < 7; i++) {
        ob[i].buffer_type = MYSQL_TYPE_STRING;
        ob[i].buffer = col[i];
        ob[i].buffer_length = 64;
        ob[i].is_null = &isnull[i];
        ob[i].length = &clen[i];
    }

    mysql_stmt_bind_result(stmt, ob);
    mysql_stmt_store_result(stmt);

    int found = 0;
    if (mysql_stmt_fetch(stmt) == 0) {
        char *row[7];
        for (int i = 0; i < 7; i++)
            row[i] = isnull[i] ? NULL : col[i];
        
        row_to_account(row, out);
        found = 1;
    }

    mysql_free_result(meta);
    mysql_stmt_close(stmt);
    return found ? BANK_OK : BANK_ERR_NOT_FOUND;
}

int db_account_update_balance(MYSQL *conn, uint32_t account_id, double delta, double *new_balance_out) {
    const char *sql = "UPDATE accounts SET balance=balance+? WHERE account_id=? AND (balance+?) >= 0";
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt) 
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt); return BANK_ERR_DB;
    }

    MYSQL_BIND bind[3]; memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_DOUBLE; bind[0].buffer = &delta;
    
    unsigned long aid = account_id;
    bind[1].buffer_type = MYSQL_TYPE_LONG; bind[1].buffer = &aid; bind[1].is_unsigned = 1;
    bind[2].buffer_type = MYSQL_TYPE_DOUBLE; bind[2].buffer = &delta;
    
    mysql_stmt_bind_param(stmt, bind);
    
    int rc = mysql_stmt_execute(stmt);
    if (rc) { 
        LOG_ERROR("db_account_update_balance: %s", mysql_stmt_error(stmt)); 
    }

    int affected = rc ? 0 : (int)mysql_stmt_affected_rows(stmt);
    mysql_stmt_close(stmt);

    if (rc) 
        return BANK_ERR_DB;
    if (affected == 0) 
        return BANK_ERR_INSUFFICIENT;

    if (new_balance_out) {
        Account a;
        if (db_account_get_by_id(conn, account_id, &a) == BANK_OK)
            *new_balance_out = a.balance;
    }

    return BANK_OK;
}

int db_account_set_frozen(MYSQL *conn, uint32_t account_id, int frozen) {
    const char *sql = "UPDATE accounts SET is_frozen=? WHERE account_id=?";
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt) 
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt); return BANK_ERR_DB;
    }

    MYSQL_BIND bind[2]; 
    memset(bind, 0, sizeof(bind));

    int fz = frozen ? 1 : 0;
    bind[0].buffer_type = MYSQL_TYPE_LONG; bind[0].buffer = &fz;
    
    unsigned long aid = account_id;
    bind[1].buffer_type = MYSQL_TYPE_LONG; bind[1].buffer = &aid; bind[1].is_unsigned = 1;
    
    mysql_stmt_bind_param(stmt, bind);
    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;
    
    mysql_stmt_close(stmt);
    return rc;
}

int db_account_update_currency(MYSQL *conn, uint32_t account_id, const char *currency) {
    const char *sql = "UPDATE accounts SET currency=? WHERE account_id=?";
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt) 
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt); return BANK_ERR_DB;
    }

    MYSQL_BIND bind[2]; memset(bind, 0, sizeof(bind));
    unsigned long clen = strlen(currency), aid = account_id;
    
    bind[0].buffer_type = MYSQL_TYPE_STRING; bind[0].buffer = (void*)currency; bind[0].length = &clen;
    bind[1].buffer_type = MYSQL_TYPE_LONG; bind[1].buffer = &aid; bind[1].is_unsigned = 1;
    
    mysql_stmt_bind_param(stmt, bind);
    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;
    
    mysql_stmt_close(stmt);
    return rc;
}
