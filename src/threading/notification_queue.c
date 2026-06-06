#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "utils/logger.h"
#include "utils/error_codes.h"
#include "threading/notification_queue.h"


#define NOTIF_CAPACITY 256

static Notification g_queue[NOTIF_CAPACITY];

static CRITICAL_SECTION g_cs;
static HANDLE g_sem;

static int g_head = 0, g_tail = 0, g_count = 0;
static int g_ready = 0;

void notif_queue_init(void) {
    g_head = g_tail = g_count = 0;
    InitializeCriticalSection(&g_cs);

    g_sem = CreateSemaphoreA(NULL, 0, NOTIF_CAPACITY, NULL);

    g_ready = 1;
    LOG_INFO("Notification queue initialised");
}

void notif_queue_destroy(void) {
    if (!g_ready)
        return;

    CloseHandle(g_sem);
    DeleteCriticalSection(&g_cs);
    g_ready = 0;
}

int notif_queue_push(const Notification *n) {
    if (!g_ready || !n)
        return BANK_ERR_THREAD;

    EnterCriticalSection(&g_cs);

    if (g_count >= NOTIF_CAPACITY) {
        LeaveCriticalSection(&g_cs);
        LOG_WARN("notif_queue_push: queue full, dropping notification for user %u", n->user_id);
        return BANK_ERR_THREAD;
    }

    g_queue[g_tail] = *n;
    g_tail = (g_tail + 1) % NOTIF_CAPACITY;

    g_count++;
    LeaveCriticalSection(&g_cs);
    ReleaseSemaphore(g_sem, 1, NULL);
    return BANK_OK;
}

int notif_queue_pop(Notification *out, int timeout_ms) {
    if (!g_ready || !out)
        return BANK_ERR_THREAD;

    DWORD res = WaitForSingleObject(g_sem, (DWORD)(timeout_ms < 0 ? INFINITE : timeout_ms));
    if (res != WAIT_OBJECT_0)
        return BANK_ERR_TIMEOUT;

    EnterCriticalSection(&g_cs);
    if (g_count == 0) {
        LeaveCriticalSection(&g_cs);
        return BANK_ERR_NOT_FOUND;
    }

    *out = g_queue[g_head];
    g_head = (g_head + 1) % NOTIF_CAPACITY;

    g_count--;
    LeaveCriticalSection(&g_cs);
    return BANK_OK;
}

int notif_queue_count(void) {
    if (!g_ready)
        return 0;
    
    EnterCriticalSection(&g_cs);
    
    int c = g_count;
    LeaveCriticalSection(&g_cs);
    return c;
}
