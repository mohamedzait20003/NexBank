cmake_minimum_required(VERSION 3.20)
project(NexBank C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

if(WIN32)
    add_compile_definitions(WIN32_LEAN_AND_MEAN NOGDI NOUSER)
endif()

find_package(PkgConfig REQUIRED)

pkg_check_modules(RAYLIB  REQUIRED raylib)
pkg_check_modules(OPENSSL REQUIRED openssl)
pkg_check_modules(MARIADB REQUIRED libmariadb)

# -----------------------------------------------------------------------
# Sources
# -----------------------------------------------------------------------
file(GLOB_RECURSE BANK_SOURCES "src/*.c")
list(FILTER BANK_SOURCES EXCLUDE REGEX ".*/tests/.*")

add_executable(NexBank ${BANK_SOURCES})

target_include_directories(NexBank PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${RAYLIB_INCLUDE_DIRS}
    ${OPENSSL_INCLUDE_DIRS}
    ${MARIADB_INCLUDE_DIRS}
)

target_link_libraries(NexBank PRIVATE
    ${RAYLIB_LIBRARIES}
    ${OPENSSL_LIBRARIES}
    ${MARIADB_LIBRARIES}
    comdlg32
)

target_compile_options(NexBank PRIVATE
    -Wall
    -Wextra
    -Wno-unused-parameter
    ${RAYLIB_CFLAGS_OTHER}
)

# -----------------------------------------------------------------------
# Assets
# -----------------------------------------------------------------------
add_custom_command(TARGET NexBank POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:NexBank>/assets"
    COMMENT "Copying assets"
)

# -----------------------------------------------------------------------
# Tests
# -----------------------------------------------------------------------
enable_testing()
add_subdirectory(tests)
