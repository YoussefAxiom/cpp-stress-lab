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
set_target_properties(helper_echo_upper helper_fail_on_big helper_sleeper
  PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/helpers")

add_test(NAME unit COMMAND test_core)

add_executable(demo_brute examples/max_subarray/brute.cpp)
add_executable(demo_fast examples/max_subarray/fast.cpp)
add_executable(demo_fast_buggy examples/max_subarray/fast_buggy.cpp)
