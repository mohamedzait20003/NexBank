#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "utils/logger.h"
#include "utils/error_codes.h"
#include "threading/thread_pool.h"


#define QUEUE_CAPACITY 256

typedef struct {
    WorkFunc func;
    void    *arg;
} WorkItem;

struct ThreadPool {
    HANDLE threads[16];
    int num_threads;
    WorkItem queue[QUEUE_CAPACITY];
    int q_head, q_tail, q_count;
    CRITICAL_SECTION cs;
    HANDLE sem;
    HANDLE shutdown_ev;
};

static DWORD WINAPI worker_thread(LPVOID param) {
    ThreadPool *pool = (ThreadPool *)param;
    HANDLE wait_handles[2] = { pool->sem, pool->shutdown_ev };

    while (1) {
        DWORD res = WaitForMultipleObjects(2, wait_handles, FALSE, INFINITE);
        if (res == WAIT_OBJECT_0 + 1)
            break;

        EnterCriticalSection(&pool->cs);
        if (pool->q_count == 0) {
            LeaveCriticalSection(&pool->cs);
            continue;
        }

        WorkItem item = pool->queue[pool->q_head];
        pool->q_head = (pool->q_head + 1) % QUEUE_CAPACITY;

        pool->q_count--;
        LeaveCriticalSection(&pool->cs);
        item.func(item.arg);
    }

    return 0;
}

ThreadPool *thread_pool_create(int num_threads) {
    if (num_threads < 1 || num_threads > 16)
        num_threads = 4;
    
    ThreadPool *pool = (ThreadPool *)calloc(1, sizeof(ThreadPool));
    if (!pool)
        return NULL;

    pool->num_threads = num_threads;
    pool->q_head = pool->q_tail = pool->q_count = 0;

    InitializeCriticalSection(&pool->cs);
    pool->sem = CreateSemaphoreA(NULL, 0, QUEUE_CAPACITY, NULL);
    pool->shutdown_ev = CreateEventA(NULL, TRUE, FALSE, NULL);

    for (int i = 0; i < num_threads; i++) {
        pool->threads[i] = CreateThread(NULL, 0, worker_thread, pool, 0, NULL);
        
        if (!pool->threads[i]) {
            LOG_ERROR("thread_pool_create: failed to create thread %d", i);
        }
    }

    LOG_INFO("Thread pool created with %d workers", num_threads);
    return pool;
}

int thread_pool_submit(ThreadPool *pool, WorkFunc func, void *arg) {
    if (!pool || !func)
        return BANK_ERR_VALIDATION;

    EnterCriticalSection(&pool->cs);
    if (pool->q_count >= QUEUE_CAPACITY) {
        LeaveCriticalSection(&pool->cs);
        LOG_WARN("thread_pool_submit: queue full, dropping work item");
        return BANK_ERR_THREAD;
    }

    pool->queue[pool->q_tail].func = func;
    pool->queue[pool->q_tail].arg  = arg;
    pool->q_tail = (pool->q_tail + 1) % QUEUE_CAPACITY;
    pool->q_count++;

    LeaveCriticalSection(&pool->cs);
    ReleaseSemaphore(pool->sem, 1, NULL);
    return BANK_OK;
}

void thread_pool_destroy(ThreadPool *pool) {
    if (!pool)
        return;
    
    SetEvent(pool->shutdown_ev);
    WaitForMultipleObjects(pool->num_threads, pool->threads, TRUE, 5000);
    
    for (int i = 0; i < pool->num_threads; i++)
        CloseHandle(pool->threads[i]);
    
    CloseHandle(pool->sem);
    CloseHandle(pool->shutdown_ev);
    DeleteCriticalSection(&pool->cs);
    free(pool);
    
    LOG_INFO("Thread pool destroyed");
}
