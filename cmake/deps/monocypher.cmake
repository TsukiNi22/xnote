# Monocypher 4.0.3 (third_party/monocypher, CC0-1.0 or BSD-2-Clause): X25519, Elligator 2 and XChaCha20-Poly1305 of the server mode
add_library(xnote_monocypher STATIC
    ${CMAKE_SOURCE_DIR}/third_party/monocypher/monocypher.c
)
add_library(xnote::monocypher ALIAS xnote_monocypher)
target_include_directories(xnote_monocypher SYSTEM PUBLIC ${CMAKE_SOURCE_DIR}/third_party/monocypher)
target_compile_options(xnote_monocypher PRIVATE
    -w # third-party code: no warning
    -g0
    -O2
)
