# Module crypto (xnote::crypto): SecureBuffer, AEAD, KDF, envelope, random, hashes, keys, TOTP, hardening
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_CRYPTO
    # Memory
    src/xnote/crypto/SecureMemory.cpp
    src/xnote/crypto/SecureBuffer.cpp
    # Primitives
    src/xnote/crypto/Random.cpp
    src/xnote/crypto/Aead.cpp
    src/xnote/crypto/Kdf.cpp
    # Envelope
    src/xnote/crypto/Envelope.cpp
    src/xnote/crypto/EnvelopeWriter.cpp
    src/xnote/crypto/EnvelopeReader.cpp
)

# Platform files: one per system, same functions (page lock, process hardening)
if(WIN32)
    list(APPEND SRC_CRYPTO
        src/xnote/crypto/platform/windows/PageLock.cpp
        src/xnote/crypto/platform/windows/Hardening.cpp
    )
else()
    list(APPEND SRC_CRYPTO
        src/xnote/crypto/platform/linux/PageLock.cpp
        src/xnote/crypto/platform/linux/Hardening.cpp
    )
endif()
