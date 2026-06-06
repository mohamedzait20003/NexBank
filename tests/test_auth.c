#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "auth/auth.h"
#include "auth/crypto.h"
#include "auth/session.h"
#include "db/db_pool.h"
#include "db/db_user.h"
#include "utils/logger.h"
#include "utils/error_codes.h"

static int tests_run = 0, tests_passed = 0;

#define TEST(name) do { tests_run++; printf("  %-50s", name); } while(0)
#define PASS()     do { tests_passed++; printf("[PASS]\n"); } while(0)

static const char *db_host(void) { const char *v = getenv("DB_HOST"); return v ? v : "localhost"; }
static const char *db_user_env(void) { const char *v = getenv("DB_USER"); return v ? v : "root"; }
static const char *db_pass(void) { const char *v = getenv("DB_PASS"); return v ? v : ""; }
static const char *db_name(void) { const char *v = getenv("DB_NAME"); return v ? v : "nexbank"; }

int main(void) {
    printf("=== test_auth ===\n");

    SetEnvironmentVariableA("BANK_AES_KEY",
        "0102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f20");

    log_init(NULL);
    if (crypto_init() != BANK_OK) { printf("FATAL: crypto_init failed\n"); return 1; }
    session_cache_init();

    if (db_pool_init(db_host(), db_user_env(), db_pass(), db_name(), 2) != BANK_OK) {
        printf("[SKIP] MySQL not reachable — skipping auth tests\n");
        session_cache_destroy(); log_close(); return 0;
    }

    /* Use a unique test username to avoid collisions */
    char test_user[64];
    snprintf(test_user, sizeof(test_user), "test_user_%lu", (unsigned long)GetTickCount());
    const char *test_email_suffix = "@test.nexbank.local";
    char test_email[128];
    snprintf(test_email, sizeof(test_email), "%s%s", test_user, test_email_suffix);

    AuthResult ar;

    TEST("Register new user succeeds");
    int rc = auth_register(test_user, test_email, "SecureP@ss1234", "Test User", "", &ar);
    assert(rc == BANK_OK && ar.ok && ar.user.user_id > 0);
    PASS();

    TEST("Register duplicate user fails with DUPLICATE error");
    AuthResult ar2;
    rc = auth_register(test_user, test_email, "SecureP@ss1234", "Test User", "", &ar2);
    assert(rc == BANK_ERR_DUPLICATE);
    PASS();

    TEST("Login with correct password succeeds");
    AuthResult login_ar;
    rc = auth_login(test_user, "SecureP@ss1234", "127.0.0.1", &login_ar);
    assert(rc == BANK_OK && login_ar.ok);
    assert(strlen(login_ar.session.token) == 64);
    PASS();

    TEST("Login with wrong password fails");
    AuthResult bad_ar;
    rc = auth_login(test_user, "WrongPassword!", "127.0.0.1", &bad_ar);
    assert(rc == BANK_ERR_AUTH_FAIL);
    PASS();

    TEST("validate_session with valid token succeeds");
    User validated_user;
    rc = auth_validate_session(login_ar.session.token, &validated_user);
    assert(rc == BANK_OK);
    assert(validated_user.user_id == login_ar.user.user_id);
    PASS();

    TEST("Logout revokes session");
    rc = auth_logout(login_ar.session.token);
    assert(rc == BANK_OK);
    PASS();

    TEST("validate_session fails after logout");
    rc = auth_validate_session(login_ar.session.token, &validated_user);
    assert(rc != BANK_OK);
    PASS();

    TEST("Account lockout after 5 failed logins");
    for (int i = 0; i < AUTH_MAX_FAILED_LOGINS; i++) {
        auth_login(test_user, "BadPass!", "127.0.0.1", &bad_ar);
    }
    rc = auth_login(test_user, "SecureP@ss1234", "127.0.0.1", &bad_ar);
    assert(rc == BANK_ERR_LOCKED);
    PASS();

    /* Clean up test user */
    MYSQL *conn = db_pool_acquire();
    if (conn) {
        char sql[256];
        snprintf(sql, sizeof(sql), "DELETE FROM users WHERE username='%.63s'", test_user);
        mysql_query(conn, sql);
        db_pool_release(conn);
    }

    db_pool_destroy();
    session_cache_destroy();
    log_close();

    printf("\nResults: %d/%d tests passed\n", tests_passed, tests_run);
    return (tests_passed == tests_run) ? 0 : 1;
}
