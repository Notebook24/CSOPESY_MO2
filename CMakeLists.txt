cmake_minimum_required(VERSION 3.10)
project(csopesy CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

if(MSVC)
    add_compile_options(/W3)
else()
    add_compile_options(-Wall -Wextra)
endif()

find_package(Threads REQUIRED)

# ---- main emulator ----
file(GLOB_RECURSE ALL_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
add_executable(csopesy ${ALL_SOURCES})
target_include_directories(csopesy PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(csopesy PRIVATE Threads::Threads)

# copy config.txt next to the executable after configuring
configure_file(${CMAKE_SOURCE_DIR}/config.txt ${CMAKE_BINARY_DIR}/config.txt COPYONLY)

# ---- memory unit tests (not built by default: cmake --build build --target test_memory) ----
file(GLOB MEM_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/util/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/config/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/memory/*.cpp)
add_executable(test_memory EXCLUDE_FROM_ALL
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_memory.cpp ${MEM_SOURCES})
target_include_directories(test_memory PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(test_memory PRIVATE Threads::Threads)

# ---- basic tests: parser, instructions, processes, schedulers, workers
#      (cmake --build build --target test_basic) ----
file(GLOB BASIC_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/util/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/config/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/memory/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/process/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/scheduler/*.cpp)
add_executable(test_basic EXCLUDE_FROM_ALL
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_basic.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/console/CommandParser.cpp
    ${BASIC_SOURCES})
target_include_directories(test_basic PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(test_basic PRIVATE Threads::Threads)