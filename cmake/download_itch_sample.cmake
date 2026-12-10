# Downloads and unpacks the NASDAQ ITCH 5.0 sample file.
# Run with: cmake -DURL=<url> -DDEST=<unpacked file> -DGZIP=<gzip program> -P download_itch_sample.cmake
# Works on temporary files and renames at the end, so an interrupted run never leaves a partial DEST.

if(EXISTS "${DEST}")
    return()
endif()

get_filename_component(dest_dir "${DEST}" DIRECTORY)
file(MAKE_DIRECTORY "${dest_dir}")
set(gz "${DEST}.gz")

if(NOT EXISTS "${gz}")
    message(STATUS "Downloading ${URL} (about 3.5 GB)")
    file(DOWNLOAD "${URL}" "${gz}.part" SHOW_PROGRESS STATUS status)
    list(GET status 0 code)
    if(NOT code EQUAL 0)
        list(GET status 1 msg)
        file(REMOVE "${gz}.part")
        message(FATAL_ERROR "Download of ${URL} failed: ${msg}")
    endif()
    file(RENAME "${gz}.part" "${gz}")
endif()

message(STATUS "Unpacking ${gz}")
execute_process(
    COMMAND "${GZIP}" -dc "${gz}"
    OUTPUT_FILE "${DEST}.part"
    RESULT_VARIABLE result
)
if(NOT result EQUAL 0)
    file(REMOVE "${DEST}.part")
    message(FATAL_ERROR "Unpacking ${gz} failed")
endif()
file(RENAME "${DEST}.part" "${DEST}")
file(REMOVE "${gz}")
