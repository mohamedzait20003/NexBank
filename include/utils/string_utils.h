#pragma once
#include <stddef.h>
#include <time.h>

char *str_trim(char *s);

void str_to_upper(char *s);
void str_format_date(time_t t, char *out, size_t out_sz);
void str_format_datetime(time_t t, char *out, size_t out_sz);
void bytes_to_hex(const unsigned char *bytes, size_t len, char *out_hex);
void str_format_currency(double amount, const char *currency, char *out, size_t out_sz);

int hex_to_bytes(const char *hex, unsigned char *out, size_t out_sz);
