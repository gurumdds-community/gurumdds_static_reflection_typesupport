cmake_minimum_required(VERSION 3.30)

# -freflection은 GCC 16+에서만 지원되므로 g++를 강제한다.
# 컴파일러가 명시되지 않으면 g++-16을 기본으로 찾는다.
if(NOT DEFINED CMAKE_CXX_COMPILER AND NOT DEFINED ENV{CXX})
    find_program(GURUMDDS_GXX NAMES g++-16 g++ PATHS /opt/gcc-16/bin REQUIRED)
    set(CMAKE_CXX_COMPILER "${GURUMDDS_GXX}")
endif()

project(gurumdds_static_reflection LANGUAGES CXX)

if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    message(FATAL_ERROR "g++만 지원함(-freflection은 GCC 전용): ${CMAKE_CXX_COMPILER}")
endif()
if(CMAKE_CXX_COMPILER_VERSION VERSION_LESS 16)
    message(FATAL_ERROR "GCC 16+ 필요(-freflection): ${CMAKE_CXX_COMPILER} (${CMAKE_CXX_COMPILER_VERSION})")
endif()

find_path(GURUMDDS_INCLUDE_DIR NAMES gurumdds/dds.h REQUIRED)
find_library(GURUMDDS_LIBRARY NAMES gurumdds REQUIRED)

add_library(gurumdds_static_reflection INTERFACE)
target_sources(gurumdds_static_reflection INTERFACE
    FILE_SET HEADERS
    BASE_DIRS src
    FILES src/reflection.hpp
)
target_compile_features(gurumdds_static_reflection INTERFACE cxx_std_26)
target_compile_options(gurumdds_static_reflection INTERFACE -freflection)
target_include_directories(gurumdds_static_reflection INTERFACE "${GURUMDDS_INCLUDE_DIR}")
target_link_libraries(gurumdds_static_reflection INTERFACE "${GURUMDDS_LIBRARY}")

# 실행 파일이 빌드에 사용한 GCC의 libstdc++를 찾을 수 있도록 rpath를 전파한다.
execute_process(
    COMMAND "${CMAKE_CXX_COMPILER}" --print-file-name=libstdc++.so.6
    OUTPUT_VARIABLE GCC_LIBSTDCXX
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
file(REAL_PATH "${GCC_LIBSTDCXX}" GCC_LIBSTDCXX)
get_filename_component(GCC_LIBSTDCXX_DIR "${GCC_LIBSTDCXX}" DIRECTORY)
if(IS_ABSOLUTE "${GCC_LIBSTDCXX_DIR}")
    target_link_options(gurumdds_static_reflection INTERFACE "-Wl,-rpath,${GCC_LIBSTDCXX_DIR}")
endif()

add_executable(gurumdds_reflection_demo src/main.cpp)
target_link_libraries(gurumdds_reflection_demo PRIVATE gurumdds_static_reflection)
set_target_properties(gurumdds_reflection_demo PROPERTIES
    CXX_EXTENSIONS OFF
    CXX_SCAN_FOR_MODULES OFF
)
