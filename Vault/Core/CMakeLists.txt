add_library(Core PasswordStrength.cpp StringUtils.cpp)
target_include_directories(Core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
