#pragma once
#include <mysql.h>
#include <stdint.h>
#include "models/user.h"

int db_user_count(MYSQL *conn, int *out);
int db_user_create(MYSQL *conn, const User *u);
int db_user_reset_failed_logins(MYSQL *conn, uint32_t user_id);
int db_user_find_by_id(MYSQL *conn, uint32_t user_id, User *out);
int db_user_increment_failed_logins(MYSQL *conn, uint32_t user_id);
int db_user_set_locked_until(MYSQL *conn, uint32_t user_id, time_t until);
int db_user_find_by_username(MYSQL *conn, const char *username, User *out);

int db_user_approve(MYSQL *conn, uint32_t user_id);
int db_user_get_pending(MYSQL *conn, User *out, int *count);
int db_user_reject(MYSQL *conn, uint32_t user_id, const char *reason);


