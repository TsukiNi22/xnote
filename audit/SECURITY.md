# Security review of 1.11.0 (before the final build and test pass)

Read through, targeted at what M6 to M10 added. No build and no run yet: the fuzz tests, the sanitizers and the
measures below run with the final check.

| Surface | Looked at | Result |
| ------- | --------- | ------ |
| Server mode: what a paired device reaches | routes dispatched by the tunnel | install, job launch, the scan of host folders, the MCP server and its token, the SearXNG address were reachable: now 403 `server.local_only` |
| Vault: secrets on read paths | records, revisions, revert, conflicts, search, completion, graph, events | value completion returned masked fields (TOTP seed, hidden note): now refused for entries |
| Server mode: pairing and frames | CPace draft vectors, one try per pairing, replay window | as designed, limits below |
| Outgoing requests | redirects, local addresses, protocols | 5 redirects at most, each checked like the first call; local addresses refused at socket level, `allowLocal` covers the called host only; http(s) only |
| Imported archives | entry names | `container::safeName` on zip, tar and 7z |
| Imported archives: cost | counts, sizes, key derivations | 7z stream count, header size and keys per archive, and the KDBX Argon2 work, are now capped |
| Parsers | import, 7z, URL, base64, sealed frames, text rules | mutation tests `ImportFuzz`, `InputFuzz`, `RequestFuzz` (fixed seeds) |

## Known limits, kept on purpose or still open

The first four are shown on the server screen and by `serve --lan | --tailscale | --bind` before it listens.

- Server mode travels over plain HTTP: an active attacker on the network can serve a changed page and read the code.
  No certificate warning was asked for; use Tailscale on an untrusted network.
- The page computes CPace with its own Elligator2 map over the field of `noble-curves`; `BigInt` is not constant time.
- A host of the network can keep starting pairings: the code is renewed every 5 starts (denial of pairing only).
- A paired device acts as the user: it reads and writes the unlocked bases, changes their settings and network route
  and runs their lookups (OSINT tools) on the computer. Refused: what acts on the computer outside a base, and the
  choice of the SearXNG address (it may be a local one).
- Imports and blobs over 16 MiB are refused through the tunnel; no `Range` requests there.
- Profiler text rules of the user are regular expressions: a pathological one can be slow.
- Record data passes through `std::string` outside the secret fields, which stay in `SecureBuffer`.

## Still to do at the final check

- Every test under Debug and ASan / UBSan, the fuzz tests included.
- Coverage (`coverage`), RAM and speed on the real window (`benchmark`, `tests/bench`).
- The portable build (`scripts/portable.sh`) in its container.
