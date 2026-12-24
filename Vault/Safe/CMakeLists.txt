include(FetchContent)

FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/archive/refs/tags/v3.11.3.tar.gz
    URL_HASH SHA256=0d8ef5af7f9794e3263480193c491549b2ba6cc74bb018906202ada498a79406
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_Install OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(nlohmann_json)

FetchContent_Declare(
    monocypher
    URL https://github.com/LoupVaillant/Monocypher/archive/refs/tags/4.0.3.tar.gz
    URL_HASH SHA256=a7cbae546fbdc489bca632c3747e1ceb8ca3d4bd39e2706a0916f28ccd280e50
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(monocypher)

add_library(monocypher STATIC ${monocypher_SOURCE_DIR}/src/monocypher.c)
target_include_directories(monocypher PUBLIC ${monocypher_SOURCE_DIR}/src)

add_library(Safe Safe.cpp SafeFile.cpp Argon2.cpp)
target_include_directories(Safe PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(Safe PUBLIC nlohmann_json::nlohmann_json PRIVATE monocypher)
if(WIN32)
    target_link_libraries(Safe PRIVATE bcrypt)
endif()
