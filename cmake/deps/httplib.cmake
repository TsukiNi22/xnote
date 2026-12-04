# cpp-httplib 0.69.0 (third_party/httplib, MIT): HTTP server of the UI and the API, split in httplib.h + httplib.cc
add_library(xnote_httplib STATIC
    ${CMAKE_SOURCE_DIR}/third_party/httplib/httplib.cc
)
add_library(xnote::httplib ALIAS xnote_httplib)
target_include_directories(xnote_httplib SYSTEM PUBLIC ${CMAKE_SOURCE_DIR}/third_party/httplib)
target_compile_options(xnote_httplib PRIVATE
    -w # third-party code: no warning
    -g0
    $<IF:$<CONFIG:Optimized>,-O2,-O1>
)
if(WIN32)
    target_compile_definitions(xnote_httplib PUBLIC
        _WIN32_WINNT=0x0A00 # Windows 10 API, required by cpp-httplib
        WIN32_LEAN_AND_MEAN # no winioctl.h: its _unused member clashes with the libutils macro
        NOMINMAX
    )
    target_link_libraries(xnote_httplib PUBLIC ws2_32)
else()
    find_package(Threads REQUIRED)
    target_link_libraries(xnote_httplib PUBLIC Threads::Threads)
endif()
