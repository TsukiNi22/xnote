cmake_minimum_required(VERSION 3.20)
set(TARGET xnote)
if(NOT CMAKE_TOOLCHAIN_FILE AND NOT DEFINED CMAKE_CXX_COMPILER)
    set(CMAKE_CXX_COMPILER clang++) # A toolchain (ex: cmake/toolchain/mingw-w64.cmake) or -DCMAKE_CXX_COMPILER wins
endif()
if(NOT CMAKE_TOOLCHAIN_FILE AND NOT DEFINED CMAKE_C_COMPILER)
    set(CMAKE_C_COMPILER clang) # C of the vendored code (third_party/)
endif()
project(${TARGET} VERSION 1.11.0 LANGUAGES C CXX)

# =========================
# Options
# =========================
# Project kind: defaults of the package content options below (each one can still be forced with -D...=ON/OFF)
#   binary      -> XNOTE_PACKAGE_BIN=ON  XNOTE_PACKAGE_LIB=OFF XNOTE_PACKAGE_DEV=OFF (executable only)
#   library     -> XNOTE_PACKAGE_BIN=OFF XNOTE_PACKAGE_LIB=ON  XNOTE_PACKAGE_DEV=ON  (.a / .so + headers + CMake config)
#   header-only -> XNOTE_PACKAGE_BIN=OFF XNOTE_PACKAGE_LIB=OFF XNOTE_PACKAGE_DEV=ON  (headers + CMake config only)
# A binary can also ship its library and its headers: -DXNOTE_PACKAGE_LIB=ON -DXNOTE_PACKAGE_DEV=ON
set(XNOTE_KIND "binary" CACHE STRING "Project kind: binary, library, header-only")
set_property(CACHE XNOTE_KIND PROPERTY STRINGS binary library header-only)
if(XNOTE_KIND STREQUAL "binary")
    set(KIND_BIN ON)
    set(KIND_LIB OFF)
    set(KIND_DEV OFF)
elseif(XNOTE_KIND STREQUAL "library")
    set(KIND_BIN OFF)
    set(KIND_LIB ON)
    set(KIND_DEV ON)
elseif(XNOTE_KIND STREQUAL "header-only")
    set(KIND_BIN OFF)
    set(KIND_LIB OFF)
    set(KIND_DEV ON)
else()
    message(FATAL_ERROR "Unknown XNOTE_KIND '${XNOTE_KIND}' (binary, library, header-only)")
endif()

# Package content (what is built, installed and packaged)
option(XNOTE_PACKAGE_BIN "Build and package the executable (xnote-op / -db / -as)" ${KIND_BIN})
option(XNOTE_PACKAGE_LIB "Build and package the library (lib<name>-op / -db / -as)" ${KIND_LIB})
option(XNOTE_PACKAGE_DEV "Package the public headers and the CMake config (lib<name>-dev)" ${KIND_DEV})
option(XNOTE_SHARED_LIB "Shared library (.so / .dll) instead of a static one (.a)" OFF)

# The binary of the other system, copied by the install wizard (ARCHITECTURE section 6, "Install, roles and settings"): a
# Linux package carries xnote.exe, a Windows one carries the Linux xnote. Empty: the package carries its own binary only
set(XNOTE_PAYLOAD "" CACHE FILEPATH "Binary of the other system packaged beside the executable (the MinGW xnote.exe for Linux packages, the Linux xnote for Windows ones)")

# Package building (set by the package_release target)
option(XNOTE_DEV_PACKAGE "Build development package only" OFF)
option(XNOTE_PACKAGE "Build global package" OFF)
option(XNOTE_STABLE_RELEASE "Channel as stable release" OFF)
option(XNOTE_PORTABLE "Linux: static libstdc++ and libgcc (scripts/portable.sh)" OFF)
option(BUILD_TESTS "Build unit tests" OFF)
option(BUILD_BENCH "Build the search benchmark (xnote_bench, never run by ctest)" OFF)

if(NOT XNOTE_PACKAGE_BIN AND NOT XNOTE_PACKAGE_LIB AND NOT XNOTE_PACKAGE_DEV)
    message(FATAL_ERROR "Nothing to build: enable XNOTE_PACKAGE_BIN, XNOTE_PACKAGE_LIB or XNOTE_PACKAGE_DEV")
endif()

# Target names: the executable keeps the project name, the library gets '_lib' only when both exist
if(XNOTE_PACKAGE_BIN)
    set(TARGET_LIB ${TARGET}_lib)
else()
    set(TARGET_LIB ${TARGET})
endif()
string(REGEX REPLACE "^lib" "" LIB_NAME ${TARGET}) # lib<name>.a, never liblib<name>.a

# Package names: lower case and '-' instead of '_' (Debian / Arch naming), ex: My_Lib -> my-lib, libmy-lib
string(TOLOWER "${TARGET}" PACKAGE_TARGET)
string(REPLACE "_" "-" PACKAGE_TARGET "${PACKAGE_TARGET}")
string(REGEX REPLACE "^lib" "" PACKAGE_LIB_TARGET "${PACKAGE_TARGET}")

# =========================
# Compilateur & Standard
# =========================
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}) # TARGET destination
set(CMAKE_POSITION_INDEPENDENT_CODE ON) # Moderne compilation -fPIE

# =========================
# Requirement
# =========================
set(LIBUTILS_VERSION 5.0.0) # Minimal libutils (its own major only: 5.x, Windows packages mingw64-libutils*)
include(${CMAKE_SOURCE_DIR}/cmake/deps/superbuild/use.cmake) # XNOTE_STATIC_DEPS: before libutils finds OpenSSL
find_package(utils ${LIBUTILS_VERSION} CONFIG REQUIRED) # Check utils dependencies existance
find_package(libx 0.8 CONFIG REQUIRED COMPONENTS app design net security) # Paths, processes, desktop, design tokens, addresses, AES-256-GCM
find_package(PkgConfig REQUIRED)
find_package(Python3 REQUIRED) # Used for the special dependencie
find_program(CCACHE_PROGRAM ccache) # Used for cache during compilation
if (CCACHE_PROGRAM)
    set(CMAKE_CXX_COMPILER_LAUNCHER ${CCACHE_PROGRAM})
    set(CMAKE_C_COMPILER_LAUNCHER ${CCACHE_PROGRAM})
endif()

# =========================
# Warnings
# =========================
add_compile_options(
    -W
    -Wall
    -Wextra
    -Wpedantic
    -Wunused-parameter
    -Wshadow
    -Wuninitialized
)

