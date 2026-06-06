#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "utils/validation.h"


bool validate_username(const char *s) {
    if (!s)
        return false;
    
    size_t len = strlen(s);
    if (len < 3 || len > 64)
        return false;
    
    for (size_t i = 0; i < len; i++) {
        char c = s[i];
        if (!isalnum((unsigned char)c) && c != '_' && c != '-')
            return false;
    }

    return true;
}

bool validate_email(const char *s) {
    if (!s)
        return false;
    
    size_t len = strlen(s);
    if (len < 5 || len > 255)
        return false;
    
    const char *at = strchr(s, '@');
    if (!at || at == s)
        return false;
    
    const char *dot = strrchr(at, '.');
    if (!dot || dot == at + 1 || dot >= s + len - 1)
        return false;
    
    return true;
}

PasswordStrength validate_password_strength(const char *s) {
    if (!s)
        return PWD_WEAK;
    
    size_t len = strlen(s);
    if (len < 8)
        return PWD_WEAK;

    int has_upper = 0, has_lower = 0, has_digit = 0, has_special = 0;
    
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        if (isupper(c))
            has_upper = 1;

        if (islower(c))
            has_lower = 1;

        if (isdigit(c))
            has_digit = 1;

        if (ispunct(c))
            has_special = 1;
    }

    int score = has_upper + has_lower + has_digit + has_special;
    
    if (len >= 12 && score >= 4)
        return PWD_STRONG;
    
    if (len >= 8  && score >= 3)
        return PWD_FAIR;
    
    return PWD_WEAK;
}

bool validate_amount(const char *s, double *out) {
    if (!s || *s == '\0')
        return false;
    
    char *end;
    double val = strtod(s, &end);

    while (*end) {
        if (!isspace((unsigned char)*end))
            return false; 
        
        end++;
    }

    if (val <= 0.0)
        return false;
    
    const char *dot = strchr(s, '.');

    if (dot && strlen(dot + 1) > 2)
        return false;

    if (out)
        *out = val;
    
    return true;
}

bool validate_phone(const char *s) {
    if (!s)
        return false;
    
    size_t len = strlen(s);
    if (len < 7 || len > 20)
        return false;

    for (size_t i = 0; i < len; i++) {
        char c = s[i];
        if (!isdigit((unsigned char)c) && c != '+' && c != '-' && c != ' ' && c != '(' && c != ')')
            return false;
    }

    return true;
}

void sanitize_string(char *s, size_t max_len) {
    if (!s)
        return;

    size_t start = 0, len = strlen(s);
    while (start < len && isspace((unsigned char)s[start]))
        start++;

    if (start > 0)
        memmove(s, s + start, len - start + 1);

    len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len-1])) {
        s[--len] = '\0';
    }

    if (max_len > 0 && len >= max_len)
        s[max_len - 1] = '\0';
}
