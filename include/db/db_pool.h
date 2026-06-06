#pragma once

#include <mysql.h>

#define DB_POOL_DEFAULT_SIZE 8
#define DB_POOL_ACQUIRE_TIMEOUT_MS 5000

int db_pool_init(const char *host, const char *user, const char *pass, const char *db, unsigned int pool_size);

MYSQL *db_pool_acquire(void);

void db_pool_destroy(void);
void db_pool_release(MYSQL *conn);

