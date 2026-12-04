/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 04/12/2026 by @author Tsukini

File Name:
##  @file CryptoType.hpp

File Description:
##  Types of the crypto: sizes, Argon2id parameters, digests, hardening status, byte sink
\**************************************************************/

#ifndef CRYPTOTYPE_H
    #define CRYPTOTYPE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include <functional> // std::function
    #include <cstdint>    // std::uint8_t, std::uint32_t, std::uint64_t
    #include <cstddef>    // std::size_t
    #include <span>       // std::span

namespace xnote::crypto { // namespace start
//----------------------------------------------------------------//
/* DEFINE */

/* aead (AES-256-GCM) */
inline constexpr std::size_t KEY_SIZE = 32; // 256-bit keys (AES-256-GCM, data keys, sub-keys)
inline constexpr std::size_t NONCE_SIZE = 12; // 96-bit random nonces
inline constexpr std::size_t TAG_SIZE = 16; // 128-bit tags

/* envelope */
inline constexpr std::size_t CHUNK_SIZE = 1024 * 1024; // plain text of one record (1 MiB)
inline constexpr std::size_t STREAM_ID_SIZE = 16; // random id at the start of an envelope, in the AAD of each record
inline constexpr std::size_t RECORD_SIZE = NONCE_SIZE + CHUNK_SIZE + TAG_SIZE; // one full record: nonce || cipher || tag

/* kdf (Argon2id, RFC 9106) */
inline constexpr std::size_t SALT_SIZE = 16; // salt of a passphrase key
inline constexpr std::uint32_t ARGON2_MEMORY_MAX = 4 * 1024 * 1024; // KiB (4 GiB): limit of the parameters read from a file
inline constexpr std::uint32_t ARGON2_ITERATIONS_MAX = 64;
inline constexpr std::uint32_t ARGON2_LANES_MAX = 64;

//----------------------------------------------------------------//
/* ENUM */

enum class Digest: std::uint8_t {
    Sha256, // RFC 5869 vectors
    Sha512, // xnote sub-keys
};

//----------------------------------------------------------------//
/* STRUCT */

// Cost of a passphrase key, stored by the caller next to the salt (sealed base header)
struct Argon2Params {
    std::uint32_t memory = 64 * 1024; // KiB (64 MiB), at least 8 per lane
    std::uint32_t iterations = 3; // passes over the memory (t)
    std::uint32_t lanes = 4; // parallelism (p)
};

// What hardenProcess() could set (best effort: each step is independent)
struct HardeningStatus {
    bool coreDumpsOff = false; // RLIMIT_CORE = 0 (Linux), WER dumps off (Windows)
    bool notDumpable = false; // PR_SET_DUMPABLE = 0: no core, no ptrace by the same user (Linux)
    bool errorReportingOff = false; // no error dialog, no WER report (Windows)
    std::uint64_t lockLimit = 0; // bytes the process may lock (mlock) after raising the soft limit, UINT64_MAX = no limit
};

//----------------------------------------------------------------//
/* TYPEDEF */

using ByteSink = std::function<void(const std::span<const std::uint8_t> bytes)>; // output of a stream (envelope)

} // namespace end
#endif /* CRYPTOTYPE_H */
