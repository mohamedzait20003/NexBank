#include <time.h>
#include <stdio.h>
#include <mysql.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>


#include "db/db_pool.h"
#include "db/db_report.h"
#include "utils/logger.h"
#include "auth/session.h"
#include "utils/error_codes.h"
#include "ipc/shared_memory.h"
#include "threading/bg_jobs.h"
#include "threading/notification_queue.h"


#define NUM_BG_THREADS 4

static HANDLE g_threads[NUM_BG_THREADS];
static HANDLE g_shutdown_events[NUM_BG_THREADS];


static int should_stop(int idx) {
    return WaitForSingleObject(g_shutdown_events[idx], 0) == WAIT_OBJECT_0;
}

static void sleep_or_stop(int idx, DWORD ms) {
    WaitForSingleObject(g_shutdown_events[idx], ms);
}

static DWORD WINAPI interest_thread(LPVOID param) {
    int idx = 0;
    (void)param;

    LOG_INFO("[bg] Interest thread started");

    while (!should_stop(idx)) {
        MYSQL *conn = db_pool_acquire();

        if (conn) {
            LOG_INFO("[bg] Interest calculation cycle");
            db_pool_release(conn);
        }

        const char *env = getenv("BG_INTEREST_INTERVAL_S");
        DWORD interval = env ? (DWORD)(atoi(env) * 1000) : 86400000;
        sleep_or_stop(idx, interval);
    }

    LOG_INFO("[bg] Interest thread stopped");
    return 0;
}

static DWORD WINAPI report_thread(LPVOID param) {
    int idx = 1;
    (void)param;

    LOG_INFO("[bg] Report thread started");

    while (!should_stop(idx)) {
        MYSQL *conn = db_pool_acquire();

        if (conn) {
            time_t now = time(NULL);
            time_t start = now - 86400;

            BankReport report;

            if (db_report_generate(conn, start, now, &report) == BANK_OK) {
                BankSharedState *st = shm_get_state();

                if (st) {
                    EnterCriticalSection(&g_shared_state_lock);

                    st->total_deposits_today = report.total_deposits;
                    st->total_withdrawals_today = report.total_withdrawals;
                    st->total_active_loans = report.total_active_loans;
                    st->total_user_count = (uint32_t)report.user_count;
                    
                    time_t ts = time(NULL);
                    struct tm *tm = localtime(&ts);
                    strftime(st->report_timestamp, sizeof(st->report_timestamp), "%Y-%m-%d %H:%M:%S", tm);
                    
                    LeaveCriticalSection(&g_shared_state_lock);
                    InterlockedExchange(&st->report_cache_ready, 1);
                }
            }

            db_pool_release(conn);
        }

        const char *env = getenv("BG_REPORT_INTERVAL_S");
        DWORD interval = env ? (DWORD)(atoi(env) * 1000) : 3600000;
        sleep_or_stop(idx, interval);
    }
    
    LOG_INFO("[bg] Report thread stopped");
    return 0;
}

static DWORD WINAPI session_cleanup_thread(LPVOID param) {
    int idx = 2; (void)param;
    LOG_INFO("[bg] Session cleanup thread started");

    while (!should_stop(idx)) {
        session_cache_purge_expired();
        MYSQL *conn = db_pool_acquire();

        if (conn) {
            mysql_query(conn, "DELETE FROM sessions WHERE expires_at < NOW() OR is_revoked=1");
            db_pool_release(conn);
        }

        const char *env = getenv("BG_SESSION_CLEANUP_INTERVAL_S");
        DWORD interval = env ? (DWORD)(atoi(env) * 1000) : 300000;
        sleep_or_stop(idx, interval);
    }

    LOG_INFO("[bg] Session cleanup thread stopped");
    return 0;
}

static DWORD WINAPI notification_thread(LPVOID param) {
    int idx = 3; (void)param;
    LOG_INFO("[bg] Notification dispatch thread started");

    while (!should_stop(idx)) {
        Notification notif;
        int rc = notif_queue_pop(&notif, 100);

        if (rc == BANK_OK) {
            MYSQL *conn = db_pool_acquire();

            if (conn) {
                char sql[1024];

                snprintf(sql, sizeof(sql), "INSERT INTO notifications (user_id,type,title,body)"
                    " VALUES (%u,'%.63s','%.254s','%.511s')",
                    notif.user_id, notif.type, notif.title, notif.body
                );

                mysql_query(conn, sql);
                db_pool_release(conn);
            }

            BankSharedState *st = shm_get_state();
            if (st)
                InterlockedIncrement(&st->unread_notification_count);
        }
    }

    LOG_INFO("[bg] Notification dispatch thread stopped");
    return 0;
}

int bg_jobs_start(void) {
    typedef DWORD (WINAPI *ThreadFunc)(LPVOID);

    ThreadFunc funcs[NUM_BG_THREADS] = {
        interest_thread,
        report_thread,
        session_cleanup_thread,
        notification_thread
    };

    for (int i = 0; i < NUM_BG_THREADS; i++) {
        g_shutdown_events[i] = CreateEventA(NULL, TRUE, FALSE, NULL);
        
        if (!g_shutdown_events[i]) {
            LOG_ERROR("bg_jobs_start: CreateEvent failed");
            return BANK_ERR_THREAD;
        }

        g_threads[i] = CreateThread(NULL, 0, funcs[i], NULL, 0, NULL);
        if (!g_threads[i]) {
            LOG_ERROR("bg_jobs_start: CreateThread %d failed", i);
            return BANK_ERR_THREAD;
        }
    }

    LOG_INFO("Background jobs started (%d threads)", NUM_BG_THREADS);
    return BANK_OK;
}

void bg_jobs_shutdown(void) {
    for (int i = 0; i < NUM_BG_THREADS; i++) {
        if (g_shutdown_events[i])
            SetEvent(g_shutdown_events[i]);
    }

    WaitForMultipleObjects(NUM_BG_THREADS, g_threads, TRUE, 5000);

    for (int i = 0; i < NUM_BG_THREADS; i++) {
        if (g_threads[i])
            CloseHandle(g_threads[i]);

        if (g_shutdown_events[i])
            CloseHandle(g_shutdown_events[i]);
        
        g_threads[i] = NULL;
        g_shutdown_events[i] = NULL;
    }
    
    LOG_INFO("Background jobs shut down");
}
