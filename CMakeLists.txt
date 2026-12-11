cmake_minimum_required(VERSION 3.25)

project(nasdaq_itch_ouch
    VERSION 3.0
    DESCRIPTION "Header-only C++ messages for NASDAQ ITCH 5.0 and OUCH"
    LANGUAGES CXX)

option(NASDAQ_BUILD_TESTS "Build the unit tests" ${PROJECT_IS_TOP_LEVEL})
option(NASDAQ_BUILD_EXAMPLES "Build the examples" ${PROJECT_IS_TOP_LEVEL})
option(NASDAQ_BUILD_BENCHMARKS "Build the benchmarks" ${PROJECT_IS_TOP_LEVEL})
option(NASDAQ_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
# e.g. -DNASDAQ_SANITIZER=address,undefined
set(NASDAQ_SANITIZER "" CACHE STRING "Comma separated list of sanitizers to build with")

if(NASDAQ_SANITIZER)
    # applied to everything, so that soupbincpp and the tests are instrumented too
    add_compile_options(-fsanitize=${NASDAQ_SANITIZER} -fno-omit-frame-pointer -fno-sanitize-recover=all -g)
    add_link_options(-fsanitize=${NASDAQ_SANITIZER})
endif()

# SoupBinTCP session layer (git submodule: run `git submodule update --init` after cloning)
add_subdirectory(external/soupbincpp)

# warnings for this project's own targets only, never passed on to users of the library
add_library(nasdaq_warnings INTERFACE)
if(MSVC)
    target_compile_options(nasdaq_warnings INTERFACE /W4 $<$<BOOL:${NASDAQ_WARNINGS_AS_ERRORS}>:/WX>)
else()
    target_compile_options(nasdaq_warnings INTERFACE -Wall -Wextra -Wpedantic
        $<$<BOOL:${NASDAQ_WARNINGS_AS_ERRORS}>:-Werror>)
endif()

# header-only ITCH and OUCH messages, plus the SoupBinTCP library to carry them
add_library(nasdaq_itch_ouch INTERFACE)
add_library(nasdaq_itch_ouch::nasdaq_itch_ouch ALIAS nasdaq_itch_ouch)
target_include_directories(nasdaq_itch_ouch INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
target_compile_features(nasdaq_itch_ouch INTERFACE cxx_std_17)
target_link_libraries(nasdaq_itch_ouch INTERFACE soupbincpp::soupbincpp)

if(NASDAQ_BUILD_TESTS)
    enable_testing()
    add_subdirectory(test)
endif()

if(NASDAQ_BUILD_EXAMPLES)
    foreach(example itch_feed ouch_order)
        add_executable(${example} examples/${example}.cpp)
        target_link_libraries(${example} PRIVATE nasdaq_itch_ouch::nasdaq_itch_ouch nasdaq_warnings)
        # run each example as a test, so that the README's code keeps working
        if(NASDAQ_BUILD_TESTS)
            add_test(NAME example.${example} COMMAND ${example})
            set_tests_properties(example.${example} PROPERTIES TIMEOUT 10)
        endif()
    endforeach()
endif()

if(NASDAQ_BUILD_BENCHMARKS)
    # run with an ITCH 5.0 file: build/release/itch_bench test/test_resources/12302019.NASDAQ_ITCH50
    add_executable(itch_bench bench/itch_bench.cpp)
    target_link_libraries(itch_bench PRIVATE nasdaq_itch_ouch::nasdaq_itch_ouch nasdaq_warnings)
endif()
