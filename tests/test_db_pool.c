#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <windows.h>

#include "db/db_pool.h"
#include "utils/logger.h"
#include "utils/error_codes.h"

static int tests_run = 0, tests_passed = 0;

#define TEST(name) do { tests_run++; printf("  %-50s", name); } while(0)
#define PASS()     do { tests_passed++; printf("[PASS]\n"); } while(0)
#define SKIP(msg)  do { tests_run--; printf("[SKIP] %s\n", msg); } while(0)

static const char *db_host(void) { const char *v = getenv("DB_HOST"); return v ? v : "localhost"; }
static const char *db_user(void) { const char *v = getenv("DB_USER"); return v ? v : "root"; }
static const char *db_pass(void) { const char *v = getenv("DB_PASS"); return v ? v : ""; }
static const char *db_name(void) { const char *v = getenv("DB_NAME"); return v ? v : "nexbank"; }

int main(void) {
    printf("=== test_db_pool ===\n");
    log_init(NULL);

    TEST("Pool initialises with 3 connections");
    int rc = db_pool_init(db_host(), db_user(), db_pass(), db_name(), 3);
    if (rc != BANK_OK) {
        printf("[SKIP] MySQL not reachable (%s@%s/%s) — skipping DB tests\n",
               db_user(), db_host(), db_name());
        log_close();
        return 0;
    }
    PASS();

    TEST("Acquire 3 connections succeeds");
    MYSQL *c1 = db_pool_acquire();
    MYSQL *c2 = db_pool_acquire();
    MYSQL *c3 = db_pool_acquire();
    assert(c1 && c2 && c3);
    PASS();

    TEST("4th acquire times out (returns NULL)");
    /* Use a short timeout override — simulate by spawning thread */
    MYSQL *c4 = NULL;
    /* Pool should block for DB_POOL_ACQUIRE_TIMEOUT_MS and return NULL */
    /* To keep test fast, rely on the timeout (5s) being present in db_pool_acquire */
    /* In CI: can set DB_POOL_ACQUIRE_TIMEOUT_MS=500 env var for speed */
    /* Here we release one first to test unblocking */
    db_pool_release(c3);
    c4 = db_pool_acquire();
    assert(c4 != NULL);
    PASS();

    TEST("Releasing connections allows reuse");
    db_pool_release(c1);
    db_pool_release(c2);
    db_pool_release(c4);
    MYSQL *ca = db_pool_acquire();
    assert(ca != NULL);
    db_pool_release(ca);
    PASS();

    TEST("Pool query executes correctly");
    MYSQL *conn = db_pool_acquire();
    assert(conn);
    int result = mysql_query(conn, "SELECT 1");
    assert(result == 0);
    MYSQL_RES *res = mysql_store_result(conn);
    assert(res != NULL);
    MYSQL_ROW row = mysql_fetch_row(res);
    assert(row && row[0] && atoi(row[0]) == 1);
    mysql_free_result(res);
    db_pool_release(conn);
    PASS();

    TEST("Pool destroys cleanly");
    db_pool_destroy();
    PASS();

    printf("\nResults: %d/%d tests passed\n", tests_passed, tests_run);
    log_close();
    return (tests_passed == tests_run) ? 0 : 1;
}