# =========================
# Sources
# =========================
# Executable only (never in the library)
set(SRC # xstyle: ignore CMAKE-UNREGISTERED (the module sources are listed in cmake/sources/<module>.cmake)
    # Entry
    src/xnote/main.cpp
)

# Windows: icon, version and manifest (UTF-8 code page: arguments and paths with accents) of xnote.exe
if(WIN32)
    enable_language(RC)
    configure_file(${CMAKE_SOURCE_DIR}/packaging/windows/xnote.rc.in ${CMAKE_BINARY_DIR}/xnote.rc @ONLY)
    list(APPEND SRC ${CMAKE_BINARY_DIR}/xnote.rc)
endif()

# Modules (docs/dev/ARCHITECTURE.md): one list per module in cmake/sources/<module>.cmake (SRC_<MODULE>)
set(XNOTE_MODULES
    core
    storage
    crypto
    search
    server
    api
    ui
    window
    tty
    net
    links
    osint
    transfer
    mcp
    migration
    install
    guard
    graph
    notebook
    profiler
    vault
)

# Shared by the executable and the library (the <name>_lib target when both exist): every module, in this order
set(SRC_SHARED "")
foreach(module ${XNOTE_MODULES})
    include(${CMAKE_SOURCE_DIR}/cmake/sources/${module}.cmake)
    string(TOUPPER ${module} MODULE_UPPER)
    list(APPEND SRC_SHARED ${SRC_${MODULE_UPPER}})
endforeach()

# Library: compiled (.a / .so), or INTERFACE when only the headers are shipped (header-only)
if(XNOTE_PACKAGE_LIB)
    if(XNOTE_SHARED_LIB)
        add_library(${TARGET_LIB} SHARED ${SRC_SHARED})
    else()
        add_library(${TARGET_LIB} STATIC ${SRC_SHARED})
    endif()
elseif(NOT XNOTE_PACKAGE_BIN)
    add_library(${TARGET_LIB} INTERFACE)
endif()

# Executable: linked on the library when it exists, else built from the same sources
if(XNOTE_PACKAGE_BIN)
    if(XNOTE_PACKAGE_LIB)
        add_executable(${TARGET} ${SRC})
    else()
        add_executable(${TARGET} ${SRC} ${SRC_SHARED})
    endif()
endif()

# Compiled targets (modes, includes, exception header)
set(COMPILED_TARGETS "")
if(XNOTE_PACKAGE_BIN)
    list(APPEND COMPILED_TARGETS ${TARGET})
endif()
if(XNOTE_PACKAGE_LIB)
    list(APPEND COMPILED_TARGETS ${TARGET_LIB})
endif()

# =========================
# Third-party (vendored)
# =========================
# One static target per file of cmake/deps (xnote::<name>), sources in third_party/<name>
set(XNOTE_DEPS
    sqlite
    yyjson
    httplib
    openssl
    zlib
    blake3
    bcrypt_pbkdf
    pugixml
    md4c
    monocypher
    qrcodegen
    archive
    hpdf
    curl
    lexbor
    tor
)
foreach(dep ${XNOTE_DEPS})
    include(${CMAKE_SOURCE_DIR}/cmake/deps/${dep}.cmake)
endforeach()

# =========================
# Special Targets
# =========================
# In include/<name>/exception: a path of its own once installed (several projects can be installed side by side)
# Set before tests/: the test binary includes the generated header from this folder
set(GENERATED_EXCEPTION_DIR "${CMAKE_SOURCE_DIR}/include/${TARGET}/exception")

if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
if(BUILD_BENCH)
    add_subdirectory(tests/bench)
endif()

