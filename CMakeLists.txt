cmake_minimum_required(VERSION 3.16)
project(Time LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(time_lib STATIC
    src/time.cpp
)

target_include_directories(time_lib PUBLIC src)

option(BUILD_TESTS "Build good_test and bad_test" ON)
if(BUILD_TESTS)
    add_executable(good_test tests/good_test.cpp)
    target_link_libraries(good_test PRIVATE time_lib)

    add_executable(bad_test tests/bad_test.cpp)
    target_link_libraries(bad_test PRIVATE time_lib)
endif()
