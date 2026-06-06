cmake_minimum_required(VERSION 3.20)

# Each test links only the units it actually needs.
# Shared helper: logger + string_utils
set(COMMON_SRCS
    ${CMAKE_SOURCE_DIR}/src/utils/logger.c
    ${CMAKE_SOURCE_DIR}/src/utils/string_utils.c
)

# -----------------------------------------------------------------------
# test_validation
# -----------------------------------------------------------------------
add_executable(test_validation
    test_validation.c
    ${COMMON_SRCS}
    ${CMAKE_SOURCE_DIR}/src/utils/validation.c
)
target_include_directories(test_validation PRIVATE ${CMAKE_SOURCE_DIR}/include)
add_test(NAME test_validation COMMAND test_validation)

# -----------------------------------------------------------------------
# test_crypto
# -----------------------------------------------------------------------
add_executable(test_crypto
    test_crypto.c
    ${COMMON_SRCS}
    ${CMAKE_SOURCE_DIR}/src/auth/crypto.c
    ${CMAKE_SOURCE_DIR}/src/utils/validation.c
)
target_include_directories(test_crypto PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${OPENSSL_INCLUDE_DIRS}
)
target_link_libraries(test_crypto PRIVATE ${OPENSSL_LIBRARIES})
add_test(NAME test_crypto COMMAND test_crypto)

# -----------------------------------------------------------------------
# test_db_pool
# -----------------------------------------------------------------------
add_executable(test_db_pool
    test_db_pool.c
    ${COMMON_SRCS}
    ${CMAKE_SOURCE_DIR}/src/db/db_pool.c
)
target_include_directories(test_db_pool PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${MARIADB_INCLUDE_DIRS}
)
target_link_libraries(test_db_pool PRIVATE ${MARIADB_LIBRARIES} ws2_32)
add_test(NAME test_db_pool COMMAND test_db_pool)

# -----------------------------------------------------------------------
# test_auth
# -----------------------------------------------------------------------
add_executable(test_auth
    test_auth.c
    ${COMMON_SRCS}
    ${CMAKE_SOURCE_DIR}/src/utils/validation.c
    ${CMAKE_SOURCE_DIR}/src/auth/crypto.c
    ${CMAKE_SOURCE_DIR}/src/auth/auth.c
    ${CMAKE_SOURCE_DIR}/src/auth/session.c
    ${CMAKE_SOURCE_DIR}/src/db/db_pool.c
    ${CMAKE_SOURCE_DIR}/src/db/db_user.c
    ${CMAKE_SOURCE_DIR}/src/db/db_account.c
)
target_include_directories(test_auth PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${OPENSSL_INCLUDE_DIRS}
    ${MARIADB_INCLUDE_DIRS}
)
target_link_libraries(test_auth PRIVATE ${OPENSSL_LIBRARIES} ${MARIADB_LIBRARIES} ws2_32)
add_test(NAME test_auth COMMAND test_auth)
