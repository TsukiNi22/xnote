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
##  @file SealedType.hpp

File Description:
##  Sizes, limits and types of the sealed base format
\**************************************************************/

#ifndef SEALEDTYPE_H
    #define SEALEDTYPE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include "../../crypto/SecureBuffer.hpp" // xnote::crypto::SecureBuffer
    #include "../../crypto/CryptoType.hpp"   // xnote::crypto::Argon2Params, xnote::crypto::SALT_SIZE, xnote::crypto::KEY_SIZE
    #include "../StorageType.hpp"            // xnote::storage::Mode
    #include <string_view>                   // std::string_view
    #include <optional>                      // std::optional
    #include <cstdint>                       // std::uint8_t, std::uint16_t, std::uint32_t, std::uint64_t
    #include <cstddef>                       // std::size_t
    #include <string>                        // std::string
    #include <array>                         // std::array

namespace xnote::storage::sealed { // namespace start
//----------------------------------------------------------------//
/* DEFINE */

/* file (layout in docs/dev/ARCHITECTURE.md, section 4 "Sealed base") */
inline constexpr std::string_view MAGIC = std::string_view("XNOTE\0", 6);
inline constexpr std::uint16_t FORMAT_VERSION = 1;
inline constexpr std::size_t COUNTER_OFFSET = 8; // records A and B
inline constexpr std::size_t COUNTER_RECORD_SIZE = 16; // seq (4), failures (4), check (8)
inline constexpr std::size_t HEADER_SIZE_OFFSET = 40; // H (u32)
inline constexpr std::size_t HEADER_BODY_OFFSET = 44; // first byte counted by H
inline constexpr std::size_t HEADER_MAX = 65536; // limit of H
inline constexpr std::size_t FILE_ID_SIZE = 16;
inline constexpr std::size_t CHECK_SIZE = 16; // header check
inline constexpr std::size_t COUNTER_CHECK_SIZE = 8;
inline constexpr std::size_t SAVE_SALT_SIZE = 16; // before the envelope of a region: its key is hkdf(data key, save salt)
/* slots */
inline constexpr std::size_t SLOT_COUNT = 2; // the real one and the duress one (or random bytes), at a random position
inline constexpr std::size_t SLOT_PLAIN_SIZE = 48; // data key (32), flags (1), zeros (15)
inline constexpr std::size_t SLOT_SIZE = xnote::crypto::NONCE_SIZE + SLOT_PLAIN_SIZE + xnote::crypto::TAG_SIZE; // 76
inline constexpr std::uint8_t SLOT_FLAG_WIPE = 0x01; // destroy the other slot when this one opens
/* clear fields */
inline constexpr std::size_t ALIAS_MAX = 192; // bytes (48 characters of the alias rules)
inline constexpr std::size_t DISPLAY_NAME_MAX = 255; // bytes, 0 = none
inline constexpr int MAX_FAILURES_MAX = 50; // 0 = no self-destruct
/* body */
inline constexpr std::uint64_t IMAGE_MAX = 1024ULL * 1024 * 1024; // SQLite memdb limit (1 GiB)
inline constexpr std::uint64_t PADDING_MIN = 1024 * 1024; // plain text of a region: 1 MiB at least, then Padme
inline constexpr std::uint32_t ARGON2_MEMORY_CAP = 1024 * 1024; // KiB (1 GiB): parameters read from a file, beside kdf::check
/* save */
inline constexpr int SAVE_DELAY_MS = 250; // after a committed write, the writes of the window join it

//----------------------------------------------------------------//
/* ENUM */

enum class UnlockStatus: std::uint8_t {
    Opened, // the real or the duress passphrase: the same status, nothing tells them apart
    WrongPassphrase,
    Destroyed, // the counter reached maxFailures: the slots were overwritten, the files removed
};

enum class DuressAction: std::uint8_t {
    None, // the second slot and region are random bytes
    Decoy, // the duress passphrase opens a decoy base of the same mode
    Wipe, // the duress passphrase destroys the real slot, then opens an empty base of the same mode
};

//----------------------------------------------------------------//
/* STRUCT */

struct Counter {
    std::uint32_t seq = 0; // the valid record with the higher seq wins
    std::uint32_t failures = 0; // failed unlocks since the last success
};

// Everything of a sealed file but its regions: public bytes only, never a key
struct Header {
    xnote::storage::sealed::Counter counter;
    bool counterValid = true; // false: both records damaged, the count started again at 0
    std::array<std::uint8_t, xnote::storage::sealed::FILE_ID_SIZE> fileId{};
    std::array<std::uint8_t, xnote::crypto::SALT_SIZE> salt{};
    xnote::crypto::Argon2Params params;
    xnote::storage::Mode mode = xnote::storage::Mode::Profiler;
    int level = 3; // 1 encrypted, 3 restricted (encrypted + sensitive)
    int maxFailures = 5; // 0 = off (clear part from here)
    std::string alias;
    std::string displayName; // empty = none
    std::array<std::array<std::uint8_t, xnote::storage::sealed::SLOT_SIZE>, xnote::storage::sealed::SLOT_COUNT> slots{};
    std::array<std::uint64_t, xnote::storage::sealed::SLOT_COUNT> regionSizes{}; // L0, L1
    std::size_t size = 0; // bytes before region 0 (44 + H)
};

// A new sealed base (the passphrases travel apart, in SecureBuffer)
struct CreateSpec {
    xnote::storage::Mode mode = xnote::storage::Mode::Profiler;
    int level = 3; // 1 or 3
    std::string name; // real name, encrypted
    std::string owner; // encrypted, empty = none
    std::string alias; // clear
    std::string displayName; // clear, empty = none
    int maxFailures = 5; // 0 to 50
    xnote::storage::sealed::DuressAction duress = xnote::storage::sealed::DuressAction::None;
    xnote::crypto::Argon2Params params; // the defaults of crypto (64 MiB, t = 3, p = 4); lower only in the tests
};

struct UnlockResult {
    xnote::storage::sealed::UnlockStatus status = xnote::storage::sealed::UnlockStatus::WrongPassphrase;
    std::optional<int> remaining; // WrongPassphrase: tries left before the self-destruct, none when it is off
    bool counterReset = false; // both counter records were damaged: the count started again at 0 (a warning to log)
};

} // namespace end

#endif /* SEALEDTYPE_H */
