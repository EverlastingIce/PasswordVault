add_subdirectory(Safe)
add_subdirectory(Cli)

add_executable(Vault main.cpp)
target_link_libraries(Vault PRIVATE Cli)
