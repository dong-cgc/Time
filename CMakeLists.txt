cmake_minimum_required(VERSION 3.16)

# Version stays at 2.0.0-dev on the v2-dev branch; the project(VERSION) field
# has no dev suffix, so keep the release tag for when it merges into main.
project(Time VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Legacy name-based clock (v1.4.x API), still shipped so old code keeps building.
add_library(time_lib STATIC
    time_legacy/time.cpp
)
target_include_directories(time_lib PUBLIC time_legacy)

# Header-only time engine: instance clock + poll-based timer queue.
add_library(time_engine INTERFACE)
target_include_directories(time_engine INTERFACE src)
target_compile_features(time_engine INTERFACE cxx_std_20)
add_library(timelib::engine ALIAS time_engine)

option(BUILD_TESTS "Build the test executables" ON)
if(BUILD_TESTS)
    add_executable(good_test tests/good_test.cpp)
    target_link_libraries(good_test PRIVATE time_lib)

    add_executable(bad_test tests/bad_test.cpp)
    target_link_libraries(bad_test PRIVATE time_lib)

    # Engine is header-only and independent of the legacy library: it must
    # build without linking anything.
    add_executable(engine_test tests/engine_test.cpp)
    target_link_libraries(engine_test PRIVATE time_engine)

    # Numbers quoted in the README come from this program, not from a guess.
    add_executable(bench_engine bench/bench_engine.cpp)
    target_link_libraries(bench_engine PRIVATE time_engine)
endif()
