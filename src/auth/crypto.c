#include <string.h>
#include <stdlib.h>
#include <openssl/sha.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#include "auth/crypto.h"
#include "utils/logger.h"
#include "utils/error_codes.h"
#include "utils/string_utils.h"

#define AES_KEY_BYTES  32
#define AES_IV_BYTES   16
#define SALT_BYTES     32

static int g_crypto_ready = 0;
static unsigned char g_aes_key[AES_KEY_BYTES];

int crypto_init(void) {
    const char *key_hex = getenv("BANK_AES_KEY");

    if (!key_hex) {
        LOG_ERROR("BANK_AES_KEY environment variable is not set");
        return BANK_ERR_CRYPTO;
    }

    if (strlen(key_hex) != AES_KEY_BYTES * 2) {
        LOG_ERROR("BANK_AES_KEY must be exactly %d hex characters", AES_KEY_BYTES * 2);
        return BANK_ERR_CRYPTO;
    }

    int n = hex_to_bytes(key_hex, g_aes_key, AES_KEY_BYTES);

    if (n != AES_KEY_BYTES) {
        LOG_ERROR("Failed to decode BANK_AES_KEY");
        return BANK_ERR_CRYPTO;
    }

    g_crypto_ready = 1;
    LOG_INFO("Crypto module initialised");
    return BANK_OK;
}

int crypto_generate_salt(char *out_hex_64) {
    unsigned char buf[SALT_BYTES];

    if (RAND_bytes(buf, SALT_BYTES) != 1) {
        return BANK_ERR_CRYPTO;
    }

    bytes_to_hex(buf, SALT_BYTES, out_hex_64);
    return BANK_OK;
}

int crypto_generate_token(char *out_hex_64) {
    return crypto_generate_salt(out_hex_64);
}

int crypto_sha256_hash(const char *salt_hex, const char *password, char *out_hex_64) {
    if (!salt_hex || !password || !out_hex_64) {
        return BANK_ERR_CRYPTO;
    }

    unsigned char salt_bytes[SALT_BYTES];
    int salt_len = hex_to_bytes(salt_hex, salt_bytes, SALT_BYTES);
    if (salt_len <= 0) {
        return BANK_ERR_CRYPTO;
    }

    size_t pwd_len = strlen(password);
    size_t total   = (size_t)salt_len + pwd_len;
    unsigned char *buf = (unsigned char *)malloc(total);

    if (!buf) {
        return BANK_ERR_CRYPTO;
    }

    memcpy(buf, salt_bytes, (size_t)salt_len);
    memcpy(buf + salt_len, password, pwd_len);

    unsigned char digest[SHA256_DIGEST_LENGTH];
    SHA256(buf, total, digest);
    free(buf);

    bytes_to_hex(digest, SHA256_DIGEST_LENGTH, out_hex_64);
    return BANK_OK;
}

int crypto_aes256_encrypt(const unsigned char *plaintext, size_t plain_len,  unsigned char *out, size_t *out_len) {
    if (!g_crypto_ready) {
        return BANK_ERR_CRYPTO;
    }

    unsigned char iv[AES_IV_BYTES];
    if (RAND_bytes(iv, AES_IV_BYTES) != 1) {
        return BANK_ERR_CRYPTO;
    }

    memcpy(out, iv, AES_IV_BYTES);

    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    if (!ctx) {
        return BANK_ERR_CRYPTO;
    }

    int ok = EVP_EncryptInit_ex(ctx, EVP_aes_256_cbc(), NULL, g_aes_key, iv);
    if (ok != 1) { 
        EVP_CIPHER_CTX_free(ctx); 
        return BANK_ERR_CRYPTO; 
    }

    int len1 = 0, len2 = 0;
    ok = EVP_EncryptUpdate(ctx, out + AES_IV_BYTES, &len1, plaintext, (int)plain_len);
    if (ok != 1) { 
        EVP_CIPHER_CTX_free(ctx); 
        return BANK_ERR_CRYPTO; 
    }

    ok = EVP_EncryptFinal_ex(ctx, out + AES_IV_BYTES + len1, &len2);
    EVP_CIPHER_CTX_free(ctx);
    if (ok != 1) 
        return BANK_ERR_CRYPTO;

    *out_len = AES_IV_BYTES + (size_t)len1 + (size_t)len2;
    return BANK_OK;
}

int crypto_aes256_decrypt(const unsigned char *ciphertext, size_t cipher_len, unsigned char *out, size_t *out_len) {
    if (!g_crypto_ready) {
        return BANK_ERR_CRYPTO;
    }

    if (cipher_len <= AES_IV_BYTES) {
        return BANK_ERR_CRYPTO;
    }

    const unsigned char *iv   = ciphertext;
    const unsigned char *data = ciphertext + AES_IV_BYTES;
    int data_len = (int)(cipher_len - AES_IV_BYTES);

    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    if (!ctx) {
        return BANK_ERR_CRYPTO;
    }

    int ok = EVP_DecryptInit_ex(ctx, EVP_aes_256_cbc(), NULL, g_aes_key, iv);
    if (ok != 1) { 
        EVP_CIPHER_CTX_free(ctx); 
        return BANK_ERR_CRYPTO; 
    }

    int len1 = 0, len2 = 0;
    ok = EVP_DecryptUpdate(ctx, out, &len1, data, data_len);
    if (ok != 1) { 
        EVP_CIPHER_CTX_free(ctx); 
        return BANK_ERR_CRYPTO; 
    }

    ok = EVP_DecryptFinal_ex(ctx, out + len1, &len2);
    EVP_CIPHER_CTX_free(ctx);
    if (ok != 1) 
        return BANK_ERR_CRYPTO;

    *out_len = (size_t)len1 + (size_t)len2;
    out[*out_len] = '\0';
    return BANK_OK;
}
