#include "db/db_pool.h"
#include "utils/logger.h"
#include "utils/error_codes.h"
#include <mysql.h>
#include <windows.h>
#include <stdlib.h>
#include <string.h>

#define MAX_POOL_SIZE 32

typedef struct {
    MYSQL *conn;
    int in_use;
} PoolSlot;

static PoolSlot g_pool[MAX_POOL_SIZE];

static unsigned int g_pool_size = 0;

static HANDLE g_pool_sem;
static CRITICAL_SECTION g_pool_cs;

static char g_host[128], g_user[128], g_pass[128], g_db[128];

static MYSQL *create_connection(void) {
    MYSQL *conn = mysql_init(NULL);

    if (!conn) {
        LOG_ERROR("mysql_init failed");
        return NULL;
    }

    if (!mysql_real_connect(conn, g_host, g_user, g_pass, g_db, 0, NULL, 0)) {
        LOG_ERROR("MySQL connect failed: %s", mysql_error(conn));
        mysql_close(conn);
        return NULL;
    }

    my_bool reconnect = 1;
    mysql_options(conn, MYSQL_OPT_RECONNECT, &reconnect);
    return conn;
}

int db_pool_init(const char *host, const char *user, const char *pass, const char *db, unsigned int pool_size) {
    if (pool_size == 0 || pool_size > MAX_POOL_SIZE) 
        pool_size = DB_POOL_DEFAULT_SIZE;

    strncpy(g_host, host, sizeof(g_host) - 1);
    strncpy(g_user, user, sizeof(g_user) - 1);
    strncpy(g_pass, pass, sizeof(g_pass) - 1);
    strncpy(g_db, db, sizeof(g_db) - 1);
    g_pool_size = pool_size;

    mysql_library_init(0, NULL, NULL);
    InitializeCriticalSection(&g_pool_cs);

    for (unsigned int i = 0; i < pool_size; i++) {
        g_pool[i].conn = create_connection();
        g_pool[i].in_use = 0;

        if (!g_pool[i].conn) {
            for (unsigned int j = 0; j < i; j++)
                mysql_close(g_pool[j].conn);

            DeleteCriticalSection(&g_pool_cs);
            return BANK_ERR_DB;
        }
    }

    g_pool_sem = CreateSemaphoreA(NULL, (LONG)pool_size, (LONG)pool_size, NULL);

    if (!g_pool_sem) {
        for (unsigned int i = 0; i < pool_size; i++)
            mysql_close(g_pool[i].conn);

        DeleteCriticalSection(&g_pool_cs);
        return BANK_ERR_THREAD;
    }

    LOG_INFO("DB pool initialised with %u connections to %s/%s", pool_size, host, db);
    return BANK_OK;
}

MYSQL *db_pool_acquire(void) {
    DWORD res = WaitForSingleObject(g_pool_sem, DB_POOL_ACQUIRE_TIMEOUT_MS);
    if (res != WAIT_OBJECT_0) {
        LOG_WARN("db_pool_acquire: timeout after %d ms", DB_POOL_ACQUIRE_TIMEOUT_MS);
        return NULL;
    }

    EnterCriticalSection(&g_pool_cs);
    MYSQL *conn = NULL;
    for (unsigned int i = 0; i < g_pool_size; i++) {
        if (!g_pool[i].in_use) {
            if (mysql_ping(g_pool[i].conn) != 0) {
                mysql_close(g_pool[i].conn);
                g_pool[i].conn = create_connection();
            }

            if (g_pool[i].conn) {
                g_pool[i].in_use = 1;
                conn = g_pool[i].conn;
            }

            break;
        }
    }

    LeaveCriticalSection(&g_pool_cs);

    if (!conn) {
        LOG_ERROR("db_pool_acquire: internal inconsistency");
        ReleaseSemaphore(g_pool_sem, 1, NULL);
    }

    return conn;
}

void db_pool_release(MYSQL *conn) {
    if (!conn)
        return;

    EnterCriticalSection(&g_pool_cs);
    for (unsigned int i = 0; i < g_pool_size; i++) {
        if (g_pool[i].conn == conn) {
            g_pool[i].in_use = 0;
            break;
        }
    }

    LeaveCriticalSection(&g_pool_cs);
    ReleaseSemaphore(g_pool_sem, 1, NULL);
}

void db_pool_destroy(void) {
    if (g_pool_sem) {
        CloseHandle(g_pool_sem);
        g_pool_sem = NULL;
    }

    EnterCriticalSection(&g_pool_cs);
    for (unsigned int i = 0; i < g_pool_size; i++) {
        if (g_pool[i].conn) {
            mysql_close(g_pool[i].conn);
            g_pool[i].conn = NULL;
        }
    }
    
    g_pool_size = 0;
    LeaveCriticalSection(&g_pool_cs);
    DeleteCriticalSection(&g_pool_cs);
    mysql_library_end();
    LOG_INFO("DB pool destroyed");
}
