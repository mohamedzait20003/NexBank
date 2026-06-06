#pragma once
#include <stddef.h>


int crypto_generate_salt(char *out_hex_64);
int crypto_generate_token(char *out_hex_64);

int crypto_sha256_hash(const char *salt_hex, const char *password, char *out_hex_64);

int crypto_aes256_encrypt(const unsigned char *plaintext, size_t plain_len, unsigned char *out, size_t *out_len);
int crypto_aes256_decrypt(const unsigned char *ciphertext, size_t cipher_len, unsigned char *out, size_t *out_len);

int crypto_init(void);
