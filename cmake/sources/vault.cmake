# Module vault (xnote::vault): entries, TOTP, secure reveal, generator, strength and reuse
# Sources of the module, from the root (no GLOB); its task adds each new .cpp here
set(SRC_VAULT
    src/xnote/vault/entry/Doc.cpp
    src/xnote/vault/entry/Entry.cpp
    src/xnote/vault/totp/Totp.cpp
    src/xnote/vault/audit/Strength.cpp
    src/xnote/vault/audit/Audit.cpp
    src/xnote/vault/generator/Password.cpp
    src/xnote/vault/generator/Hash.cpp
    src/xnote/vault/generator/Ssh.cpp
)
