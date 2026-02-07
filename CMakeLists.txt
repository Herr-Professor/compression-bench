cmake_minimum_required(VERSION 3.20)
project(compression_lib VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_TESTING "Build tests" ON)
option(ENABLE_PGO "Enable profile-guided optimization flags" OFF)
option(ENABLE_NATIVE_OPT "Enable -march=native" OFF)
option(USE_CATCH2 "Use Catch2 for tests when available" OFF)
option(USE_MATPLOTLIB_CPP "Enable matplotlib-cpp integration when available" OFF)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    add_compile_options(-Wall -Wextra -Werror -Wpedantic)
    if(ENABLE_NATIVE_OPT)
        add_compile_options(-march=native)
    endif()
    if(ENABLE_PGO)
        if(CMAKE_BUILD_TYPE STREQUAL "Release")
            add_compile_options(-fprofile-use -fprofile-correction)
            add_link_options(-fprofile-use -fprofile-correction)
        endif()
    endif()
endif()

include(GNUInstallDirs)

if(USE_CATCH2)
    find_package(Catch2 3 QUIET)
    if(Catch2_FOUND)
        message(STATUS "Catch2 found and available for optional test integration")
    else()
        message(WARNING "USE_CATCH2 is ON but Catch2 was not found")
    endif()
endif()

if(USE_MATPLOTLIB_CPP)
    find_path(MATPLOTLIB_CPP_INCLUDE_DIR matplotlibcpp.h)
    if(MATPLOTLIB_CPP_INCLUDE_DIR)
        message(STATUS "matplotlib-cpp found at ${MATPLOTLIB_CPP_INCLUDE_DIR}")
    else()
        message(WARNING "USE_MATPLOTLIB_CPP is ON but matplotlibcpp.h was not found")
    endif()
endif()

set(COMPRESS_PUBLIC_HEADERS
    include/compress/compress.h
    include/compress/benchmark.h
)

set(COMPRESS_SOURCES
    src/compress.cpp
    src/core/bitstream.cpp
    src/core/buffer.cpp
    src/core/hash.cpp
    src/core/simd.cpp
    src/core/format.cpp
    src/core/crc32.cpp
    src/algorithms/rle.cpp
    src/algorithms/huffman.cpp
    src/algorithms/lz77.cpp
    src/algorithms/lzw.cpp
    src/algorithms/deflate.cpp
    src/benchmark/suite.cpp
    src/benchmark/metrics.cpp
    src/benchmark/visualizer.cpp
    src/benchmark/dataset.cpp
    src/utils/timer.cpp
    src/utils/memory.cpp
    src/utils/cli.cpp
)

add_library(compress STATIC ${COMPRESS_SOURCES} ${COMPRESS_PUBLIC_HEADERS})
target_include_directories(compress
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(USE_MATPLOTLIB_CPP AND MATPLOTLIB_CPP_INCLUDE_DIR)
    target_include_directories(compress PRIVATE ${MATPLOTLIB_CPP_INCLUDE_DIR})
endif()

add_executable(compressor src/main.cpp)
target_link_libraries(compressor PRIVATE compress)

install(TARGETS compress compressor
    EXPORT compressTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES ${COMPRESS_PUBLIC_HEADERS} DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/compress)

install(EXPORT compressTargets
    FILE compressTargets.cmake
    NAMESPACE compress::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/compress
)

if(BUILD_TESTING)
    enable_testing()

    add_executable(test_huffman tests/test_huffman.cpp)
    target_link_libraries(test_huffman PRIVATE compress)
    target_include_directories(test_huffman PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME test_huffman COMMAND test_huffman)

    add_executable(test_lz77 tests/test_lz77.cpp)
    target_link_libraries(test_lz77 PRIVATE compress)
    target_include_directories(test_lz77 PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME test_lz77 COMMAND test_lz77)

    add_executable(test_correctness tests/test_correctness.cpp)
    target_link_libraries(test_correctness PRIVATE compress)
    target_include_directories(test_correctness PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME test_correctness COMMAND test_correctness)

    add_executable(test_edge_cases tests/test_edge_cases.cpp)
    target_link_libraries(test_edge_cases PRIVATE compress)
    target_include_directories(test_edge_cases PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME test_edge_cases COMMAND test_edge_cases)
endif()
