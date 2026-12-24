# md4c 0.6.0 (third_party/md4c, MIT): Markdown to HTML of the exports
add_library(xnote_md4c STATIC
    ${CMAKE_SOURCE_DIR}/third_party/md4c/entity.c
    ${CMAKE_SOURCE_DIR}/third_party/md4c/md4c-html.c
    ${CMAKE_SOURCE_DIR}/third_party/md4c/md4c.c
)
add_library(xnote::md4c ALIAS xnote_md4c)
target_include_directories(xnote_md4c SYSTEM PUBLIC ${CMAKE_SOURCE_DIR}/third_party/md4c)
target_compile_options(xnote_md4c PRIVATE
    -w # third-party code: no warning
    -g0
    -O2
)
