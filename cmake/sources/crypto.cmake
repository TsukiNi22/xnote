# Module crypto (xnote::crypto): SecureBuffer, AEAD, KDF, envelope, random, hashes, keys, TOTP, hardening
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_CRYPTO
    src/xnote/crypto/SecureMemory.cpp
    src/xnote/crypto/SecureBuffer.cpp
    src/xnote/crypto/Random.cpp
    src/xnote/crypto/Aead.cpp
    src/xnote/crypto/Kdf.cpp
    src/xnote/crypto/Envelope.cpp
    src/xnote/crypto/EnvelopeWriter.cpp
    src/xnote/crypto/EnvelopeReader.cpp
    src/xnote/crypto/Hardening.cpp
)