file(GLOB_RECURSE EXCEPTION_CONFIG_FILES
    CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/cmake/config/exceptions/*.json"
)
set(GENERATED_EXCEPTION_HEADER
    "${GENERATED_EXCEPTION_DIR}/generated_external_exception_header.hpp"
)
add_custom_command(
    OUTPUT ${GENERATED_EXCEPTION_HEADER}
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/cmake/scripts/generate_exception_header.py
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    DEPENDS ${EXCEPTION_CONFIG_FILES} ${CMAKE_SOURCE_DIR}/cmake/scripts/generate_exception_header.py
    COMMENT "Generating exception header (config changed)"
    VERBATIM
)
add_custom_target(generated_external_exception_header ALL # ALL: also generated for a header-only project
    DEPENDS ${GENERATED_EXCEPTION_HEADER}
)

# =========================
# Release (build Debug, Asan & Optimized)
# =========================
# The nested builds use one job per core: a bare --parallel is an unbounded make -j (killed out of memory on a CI runner)
cmake_host_system_information(RESULT RELEASE_JOBS QUERY NUMBER_OF_LOGICAL_CORES)
# Asan: not with MinGW (Windows packages mingw64-*, built with the MinGW toolchain)
set(RELEASE_ASAN_COMMANDS "")
set(INSTALL_ASAN_COMMANDS "")
set(PACKAGE_ASAN_COMMANDS "")
if(NOT WIN32)
    list(APPEND RELEASE_ASAN_COMMANDS
        COMMAND ${CMAKE_COMMAND} -S ${CMAKE_SOURCE_DIR} -B ${CMAKE_BINARY_DIR} -DCMAKE_BUILD_TYPE=Asan
        COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --parallel ${RELEASE_JOBS}
    )
    list(APPEND INSTALL_ASAN_COMMANDS
        COMMAND ${CMAKE_COMMAND} -S ${CMAKE_SOURCE_DIR} -B ${CMAKE_BINARY_DIR} -DCMAKE_BUILD_TYPE=Asan
        COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target install --parallel ${RELEASE_JOBS}
    )
    list(APPEND PACKAGE_ASAN_COMMANDS
        COMMAND ${CMAKE_COMMAND} -S ${CMAKE_SOURCE_DIR} -B ${CMAKE_BINARY_DIR} -DCMAKE_BUILD_TYPE=Asan -DXNOTE_DEV_PACKAGE=OFF -DXNOTE_PACKAGE=OFF
        COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target package --parallel ${RELEASE_JOBS}
    )
endif()

add_custom_target(release
    COMMAND ${CMAKE_COMMAND} -S ${CMAKE_SOURCE_DIR} -B ${CMAKE_BINARY_DIR} -DCMAKE_BUILD_TYPE=Debug
    COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --parallel ${RELEASE_JOBS}
    ${RELEASE_ASAN_COMMANDS}
    COMMAND ${CMAKE_COMMAND} -S ${CMAKE_SOURCE_DIR} -B ${CMAKE_BINARY_DIR} -DCMAKE_BUILD_TYPE=Optimized
    COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --parallel ${RELEASE_JOBS}
    COMMENT "Building the debug versions Debug & Asan (lib${LIB_NAME}_debug.a, lib${LIB_NAME}_asan.a) and the Optimized one (lib${LIB_NAME}.a; the executable at the root is the last one built), no Asan with MinGW"
    VERBATIM
)
add_custom_target(install_release
    COMMAND ${CMAKE_COMMAND} -S ${CMAKE_SOURCE_DIR} -B ${CMAKE_BINARY_DIR} -DCMAKE_BUILD_TYPE=Debug
    COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target install --parallel ${RELEASE_JOBS}
    ${INSTALL_ASAN_COMMANDS}
    COMMAND ${CMAKE_COMMAND} -S ${CMAKE_SOURCE_DIR} -B ${CMAKE_BINARY_DIR} -DCMAKE_BUILD_TYPE=Optimized
    COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target install --parallel ${RELEASE_JOBS}
    COMMENT "Installing the debug versions Debug & Asan and the Optimized one (the executable: Optimized only, same path), no Asan with MinGW"
    VERBATIM
)

# Packages: one build per variant (-db, -as, -op: executable and/or library), then the headers (-dev*) and the global one
set(PACKAGE_VARIANT_COMMANDS "")
set(PACKAGE_DEV_COMMANDS "")
if(COMPILED_TARGETS)
    list(APPEND PACKAGE_VARIANT_COMMANDS
        COMMAND ${CMAKE_COMMAND} -S ${CMAKE_SOURCE_DIR} -B ${CMAKE_BINARY_DIR} -DCMAKE_BUILD_TYPE=Debug -DXNOTE_DEV_PACKAGE=OFF -DXNOTE_PACKAGE=OFF
        COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target package --parallel ${RELEASE_JOBS}
        ${PACKAGE_ASAN_COMMANDS}
        COMMAND ${CMAKE_COMMAND} -S ${CMAKE_SOURCE_DIR} -B ${CMAKE_BINARY_DIR} -DCMAKE_BUILD_TYPE=Optimized -DXNOTE_DEV_PACKAGE=OFF -DXNOTE_PACKAGE=OFF
        COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target package --parallel ${RELEASE_JOBS}
    )
endif()
if(XNOTE_PACKAGE_DEV)
    list(APPEND PACKAGE_DEV_COMMANDS
        COMMAND ${CMAKE_COMMAND} -S ${CMAKE_SOURCE_DIR} -B ${CMAKE_BINARY_DIR} -DCMAKE_BUILD_TYPE=Optimized -DXNOTE_DEV_PACKAGE=ON -DXNOTE_PACKAGE=OFF
        COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target package --parallel ${RELEASE_JOBS}
    )
endif()

add_custom_target(package_release
    ${PACKAGE_VARIANT_COMMANDS}
    ${PACKAGE_DEV_COMMANDS}
    COMMAND ${CMAKE_COMMAND} -S ${CMAKE_SOURCE_DIR} -B ${CMAKE_BINARY_DIR} -DCMAKE_BUILD_TYPE=Optimized -DXNOTE_DEV_PACKAGE=OFF -DXNOTE_PACKAGE=ON
    COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target package --parallel ${RELEASE_JOBS}
    COMMENT "Building the packages: the variants -db, -as, -op (executable and/or library), the headers -dev* and the global one, mingw64-* without Asan with the MinGW toolchain"
    VERBATIM
)

# =========================
# Dependencies
# =========================
foreach(target ${COMPILED_TARGETS})
    target_include_directories(${target} PRIVATE ${GENERATED_EXCEPTION_DIR})
    add_dependencies(${target} generated_external_exception_header)
    target_link_libraries(${target} PRIVATE x::app x::design x::net x::security)
    target_compile_definitions(${target} PRIVATE XNOTE_VERSION="${PROJECT_VERSION}") # --version, --licenses, GET /session
    foreach(dep ${XNOTE_DEPS})
        target_link_libraries(${target} PRIVATE xnote::${dep})
    endforeach()
    if(WIN32)
        target_link_libraries(${target} PRIVATE iphlpapi) # addresses of the server mode
    endif()
endforeach()
if(XNOTE_PACKAGE_LIB)
    target_link_libraries(${TARGET_LIB} PUBLIC utils::utils) # The users of the library need libutils too
endif()
if(XNOTE_PACKAGE_BIN)
    if(XNOTE_PACKAGE_LIB)
        target_link_libraries(${TARGET} PRIVATE ${TARGET_LIB})
    else()
        target_link_libraries(${TARGET} PRIVATE utils::utils)
    endif()
    if(WIN32 AND NOT XNOTE_SHARED_LIB)
        target_link_options(${TARGET} PRIVATE -static-libgcc -static-libstdc++ -static) # standalone .exe (no MinGW runtime dll)
    endif()
    if(UNIX AND XNOTE_PORTABLE)
        target_link_options(${TARGET} PRIVATE -static-libgcc -static-libstdc++) # only the glibc of the system is left
    endif()
endif()
if(TARGET ${TARGET_LIB} AND NOT XNOTE_PACKAGE_LIB)
    target_link_libraries(${TARGET_LIB} INTERFACE utils::utils) # header-only
endif()

# =========================
# Includes
# =========================
if(XNOTE_PACKAGE_BIN)
    target_include_directories(${TARGET} PRIVATE include)
endif()
if(TARGET ${TARGET_LIB})
    if(XNOTE_PACKAGE_LIB)
        set(INCLUDE_SCOPE PUBLIC)
    else()
        set(INCLUDE_SCOPE INTERFACE)
    endif()
    target_include_directories(${TARGET_LIB} ${INCLUDE_SCOPE}
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    )
endif()

# =========================
# Modes
# =========================
if(XNOTE_PACKAGE_LIB)
    set_target_properties(${TARGET_LIB} PROPERTIES
        OUTPUT_NAME "${LIB_NAME}$<$<CONFIG:Debug>:_debug>$<$<CONFIG:Asan>:_asan>"
        EXPORT_NAME ${TARGET} # find_package(xnote): xnote::xnote
    )
endif()

foreach(target ${COMPILED_TARGETS})
    if(WIN32)
        # MinGW: no AddressSanitizer (Asan = Debug), no PLT (not ELF)
        target_compile_options(${target} PRIVATE
            $<$<CONFIG:Debug,Asan>:-g -ggdb3>
            $<$<CONFIG:Optimized>:-O3 -ffast-math -funroll-loops -pipe -DNDEBUG>
        )
    else()
        # No -march=native: the executable and the library are distributed (packages)
        target_compile_options(${target} PRIVATE
            $<$<CONFIG:Debug>:-g -ggdb3>
            $<$<CONFIG:Asan>:-fsanitize=address -fno-omit-frame-pointer -g -ggdb3>
            $<$<CONFIG:Optimized>:-O3 -ffast-math -funroll-loops -fno-plt -pipe -DNDEBUG>
        )
        target_link_options(${target} PRIVATE
            $<$<CONFIG:Asan>:-fsanitize=address>
        )
    endif()
endforeach()

# =========================
# Installation
# =========================
if(NOT XNOTE_PACKAGE)
include(GNUInstallDirs) # load variable used for installation
include(CMakePackageConfigHelpers)

# Executable (component bin): Optimized only, same path for every variant (packages in conflict)
if(XNOTE_PACKAGE_BIN)
    if(XNOTE_PAYLOAD AND NOT EXISTS "${XNOTE_PAYLOAD}")
        message(FATAL_ERROR "XNOTE_PAYLOAD '${XNOTE_PAYLOAD}' does not exist")
    endif()
    if(XNOTE_PAYLOAD AND NOT WIN32)
        # Linux: both binaries in <prefix>/lib/xnote (the wizard looks there), bin/xnote is a link to the real one
        install(TARGETS ${TARGET}
            RUNTIME DESTINATION ${CMAKE_INSTALL_LIBDIR}/xnote COMPONENT bin
        )
        install(PROGRAMS "${XNOTE_PAYLOAD}"
            DESTINATION ${CMAKE_INSTALL_LIBDIR}/xnote
            RENAME xnote.exe
            COMPONENT bin
        )
        # The wizard copies xnote.exe to the other system: the loader of its WebView2 window goes with it (same folder, found by Targets::payload)
        include(${CMAKE_SOURCE_DIR}/cmake/package/webview2_loader.cmake)
        install(FILES "${XNOTE_WEBVIEW2_LOADER_FILE}" DESTINATION ${CMAKE_INSTALL_LIBDIR}/xnote COMPONENT bin)
        install(CODE "
            file(MAKE_DIRECTORY \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}\")
            file(CREATE_LINK \"../${CMAKE_INSTALL_LIBDIR}/xnote/xnote\" \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}/xnote\" SYMBOLIC)
        " COMPONENT bin)
    else()
        install(TARGETS ${TARGET}
            RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT bin
        )
        if(WIN32 AND XNOTE_PAYLOAD) # the WebView2 window of xnote.exe: its loader in the same folder
            include(${CMAKE_SOURCE_DIR}/cmake/package/webview2_loader.cmake)
            install(FILES "${XNOTE_WEBVIEW2_LOADER_FILE}" DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT bin)
        endif()
        if(XNOTE_PAYLOAD) # Windows: the Linux binary in <bin>/payload/xnote
            install(PROGRAMS "${XNOTE_PAYLOAD}"
                DESTINATION ${CMAKE_INSTALL_BINDIR}/payload
                RENAME xnote
                COMPONENT bin
            )
        endif()
    endif()

    # licenses: the code compiled in and the c2dmp grant (THIRD_PARTY_NOTICES.md)
    install(
        FILES ${CMAKE_SOURCE_DIR}/LICENSE ${CMAKE_SOURCE_DIR}/THIRD_PARTY_NOTICES.md
        DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/${TARGET}
        COMPONENT bin
    )
endif()

# Library (component lib) and its export (component headers: find_package(xnote CONFIG REQUIRED))
if(TARGET ${TARGET_LIB})
    install(TARGETS ${TARGET_LIB}
        EXPORT ${TARGET}Targets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT lib
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT lib
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT lib
        INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    )
endif()

if(XNOTE_PACKAGE_DEV)
    # license
    install(
        FILES ${CMAKE_SOURCE_DIR}/LICENSE
        DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/${TARGET}
        COMPONENT headers
    )

    # header
    install(DIRECTORY include/
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        COMPONENT headers
        PATTERN "*.in" EXCLUDE
    )

    # CMake setup for find_package(xnote CONFIG REQUIRED): only with a library target to export
    if(TARGET ${TARGET_LIB})
        set(CONFIG_INSTALL_DIR
            ${CMAKE_INSTALL_LIBDIR}/cmake/${TARGET}
        )

        install(EXPORT ${TARGET}Targets
            FILE ${TARGET}Targets.cmake
            NAMESPACE ${TARGET}::
            DESTINATION ${CONFIG_INSTALL_DIR}
        )

        # Not SECURE!!!!!!!!!! Depends on the 'CMakeFiles/Export' path (one config file per variant: -dev-db, -dev-as, -dev-op)
        # Fuck EXPORT, Fuck Export/<hash>/, Fuck!!!!!!
        set(EXPORT_PATH "CMakeFiles/Export")
        if(XNOTE_DEV_PACKAGE)
            # main-headers
            file(GLOB_RECURSE XNOTE_EXPORT_FILES "${CMAKE_BINARY_DIR}/${EXPORT_PATH}/*/${TARGET}Targets.cmake")
            install(
                FILES ${XNOTE_EXPORT_FILES}
                DESTINATION ${CONFIG_INSTALL_DIR}
                COMPONENT headers
            )

            # sub-headers (compiled library only: an INTERFACE library has no per-config file)
            if(XNOTE_PACKAGE_LIB)
                file(GLOB_RECURSE XNOTE_EXPORT_FILES "${CMAKE_BINARY_DIR}/${EXPORT_PATH}/*/${TARGET}Targets-debug.cmake")
                install(
                    FILES ${XNOTE_EXPORT_FILES}
                    DESTINATION ${CONFIG_INSTALL_DIR}
                    COMPONENT headers-db
                )
                file(GLOB_RECURSE XNOTE_EXPORT_FILES "${CMAKE_BINARY_DIR}/${EXPORT_PATH}/*/${TARGET}Targets-asan.cmake")
                install(
                    FILES ${XNOTE_EXPORT_FILES}
                    DESTINATION ${CONFIG_INSTALL_DIR}
                    COMPONENT headers-as
                )
                file(GLOB_RECURSE XNOTE_EXPORT_FILES
                    "${CMAKE_BINARY_DIR}/${EXPORT_PATH}/*/${TARGET}Targets-optimized.cmake"
                    "${CMAKE_BINARY_DIR}/${EXPORT_PATH}/*/${TARGET}Targets-noconfig.cmake" # No config select optimized by default
                )
                install(
                    FILES ${XNOTE_EXPORT_FILES}
                    DESTINATION ${CONFIG_INSTALL_DIR}
                    COMPONENT headers-op
                )
            endif()
        endif()

        configure_package_config_file(
            ${CMAKE_SOURCE_DIR}/cmake/package/Config.cmake.in
            ${CMAKE_CURRENT_BINARY_DIR}/${TARGET}Config.cmake
            INSTALL_DESTINATION ${CONFIG_INSTALL_DIR}
        )

        write_basic_package_version_file(
            ${CMAKE_CURRENT_BINARY_DIR}/${TARGET}ConfigVersion.cmake
            VERSION ${PROJECT_VERSION}
            COMPATIBILITY SameMajorVersion
        )

        install(
            FILES
                ${CMAKE_CURRENT_BINARY_DIR}/${TARGET}Config.cmake
                ${CMAKE_CURRENT_BINARY_DIR}/${TARGET}ConfigVersion.cmake
            DESTINATION ${CONFIG_INSTALL_DIR}
            COMPONENT headers
        )
    endif()
endif()

endif()
# =========================
# Utils
# =========================
add_custom_target(get_unregistered_files
    COMMAND bash ${CMAKE_SOURCE_DIR}/cmake/scripts/check_files.sh unregistered ${SRC} ${SRC_SHARED}
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

# =========================
# Package Building
# =========================
set(CPACK_PACKAGE_VENDOR "TsukiNi22")
set(CPACK_PACKAGE_CONTACT "contact@tsukini.studio")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/LICENSE")

set(CPACK_GENERATOR "RPM;DEB")
set(CPACK_PROJECT_CONFIG_FILE "${CMAKE_SOURCE_DIR}/cmake/package/CPackProjectConfig.cmake") # install prefix per generator

# Arch Linux (pacman): CPack External generator, one .pkg.tar.zst per component written by cmake/package/CPackArch.cmake
find_program(BSDTAR_PROGRAM bsdtar)
if(NOT WIN32 AND BSDTAR_PROGRAM)
    list(APPEND CPACK_GENERATOR "External")
    set(CPACK_EXTERNAL_ENABLE_STAGING ON)
    set(CPACK_EXTERNAL_PACKAGE_SCRIPT "${CMAKE_SOURCE_DIR}/cmake/package/CPackArch.cmake")
elseif(NOT WIN32)
    message(STATUS "Arch packages skipped: bsdtar (libarchive) not found")
endif()

# Windows (cross compiled): mingw64-*, installed in the MinGW sysroot (found by the MinGW toolchain)
if(WIN32)
    set(PACKAGE_PREFIX "mingw64-")
    set(CPACK_XNOTE_RPM_PREFIX "/usr/x86_64-w64-mingw32/sys-root/mingw") # Fedora (mingw64-filesystem)
    set(CPACK_XNOTE_DEB_PREFIX "/usr/x86_64-w64-mingw32") # Debian / Ubuntu (mingw-w64)
    set(CPACK_RPM_PACKAGE_ARCHITECTURE "noarch") # Windows binaries: no host architecture
    set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "all")
    set(CPACK_RPM_PACKAGE_AUTOREQPROV OFF)
    set(CPACK_RPM_SPEC_MORE_DEFINE "%define __os_install_post %{nil}\n%define debug_package %{nil}\n%define _binaries_in_noarch_packages_terminate_build 0") # the Linux xnote of the wizard payload is in the noarch package # no host strip / debuginfo
    set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
        /usr/x86_64-w64-mingw32
        /usr/x86_64-w64-mingw32/sys-root
        /usr/x86_64-w64-mingw32/sys-root/mingw
        /usr/x86_64-w64-mingw32/sys-root/mingw/bin
        /usr/x86_64-w64-mingw32/sys-root/mingw/include
        /usr/x86_64-w64-mingw32/sys-root/mingw/lib
        /usr/x86_64-w64-mingw32/sys-root/mingw/lib/cmake
        /usr/x86_64-w64-mingw32/sys-root/mingw/share
        /usr/x86_64-w64-mingw32/sys-root/mingw/share/licenses
    )
    set(LIBUTILS_PACKAGE "mingw64-libutils")
    set(SYSTEM_DEPENDS "") # no Debian package of the MinGW OpenSSL
    set(DEB_RUNTIME_DEPENDS "")
    if(XNOTE_STATIC_DEPS) # CI_WEB_READY: OpenSSL and zlib are linked in
        set(RPM_SYSTEM_REQUIRES "")
    else()
        set(RPM_SYSTEM_REQUIRES ", mingw64-openssl") # dll of the sysroot needed by libutils
    endif()
