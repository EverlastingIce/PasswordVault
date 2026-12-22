cmake_minimum_required(VERSION 3.17)
project(my_project VERSION 0.2 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CONFIGURATION_TYPES Debug;Release CACHE STRING "" FORCE)

# Order matters: dependencies before dependents
add_subdirectory(Vault)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
