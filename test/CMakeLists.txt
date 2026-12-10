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
)

target_link_libraries(nasdaq_tests
    nasdaq_itch_ouch
    GTest::gtest
    GTest::gtest_main
)
