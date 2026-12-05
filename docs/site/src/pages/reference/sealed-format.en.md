+++
title = "Sealed base format"
summary = "Summary of the sealed base file (format version 1): layout, slots, regions, counter, what a copy reveals."
section = "reference"
order = 4
keywords = "sealed format base.xnote layout slot region argon2id aes-256-gcm hkdf envelope padme counter header check duress threat model"
+++

Full specification: [ARCHITECTURE.md](https://github.com/TsukiNi22/xnote/blob/main/docs/dev/ARCHITECTURE.md) section 4 "Sealed base". Format version 1, integers big endian.

## Layout {#layout}

| Part | Content |
|---|---|
| Magic, version | `XNOTE\0`, `1` |
| Counter | two 16-byte records A and B: `seq`, `failures`, a check |
| Binding part | file id (random), Argon2id salt and parameters, mode, level: written once, authenticated |
| Clear part | `maxFailures` (0 to 50), alias, display name: readable without the passphrase |
| Slots | two 76-byte slots: nonce, AES-256-GCM of the 48-byte slot plain text, tag |
| Header check | 16 bytes of HKDF-SHA-512 over the header: a keyless damage check |
| Regions | two regions: save salt (16) then a chunked envelope of 1 MiB records |

## Keys and sealing {#keys}

- The passphrase goes through Argon2id (RFC 9106, 64 MiB, 3 passes, 4 lanes by default) into the key of a slot. Both slots are always tried, with one derivation.
- A slot holds the 256-bit data key of its region and a flag (`wipe`). Slot `i` opens region `i` only.
- Each save draws a new save salt and seals the region under `HKDF(data key, save salt)`, so the random 96-bit nonces never pile up under one key.
- Slots and regions are bound to the file (magic, version, file id, salt, parameters, mode, level) through their AAD: moved to another file or swapped, they fail their tag.
- A region holds the SQLite image only (`sqlite3_serialize`), padded with Padme to a size that leaks `O(log log N)` bits (1 MiB at least, 12 % overhead at most), at most 1 GiB.
- The header is checked before any key derivation and before the counter: a damaged file never burns a try.

## Counter and destruction {#counter}

The counter is written and flushed before the derivation; a torn write leaves the previous record valid. At the limit both slots are overwritten in place in `base.xnote`, `base.prev` and `base.xnote.tmp`, then the files and the folder are removed. A destroy cut short ends at the next try without a derivation.

## Duress {#duress}

The real base takes slot and region `r` (random). The other slot holds the duress key, with the flag `wipe` or not, and its region is an empty base of the same mode (`decoy` or `wipe`); without duress both are random bytes of the same sizes. See the [user guide](page:lock-and-panic#duress).

## What a copy reveals {#reveals}

Without a passphrase: that it is a sealed xnote base, its mode, level, alias, display name, `maxFailures`, current failure count, the Argon2id parameters and the size of each region (within 12 %). Not whether a duress passphrase exists, which slot is real, the name, the owner, the dates or the records. Two copies taken at different times show which region changed. See [Known limits](page:known-limits#limits).
