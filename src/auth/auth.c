#include <time.h>
#include <stdio.h>
#include <mysql.h>
#include <stdlib.h>
#include <string.h>

#include "auth/auth.h"
#include "db/db_pool.h"
#include "db/db_user.h"
#include "auth/crypto.h"
#include "auth/session.h"
#include "utils/logger.h"
#include "utils/validation.h"
#include "utils/error_codes.h"

int auth_register(const char *username, const char *email, const char *password, const char *full_name, const char *phone, AuthResult *out) {
    memset(out, 0, sizeof(*out));

    if (!validate_username(username)) {
        snprintf(out->error, sizeof(out->error), "Username must be 3-64 chars (alphanumeric, underscore)");
        return BANK_ERR_VALIDATION;
    }
    if (!validate_email(email)) {
        snprintf(out->error, sizeof(out->error), "Invalid email address");
        return BANK_ERR_VALIDATION;
    }
    if (validate_password_strength(password) == PWD_WEAK) {
        snprintf(out->error, sizeof(out->error), "Password too weak — use 8+ chars with upper, lower, digit");
        return BANK_ERR_VALIDATION;
    }

    char salt[65], hash[65];
    if (crypto_generate_salt(salt) != BANK_OK) 
        return BANK_ERR_CRYPTO;

    if (crypto_sha256_hash(salt, password, hash) != BANK_OK)
        return BANK_ERR_CRYPTO;

    User u; memset(&u, 0, sizeof(u));
    strncpy(u.username, username, 64);
    strncpy(u.email, email, 255);
    strncpy(u.password_hash, hash, 64);
    strncpy(u.password_salt, salt, 64);
    strncpy(u.full_name, full_name, 255);

    if (phone) 
        strncpy(u.phone, phone, 32);

    u.role = ROLE_USER;

    MYSQL *conn = db_pool_acquire();
    if (!conn) 
        return BANK_ERR_DB;

    int rc = db_user_create(conn, &u);
    if (rc != BANK_OK) {
        db_pool_release(conn);
        if (rc == BANK_ERR_DUPLICATE)
            snprintf(out->error, sizeof(out->error), "Username or email already exists");

        return rc;
    }

    db_pool_release(conn);
    out->ok = 1;
    LOG_INFO("Registration request submitted for '%s'", username);
    return BANK_OK;
}

