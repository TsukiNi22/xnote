# libarchive (BSD-2-Clause) with liblzma (0BSD) and zstd (BSD-3-Clause): zip, 7z and tar containers of the exports
# Static from the deps prefix with XNOTE_STATIC_DEPS (cmake/deps/superbuild/use.cmake), else the system packages
# (libarchive-devel, xz-devel, mingw64-libarchive, mingw64-xz-libs)
add_library(xnote_archive INTERFACE)
add_library(xnote::archive ALIAS xnote_archive)
if(XNOTE_STATIC_DEPS)
    foreach(name archive lzma zstd)
        set(library ${XNOTE_DEPS_PREFIX}/lib/lib${name}.a)
        if(WIN32 AND name STREQUAL "zstd" AND NOT EXISTS ${library})
            set(library ${XNOTE_DEPS_PREFIX}/lib/libzstd_static.a) # zstd suffixes its MSVC-like static name
        endif()
        if(NOT EXISTS ${library})
            message(FATAL_ERROR "XNOTE_STATIC_DEPS: ${library} not found, run scripts/deps.sh")
        endif()
        target_link_libraries(xnote_archive INTERFACE ${library})
    endforeach()
    target_include_directories(xnote_archive SYSTEM INTERFACE ${XNOTE_DEPS_PREFIX}/include)
    target_link_libraries(xnote_archive INTERFACE xnote::zlib OpenSSL::Crypto) # deflate, AES-256 of the zip
    if(WIN32)
        target_compile_definitions(xnote_archive INTERFACE LIBARCHIVE_STATIC LZMA_API_STATIC)
        target_link_libraries(xnote_archive INTERFACE bcrypt)
    endif()
else()
    find_package(LibArchive 3.7.7 REQUIRED)
    find_package(LibLZMA 5.6 REQUIRED) # the 7z files with a password are written by xnote itself
    target_link_libraries(xnote_archive INTERFACE LibArchive::LibArchive LibLZMA::LibLZMA)
endif()