else()
    set(PACKAGE_PREFIX "")
    set(LIBUTILS_PACKAGE "libutils")
    set(SYSTEM_DEPENDS "")
    # Shared libraries of a linked binary (executable, .so): found by the RPM auto requires, listed by hand for
    # Debian (no dpkg-shlibdeps on the build image). Update it with the libraries linked (readelf -d <binary>)
    set(DEB_RUNTIME_DEPENDS "libc6, libgcc-s1, libstdc++6, libssl3")
    set(RPM_SYSTEM_REQUIRES "") # found by the RPM auto requires (openssl-libs)
    set(ARCH_RUNTIME_DEPENDS "openssl") # shared libraries of OpenSSL used by libutils
    if(XNOTE_STATIC_DEPS) # CI_WEB_READY: OpenSSL and zlib are linked in, only the system libraries stay
        set(DEB_RUNTIME_DEPENDS "libc6, libgcc-s1, libstdc++6")
        set(ARCH_RUNTIME_DEPENDS "")
    endif()
endif()

# Package bases: the executable <name>, the library lib<name>, the headers with the library (else with the executable)
set(PACKAGE_BIN "${PACKAGE_PREFIX}${PACKAGE_TARGET}")
set(PACKAGE_LIB "${PACKAGE_PREFIX}lib${PACKAGE_LIB_TARGET}")
if(XNOTE_PACKAGE_BIN)
    set(PACKAGE_BASE "${PACKAGE_BIN}")
