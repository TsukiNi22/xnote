+++
title = "Blob format"
summary = "How a file is stored in a base: the folder, the envelope of a sealed base, the per-file keys, random access, Padme padding and the wipes."
section = "reference"
order = 9
keywords = "blob format envelope aead hkdf key dedup hmac padme padding records 1 MiB range random access blobs table wipe overwrite orphan sweep"
+++

The full specification is ARCHITECTURE section 4, "Blobs". This page sums it up.

## Layout {#layout}

Files live in `<base folder>/blobs/<id>`, where the id is 32 hexadecimal characters. A `blobs` table (migration 2) holds one row per file: its size, type and content hash. The first 4096 bytes are sniffed to find the type; the file is limited to 4 GiB.

| Base | File content | Dedup key |
|---|---|---|
| Open | the plain bytes | SHA-256 |
| Sealed | an envelope of the stored bytes | HMAC-SHA-256 under a key derived from the base |

## Sealed envelope {#envelope}

- A stream id of 16 bytes, then records of 1 MiB (the last one holds 0 to 1 MiB; an empty file is one empty record). Each record is authenticated by AES-256-GCM.
- Keys: HKDF-SHA-512 gives a blob root key and a dedup key from the data key of the open region, then one key per file from its id. The decoy region has another data key, so its files never open under the real ones' keys.
- The additional data of each record binds `xnote/blob/v1`, the id, the stream id, the record index and a last-record flag. A renamed, reordered, swapped or truncated record fails its tag, and the answer is cut: nothing unauthenticated is ever sent.
- A download decrypts one record at a time in locked memory. A `Range` opens only the records it covers, so audio and video seek without a full read.
- The upload writes ciphertext as the body arrives; no plain temporary file, never the whole file in RAM.

## Padding {#padding}

A restricted base (level 3) pads every file with Padme, at most 12 % more, with zero bytes inside the envelope. The row keeps the true size; ranges never reach the padding. An encrypted base (level 1) does not pad, so its file size is the plain size plus 28 bytes per MiB.

## Wipes {#wipes}

- Delete on an encrypted or sensitive base overwrites the file once, then removes it.
- At open, files that no row names are swept.
- A `wipe` duress answer renames the folder, creates a new empty one and overwrites and removes the old one in the background.
- A lock or a panic wipes both keys and ends any running download at the next record.
