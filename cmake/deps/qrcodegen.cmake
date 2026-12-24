# QR Code generator 1.8.0 (third_party/qrcodegen, MIT): the pairing address of the server mode
add_library(xnote_qrcodegen STATIC
    ${CMAKE_SOURCE_DIR}/third_party/qrcodegen/qrcodegen.cpp
)
add_library(xnote::qrcodegen ALIAS xnote_qrcodegen)
target_include_directories(xnote_qrcodegen SYSTEM PUBLIC ${CMAKE_SOURCE_DIR}/third_party/qrcodegen)
target_compile_options(xnote_qrcodegen PRIVATE
    -w # third-party code: no warning
    -g0
    -O2
)
