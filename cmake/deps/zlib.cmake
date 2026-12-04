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
    find_package(ZLIB 1.2.13 REQUIRED) # zlib-devel / zlib-ng-compat-devel, mingw64-zlib
    add_library(xnote_zlib INTERFACE)
    target_link_libraries(xnote_zlib INTERFACE ZLIB::ZLIB)
endif()
add_library(xnote::zlib ALIAS xnote_zlib)
