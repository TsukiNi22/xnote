# Static deps prefix, shared by the superbuild (cmake/deps/superbuild) and the app (cmake/deps/<name>.cmake)
#   XNOTE_DEPS_TRIPLET  x86_64-linux-gnu | x86_64-w64-mingw32 (from the toolchain)
#   XNOTE_DEPS_PREFIX   ~/.cache/xnote-deps/<triplet> unless given (-DXNOTE_DEPS_PREFIX=...)
#   XNOTE_DEPS_KEY      hash of the superbuild files, written in <prefix>/xnote-deps.stamp by scripts/deps.sh
# Script mode (cmake -P prefix.cmake) prints the key only: scripts/deps.sh compares it with the stamp

# Key (the files that change what is built)
set(XNOTE_DEPS_KEY_FILES
    CMakeLists.txt
    versions.cmake
    patch-libevent.cmake
)
set(XNOTE_DEPS_HASHES "")
foreach(file ${XNOTE_DEPS_KEY_FILES})
    file(SHA256 ${CMAKE_CURRENT_LIST_DIR}/${file} hash)
    string(APPEND XNOTE_DEPS_HASHES "${hash}")
endforeach()
string(SHA256 XNOTE_DEPS_KEY "${XNOTE_DEPS_HASHES}")

if(CMAKE_SCRIPT_MODE_FILE)
    execute_process(COMMAND ${CMAKE_COMMAND} -E echo "${XNOTE_DEPS_KEY}")
    return()
endif()

# Triplet of the target
if(WIN32)
    set(XNOTE_DEPS_TRIPLET "${CMAKE_SYSTEM_PROCESSOR}-w64-mingw32")
else()
    set(XNOTE_DEPS_TRIPLET "${CMAKE_SYSTEM_PROCESSOR}-linux-gnu")
endif()
string(TOLOWER "${XNOTE_DEPS_TRIPLET}" XNOTE_DEPS_TRIPLET)
string(REPLACE "amd64" "x86_64" XNOTE_DEPS_TRIPLET "${XNOTE_DEPS_TRIPLET}")

# Prefix (one per triplet, built once by scripts/deps.sh)
set(XNOTE_DEPS_PREFIX "$ENV{HOME}/.cache/xnote-deps/${XNOTE_DEPS_TRIPLET}" CACHE PATH "Prefix of the static deps (scripts/deps.sh)")
set(XNOTE_DEPS_STAMP "${XNOTE_DEPS_PREFIX}/xnote-deps.stamp")

# Check the prefix is built and up to date (used by cmake/deps/<name>.cmake when XNOTE_STATIC_DEPS is ON)
function(xnote_deps_check)
    if(NOT EXISTS ${XNOTE_DEPS_STAMP})
        message(FATAL_ERROR "XNOTE_STATIC_DEPS: no static deps in ${XNOTE_DEPS_PREFIX}, run scripts/deps.sh first")
    endif()
    file(READ ${XNOTE_DEPS_STAMP} stamp)
    string(STRIP "${stamp}" stamp)
    if(NOT stamp STREQUAL XNOTE_DEPS_KEY)
        message(FATAL_ERROR "XNOTE_STATIC_DEPS: ${XNOTE_DEPS_PREFIX} is out of date (cmake/deps/superbuild changed), run scripts/deps.sh")
    endif()
endfunction()
