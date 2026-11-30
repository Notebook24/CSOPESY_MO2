cmake_minimum_required(VERSION 3.16)
project(csopesy LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Threads REQUIRED)

# Picks up every .cpp under src/ (all devs' folders). Re-run `cmake ..` after
# pulling new files if they are not detected.
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)

add_executable(csopesy ${SOURCES})
target_include_directories(csopesy PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_compile_options(csopesy PRIVATE -Wall -Wextra)
target_link_libraries(csopesy PRIVATE Threads::Threads)

# Copy config.txt next to the binary so `initialize` finds it
if(EXISTS ${CMAKE_SOURCE_DIR}/config.txt)
  configure_file(${CMAKE_SOURCE_DIR}/config.txt ${CMAKE_BINARY_DIR}/config.txt COPYONLY)
endif()