#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "db/db_pool.h"
#include "auth/crypto.h"
#include "auth/session.h"
#include "utils/logger.h"
#include "gui/gui_core.h"
#include "utils/error_codes.h"
#include "ipc/shared_memory.h"
#include "threading/bg_jobs.h"
#include "threading/thread_pool.h"
#include "threading/notification_queue.h"


ThreadPool *g_thread_pool = NULL;

static const char *db_host(void) { 
    const char *v = getenv("DB_HOST"); 
    return v ? v : "localhost"; 
}

static const char *db_user(void) { 
    const char *v = getenv("DB_USER"); 
    return v ? v : "root"; 
}

static const char *db_pass(void) { 
    const char *v = getenv("DB_PASS"); 
    return v ? v : ""; 
}

static const char *db_name(void) { 
    const char *v = getenv("DB_NAME"); 
    return v ? v : "nexbank"; 
}

int main(void) {
    if (log_init("nexbank.log") != 0) {
        fprintf(stderr, "Warning: could not open log file\n");
    }

    LOG_INFO("NexBank starting up");

    if (crypto_init() != BANK_OK) {
        LOG_FATAL("Crypto init failed. Set BANK_AES_KEY=<64 hex chars> in environment");
        log_close();
        return 1;
    }

    session_cache_init();
    if (shm_init() != BANK_OK) {
        LOG_FATAL("Shared memory init failed");
        session_cache_destroy();
        log_close();
        return 1;
    }

    if (db_pool_init(db_host(), db_user(), db_pass(), db_name(), 8) != BANK_OK) {
        LOG_FATAL("DB pool init failed — check MySQL connection settings");
        shm_destroy();
        session_cache_destroy();
        log_close();
        return 1;
    }


    notif_queue_init();
    g_thread_pool = thread_pool_create(4);
    if (!g_thread_pool) {
        LOG_FATAL("Thread pool creation failed");
        notif_queue_destroy();
        db_pool_destroy();
        shm_destroy();
        session_cache_destroy();
        log_close();
        return 1;
    }

    if (bg_jobs_start() != BANK_OK) {
        LOG_WARN("Some background jobs failed to start — continuing anyway");
    }

    LOG_INFO("All subsystems initialised — launching GUI");
    gui_core_run();

    LOG_INFO("Shutting down...");
    bg_jobs_shutdown();
    thread_pool_destroy(g_thread_pool);
    notif_queue_destroy();
    db_pool_destroy();
    shm_destroy();
    session_cache_destroy();
    log_close();

    LOG_INFO("NexBank shut down cleanly");
    return 0;
}
