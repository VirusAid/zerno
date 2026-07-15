cmake_minimum_required(VERSION 3.14)
project(zerno VERSION 0.1.0 LANGUAGES CXX)

add_library(zerno INTERFACE)
add_library(zerno::zerno ALIAS zerno)

target_include_directories(zerno INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)
target_compile_features(zerno INTERFACE cxx_std_17)

# ---------------------------------------------------------------------------

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(ZERNO_IS_TOP_LEVEL ON)
else()
    set(ZERNO_IS_TOP_LEVEL OFF)
endif()

option(ZERNO_BUILD_TESTS "Build zerno tests" ${ZERNO_IS_TOP_LEVEL})
option(ZERNO_BUILD_EXAMPLES "Build zerno examples" ${ZERNO_IS_TOP_LEVEL})

if(ZERNO_BUILD_TESTS)
    enable_testing()
    add_executable(zerno_tests tests/test_zerno.cpp)
    target_link_libraries(zerno_tests PRIVATE zerno)
    # Parity tests read ./data/*.tiktoken and ./tests/vectors/*; they skip
    # gracefully when the vocabulary files have not been downloaded.
    add_test(NAME zerno_tests COMMAND zerno_tests
             WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
endif()

if(ZERNO_BUILD_EXAMPLES)
    foreach(example 01_count 02_chunk)
        add_executable(${example} examples/${example}.cpp)
        target_link_libraries(${example} PRIVATE zerno)
    endforeach()
endif()

# ---------------------------------------------------------------------------

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

install(TARGETS zerno EXPORT zernoTargets)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT zernoTargets
    NAMESPACE zerno::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/zerno)

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/zernoConfigVersion.cmake"
    COMPATIBILITY SameMajorVersion
    ARCH_INDEPENDENT)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/zernoConfig.cmake"
    "include(\"\${CMAKE_CURRENT_LIST_DIR}/zernoTargets.cmake\")\n")
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/zernoConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/zernoConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/zerno)
