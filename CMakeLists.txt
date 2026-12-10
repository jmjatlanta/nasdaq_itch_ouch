cmake_minimum_required(VERSION 3.25)
cmake_policy(VERSION 3.25)
set(CMAKE_CXX_STANDARD 20)

project(nasdaq_itch VERSION 3.0 DESCRIPTION "nasdaq_itch" LANGUAGES CXX)

# SoupBinTCP session layer (git submodule: run `git submodule update --init` after cloning)
add_subdirectory( external/soupbincpp )

# header-only ITCH and OUCH messages, plus the SoupBinTCP library to carry them
add_library( nasdaq_itch_ouch INTERFACE )
target_include_directories( nasdaq_itch_ouch INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include )
target_link_libraries( nasdaq_itch_ouch INTERFACE soupbincpp::soupbincpp )

add_subdirectory( test )
