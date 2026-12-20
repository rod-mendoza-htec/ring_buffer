cmake_minimum_required(VERSION 3.16)
project(ring_buffer C CXX)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(RING_ENABLE_SANITIZERS "Enable ASan/UBSan" OFF)
if(RING_ENABLE_SANITIZERS)
    add_compile_options(-fsanitize=address,undefined,leak -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined,leak)
endif()

include(FetchContent)
FetchContent_Declare(
    unity
    GIT_REPOSITORY https://github.com/ThrowTheSwitch/Unity.git
    GIT_TAG        v2.6.1
)
FetchContent_MakeAvailable(unity)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.14.0
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_library(int_ring src/int_ring.c)
target_include_directories(int_ring PUBLIC include)
target_compile_options(int_ring PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)

add_library(ring_buffer src/ring_buffer.c)
target_include_directories(ring_buffer PUBLIC include)
target_compile_options(ring_buffer PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)

add_library(event_buffer src/event_buffer.c)
target_link_libraries(event_buffer PUBLIC ring_buffer)
target_include_directories(event_buffer PUBLIC include)
target_compile_options(event_buffer PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)

add_library(event_file src/event_file.c)
target_link_libraries(event_file PUBLIC event_buffer)
target_include_directories(event_file PUBLIC include)
target_compile_options(event_file PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)

add_library(event_buffer_cpp src/event_buffer.cpp)
target_link_libraries(event_buffer_cpp PUBLIC event_buffer event_file)
target_include_directories(event_buffer_cpp PUBLIC include)
target_compile_features(event_buffer_cpp PUBLIC cxx_std_17)
target_compile_options(event_buffer_cpp PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)

add_executable(eventrec src/eventrec.cpp)
target_link_libraries(eventrec PRIVATE event_buffer_cpp)
target_compile_options(eventrec PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)

enable_testing()
add_executable(int_ring_test tests/int_ring_test.c)
target_link_libraries(int_ring_test PRIVATE int_ring unity)
target_compile_options(int_ring_test PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
add_test(NAME int_ring_test COMMAND int_ring_test)

add_executable(int_ring_error_test tests/int_ring_error_test.c)
target_link_libraries(int_ring_error_test PRIVATE int_ring unity)
target_compile_options(int_ring_error_test PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
add_test(NAME int_ring_error_test COMMAND int_ring_error_test)

add_executable(ring_buffer_test tests/ring_buffer_test.c)
target_link_libraries(ring_buffer_test PRIVATE ring_buffer unity)
target_compile_options(ring_buffer_test PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
add_test(NAME ring_buffer_test COMMAND ring_buffer_test)

add_executable(regression_test tests/regression_test.c)
target_link_libraries(regression_test PRIVATE ring_buffer unity)
target_compile_options(regression_test PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
add_test(NAME regression_test COMMAND regression_test)

add_executable(event_buffer_test tests/event_buffer_test.c)
target_link_libraries(event_buffer_test PRIVATE event_buffer unity)
target_compile_options(event_buffer_test PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
add_test(NAME event_buffer_test COMMAND event_buffer_test)

add_executable(event_file_test tests/event_file_test.c)
target_link_libraries(event_file_test PRIVATE event_file unity)
target_compile_options(event_file_test PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
add_test(NAME event_file_test COMMAND event_file_test)

add_executable(event_buffer_cpp_test tests/event_buffer_cpp_test.cpp)
target_link_libraries(event_buffer_cpp_test PRIVATE event_buffer_cpp GTest::gtest_main)
target_compile_options(event_buffer_cpp_test PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
add_test(NAME event_buffer_cpp_test COMMAND event_buffer_cpp_test)

add_executable(randomized_test tests/randomized_test.cpp)
target_link_libraries(randomized_test PRIVATE event_buffer_cpp GTest::gtest_main)
target_compile_options(randomized_test PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
add_test(NAME randomized_test COMMAND randomized_test)

add_executable(cli_test tests/cli_test.cpp)
target_link_libraries(cli_test PRIVATE GTest::gtest_main)
target_compile_definitions(cli_test PRIVATE
    EVENTREC_EXECUTABLE="$<TARGET_FILE:eventrec>"
)
target_compile_options(cli_test PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
add_dependencies(cli_test eventrec)
add_test(NAME cli_test COMMAND cli_test)