cmake_minimum_required(VERSION 3.16)
project(stresslab CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(stresslab_core
  src/runner.cpp
  src/shrink.cpp
  src/generate.cpp
)
target_include_directories(stresslab_core PUBLIC include)
target_compile_options(stresslab_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(stresslab src/main.cpp)
target_link_libraries(stresslab PRIVATE stresslab_core)
target_compile_options(stresslab PRIVATE -Wall -Wextra -Wpedantic)

enable_testing()

add_executable(test_core tests/test_core.cpp)
target_link_libraries(test_core PRIVATE stresslab_core)
target_compile_definitions(test_core PRIVATE HELPERS_DIR="${CMAKE_CURRENT_BINARY_DIR}/helpers")

add_executable(helper_echo_upper tests/helpers/echo_upper.cpp)
add_executable(helper_fail_on_big tests/helpers/fail_on_big.cpp)
add_executable(helper_sleeper tests/helpers/sleeper.cpp)
add_executable(helper_flood tests/helpers/flood.cpp)
set_target_properties(helper_echo_upper helper_fail_on_big helper_sleeper helper_flood
  PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/helpers")

add_test(NAME unit COMMAND test_core)

# A missing program must be an environment error (exit 3), never a counterexample.
add_test(NAME missing_program_is_exit_3
         COMMAND stresslab --brute $<TARGET_FILE:demo_brute> --fast /nonexistent/binary --iters 1)
set_tests_properties(missing_program_is_exit_3 PROPERTIES
  PASS_REGULAR_EXPRESSION "environment error: cannot execute"
  WILL_FAIL FALSE)

# seed 0 is rejected with a usage error (exit 2).
add_test(NAME seed_zero_is_exit_2
         COMMAND stresslab --brute $<TARGET_FILE:demo_brute> --fast $<TARGET_FILE:demo_fast> --seed 0)
set_tests_properties(seed_zero_is_exit_2 PROPERTIES PASS_REGULAR_EXPRESSION "--seed must be 1")

add_executable(demo_brute examples/max_subarray/brute.cpp)
add_executable(demo_fast examples/max_subarray/fast.cpp)
add_executable(demo_fast_buggy examples/max_subarray/fast_buggy.cpp)
add_executable(demo_fast_sorts_first examples/max_subarray/fast_sorts_first.cpp)
