add_library(Cli Cli.cpp CliInput.cpp CliPasswordPrompts.cpp PasswordStrengthDisplay.cpp ProgressBar.cpp)
target_include_directories(Cli PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(Cli PUBLIC Safe Core)
