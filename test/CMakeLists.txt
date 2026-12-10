cmake_minimum_required(VERSION 3.25 )
cmake_policy(VERSION 3.25)
set(CMAKE_CXX_STANDARD 17)

project ( nasdaq_tests )

include(FetchContent)
FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/03597a01ee50ed33e9dfd640b249b4be3799d395.zip
)
FetchContent_MakeAvailable(googletest)

add_executable( nasdaq_tests
    itch.cpp
    ouch.cpp
    no_alloc.cpp
)

target_link_libraries(nasdaq_tests
    nasdaq_itch_ouch
    GTest::gtest
    GTest::gtest_main
)

# NASDAQ ITCH 5.0 sample file for the itch.parseFile test.
# Kept in test/test_resources, outside the build directory, so a fresh build does not download it again.
set(TEST_RESOURCES_DIR "${PROJECT_SOURCE_DIR}/test_resources")
file(MAKE_DIRECTORY "${TEST_RESOURCES_DIR}")
set(ITCH_SAMPLE_FILE "${TEST_RESOURCES_DIR}/12302019.NASDAQ_ITCH50" CACHE FILEPATH
    "Unpacked NASDAQ ITCH 5.0 sample file used by the itch.parseFile test")
option(ITCH_DOWNLOAD_SAMPLE "Download ITCH_SAMPLE_FILE when it does not exist" ON)
set(ITCH_SAMPLE_URL "https://emi.nasdaq.com/ITCH/Nasdaq%20ITCH/12302019.NASDAQ_ITCH50.gz")
cmake_path(ABSOLUTE_PATH ITCH_SAMPLE_FILE NORMALIZE)

target_compile_definitions(nasdaq_tests PRIVATE ITCH_SAMPLE_FILE="${ITCH_SAMPLE_FILE}")

if(ITCH_DOWNLOAD_SAMPLE AND NOT EXISTS "${ITCH_SAMPLE_FILE}")
    find_program(GZIP_PROGRAM gzip)
    if(GZIP_PROGRAM)
        add_custom_command(
            OUTPUT "${ITCH_SAMPLE_FILE}"
            COMMAND ${CMAKE_COMMAND}
                -DURL=${ITCH_SAMPLE_URL}
                -DDEST=${ITCH_SAMPLE_FILE}
                -DGZIP=${GZIP_PROGRAM}
                -P ${PROJECT_SOURCE_DIR}/../cmake/download_itch_sample.cmake
            COMMENT "Fetching NASDAQ ITCH sample file to ${ITCH_SAMPLE_FILE}"
            USES_TERMINAL
        )
        add_custom_target(itch_sample DEPENDS "${ITCH_SAMPLE_FILE}")
        add_dependencies(nasdaq_tests itch_sample)
    else()
        message(WARNING "gzip not found: cannot unpack the ITCH sample file, itch.parseFile will be skipped")
    endif()
endif()
