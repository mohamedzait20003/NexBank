#include "utils/string_utils.h"
#include <string.h>
#include <ctype.h>
#include <stdio.h>

char *str_trim(char *s) {
    if (!s) return s;
    while (isspace((unsigned char)*s)) s++;
    if (*s == '\0') return s;
    char *end = s + strlen(s) - 1;
    while (end > s && isspace((unsigned char)*end)) end--;
    *(end + 1) = '\0';
    return s;
}

void str_to_upper(char *s) {
    if (!s) return;
    while (*s) { *s = (char)toupper((unsigned char)*s); s++; }
}

void str_format_currency(double amount, const char *currency, char *out, size_t out_sz) {
    /* Formats as e.g. "USD 1,234.56" */
    char num[64];
    long long whole = (long long)amount;
    int cents = (int)((amount - (double)whole) * 100.0 + 0.5);

    /* build reversed digit groups */
    char tmp[32];
    int idx = 0, digits = 0;
    if (whole == 0) { tmp[idx++] = '0'; }
    long long w = whole < 0 ? -whole : whole;
    while (w > 0) {
        if (digits > 0 && digits % 3 == 0) tmp[idx++] = ',';
        tmp[idx++] = '0' + (int)(w % 10);
        w /= 10; digits++;
    }
    if (whole < 0) tmp[idx++] = '-';
    /* reverse */
    for (int i = 0; i < idx / 2; i++) {
        char c = tmp[i]; tmp[i] = tmp[idx-1-i]; tmp[idx-1-i] = c;
    }
    tmp[idx] = '\0';
    snprintf(num, sizeof(num), "%s.%02d", tmp, cents < 0 ? -cents : cents);
    snprintf(out, out_sz, "%s %s", currency ? currency : "USD", num);
}

void str_format_datetime(time_t t, char *out, size_t out_sz) {
    struct tm *tm = localtime(&t);
    strftime(out, out_sz, "%Y-%m-%d %H:%M:%S", tm);
}

void str_format_date(time_t t, char *out, size_t out_sz) {
    struct tm *tm = localtime(&t);
    strftime(out, out_sz, "%Y-%m-%d", tm);
}

void bytes_to_hex(const unsigned char *bytes, size_t len, char *out_hex) {
    static const char hex[] = "0123456789abcdef";
    for (size_t i = 0; i < len; i++) {
        out_hex[i*2]     = hex[bytes[i] >> 4];
        out_hex[i*2 + 1] = hex[bytes[i] & 0x0F];
    }
    out_hex[len*2] = '\0';
}

int hex_to_bytes(const char *hex, unsigned char *out, size_t out_sz) {
    size_t hex_len = strlen(hex);
    if (hex_len % 2 != 0 || hex_len / 2 > out_sz) return -1;
    for (size_t i = 0; i < hex_len / 2; i++) {
        unsigned int byte;
        if (sscanf(hex + i*2, "%02x", &byte) != 1) return -1;
        out[i] = (unsigned char)byte;
    }
    return (int)(hex_len / 2);
}
