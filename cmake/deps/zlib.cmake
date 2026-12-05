# zlib (Zlib license): gzip of the assets, archives
# Static from the deps prefix with XNOTE_STATIC_DEPS (cmake/deps/superbuild/use.cmake), else the system package
if(XNOTE_STATIC_DEPS)
    if(WIN32)
        set(ZLIB_STATIC_NAME libzs.a) # zlib names its MinGW static library zs
    else()
        set(ZLIB_STATIC_NAME libz.a)
    endif()
    set(ZLIB_STATIC_LIBRARY ${XNOTE_DEPS_PREFIX}/lib/${ZLIB_STATIC_NAME})
    if(NOT EXISTS ${ZLIB_STATIC_LIBRARY})
        message(FATAL_ERROR "XNOTE_STATIC_DEPS: ${ZLIB_STATIC_LIBRARY} not found, run scripts/deps.sh")
    endif()
    add_library(xnote_zlib INTERFACE)
    target_include_directories(xnote_zlib SYSTEM INTERFACE ${XNOTE_DEPS_PREFIX}/include)
    target_link_libraries(xnote_zlib INTERFACE ${ZLIB_STATIC_LIBRARY})
else()
    # System package (zlib-devel / zlib-ng-compat-devel, mingw64-zlib): required with XNOTE_STATIC_DEPS only (the release CI, whose image
    # has it); a build without it still works, nothing of the app includes zlib yet
    find_package(ZLIB 1.2.13 QUIET)
    add_library(xnote_zlib INTERFACE)
    if(ZLIB_FOUND)
        target_link_libraries(xnote_zlib INTERFACE ZLIB::ZLIB)
    else()
        message(STATUS "zlib not found: xnote::zlib is empty (nothing uses it yet)")
    endif()
endif()
add_library(xnote::zlib ALIAS xnote_zlib)
