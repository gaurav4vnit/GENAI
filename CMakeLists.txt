cmake_minimum_required(VERSION 3.16)
project(GENAI LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

set(CMAKE_CXX_FLAGS_DEBUG "-g -O0")
set(CMAKE_EXE_LINKER_FLAGS_DEBUG "-g")
set(CMAKE_CXX_FLAGS_RELEASE "-O3")

find_package(CURL REQUIRED)
find_package(OpenSSL REQUIRED)

if(NOT CMAKE_BUILD_TYPE STREQUAL "Release")
    add_compile_definitions(DEBUG=1)
endif()

add_executable(${PROJECT_NAME}
    src/main.cpp
    src/delta_exchange.cpp
    src/http_client.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE src)

target_link_libraries(${PROJECT_NAME} PRIVATE
    CURL::libcurl
    OpenSSL::SSL
    OpenSSL::Crypto
)
