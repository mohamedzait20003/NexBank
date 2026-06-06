#pragma once

#define BANK_OK                 0
#define BANK_ERR_DB            -1
#define BANK_ERR_NOT_FOUND     -2
#define BANK_ERR_AUTH_FAIL     -3
#define BANK_ERR_LOCKED        -4
#define BANK_ERR_INSUFFICIENT  -5
#define BANK_ERR_VALIDATION    -6
#define BANK_ERR_CRYPTO        -7
#define BANK_ERR_THREAD        -8
#define BANK_ERR_TIMEOUT       -9
#define BANK_ERR_SHM           -10
#define BANK_ERR_DUPLICATE     -11
#define BANK_ERR_FROZEN        -12
#define BANK_ERR_PERMISSION       -13
#define BANK_ERR_PENDING_APPROVAL -14

static inline const char *bank_strerror(int code) {
    switch (code) {
        case BANK_OK:
            return "Success";
        case BANK_ERR_DB:
            return "Database error";
        case BANK_ERR_NOT_FOUND:
            return "Record not found";
        case BANK_ERR_AUTH_FAIL:
            return "Authentication failed";
        case BANK_ERR_LOCKED:
            return "Account is locked";
        case BANK_ERR_INSUFFICIENT:
            return "Insufficient funds";
        case BANK_ERR_VALIDATION:
            return "Validation error";
        case BANK_ERR_CRYPTO:
            return "Cryptography error";
        case BANK_ERR_THREAD:
            return "Threading error";
        case BANK_ERR_TIMEOUT:
            return "Operation timed out";
        case BANK_ERR_SHM:
            return "Shared memory error";
        case BANK_ERR_DUPLICATE:
            return "Duplicate entry";
        case BANK_ERR_FROZEN:
            return "Account is frozen";
        case BANK_ERR_PERMISSION:
            return "Permission denied";
        case BANK_ERR_PENDING_APPROVAL:
            return "Account pending admin approval";
        default:
            return "Unknown error";
    }
}
