+++
title = "Vault"
summary = "Secrets of an encrypted base: entries, TOTP codes, generator and audit."
section = "guide"
order = 20
keywords = "vault password totp ssh gpg seed card wifi generator audit reveal coffre mot de passe"
+++

## Entries {#entries}

A Vault base is always encrypted. It holds accounts, TOTP, API keys, documents, SSH and GPG keys, seeds, cards, Wi-Fi networks and notes, each with its checks.

A secret never leaves the server in a list, a read, a write answer or a revision: the page asks for it with **reveal**, only when you show or copy it.

## Codes, strength and audit {#audit}

TOTP codes follow RFC 6238. The audit reports weak and reused passwords, expired entries and the ones due for rotation.

## Generator {#generator}

The server draws passwords, passphrases, tokens, SSH keys with a passphrase (Ed25519, RSA 3072 / 4096, ECDSA P-256) and hash chains (SHA-2, SHA-3, BLAKE2b, BLAKE3).
