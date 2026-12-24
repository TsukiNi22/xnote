# Security review of 1.11.0 (before the final build and test pass)

Read through, targeted at what M6 to M10 added. No build and no run yet: the fuzz tests, the sanitizers and the
measures below run with the final check.

| Surface | Looked at | Result |
| ------- | --------- | ------ |
| Server mode: what a paired device reaches | routes dispatched by the tunnel | install, job launch, the scan of host folders, the MCP server and its token, the SearXNG address were reachable: now 403 (install and launch: `server.right_tools` until the right is given) |
| Vault: secrets on read paths | records, revisions, revert, conflicts, search, completion, graph, events | value completion returned masked fields (TOTP seed, hidden note): now refused for entries |
| Server mode: pairing and frames | CPace draft vectors, one try per pairing, replay window | as designed, limits below |
| Outgoing requests | redirects, local addresses, protocols | 5 redirects at most, each checked like the first call; local addresses refused at socket level, `allowLocal` covers the called host only; http(s) only |
| Imported archives | entry names | `container::safeName` on zip, tar and 7z |
| Imported archives: cost | counts, sizes, key derivations | 7z stream count, header size and keys per archive, and the KDBX Argon2 work, are now capped |
| Parsers | import, 7z, URL, base64, sealed frames, text rules | mutation tests `ImportFuzz`, `InputFuzz`, `RequestFuzz` (fixed seeds) |

## Rights of a paired device

Given device by device on the computer that runs xnote (Settings > Server: the device list, and the pairing screen for
the next one). Off by default, never set through the tunnel or by the AI, forgotten with the device.

| Right | Without it | With it |
| ----- | ---------- | ------- |
| Run tools on this PC | 403 `server.right_tools` on the OSINT programs, the install wizard and the launch of what it wrote | allowed |
| Change the network route | 403 `server.right_route` on a less private route (Tor, then SOCKS5, then direct), another SOCKS5 address, scripts or lookups turned on, a source turned on again | allowed |

Towards a more private setting needs no right. Refused whatever the rights: the scan of host folders, the MCP server and
its token, the choice of the SearXNG address (it may be a local one), the rights themselves. A right taken back applies
at once and a running OSINT program of that device is killed (the process xnote started).

Taking a right back does not cut an install job already running: a half-done install is worse than a finished one.

### The protection of a base

Lowered on the computer only, no right gives it to a paired device (403 `server.protection_host_only`):

- a higher self-destruct limit (failed passphrases) on a sealed base, or none; a lower one is allowed
- a migration whose target lacks a protection bit of the source (encrypted, sensitive)

The idle auto-wipe delay has no setting a device reaches (15 minutes, fixed). The auto-lock delay of the Vault screen
lives in the page: on a paired device the page offers no delay longer than the default and no "Never", which the server
cannot enforce. The page heartbeat of a paired device does not count: the "server lost" wipe watches the page of the
computer. Its other requests are activity and put the idle wipe off, like any use of xnote.

## Known limits, kept on purpose or still open

The first four are shown on the server screen and by `serve --lan | --tailscale | --bind` before it listens.

- Server mode travels over plain HTTP: an active attacker on the network can serve a changed page and read the code.
  No certificate warning was asked for; use Tailscale on an untrusted network.
- The page computes CPace with its own Elligator2 map over the field of `noble-curves`; `BigInt` is not constant time.
- A host of the network can keep starting pairings: the code is renewed every 5 starts (denial of pairing only).
- A paired device acts as the user on the data: it reads and writes the unlocked bases, changes their settings and
  sends their lookups and web searches. It never lowers the protection by itself (see "Rights of a paired device").
- Imports and blobs over 16 MiB are refused through the tunnel; no `Range` requests there.
- Profiler text rules of the user are regular expressions: a pathological one can be slow.
- Record data passes through `std::string` outside the secret fields, which stay in `SecureBuffer`.

## Still to do at the final check

- Every test under Debug and ASan / UBSan, the fuzz tests included.
- Coverage (`coverage`), RAM and speed on the real window (`benchmark`, `tests/bench`).
- The portable build (`scripts/portable.sh`) in its container.
