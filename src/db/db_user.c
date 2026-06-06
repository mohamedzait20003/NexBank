#include <time.h>
#include <stdio.h>
#include <mysql.h>
#include <string.h>
#include <stdlib.h>

#include "db/db_user.h"
#include "utils/logger.h"
#include "utils/error_codes.h"

#define NCOLS 13

static void row_to_user(MYSQL_ROW row, User *u) {
    memset(u, 0, sizeof(*u));

    if (row[0])  
        u->user_id = (uint32_t)atoi(row[0]);

    if (row[1])
        strncpy(u->username, row[1], 64);

    if (row[2])
        strncpy(u->email, row[2], 255);
        
    if (row[3])
        strncpy(u->password_hash, row[3], 64);

    if (row[4])
        strncpy(u->password_salt, row[4], 64);

    if (row[5])
        strncpy(u->full_name, row[5], 255);

    if (row[6])
        strncpy(u->phone, row[6], 32);

    u->role = (row[7] && strcmp(row[7], "admin") == 0) ? ROLE_ADMIN : ROLE_USER;

    if (row[8])
        strncpy(u->status, row[8], 15);

    if (row[9])
        strncpy(u->rejection_reason, row[9], 255);

    if (row[10]) 
        u->is_active = atoi(row[10]);
    if (row[11])
        u->failed_logins = atoi(row[11]);

    if (row[12]) {
        struct tm tm = {0};
        sscanf(row[12], "%d-%d-%d %d:%d:%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec);
        tm.tm_year -= 1900; tm.tm_mon -= 1;
        u->locked_until = mktime(&tm);
    }
}

int db_user_create(MYSQL *conn, const User *u) {
    const char *sql = "INSERT INTO users (username,email,password_hash,password_salt,full_name,phone,role,status,is_active) VALUES (?,?,?,?,?,?,?,'pending',0)";

    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt) 
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        LOG_ERROR("db_user_create prepare: %s", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    const char *role_str = (u->role == ROLE_ADMIN) ? "admin" : "user";

    MYSQL_BIND bind[7];
    memset(bind, 0, sizeof(bind));

    unsigned long lens[7];
    const char *vals[7] = {
        u->username,
        u->email,
        u->password_hash,
        u->password_salt,
        u->full_name,
        u->phone,
        role_str
    };

    for (int i = 0; i < 7; i++) {
        bind[i].buffer_type = MYSQL_TYPE_STRING;
        bind[i].buffer = (void *)vals[i];
        lens[i] = (unsigned long)strlen(vals[i]);
        bind[i].length = &lens[i];
    }

    if (mysql_stmt_bind_param(stmt, bind)) {
        LOG_ERROR("db_user_create bind: %s", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    int rc = mysql_stmt_execute(stmt);
    if (rc) {
        unsigned int err = mysql_stmt_errno(stmt);
        LOG_ERROR("db_user_create execute: %s", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return (err == 1062) ? BANK_ERR_DUPLICATE : BANK_ERR_DB;
    }

    mysql_stmt_close(stmt);
    return BANK_OK;
}

static int find_user_by_field(MYSQL *conn, const char *field, const char *value, User *out) {
    char sql[320];

    snprintf(sql, sizeof(sql), "SELECT user_id,username,email,password_hash,password_salt,"
        "full_name,phone,role,status,rejection_reason,"
        "is_active,failed_logins,locked_until"
        " FROM users WHERE %s=? LIMIT 1", field
    );

    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt) 
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND in_bind; 
    memset(&in_bind, 0, sizeof(in_bind));
    unsigned long vlen = (unsigned long)strlen(value);

    in_bind.buffer_type = MYSQL_TYPE_STRING;
    in_bind.buffer = (void *)value;
    in_bind.length = &vlen;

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


    char col[NCOLS][256]; memset(col, 0, sizeof(col));
    my_bool is_null[NCOLS]; unsigned long col_len[NCOLS];
    MYSQL_BIND out_bind[NCOLS]; memset(out_bind, 0, sizeof(out_bind));
    for (int i = 0; i < NCOLS; i++) {
        out_bind[i].buffer_type   = MYSQL_TYPE_STRING;
        out_bind[i].buffer        = col[i];
        out_bind[i].buffer_length = 256;
        out_bind[i].is_null       = &is_null[i];
        out_bind[i].length        = &col_len[i];
    }
    mysql_stmt_bind_result(stmt, out_bind);
    mysql_stmt_store_result(stmt);

    int found = 0;
    if (mysql_stmt_fetch(stmt) == 0) {
        char *row[NCOLS];

        for (int i = 0; i < NCOLS; i++) 
            row[i] = is_null[i] ? NULL : col[i];

        row_to_user(row, out);
        found = 1;
    }

    mysql_free_result(meta);
    mysql_stmt_close(stmt);
    return found ? BANK_OK : BANK_ERR_NOT_FOUND;
}

int db_user_find_by_username(MYSQL *conn, const char *username, User *out) {
    return find_user_by_field(conn, "username", username, out);
}

int db_user_find_by_id(MYSQL *conn, uint32_t user_id, User *out) {
    char id_str[16];
    snprintf(id_str, sizeof(id_str), "%u", user_id);
    return find_user_by_field(conn, "user_id", id_str, out);
}

static int simple_uint_stmt(MYSQL *conn, const char *sql, uint32_t user_id) {
    MYSQL_STMT *stmt = mysql_stmt_init(conn);

    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND bind;
    memset(&bind, 0, sizeof(bind));

    unsigned long id = user_id;
    bind.buffer_type = MYSQL_TYPE_LONG;
    bind.buffer = &id;
    bind.is_unsigned = 1;

    mysql_stmt_bind_param(stmt, &bind);
    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;
    mysql_stmt_close(stmt);
    return rc;
}

int db_user_increment_failed_logins(MYSQL *conn, uint32_t user_id) {
    return simple_uint_stmt(conn, "UPDATE users SET failed_logins=failed_logins+1 WHERE user_id=?", user_id);
}

int db_user_reset_failed_logins(MYSQL *conn, uint32_t user_id) {
    return simple_uint_stmt(conn, "UPDATE users SET failed_logins=0, locked_until=NULL WHERE user_id=?", user_id);
}

int db_user_set_locked_until(MYSQL *conn, uint32_t user_id, time_t until) {
    const char *sql = "UPDATE users SET locked_until=FROM_UNIXTIME(?), failed_logins=failed_logins WHERE user_id=?";
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    
    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND bind[2];
    memset(bind, 0, sizeof(bind));

    long long ts = (long long)until;
    bind[0].buffer_type = MYSQL_TYPE_LONGLONG; 
    bind[0].buffer = &ts;

    unsigned long uid = user_id;

    bind[1].buffer_type = MYSQL_TYPE_LONG;
    bind[1].buffer = &uid;
    bind[1].is_unsigned = 1;

    mysql_stmt_bind_param(stmt, bind);
    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;
    mysql_stmt_close(stmt);
    return rc;
}

int db_user_count(MYSQL *conn, int *out) {
    MYSQL_RES *res = mysql_query(conn, "SELECT COUNT(*) FROM users WHERE status='active' AND is_active=1 AND role='user'") ? NULL : mysql_store_result(conn);
    
    if (!res)
        return BANK_ERR_DB;

    MYSQL_ROW row = mysql_fetch_row(res);

    if (row && row[0]) 
        *out = atoi(row[0]);

    mysql_free_result(res);
    return BANK_OK;
}

int db_user_get_pending(MYSQL *conn, User *out, int *count) {
    const char *sql = "SELECT user_id,username,email,password_hash,password_salt, full_name,phone,role,status,rejection_reason, is_active,failed_logins,locked_until FROM users WHERE status='pending' ORDER BY created_at ASC LIMIT 200";

    if (mysql_query(conn, sql))
        return BANK_ERR_DB;

    MYSQL_RES *res = mysql_store_result(conn);
    if (!res) 
        return BANK_ERR_DB;

    int n = 0;
    MYSQL_ROW row;

    while ((row = mysql_fetch_row(res)) != NULL) {
        row_to_user(row, &out[n++]);
    }

    mysql_free_result(res);
    *count = n;
    return BANK_OK;
}

int db_user_approve(MYSQL *conn, uint32_t user_id) {
    const char *sql = "UPDATE users SET status='active', is_active=1 WHERE user_id=? AND status='pending'";

    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt) 
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND bind;
    memset(&bind, 0, sizeof(bind));

    unsigned long uid = user_id;
    bind.buffer_type = MYSQL_TYPE_LONG;
    bind.buffer = &uid;
    bind.is_unsigned = 1;

    mysql_stmt_bind_param(stmt, &bind);

    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;
    if (rc == BANK_OK && mysql_stmt_affected_rows(stmt) == 0)
        rc = BANK_ERR_NOT_FOUND;

    mysql_stmt_close(stmt);
    if (rc == BANK_OK)
        LOG_INFO("User %u approved", user_id);

    return rc;
}

int db_user_reject(MYSQL *conn, uint32_t user_id, const char *reason) {
    const char *sql = "UPDATE users SET status='rejected', rejection_reason=? WHERE user_id=? AND status='pending'";

    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt) 
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND bind[2];
    memset(bind, 0, sizeof(bind));

    const char *r = reason ? reason : "";
    unsigned long rlen = (unsigned long)strlen(r);
    
    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (void *)r;
    bind[0].length = &rlen;

    unsigned long uid = user_id;
    bind[1].buffer_type = MYSQL_TYPE_LONG;
    bind[1].buffer = &uid;
    bind[1].is_unsigned = 1;

    mysql_stmt_bind_param(stmt, bind);
    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;
    mysql_stmt_close(stmt);

    if (rc == BANK_OK)
        LOG_INFO("User %u rejected: %s", user_id, r);

    return rc;
}