else()
    set(PACKAGE_BASE "${PACKAGE_LIB}")
endif()
if(XNOTE_PACKAGE_LIB)
    set(PACKAGE_DEV "${PACKAGE_LIB}-dev")
else()
    set(PACKAGE_DEV "${PACKAGE_BASE}-dev")
endif()

# Setup the channel name
if(XNOTE_STABLE_RELEASE)
    set(CHANNEL "")
    set(MIRROR_CHANNEL "-pre")
else()
    set(CHANNEL "-pre")
    set(MIRROR_CHANNEL "")
endif()

# Edit release value (run count)
if(XNOTE_STABLE_RELEASE)
    # A stable version should never have to be rebuild and should always be removed or marked as depreacted
    set(CPACK_RPM_PACKAGE_RELEASE "1")
    set(CPACK_DEBIAN_PACKAGE_RELEASE "1")
    set(CPACK_ARCH_PACKAGE_RELEASE "1")
elseif(DEFINED PACKAGE_RELEASE)
    set(CPACK_RPM_PACKAGE_RELEASE "${PACKAGE_RELEASE}")
    set(CPACK_DEBIAN_PACKAGE_RELEASE "${PACKAGE_RELEASE}")
    set(CPACK_ARCH_PACKAGE_RELEASE "${PACKAGE_RELEASE}")
