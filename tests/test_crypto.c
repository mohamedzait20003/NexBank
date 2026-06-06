#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <stdlib.h>

/* Provide a stub BANK_AES_KEY for tests */
#include <windows.h>

#include "auth/crypto.h"
#include "utils/string_utils.h"
#include "utils/logger.h"

static int tests_run = 0, tests_passed = 0;

#define TEST(name) do { tests_run++; printf("  %-50s", name); } while(0)
#define PASS()     do { tests_passed++; printf("[PASS]\n"); } while(0)
#define FAIL(msg)  do { printf("[FAIL] %s\n", msg); } while(0)

static void test_salt_generation(void) {
    TEST("Salt generation produces 64-char hex string");
    char salt[65];
    int rc = crypto_generate_salt(salt);
    assert(rc == 0);
    assert(strlen(salt) == 64);
    PASS();

    TEST("Two salts are different");
    char salt2[65];
    crypto_generate_salt(salt2);
    assert(strcmp(salt, salt2) != 0);
    PASS();
}

static void test_token_generation(void) {
    TEST("Token generation produces 64-char hex string");
    char tok[65];
    int rc = crypto_generate_token(tok);
    assert(rc == 0);
    assert(strlen(tok) == 64);
    PASS();
}

static void test_sha256_hash(void) {
    TEST("SHA-256: same salt+password = same hash");
    char salt[65], hash1[65], hash2[65];
    crypto_generate_salt(salt);
    int rc1 = crypto_sha256_hash(salt, "TestPassword123!", hash1);
    int rc2 = crypto_sha256_hash(salt, "TestPassword123!", hash2);
    assert(rc1 == 0 && rc2 == 0);
    assert(strcmp(hash1, hash2) == 0);
    assert(strlen(hash1) == 64);
    PASS();

    TEST("SHA-256: different salts = different hashes");
    char salt2[65], hash3[65];
    crypto_generate_salt(salt2);
    crypto_sha256_hash(salt2, "TestPassword123!", hash3);
    assert(strcmp(hash1, hash3) != 0);
    PASS();

    TEST("SHA-256: different passwords = different hashes");
    char hash4[65];
    crypto_sha256_hash(salt, "OtherPassword456!", hash4);
    assert(strcmp(hash1, hash4) != 0);
    PASS();
}

static void test_aes256(void) {
    TEST("AES-256: encrypt then decrypt roundtrip");
    const char *plaintext = "Hello, NexBank! This is a secret.";
    size_t plen = strlen(plaintext);
    unsigned char cipher[256]; size_t clen = 0;
    int rc = crypto_aes256_encrypt((const unsigned char *)plaintext, plen, cipher, &clen);
    assert(rc == 0);
    assert(clen > plen);  /* IV prefix + padding */

    unsigned char decrypted[256]; size_t dlen = 0;
    rc = crypto_aes256_decrypt(cipher, clen, decrypted, &dlen);
    assert(rc == 0);
    assert(dlen == plen);
    assert(memcmp(decrypted, plaintext, plen) == 0);
    PASS();

    TEST("AES-256: different encryptions of same plaintext differ (random IV)");
    unsigned char cipher2[256]; size_t clen2 = 0;
    crypto_aes256_encrypt((const unsigned char *)plaintext, plen, cipher2, &clen2);
    assert(memcmp(cipher, cipher2, clen) != 0);
    PASS();
}

static void test_hex_utils(void) {
    TEST("bytes_to_hex / hex_to_bytes roundtrip");
    unsigned char bytes[4] = {0xDE, 0xAD, 0xBE, 0xEF};
    char hex[9];
    bytes_to_hex(bytes, 4, hex);
    assert(strcmp(hex, "deadbeef") == 0);
    unsigned char decoded[4];
    int n = hex_to_bytes(hex, decoded, 4);
    assert(n == 4);
    assert(memcmp(decoded, bytes, 4) == 0);
    PASS();
}

int main(void) {
    printf("=== test_crypto ===\n");

    /* Set test AES key (64 hex chars = 32 bytes) */
    SetEnvironmentVariableA("BANK_AES_KEY",
        "0102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f20");

    log_init(NULL); /* stderr only */
    int rc = crypto_init();
    if (rc != 0) { printf("FATAL: crypto_init failed — check BANK_AES_KEY\n"); return 1; }

    test_salt_generation();
    test_token_generation();
    test_sha256_hash();
    test_aes256();
    test_hex_utils();

    printf("\nResults: %d/%d tests passed\n", tests_passed, tests_run);
    log_close();
    return (tests_passed == tests_run) ? 0 : 1;
}
