cmake_minimum_required(VERSION 3.16)

# Version follows the release tag: 2.0.1 is the documentation and hardening
# release on top of 2.0.0, with no API change.
project(Time VERSION 2.0.1 LANGUAGES CXX)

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

    # Register with CTest so `ctest --test-dir build` runs all three suites
    # without hardcoding a path or a generator.
    enable_testing()
    add_test(NAME good_suite COMMAND good_test)
    add_test(NAME bad_suite COMMAND bad_test)
    add_test(NAME engine_suite COMMAND engine_test)
endif()
