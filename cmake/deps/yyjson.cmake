# yyjson 0.13.0 (third_party/yyjson, MIT): JSON of the API and of the records
add_library(xnote_yyjson STATIC
    ${CMAKE_SOURCE_DIR}/third_party/yyjson/yyjson.c
)
add_library(xnote::yyjson ALIAS xnote_yyjson)
target_include_directories(xnote_yyjson SYSTEM PUBLIC ${CMAKE_SOURCE_DIR}/third_party/yyjson)
target_compile_options(xnote_yyjson PRIVATE
    -w # third-party code: no warning
    -g0
    -O2
)