int auth_login(const char *username, const char *password, const char *ip_address, AuthResult *out) {
    memset(out, 0, sizeof(*out));

    MYSQL *conn = db_pool_acquire();
    if (!conn) 
        return BANK_ERR_DB;

    User u;
    int rc = db_user_find_by_username(conn, username, &u);

    if (rc == BANK_ERR_NOT_FOUND) {
        db_pool_release(conn);
        snprintf(out->error, sizeof(out->error), "Invalid username or password");
        return BANK_ERR_AUTH_FAIL;
    }

    if (rc != BANK_OK) { 
        db_pool_release(conn);
        return rc;
    }

    if (strcmp(u.status, "pending") == 0) {
        db_pool_release(conn);
        snprintf(out->error, sizeof(out->error), "Your account is pending admin approval");
        return BANK_ERR_PENDING_APPROVAL;
    }
    if (strcmp(u.status, "rejected") == 0) {
        db_pool_release(conn);

        if (u.rejection_reason[0])
            snprintf(out->error, sizeof(out->error), "Registration rejected: %s", u.rejection_reason);
        else
            snprintf(out->error, sizeof(out->error), "Your registration was rejected by the bank");
        
        return BANK_ERR_AUTH_FAIL;
    }

    if (!u.is_active) {
        db_pool_release(conn);
        snprintf(out->error, sizeof(out->error), "Account is disabled");
        return BANK_ERR_AUTH_FAIL;
    }

    time_t now = time(NULL);
    if (u.locked_until > now) {
        db_pool_release(conn);
        snprintf(out->error, sizeof(out->error), "Account locked. Try again in %d minutes", (int)((u.locked_until - now) / 60 + 1));
        return BANK_ERR_LOCKED;
    }

    char hash[65];
    if (crypto_sha256_hash(u.password_salt, password, hash) != BANK_OK) {
        db_pool_release(conn); return BANK_ERR_CRYPTO;
    }

    if (strcmp(hash, u.password_hash) != 0) {
        db_user_increment_failed_logins(conn, u.user_id);
        if (u.failed_logins + 1 >= AUTH_MAX_FAILED_LOGINS) {
            time_t lock_until = now + AUTH_LOCKOUT_MINUTES * 60;
            db_user_set_locked_until(conn, u.user_id, lock_until);

            db_pool_release(conn);
            snprintf(out->error, sizeof(out->error), "Too many failed attempts. Account locked for %d minutes", AUTH_LOCKOUT_MINUTES);
            return BANK_ERR_LOCKED;
        }

        db_pool_release(conn);
        snprintf(out->error, sizeof(out->error), "Invalid username or password");
        return BANK_ERR_AUTH_FAIL;
    }

    db_user_reset_failed_logins(conn, u.user_id);

    char token[65];
    if (crypto_generate_token(token) != BANK_OK) {
        db_pool_release(conn);
        return BANK_ERR_CRYPTO;
    }

    time_t expires = now + SESSION_TTL_MINUTES * 60;
    char sql[512];

    snprintf(sql, sizeof(sql), "INSERT INTO sessions (user_id,token,ip_address,expires_at) VALUES (%u,'%s','%s',FROM_UNIXTIME(%lld))", u.user_id, token, ip_address ? ip_address : "0.0.0.0", (long long)expires);
    mysql_query(conn, sql);
    db_pool_release(conn);

    out->user = u;
    strncpy(out->session.token, token, 64);

    out->session.user_id = u.user_id;
    out->session.expires_at = expires;
    out->ok = 1;

    session_cache_put(&out->session, &out->user);
    LOG_INFO("User '%s' logged in", username);
    return BANK_OK;
}

int auth_logout(const char *token) {
    session_cache_remove(token);
    MYSQL *conn = db_pool_acquire();
    if (!conn) 
        return BANK_ERR_DB;

    char sql[128];
    snprintf(sql, sizeof(sql), "UPDATE sessions SET is_revoked=1 WHERE token='%.64s'", token);
    
    mysql_query(conn, sql);
    db_pool_release(conn);
    return BANK_OK;
}

int auth_validate_session(const char *token, User *out_user) {
    if (session_cache_get(token, out_user) == BANK_OK) 
        return BANK_OK;

    MYSQL *conn = db_pool_acquire();
    if (!conn) 
        return BANK_ERR_DB;

    char sql[256];
    snprintf(sql, sizeof(sql), "SELECT user_id, expires_at > NOW(), is_revoked FROM sessions WHERE token='%.64s' LIMIT 1", token);

    if (mysql_query(conn, sql)) {
        db_pool_release(conn);
        return BANK_ERR_DB;
    }

    MYSQL_RES *res = mysql_store_result(conn);
    if (!res) {
        db_pool_release(conn);
        return BANK_ERR_DB;
    }

    MYSQL_ROW row = mysql_fetch_row(res);
    if (!row) {
        mysql_free_result(res);
        db_pool_release(conn);
        return BANK_ERR_NOT_FOUND;
    }

    uint32_t uid = row[0] ? (uint32_t)atoi(row[0]) : 0;
    int not_expired = row[1] ? atoi(row[1]) : 0;
    int is_revoked = row[2] ? atoi(row[2]) : 1;

    mysql_free_result(res);

    if (!not_expired || is_revoked) {
        db_pool_release(conn);
        return BANK_ERR_AUTH_FAIL;
    }

    int rc = db_user_find_by_id(conn, uid, out_user);
    db_pool_release(conn);
    if (rc != BANK_OK) 
        return rc;

    Session s; 
    memset(&s, 0, sizeof(s));
    strncpy(s.token, token, 64);
    
    s.user_id = uid;
    session_cache_put(&s, out_user);
    return BANK_OK;
}
