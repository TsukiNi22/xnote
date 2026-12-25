set(APP_TARGET ${TARGET}) # the binary of the end to end tests
set(TARGET unit_tests)

# =========================
# Compilateur & Standard
# =========================
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}) # TARGET destination

# =========================
# Requirement
# =========================
if(CMAKE_CROSSCOMPILING)
    find_package(GTest CONFIG QUIET) # built for the target in the sysroot (ex: mingw64-unit-tests image)
endif()
if(CMAKE_CROSSCOMPILING AND NOT GTest_FOUND)
    # No GTest package for the target (ex: MinGW): built from the sources
    include(FetchContent)
    FetchContent_Declare(googletest
        URL https://github.com/google/googletest/releases/download/v1.17.0/googletest-1.17.0.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP ON
    )
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
elseif(NOT CMAKE_CROSSCOMPILING)
    find_package(GTest REQUIRED)
endif()

# =========================
# Sources
# =========================
# Project sources: the library target when it exists, else the shared list of the parent (never its entry point)
set(SRC_PROJECT "")
if(NOT XNOTE_PACKAGE_LIB)
    set(SRC_PROJECT ${SRC_SHARED})
    list(TRANSFORM SRC_PROJECT PREPEND ${CMAKE_SOURCE_DIR}/)
endif()

# One list per module in cmake/tests/<module>.cmake (TESTS_<MODULE>, paths from tests/)
set(SRC "")
foreach(module ${XNOTE_MODULES})
    include(${CMAKE_SOURCE_DIR}/cmake/tests/${module}.cmake)
    string(TOUPPER ${module} MODULE_UPPER)
    list(APPEND SRC ${TESTS_${MODULE_UPPER}})
endforeach()
include(${CMAKE_SOURCE_DIR}/cmake/tests/e2e.cmake)
list(APPEND SRC ${TESTS_E2E})
if(WIN32)
    list(APPEND SRC ${CMAKE_BINARY_DIR}/xnote.rc) # the code page of xnote.exe (arguments and paths with accents)
endif()
add_executable(${TARGET} ${SRC} ${SRC_PROJECT})

# =========================
# Dependencies
# =========================
target_include_directories(${TARGET} PRIVATE ../include/ ${GENERATED_EXCEPTION_DIR} .)
target_link_libraries(${TARGET} PRIVATE utils::utils x::app x::design x::net x::security GTest::gtest GTest::gtest_main)
if(XNOTE_PACKAGE_LIB)
    target_link_libraries(${TARGET} PRIVATE ${TARGET_LIB})
endif()
add_dependencies(${TARGET} generated_external_exception_header ${APP_TARGET}) # the e2e tests start the binary
target_compile_definitions(${TARGET} PRIVATE
    XNOTE_VERSION="${PROJECT_VERSION}"
    XNOTE_E2E_BIN="$<TARGET_FILE:${APP_TARGET}>"
    XNOTE_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)
foreach(dep ${XNOTE_DEPS})
    target_link_libraries(${TARGET} PRIVATE xnote::${dep})
endforeach()
if(WIN32)
    target_link_options(${TARGET} PRIVATE -static-libgcc -static-libstdc++ -static) # standalone .exe (no MinGW runtime dll)
endif()

# =========================
# Modes
# =========================
target_compile_options(${TARGET} PRIVATE -g -ggdb3)
if(NOT WIN32)
    # libutils_asan.a needs the AddressSanitizer runtime at the link
    target_compile_options(${TARGET} PRIVATE $<$<CONFIG:Asan>:-fsanitize=address -fno-omit-frame-pointer>)
    target_link_options(${TARGET} PRIVATE $<$<CONFIG:Asan>:-fsanitize=address>)
endif()

include(GoogleTest)
if(CMAKE_CROSSCOMPILING)
    # Listed when ctest runs (CMAKE_CROSSCOMPILING_EMULATOR, ex: wine), not at the build
    gtest_discover_tests(${TARGET}
        DISCOVERY_MODE PRE_TEST
        DISCOVERY_TIMEOUT 120 # first start of wine
    )
else()
    gtest_discover_tests(${TARGET})
endif()
