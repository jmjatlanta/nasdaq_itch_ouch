include(FetchContent)
FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/releases/download/v1.15.2/googletest-1.15.2.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP ON
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(nasdaq_tests
    file_reader.cpp
    itch.cpp
    layout.cpp
    ouch.cpp
    no_alloc.cpp
)

target_link_libraries(nasdaq_tests
    PRIVATE
        nasdaq_itch_ouch::nasdaq_itch_ouch
        nasdaq_warnings
        GTest::gtest_main
)

# NASDAQ ITCH 5.0 sample file for the itch.parseFile test.
# Kept in test/test_resources, outside the build directory, so a fresh build does not download it again.
set(TEST_RESOURCES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/test_resources")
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
                -P ${PROJECT_SOURCE_DIR}/cmake/download_itch_sample.cmake
            COMMENT "Fetching NASDAQ ITCH sample file to ${ITCH_SAMPLE_FILE}"
            USES_TERMINAL
        )
        add_custom_target(itch_sample DEPENDS "${ITCH_SAMPLE_FILE}")
        add_dependencies(nasdaq_tests itch_sample)
    else()
        message(WARNING "gzip not found: cannot unpack the ITCH sample file, itch.parseFile will be skipped")
    endif()
endif()

include(GoogleTest)
# the sample file test reads 8 GB, which takes minutes in a Debug or sanitizer build
gtest_discover_tests(nasdaq_tests PROPERTIES TIMEOUT 1800)
