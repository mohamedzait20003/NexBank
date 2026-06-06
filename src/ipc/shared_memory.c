#include <string.h>

#include "utils/logger.h"
#include "ipc/shared_memory.h"
#include "utils/error_codes.h"


#define SHM_SIZE 4096
#define SHM_MAGIC 0xBADC0DE1
#define SHM_NAME "Local\\NexBankSharedState"

static HANDLE g_mapping = NULL;
static BankSharedState *g_state = NULL;

CRITICAL_SECTION g_shared_state_lock;

int shm_init(void) {
    InitializeCriticalSection(&g_shared_state_lock);

    g_mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, SHM_SIZE, SHM_NAME);
    
    if (!g_mapping) {
        LOG_ERROR("shm_init: CreateFileMapping failed (0x%lx)", GetLastError());
        return BANK_ERR_SHM;
    }

    g_state = (BankSharedState *)MapViewOfFile(g_mapping, FILE_MAP_ALL_ACCESS, 0, 0, SHM_SIZE);
    
    if (!g_state) {
        LOG_ERROR("shm_init: MapViewOfFile failed (0x%lx)", GetLastError());
        CloseHandle(g_mapping);
        
        g_mapping = NULL;
        return BANK_ERR_SHM;
    }

    memset(g_state, 0, SHM_SIZE);
    g_state->magic = SHM_MAGIC;
    g_state->version = 1;

    LOG_INFO("Shared memory initialised (%d bytes)", SHM_SIZE);
    return BANK_OK;
}

void shm_destroy(void) {
    if (g_state)   { 
        UnmapViewOfFile(g_state);
        g_state = NULL;
    }

    if (g_mapping) { 
        CloseHandle(g_mapping);
        g_mapping = NULL;
    }

    DeleteCriticalSection(&g_shared_state_lock);
    LOG_INFO("Shared memory destroyed");
}

BankSharedState *shm_get_state(void) {
    return g_state;
}

void shm_set_session(uint32_t user_id, const char *username, const char *role, const char *token) {
    if (!g_state) 
        return;

    EnterCriticalSection(&g_shared_state_lock);
    g_state->current_user_id = user_id;

    strncpy(g_state->current_username, username, 63);
    strncpy(g_state->current_role, role, 15);
    strncpy(g_state->session_token, token, 64);

    LeaveCriticalSection(&g_shared_state_lock);
    InterlockedExchange(&g_state->is_logged_in, 1);
}

void shm_clear_session(void) {
    if (!g_state) 
        return;

    InterlockedExchange(&g_state->is_logged_in, 0);
    EnterCriticalSection(&g_shared_state_lock);

    g_state->current_user_id = 0;
    memset(g_state->current_username, 0, sizeof(g_state->current_username));
    memset(g_state->current_role, 0, sizeof(g_state->current_role));
    memset(g_state->session_token, 0, sizeof(g_state->session_token));

    InterlockedExchange(&g_state->unread_notification_count, 0);
    LeaveCriticalSection(&g_shared_state_lock);
}

int shm_get_unread_count(void) {
    if (!g_state) 
        return 0;
    
    return (int)InterlockedCompareExchange(&g_state->unread_notification_count, 0, 0);
}

void shm_request_shutdown(void) {
    if (g_state) 
        InterlockedExchange(&g_state->shutdown_requested, 1);
}

int shm_is_shutdown_requested(void) {
    if (!g_state) 
        return 0;
        
    return (int)InterlockedCompareExchange(&g_state->shutdown_requested, 0, 0);
}
