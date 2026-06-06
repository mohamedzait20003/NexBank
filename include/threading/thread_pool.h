#pragma once

#include <stddef.h>

typedef void (*WorkFunc)(void *arg);

typedef struct ThreadPool ThreadPool;

ThreadPool *thread_pool_create(int num_threads);

void thread_pool_destroy(ThreadPool *pool);
int thread_pool_submit(ThreadPool *pool, WorkFunc func, void *arg);
