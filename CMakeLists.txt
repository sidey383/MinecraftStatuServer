cmake_minimum_required(VERSION 3.10)
project(MinecraftStatusServer VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(
    json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.12.0
)

FetchContent_MakeAvailable(json)

set(ASIO_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/asio")

include_directories("${ASIO_DIR}/include")

add_definitions(-DASIO_STANDALONE)

if(WIN32)
    add_definitions(-DWIN32_LEAN_AND_MEAN)
    add_definitions(-D_WIN32_WINNT=0x0601)

    set(PLATFORM_LIBS ws2_32 mswsock)
    message(STATUS "Windows setup")
elseif(UNIX AND NOT APPLE)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pthread")
    set(PLATFORM_LIBS pthread)
    message(STATUS "Linux setup")
else()
    message(WARNING "Unknown platform")
endif()

add_executable(${PROJECT_NAME}
    src/main.cpp
    src/configuration.cpp
    src/logger.cpp
    src/server.cpp
    src/readwrite.cpp
    src/status.cpp
)

target_link_libraries(${PROJECT_NAME} ${PLATFORM_LIBS} nlohmann_json::nlohmann_json)
