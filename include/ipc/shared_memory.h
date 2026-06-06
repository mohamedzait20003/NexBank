#pragma once

#include <windows.h>
#include <stdint.h>

#pragma pack(push, 4)

typedef struct {
    LONG magic;
    LONG version;
    LONG is_logged_in;
    uint32_t current_user_id;

    char current_username[64];
    char current_role[16];
    char session_token[65];

    LONG unread_notification_count;
    LONG report_cache_ready;

    double total_deposits_today;
    double total_withdrawals_today;
    double total_active_loans;
    uint32_t total_user_count;

    char report_timestamp[32];
    LONG shutdown_requested;
    char _pad[3896];
} BankSharedState;

#pragma pack(pop)

extern CRITICAL_SECTION g_shared_state_lock;

int shm_init(void);
void shm_destroy(void);
BankSharedState *shm_get_state(void);


void shm_clear_session(void);
void shm_request_shutdown(void);
void shm_set_session(uint32_t user_id, const char *username, const char *role, const char *token);

int shm_get_unread_count(void);
int shm_is_shutdown_requested(void);
