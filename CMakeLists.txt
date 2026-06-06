cmake_minimum_required(VERSION 3.16)
project(lcard_rms LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# ltrapi include path variable
set(LTRAPI_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ltrapi/include")
# ltrapi import library path variable
set(LTRAPI_LIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ltrapi/lib/msvc64")
# ltrapi dynamic library path variable
set(LTRAPI_DLL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ltrapi/bin/x64")

add_executable(${PROJECT_NAME} main.cpp)

target_include_directories(${PROJECT_NAME} PRIVATE ${LTRAPI_INCLUDE_DIR})

find_library(LTR11_LIB NAMES ltr11api HINTS ${LTRAPI_LIB_DIR})
find_library(LTR22_LIB NAMES ltr22api HINTS ${LTRAPI_LIB_DIR})

# link
target_link_libraries(${PROJECT_NAME} PRIVATE ${LTR11_LIB} ${LTR22_LIB})

# copy ltrapi dlls to output directory
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${LTRAPI_DLL_DIR}"
    "$<TARGET_FILE_DIR:${PROJECT_NAME}>"
    COMMENT "Copying L-Card DLLs to execution directory..."
)