else() # 0 is impossible for github.run_number
    set(CPACK_RPM_PACKAGE_RELEASE "0")
    set(CPACK_DEBIAN_PACKAGE_RELEASE "0")
    set(CPACK_ARCH_PACKAGE_RELEASE "0")
endif()

# Arch: libutils is packaged for Arch since v4.2.0
if(LIBUTILS_VERSION VERSION_LESS 4.2.0)
    set(ARCH_LIBUTILS_VERSION 4.2.0)
else()
    set(ARCH_LIBUTILS_VERSION ${LIBUTILS_VERSION})
endif()

# Version constraint of the packages of the same build: exact for a pre-release, minimal for a stable one
if(XNOTE_STABLE_RELEASE)
    set(RPM_SAME_VERSION ">= ${PROJECT_VERSION}")
    set(DEB_SAME_VERSION "(>= ${PROJECT_VERSION})")
    set(ARCH_SAME_VERSION ">=${PROJECT_VERSION}")
else()
    set(RPM_SAME_VERSION "= ${PROJECT_VERSION}-${CPACK_RPM_PACKAGE_RELEASE}")
    set(DEB_SAME_VERSION "(= ${PROJECT_VERSION}-${CPACK_DEBIAN_PACKAGE_RELEASE})")
    set(ARCH_SAME_VERSION "=${PROJECT_VERSION}-${CPACK_ARCH_PACKAGE_RELEASE}")
endif()

# Conflict between the stable & unstable channels of a package (the stable one obsoletes the -pre one)
macro(package_channel_conflict COMPONENT NAME)
    # COMPONENT: "" for the main package, else the component in upper case (LIB, HEADERS-DB...)
    if("${COMPONENT}" STREQUAL "")
        set(RPM_KEY "CPACK_RPM_PACKAGE")
        set(DEB_KEY "CPACK_DEBIAN_PACKAGE")
        set(ARCH_KEY "CPACK_ARCH_PACKAGE")
    else()
        set(RPM_KEY "CPACK_RPM_${COMPONENT}_PACKAGE")
        set(DEB_KEY "CPACK_DEBIAN_${COMPONENT}_PACKAGE")
        set(ARCH_KEY "CPACK_ARCH_${COMPONENT}_PACKAGE")
    endif()
    if(XNOTE_STABLE_RELEASE)
        # If a recent stable version exist the <package>-pre installation will result in the stable version
        set(${RPM_KEY}_OBSOLETES "${NAME}${MIRROR_CHANNEL} <= ${PROJECT_VERSION}")
        set(${DEB_KEY}_REPLACES "${NAME}${MIRROR_CHANNEL} (<= ${PROJECT_VERSION})")
        set(${ARCH_KEY}_REPLACES "${NAME}${MIRROR_CHANNEL}<=${PROJECT_VERSION}")
    endif()
    set(${RPM_KEY}_CONFLICTS "${NAME}${MIRROR_CHANNEL}")
    set(${DEB_KEY}_BREAKS "${NAME}${MIRROR_CHANNEL}")
    set(${DEB_KEY}_CONFLICTS "${NAME}${MIRROR_CHANNEL}")
    set(${ARCH_KEY}_CONFLICTS "${NAME}${MIRROR_CHANNEL}")
endmacro()

# Separate the executable, the library & the headers
set(CPACK_RPM_COMPONENT_INSTALL ON)
set(CPACK_DEB_COMPONENT_INSTALL ON)
if(XNOTE_PACKAGE)
    # Global package: installs the default packages (Optimized variants and headers)
    set(CPACK_PACKAGE_NAME "${PACKAGE_BASE}${CHANNEL}")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Project xnote (global)")
    set(CPACK_COMPONENTS_ALL "")
    set(CPACK_COMPONENT_INCLUDE_TOPLEVEL_DIRECTORY OFF) # In case~
    package_channel_conflict("" "${PACKAGE_BASE}")

    set(RPM_REQUIRES "")
    set(DEB_DEPENDS "")
    set(CPACK_ARCH_PACKAGE_DEPENDS "")
    if(XNOTE_PACKAGE_BIN)
        list(APPEND RPM_REQUIRES "${PACKAGE_BIN}-op${CHANNEL} ${RPM_SAME_VERSION}")
        list(APPEND DEB_DEPENDS "${PACKAGE_BIN}-op${CHANNEL} ${DEB_SAME_VERSION}")
        list(APPEND CPACK_ARCH_PACKAGE_DEPENDS "${PACKAGE_BIN}-op${CHANNEL}${ARCH_SAME_VERSION}")
    endif()
    if(XNOTE_PACKAGE_LIB)
        list(APPEND RPM_REQUIRES "${PACKAGE_LIB}-op${CHANNEL} ${RPM_SAME_VERSION}")
        list(APPEND DEB_DEPENDS "${PACKAGE_LIB}-op${CHANNEL} ${DEB_SAME_VERSION}")
        list(APPEND CPACK_ARCH_PACKAGE_DEPENDS "${PACKAGE_LIB}-op${CHANNEL}${ARCH_SAME_VERSION}")
    elseif(XNOTE_PACKAGE_DEV)
        list(APPEND RPM_REQUIRES "${PACKAGE_DEV}${CHANNEL} ${RPM_SAME_VERSION}")
        list(APPEND DEB_DEPENDS "${PACKAGE_DEV}${CHANNEL} ${DEB_SAME_VERSION}")
        list(APPEND CPACK_ARCH_PACKAGE_DEPENDS "${PACKAGE_DEV}${CHANNEL}${ARCH_SAME_VERSION}")
    endif()
    list(JOIN RPM_REQUIRES ", " CPACK_RPM_PACKAGE_REQUIRES)
    list(JOIN DEB_DEPENDS ", " CPACK_DEBIAN_PACKAGE_DEPENDS)
