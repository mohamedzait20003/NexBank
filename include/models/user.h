#pragma once

#include <time.h>
#include <stdint.h>

typedef enum { 
    ROLE_USER = 0,
    ROLE_ADMIN
} UserRole;

typedef struct {
    uint32_t  user_id;

    char username[65];
    char email[256];
    char password_hash[65];
    char password_salt[65];
    char full_name[256];
    char phone[33];

    UserRole role;
    char status[16];
    char rejection_reason[256];

    int is_active;
    int failed_logins;
    time_t locked_until;
    time_t created_at;
} User;

typedef struct {
    uint32_t session_id;
    uint32_t user_id;

    char token[65];
    char ip_address[46];
    time_t expires_at;
    int is_revoked;
} Session;

typedef struct {
    User user;
    Session session;
    int ok;
    char error[128];
} AuthResult;
