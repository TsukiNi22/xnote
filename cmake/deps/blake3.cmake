# BLAKE3 1.8.9 portable C (third_party/blake3, CC0 or Apache-2.0): the Vault hash tab
add_library(xnote_blake3 STATIC
    ${CMAKE_SOURCE_DIR}/third_party/blake3/blake3.c
    ${CMAKE_SOURCE_DIR}/third_party/blake3/blake3_dispatch.c
    ${CMAKE_SOURCE_DIR}/third_party/blake3/blake3_portable.c
)
add_library(xnote::blake3 ALIAS xnote_blake3)
target_include_directories(xnote_blake3 SYSTEM PUBLIC ${CMAKE_SOURCE_DIR}/third_party/blake3)
target_compile_definitions(xnote_blake3 PRIVATE
    BLAKE3_NO_SSE2
    BLAKE3_NO_SSE41
    BLAKE3_NO_AVX2
    BLAKE3_NO_AVX512
    BLAKE3_USE_NEON=0
)
target_compile_options(xnote_blake3 PRIVATE
    -w # third-party code: no warning
    -g0
    -O2
)
