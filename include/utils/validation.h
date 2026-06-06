#pragma once

#include <stdbool.h>

typedef enum {
    PWD_WEAK = 0,
    PWD_FAIR,
    PWD_STRONG
} PasswordStrength;


bool validate_email(const char *s);
bool validate_phone(const char *s);
bool validate_username(const char *s);
bool validate_amount(const char *s, double *out);

PasswordStrength validate_password_strength(const char *s);

void sanitize_string(char *s, size_t max_len);