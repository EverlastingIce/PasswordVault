include(FetchContent)

FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.tar.gz
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
# Use the same dynamic CRT as the rest of the project.
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(SafeTests SafeTests.cpp)
target_link_libraries(SafeTests PRIVATE Safe GTest::gtest_main)

add_executable(PasswordPatternTests PasswordPatternTests.cpp)
target_link_libraries(PasswordPatternTests PRIVATE Core GTest::gtest_main)

if(VAULT_BUILD_CLI)
    add_executable(CliTests CliTests.cpp)
    target_link_libraries(CliTests PRIVATE Cli Safe GTest::gtest_main)

    add_executable(PasswordStrengthTests PasswordStrengthTests.cpp)
    target_link_libraries(PasswordStrengthTests PRIVATE Cli Core GTest::gtest_main)
endif()

include(GoogleTest)
gtest_discover_tests(SafeTests)
gtest_discover_tests(PasswordPatternTests)
if(VAULT_BUILD_CLI)
    gtest_discover_tests(CliTests)
    gtest_discover_tests(PasswordStrengthTests)
endif()