elseif(XNOTE_DEV_PACKAGE)
    # Headers + CMake config (-dev), and the CMake config of each variant (-dev-db, -dev-as, -dev-op)
    set(CPACK_PACKAGE_NAME "${PACKAGE_DEV}${CHANNEL}")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Project xnote (headers/cmake)")
    set(CPACK_COMPONENTS_ALL headers)
    set(CPACK_RPM_HEADERS_PACKAGE_NAME "${CPACK_PACKAGE_NAME}")
    set(CPACK_DEBIAN_HEADERS_PACKAGE_NAME "${CPACK_PACKAGE_NAME}")
    package_channel_conflict("" "${PACKAGE_DEV}")
    set(CPACK_RPM_PACKAGE_REQUIRES "${LIBUTILS_PACKAGE}-dev >= ${LIBUTILS_VERSION}") # public headers include <utils/utils.hpp>
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "${LIBUTILS_PACKAGE}-dev (>= ${LIBUTILS_VERSION})")
    set(CPACK_ARCH_PACKAGE_DEPENDS "${LIBUTILS_PACKAGE}-dev>=${ARCH_LIBUTILS_VERSION}")

    if(XNOTE_PACKAGE_LIB)
        if(WIN32)
            set(DEV_VARIANTS db op) # no Asan with MinGW
        else()
            set(DEV_VARIANTS db as op)
        endif()
        foreach(variant ${DEV_VARIANTS})
            string(TOUPPER "${variant}" VARIANT_UPPER)
            list(APPEND CPACK_COMPONENTS_ALL headers-${variant})
            set(CPACK_RPM_HEADERS-${VARIANT_UPPER}_PACKAGE_NAME "${PACKAGE_DEV}-${variant}${CHANNEL}")
            set(CPACK_DEBIAN_HEADERS-${VARIANT_UPPER}_PACKAGE_NAME "${PACKAGE_DEV}-${variant}${CHANNEL}")
            set(CPACK_RPM_HEADERS-${VARIANT_UPPER}_PACKAGE_REQUIRES "${LIBUTILS_PACKAGE}-${variant} >= ${LIBUTILS_VERSION}") # the variant links libutils of the same variant
            set(CPACK_DEBIAN_HEADERS-${VARIANT_UPPER}_PACKAGE_DEPENDS "${LIBUTILS_PACKAGE}-${variant} (>= ${LIBUTILS_VERSION})")
            set(CPACK_ARCH_HEADERS-${VARIANT_UPPER}_PACKAGE_NAME "${PACKAGE_DEV}-${variant}${CHANNEL}")
            set(CPACK_ARCH_HEADERS-${VARIANT_UPPER}_PACKAGE_DEPENDS "${LIBUTILS_PACKAGE}-${variant}>=${ARCH_LIBUTILS_VERSION}")
            package_channel_conflict("HEADERS-${VARIANT_UPPER}" "${PACKAGE_DEV}-${variant}")
        endforeach()
    endif()
