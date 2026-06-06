#include <stdio.h>
#include <assert.h>

#include "utils/validation.h"
#include "utils/logger.h"

static int tests_run = 0, tests_passed = 0;

#define TEST(name) do { tests_run++; printf("  %-50s", name); } while(0)
#define PASS()     do { tests_passed++; printf("[PASS]\n"); } while(0)
#define FAIL(msg)  do { printf("[FAIL] %s\n", msg); } while(0)

static void test_username(void) {
    TEST("Valid username: 'alice_01'");
    assert(validate_username("alice_01")); PASS();

    TEST("Too short (2 chars)");
    assert(!validate_username("ab")); PASS();

    TEST("Empty string");
    assert(!validate_username("")); PASS();

    TEST("NULL pointer");
    assert(!validate_username(NULL)); PASS();

    TEST("Has invalid char '@'");
    assert(!validate_username("bad@user")); PASS();

    TEST("65 chars (over limit)");
    char long_name[66]; for(int i=0;i<65;i++) long_name[i]='a'; long_name[65]='\0';
    assert(!validate_username(long_name)); PASS();
}

static void test_email(void) {
    TEST("Valid email: 'user@example.com'");
    assert(validate_email("user@example.com")); PASS();

    TEST("No @ sign");
    assert(!validate_email("notanemail")); PASS();

    TEST("No dot after @");
    assert(!validate_email("user@nodot")); PASS();

    TEST("Empty string");
    assert(!validate_email("")); PASS();

    TEST("NULL pointer");
    assert(!validate_email(NULL)); PASS();
}

static void test_password_strength(void) {
    TEST("Short password: WEAK");
    assert(validate_password_strength("abc") == PWD_WEAK); PASS();

    TEST("8 chars, mixed: FAIR or STRONG");
    PasswordStrength ps = validate_password_strength("Abc@1234");
    assert(ps >= PWD_FAIR); PASS();

    TEST("12 chars, all types: STRONG");
    assert(validate_password_strength("Str0ng@Pass!") == PWD_STRONG); PASS();
}

static void test_amount(void) {
    double out;

    TEST("Valid amount: '100.50'");
    assert(validate_amount("100.50", &out)); assert(out == 100.50); PASS();

    TEST("Zero is invalid");
    assert(!validate_amount("0", &out)); PASS();

    TEST("Negative is invalid");
    assert(!validate_amount("-50.00", &out)); PASS();

    TEST("Empty string is invalid");
    assert(!validate_amount("", &out)); PASS();

    TEST("Three decimal places is invalid");
    assert(!validate_amount("10.123", &out)); PASS();

    TEST("Text is invalid");
    assert(!validate_amount("abc", &out)); PASS();

    TEST("NULL pointer is invalid");
    assert(!validate_amount(NULL, &out)); PASS();
}

int main(void) {
    printf("=== test_validation ===\n");
    log_init(NULL);

    test_username();
    test_email();
    test_password_strength();
    test_amount();

    printf("\nResults: %d/%d tests passed\n", tests_passed, tests_run);
    log_close();
    return (tests_passed == tests_run) ? 0 : 1;
}
