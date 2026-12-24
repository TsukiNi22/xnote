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
##  @file InstallType.hpp

File Description:
##  Types of the install module: discovered base, creation request, unlock outcome
\**************************************************************/

#ifndef INSTALLTYPE_H
    #define INSTALLTYPE_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include <filesystem> // std::filesystem::path
    #include <optional>   // std::optional
    #include <cstdint>    // std::uint8_t
    #include <string>     // std::string

namespace xnote::api { // namespace start
class IRecordStore;
} // namespace end

namespace xnote::storage::blobs { // namespace start
class BlobService;
} // namespace end

namespace xnote::install { // namespace start
//----------------------------------------------------------------//
/* DEFINE */

#define XNOTE_LEVEL_OPEN 0       // not encrypted, not sensitive
#define XNOTE_LEVEL_ENCRYPTED 1  // encrypted only
#define XNOTE_LEVEL_SENSITIVE 2  // sensitive only (nothing to unlock)
#define XNOTE_LEVEL_RESTRICTED 3 // encrypted and sensitive

#define XNOTE_FAILURES_DEFAULT 5 // self-destruct threshold of a sealed base by default

//----------------------------------------------------------------//
/* ENUM */

enum class UnlockStatus: std::uint8_t {
    Opened,
    WrongPassphrase,
    Destroyed, // the failure counter reached 0: the base was overwritten and removed
};

//----------------------------------------------------------------//
/* STRUCT */

// One base found in a root folder: what the clear part of the base says, never a secret
struct BaseEntry {
    std::string id;                    // [a-z0-9-]{1,64}: the routes /b/{id}, a random one for a sealed base
    std::filesystem::path folder;      // the base folder
    std::string alias;                 // listing name (generated for a sealed base, the name of an Open one)
    std::string displayName;           // custom listing name of a sealed base, clear text; empty = none
    std::string mode;                  // notebook, profiler, vault
    std::string kind = "open";         // open, sealed
    int level = XNOTE_LEVEL_OPEN;      // encrypted (1) + sensitive (2)
    std::string name;                  // real name, empty while the base is locked
    std::string owner;                 // empty while the base is locked
    std::string created;               // ISO date, empty while the base is locked
    int maxFailures = -1;              // sealed: failures allowed before the self-destruct (0 = off), clear part; -1 = not known
    bool locked = false;               // sealed and not unlocked
    bool refused = false;              // the main app role does not open it (level above 0)
    bool readOnly = false;             // the unlocked base was opened read-only
};

// POST /bases after the shape check: the semantic rules are the catalog's
struct CreateRequest {
    std::string mode;
    std::string preset;                // open, restricted, custom
    std::optional<bool> encrypted;     // custom only
    std::optional<bool> sensitive;     // custom only
    std::string name;
    std::string owner;
    std::optional<std::string> alias;
    std::optional<std::string> theme;
    std::optional<std::string> displayName;
    bool displayNameAck = false;
    std::optional<std::string> duressAction; // decoy, wipe (set with a duress passphrase)
    std::optional<int> maxFailures;    // 0 = no self-destruct, 1..50
    bool hasPassphrase = false;        // the secrets themselves travel apart, in SecureBuffer
    bool hasDuress = false;
};

// PUT /bases/{b}/settings: a member that is not set stays as it is
struct ListingChange {
    std::optional<std::string> alias;
    std::optional<std::string> displayName;   // "" removes it
    bool displayNameAck = false;
    std::optional<int> maxFailures;           // 0 = off, 1..50
};
// What the opener needs to write a new base (the secrets travel apart)
struct CreateSpec {
    std::string mode;
    int level = XNOTE_LEVEL_OPEN;
    std::string name;
    std::string owner;
    std::string alias;                 // sealed only
    std::string displayName;           // sealed only, empty = none
    std::string duressAction;          // decoy, wipe, empty = no duress slot
    int maxFailures = 5;               // sealed only
};

// An unlocked or new base: its record store stays owned by the opener
struct OpenedBase {
    xnote::api::IRecordStore* store = nullptr;
    xnote::install::BaseEntry entry;   // real name, owner, created filled in
    xnote::storage::blobs::BlobService* blobs = nullptr; // the blobs of the base (M4), owned by the opener like the store; none for a fake
};

struct UnlockOutcome {
    xnote::install::UnlockStatus status = xnote::install::UnlockStatus::Opened;
    std::optional<int> remaining;      // WrongPassphrase: failures left before the self-destruct, none when it is off
    xnote::install::OpenedBase opened; // Opened only
};

} // namespace end
#endif /* INSTALLTYPE_H */