else()
    # One variant of the executable and/or the library: -db (Debug), -as (Asan), -op (Optimized, default)
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        set(VARIANT "db")
        set(VARIANT_SUMMARY "debug")
    elseif(CMAKE_BUILD_TYPE STREQUAL "Asan")
        set(VARIANT "as")
        set(VARIANT_SUMMARY "asan")
    else()
        set(VARIANT "op")
        set(VARIANT_SUMMARY "optimized")
    endif()
    set(CPACK_PACKAGE_NAME "${PACKAGE_BASE}-${VARIANT}${CHANNEL}") # file name base: <base>-<variant>-<version>-<system>-<component>
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Project xnote (${VARIANT_SUMMARY})")
    set(CPACK_COMPONENTS_ALL "")

    # Executable: a single /usr/bin/xnote -> the variants conflict with each other (one installed at a time)
    if(XNOTE_PACKAGE_BIN)
        list(APPEND CPACK_COMPONENTS_ALL bin)
        set(CPACK_RPM_BIN_PACKAGE_NAME "${PACKAGE_BIN}-${VARIANT}${CHANNEL}")
        set(CPACK_DEBIAN_BIN_PACKAGE_NAME "${PACKAGE_BIN}-${VARIANT}${CHANNEL}")
        set(CPACK_ARCH_BIN_PACKAGE_NAME "${PACKAGE_BIN}-${VARIANT}${CHANNEL}")
        set(BIN_CONFLICTS "")
        foreach(other db as op)
            foreach(other_channel "" "-pre")
                if(NOT "${other}${other_channel}" STREQUAL "${VARIANT}${CHANNEL}")
                    list(APPEND BIN_CONFLICTS "${PACKAGE_BIN}-${other}${other_channel}")
                endif()
            endforeach()
        endforeach()
        set(CPACK_ARCH_BIN_PACKAGE_CONFLICTS ${BIN_CONFLICTS}) # list
        set(CPACK_ARCH_BIN_PACKAGE_DEPENDS "${ARCH_RUNTIME_DEPENDS}") # shared libraries of OpenSSL used by libutils (none with the static deps)
        list(JOIN BIN_CONFLICTS ", " BIN_CONFLICTS)
        if(XNOTE_STABLE_RELEASE)
            set(CPACK_RPM_BIN_PACKAGE_OBSOLETES "${PACKAGE_BIN}-${VARIANT}${MIRROR_CHANNEL} <= ${PROJECT_VERSION}")
            set(CPACK_DEBIAN_BIN_PACKAGE_REPLACES "${PACKAGE_BIN}-${VARIANT}${MIRROR_CHANNEL} (<= ${PROJECT_VERSION})")
            set(CPACK_ARCH_BIN_PACKAGE_REPLACES "${PACKAGE_BIN}-${VARIANT}${MIRROR_CHANNEL}<=${PROJECT_VERSION}")
        endif()
        set(CPACK_RPM_BIN_PACKAGE_CONFLICTS "${BIN_CONFLICTS}")
        set(CPACK_DEBIAN_BIN_PACKAGE_BREAKS "${BIN_CONFLICTS}")
        set(CPACK_DEBIAN_BIN_PACKAGE_CONFLICTS "${BIN_CONFLICTS}")
        if(DEB_RUNTIME_DEPENDS)
            set(CPACK_DEBIAN_BIN_PACKAGE_DEPENDS "${DEB_RUNTIME_DEPENDS}")
        endif()
        if(WIN32)
            set(CPACK_RPM_BIN_PACKAGE_REQUIRES "mingw64-openssl") # dll of the sysroot needed by libutils
        endif()
        if(VARIANT STREQUAL "db" AND NOT WIN32)
            set(CPACK_RPM_BIN_PACKAGE_SUGGESTS "gdb") # Suggests the installation of gdb along side the debug version
            set(CPACK_DEBIAN_BIN_PACKAGE_SUGGESTS "gdb")
            set(CPACK_ARCH_BIN_PACKAGE_OPTDEPENDS "gdb: debugging")
        endif()
    endif()

    # Library: lib<name>.a, lib<name>_debug.a, lib<name>_asan.a (installed side by side)
    if(XNOTE_PACKAGE_LIB)
        list(APPEND CPACK_COMPONENTS_ALL lib)
        set(CPACK_RPM_LIB_PACKAGE_NAME "${PACKAGE_LIB}-${VARIANT}${CHANNEL}")
        set(CPACK_DEBIAN_LIB_PACKAGE_NAME "${PACKAGE_LIB}-${VARIANT}${CHANNEL}")
        set(CPACK_ARCH_LIB_PACKAGE_NAME "${PACKAGE_LIB}-${VARIANT}${CHANNEL}")
        package_channel_conflict("LIB" "${PACKAGE_LIB}-${VARIANT}")
        if(XNOTE_PACKAGE_DEV)
            set(CPACK_RPM_LIB_PACKAGE_REQUIRES "${PACKAGE_DEV}${CHANNEL} ${RPM_SAME_VERSION}, ${PACKAGE_DEV}-${VARIANT}${CHANNEL} ${RPM_SAME_VERSION}, ${LIBUTILS_PACKAGE}-${VARIANT} >= ${LIBUTILS_VERSION}${RPM_SYSTEM_REQUIRES}")
            set(CPACK_DEBIAN_LIB_PACKAGE_DEPENDS "${PACKAGE_DEV}${CHANNEL} ${DEB_SAME_VERSION}, ${PACKAGE_DEV}-${VARIANT}${CHANNEL} ${DEB_SAME_VERSION}, ${LIBUTILS_PACKAGE}-${VARIANT} (>= ${LIBUTILS_VERSION})${SYSTEM_DEPENDS}")
            set(CPACK_ARCH_LIB_PACKAGE_DEPENDS "${PACKAGE_DEV}${CHANNEL}${ARCH_SAME_VERSION}" "${PACKAGE_DEV}-${VARIANT}${CHANNEL}${ARCH_SAME_VERSION}" "${LIBUTILS_PACKAGE}-${VARIANT}>=${ARCH_LIBUTILS_VERSION}")
        else()
            set(CPACK_RPM_LIB_PACKAGE_REQUIRES "${LIBUTILS_PACKAGE}-${VARIANT} >= ${LIBUTILS_VERSION}${RPM_SYSTEM_REQUIRES}")
            set(CPACK_DEBIAN_LIB_PACKAGE_DEPENDS "${LIBUTILS_PACKAGE}-${VARIANT} (>= ${LIBUTILS_VERSION})${SYSTEM_DEPENDS}")
            set(CPACK_ARCH_LIB_PACKAGE_DEPENDS "${LIBUTILS_PACKAGE}-${VARIANT}>=${ARCH_LIBUTILS_VERSION}")
        endif()
        if(XNOTE_SHARED_LIB AND DEB_RUNTIME_DEPENDS)
            string(APPEND CPACK_DEBIAN_LIB_PACKAGE_DEPENDS ", ${DEB_RUNTIME_DEPENDS}") # .so: linked like an executable
        endif()
        if(VARIANT STREQUAL "db" AND NOT WIN32)
            set(CPACK_RPM_LIB_PACKAGE_SUGGESTS "gdb")
            set(CPACK_DEBIAN_LIB_PACKAGE_SUGGESTS "gdb")
            set(CPACK_ARCH_LIB_PACKAGE_OPTDEPENDS "gdb: debugging")
        endif()
    endif()
endif()

# Arch (same names, channels and dependencies as the RPM / DEB, read by cmake/package/CPackArch.cmake)
set(CPACK_ARCH_PACKAGE_NAME ${CPACK_PACKAGE_NAME})
set(CPACK_ARCH_PACKAGE_DESCRIPTION "${CPACK_PACKAGE_DESCRIPTION_SUMMARY}")
set(CPACK_ARCH_PACKAGE_URL "https://github.com/TsukiNi22/xnote")
set(CPACK_ARCH_PACKAGE_PACKAGER "${CPACK_PACKAGE_VENDOR} <${CPACK_PACKAGE_CONTACT}>")
set(CPACK_ARCH_PACKAGE_LICENSE "MIT")
set(CPACK_ARCH_PACKAGE_ARCHITECTURE "any") # global package & headers
set(CPACK_ARCH_BIN_PACKAGE_ARCHITECTURE "${CMAKE_SYSTEM_PROCESSOR}")
set(CPACK_ARCH_LIB_PACKAGE_ARCHITECTURE "${CMAKE_SYSTEM_PROCESSOR}")

# RPM
set(CPACK_RPM_PACKAGE_LICENSE "MIT")

# Debian
# dpkg is not on the Fedora build image: without this, CPack leaves the architecture of the DEB empty (not installable)
if(NOT WIN32)
    if(CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
        set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "arm64")
    else()
        set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "amd64")
    endif()
endif()
set(CPACK_DEBIAN_COMPRESSION_TYPE "xz") # gzip: a debug Windows package goes over the 100 MB file limit of the mirror
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "TsukiNi22")
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/TsukiNi22/xnote")

include(CPack)
